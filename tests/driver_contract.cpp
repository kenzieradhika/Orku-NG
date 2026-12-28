// Exercise adapter result paths with deterministic C API doubles, without a server.
#include "../src/remote_db.hpp"
#include <cassert>

namespace remote_db {
struct PGconn {};
struct PGresult {};
struct MYSQL {};
struct MYSQL_RES {};
struct MYSQL_FIELD { char* name; };
}
using namespace remote_db;
static char first[]="nama",second[]="kota",coffee[]="Es 'Kopi' 🙂";
static bool query=true;
static int closed=0,freed=0;
static vector<string> commands;

int main(){
    setenv("DEMO_DATABASE","demo",1);
    setenv("DEMO_USER","demo",1);
    setenv("DEMO_PASSWORD","demo",1);
    setenv("DEMO_PORT","1234",1);
    vector<Param> params{Param(Value("String",0,coffee)),Param(Value("Option[String]"))};
    string expected=R"([{"nama":"Es 'Kopi' 🙂","kota":null}])";
    if(dlopen("libpq.so.5",RTLD_NOW)){
        Postgres pg;
        pg.PQconnectdbParams=[](const char* const*,const char* const* vals,int expand){
            assert(!expand&&string(vals[0])=="127.0.0.1");
            static PGconn c;return &c;
        };
        pg.PQfinish=[](PGconn*){++closed;};
        pg.PQstatus=[](const PGconn*){return 0;};
        pg.PQsetNoticeProcessor=[](PGconn*,NoticeProcessor f,void*){return f;};
        pg.PQexecParams=[](PGconn*,const char* sql,int n,const unsigned*,const char* const* args,const int*,const int*,int){
            assert(n==2&&string(args[0])==coffee&&!args[1]);
            assert(string(sql)=="SELECT $1, $2");
            static PGresult result;return &result;
        };
        pg.PQclear=[](PGresult*){++freed;};
        pg.PQresultStatus=[](const PGresult*){return query?2:1;};
        pg.PQcmdTuples=[](PGresult*){static char count[]="12";return count;};
        pg.PQntuples=[](const PGresult*){return 1;};
        pg.PQnfields=[](const PGresult*){return 2;};
        pg.PQfname=[](const PGresult*,int i)->char*{return i?second:first;};
        pg.PQgetisnull=[](const PGresult*,int,int i){return i;};
        pg.PQgetlength=[](const PGresult*,int,int i){return i?0:int(sizeof coffee-1);};
        pg.PQgetvalue=[](const PGresult*,int,int)->char*{return coffee;};
        Profile cfg("DEMO",true);
        assert(pg.run(cfg,"SELECT $1, $2",params,true).str==expected);
        query=false;
        assert(pg.run(cfg,"SELECT $1, $2",params,false).n==12);
        assert(closed==2&&freed==2);
        cout<<"PostgreSQL adapter contract passed\n";
    }
    if(dlopen("libmariadb.so.3",RTLD_NOW)){
        Maria my;
        query=true;closed=freed=0;
        my.mysql_init=[](MYSQL*){static MYSQL c;return &c;};
        my.mysql_close=[](MYSQL*){++closed;};
        my.mysql_options=[](MYSQL*,int,const void*){return 0;};
        my.mysql_real_connect=[](MYSQL* c,const char* host,const char*,const char*,const char*,unsigned port,const char*,unsigned long){
            assert(string(host)=="127.0.0.1"&&port==1234);return c;
        };
        my.mysql_real_query=[](MYSQL*,const char* s,unsigned long n){commands.emplace_back(s,n);return 0;};
        my.mysql_use_result=[](MYSQL*){static MYSQL_RES res;return &res;};
        my.mysql_free_result=[](MYSQL_RES*){++freed;};
        my.mysql_fetch_row=[](MYSQL_RES*)->char**{static char* row[]={coffee,nullptr};static int i=0;return i++?nullptr:row;};
        my.mysql_fetch_lengths=[](MYSQL_RES*)->unsigned long*{static unsigned long len[]={sizeof coffee-1,0};return len;};
        my.mysql_fetch_field_direct=[](MYSQL_RES*,unsigned i){static MYSQL_FIELD f[]={{first},{second}};return f+i;};
        my.mysql_num_fields=[](MYSQL_RES*){return 2u;};
        my.mysql_field_count=[](MYSQL*){return query?2u:0u;};
        my.mysql_errno=[](MYSQL*){return 0u;};
        my.mysql_affected_rows=[](MYSQL*){return 12ULL;};
        Profile cfg("DEMO",false);
        assert(my.run(cfg,"SELECT ?, ?",params,true).str==expected);
        assert(commands.size()==4&&commands[0]=="SET @orku_sql=CONVERT(X'53454C454354203F2C203F' USING utf8mb4)");
        assert(commands[1]=="PREPARE orku_stmt FROM @orku_sql");
        assert(commands[2]=="SET @orku_0=CONVERT(X'457320274B6F70692720F09F9982' USING utf8mb4),@orku_1=NULL");
        assert(commands[3]=="EXECUTE orku_stmt USING @orku_0,@orku_1");
        query=false;
        assert(my.run(cfg,"DELETE FROM demo",{},false).n==12);
        assert(commands.size()==7&&commands.back()=="EXECUTE orku_stmt");
        assert(closed==2&&freed==1);
        cout<<"MySQL adapter contract passed\n";
    }
}
