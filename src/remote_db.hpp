#pragma once
#include "json.hpp"
#include <dlfcn.h>
#include <memory>

// Interpreter-only client adapters. Keep connection details out of source,
// generated programs, diagnostics and command-line arguments.
namespace remote_db {
struct Library {
    void* handle;
    explicit Library(const char* file):handle(dlopen(file,RTLD_NOW|RTLD_LOCAL)){
        if(!handle) throw runtime_error(string("Driver tidak tersedia: ")+file);
    }
    Library(const Library&)=delete;
    template<typename F> F load(const char* name){
        auto p=dlsym(handle,name);
        if(!p) throw runtime_error("Versi driver tidak didukung");
        return reinterpret_cast<F>(p);
    }
};
#define DRIVER_FN(name,ret,...) using name##_fn=ret(*)(__VA_ARGS__);name##_fn name=load<name##_fn>(#name)
struct Profile {
    string database,user,password,port;
    unsigned portNumber=0;
    Profile(const string& prefix,bool postgres){
        if(prefix.empty()||prefix.size()>80||!ident(prefix.front())||
           !all_of(prefix.begin(),prefix.end(),[](char c){return ident(c)||digit(c);}))
            throw runtime_error("Nama profil database tidak sah");
        auto get=[&](string key){
            auto p=getenv((prefix+"_"+key).c_str());
            return p?string(p):string();
        };
        database=get("DATABASE");user=get("USER");password=get("PASSWORD");port=get("PORT");
        if(database.empty()||user.empty()||password.empty()) throw runtime_error("Profil database belum lengkap");
        if(port.empty()) port=postgres?"5432":"3306";
        auto end=port.data()+port.size();
        auto parsed=from_chars(port.data(),end,portNumber);
        if(parsed.ec!=errc()||parsed.ptr!=end||!portNumber||portNumber>65535)
            throw runtime_error("Port database tidak sah");
    }
};
struct Param {
    bool null=false;
    string text;
    explicit Param(const Value& v){
        const Value* value=&v;
        while(optionalType(value->type)){
            if(value->items.empty()){null=true;return;}
            value=&value->items.front();
        }
        text=display(*value,{});
        if(text.find('\0')!=string::npos) throw runtime_error("NUL tidak didukung sebagai parameter");
    }
};
struct Rows {
    string data="[";
    vector<string> keys;
    set<string> names;
    void addName(const char* name){
        if(!name||!validUTF(name)||!names.insert(name).second) throw runtime_error("Gunakan alias kolom unik");
        keys.push_back(structured::quote(name));
    }
    void add(size_t i,const char* value,size_t length){
        if(length>4194304) throw runtime_error("Kolom melebihi 4 MiB");
        if(i==0){if(data.size()>1) data+=',';data+='{';}
        else data+=',';
        data+=keys.at(i)+":";
        if(!value) data+="null";
        else {
            string s(value,length);
            if(!validUTF(s)) throw runtime_error("Hasil bukan UTF-8");
            data+=structured::quote(s);
        }
        if(i+1==keys.size()) data+='}';
        if(data.size()>=4194304) throw runtime_error("Hasil melebihi 4 MiB");
    }
    Value finish(){data+=']';return Value("String",0,move(data));}
};

struct PGconn;
struct PGresult;
using NoticeProcessor=void(*)(void*,const char*);
struct Postgres:Library {
    Postgres():Library("libpq.so.5"){}
    DRIVER_FN(PQconnectdbParams,PGconn*,const char* const*,const char* const*,int);
    DRIVER_FN(PQfinish,void,PGconn*);
    DRIVER_FN(PQstatus,int,const PGconn*);
    DRIVER_FN(PQexecParams,PGresult*,PGconn*,const char*,int,const unsigned*,const char* const*,const int*,const int*,int);
    DRIVER_FN(PQclear,void,PGresult*);
    DRIVER_FN(PQresultStatus,int,const PGresult*);
    DRIVER_FN(PQcmdTuples,char*,PGresult*);
    DRIVER_FN(PQntuples,int,const PGresult*);
    DRIVER_FN(PQnfields,int,const PGresult*);
    DRIVER_FN(PQfname,char*,const PGresult*,int);
    DRIVER_FN(PQgetisnull,int,const PGresult*,int,int);
    DRIVER_FN(PQgetlength,int,const PGresult*,int,int);
    DRIVER_FN(PQgetvalue,char*,const PGresult*,int,int);
    DRIVER_FN(PQsetNoticeProcessor,NoticeProcessor,PGconn*,NoticeProcessor,void*);
    Value run(const Profile& cfg,const string& sql,const vector<Param>& params,bool query){
        const char* keys[]={"host","hostaddr","port","user","password","dbname","connect_timeout",
                            "client_encoding","options",nullptr};
        const char* values[]={"127.0.0.1","127.0.0.1",cfg.port.c_str(),cfg.user.c_str(),cfg.password.c_str(),
                              cfg.database.c_str(),"3","UTF8","-c statement_timeout=5000",nullptr};
        unique_ptr<PGconn,PQfinish_fn> connection(PQconnectdbParams(keys,values,0),PQfinish);
        if(!connection||PQstatus(connection.get())!=0) throw runtime_error("Koneksi PostgreSQL gagal");
        PQsetNoticeProcessor(connection.get(),[](void*,const char*){},nullptr);
        vector<const char*> inputs;
        for(auto& param:params) inputs.push_back(param.null?nullptr:param.text.c_str());
        unique_ptr<PGresult,PQclear_fn> result(PQexecParams(connection.get(),sql.c_str(),int(inputs.size()),
            nullptr,inputs.data(),nullptr,nullptr,0),PQclear);
        auto p=result.get();
        if(!p||PQresultStatus(p)!=(query?2:1)) throw runtime_error("Pernyataan atau bentuk hasil PostgreSQL tidak sesuai");
        if(!query){
            string count=PQcmdTuples(p);
            long long n=0;
            if(!count.empty()){
                auto r=from_chars(count.data(),count.data()+count.size(),n);
                if(r.ec!=errc()||r.ptr!=count.data()+count.size()) throw runtime_error("Jumlah baris tidak sah");
            }
            return Value("Int",n);
        }
        Rows rows;
        int width=PQnfields(p),height=PQntuples(p);
        for(int j=0;j<width;j++) rows.addName(PQfname(p,j));
        for(int i=0;i<height;i++) for(int j=0;j<width;j++)
            rows.add(j,PQgetisnull(p,i,j)?nullptr:PQgetvalue(p,i,j),PQgetlength(p,i,j));
        return rows.finish();
    }
};

struct MYSQL;
struct MYSQL_RES;
struct MYSQL_FIELD;
struct Maria:Library {
    Maria():Library("libmariadb.so.3"){}
    DRIVER_FN(mysql_init,MYSQL*,MYSQL*);
    DRIVER_FN(mysql_close,void,MYSQL*);
    DRIVER_FN(mysql_options,int,MYSQL*,int,const void*);
    DRIVER_FN(mysql_real_connect,MYSQL*,MYSQL*,const char*,const char*,const char*,const char*,unsigned,const char*,unsigned long);
    DRIVER_FN(mysql_real_query,int,MYSQL*,const char*,unsigned long);
    DRIVER_FN(mysql_use_result,MYSQL_RES*,MYSQL*);
    DRIVER_FN(mysql_free_result,void,MYSQL_RES*);
    DRIVER_FN(mysql_fetch_row,char**,MYSQL_RES*);
    DRIVER_FN(mysql_fetch_lengths,unsigned long*,MYSQL_RES*);
    DRIVER_FN(mysql_fetch_field_direct,MYSQL_FIELD*,MYSQL_RES*,unsigned);
    DRIVER_FN(mysql_num_fields,unsigned,MYSQL_RES*);
    DRIVER_FN(mysql_field_count,unsigned,MYSQL*);
    DRIVER_FN(mysql_errno,unsigned,MYSQL*);
    DRIVER_FN(mysql_affected_rows,unsigned long long,MYSQL*);
    // Use server-side PREPARE and EXECUTE USING. Only hex literals enter
    // the SET commands, independently of the connection SQL escape mode.
    static string literal(const string& text){
        string s="CONVERT(X'";
        const char* digits="0123456789ABCDEF";
        for(unsigned char c:text){s+=digits[c>>4];s+=digits[c&15];}
        return s+"' USING utf8mb4)";
    }
    Value run(const Profile& cfg,const string& sql,const vector<Param>& params,bool query){
        unique_ptr<MYSQL,mysql_close_fn> client(mysql_init(nullptr),mysql_close);
        auto db=client.get();
        unsigned timeout=5,disabled=0;
        // MariaDB Connector/C 3: connect timeout, charset, LOCAL INFILE, read/write timeout.
        if(!db||mysql_options(db,0,&timeout)||mysql_options(db,7,"utf8mb4")||mysql_options(db,8,&disabled)||
           mysql_options(db,11,&timeout)||mysql_options(db,12,&timeout))
            throw runtime_error("Inisialisasi MySQL gagal");
        if(!mysql_real_connect(db,"127.0.0.1",cfg.user.c_str(),cfg.password.c_str(),cfg.database.c_str(),
                               cfg.portNumber,nullptr,0)) throw runtime_error("Koneksi MySQL gagal");
        auto send=[&](const string& command){
            if(mysql_real_query(db,command.c_str(),command.size())) throw runtime_error("Pernyataan MySQL gagal");
        };
        send("SET @orku_sql="+literal(sql));
        send("PREPARE orku_stmt FROM @orku_sql");
        string execute="EXECUTE orku_stmt",assign;
        for(size_t i=0;i<params.size();i++){
            auto key="@orku_"+to_string(i);
            assign+=(i?",":"SET ")+key+"="+(params[i].null?"NULL":literal(params[i].text));
            execute+=(i?",":" USING ")+key;
        }
        if(!assign.empty()) send(assign);
        send(execute);
        if(query!=(mysql_field_count(db)!=0)) throw runtime_error("Bentuk hasil MySQL tidak sesuai");
        if(!query){
            auto count=mysql_affected_rows(db);
            if(count>0x7fffffffffffffffULL) throw runtime_error("Jumlah baris tidak sah");
            return Value("Int",count);
        }
        unique_ptr<MYSQL_RES,mysql_free_result_fn> result(mysql_use_result(db),mysql_free_result);
        if(!result) throw runtime_error("Hasil MySQL tidak tersedia");
        Rows rows;
        auto p=result.get();
        unsigned width=mysql_num_fields(p);
        for(unsigned i=0;i<width;i++){
            // The first public member of MYSQL_FIELD is the column name.
            auto field=mysql_fetch_field_direct(p,i);
            if(!field) throw runtime_error("Metadata MySQL tidak tersedia");
            char* name=nullptr;
            __builtin_memcpy(&name,field,sizeof name);
            rows.addName(name);
        }
        while(auto values=mysql_fetch_row(p)){
            auto lengths=mysql_fetch_lengths(p);
            if(!lengths) throw runtime_error("Panjang kolom tidak tersedia");
            for(unsigned i=0;i<width;i++) rows.add(i,values[i],lengths[i]);
        }
        if(mysql_errno(db)) throw runtime_error("Pembacaan hasil MySQL gagal");
        return rows.finish();
    }
};
#undef DRIVER_FN

inline Value call(const string& name,const vector<Value>& args,Token t,bool checking){
    bool pg=name.starts_with("postgres.");
    auto method=name.substr(name.find('.')+1);
    if(method!="query"&&method!="exec") fail(t,"E101","Operasi database tidak dikenal");
    require((args.size()==2||args.size()==3)&&args[0].type=="String"&&args[1].type=="String",t);
    if(args.size()==3){
        require(isList(args[2].type),t);
        auto ty=inner(args[2].type);
        if(optionalType(ty)) ty=elementOf(ty);
        require(ty=="Bool"||ty=="String"||ty=="Float"||integers.count(ty),t,"Parameter harus skalar");
    }
    bool query=method=="query";
    if(checking) return Value(query?"String":"Int");
    try{
        Profile cfg(args[0].str,pg);
        auto& sql=args[1].str;
        if(sql.empty()||sql.size()>1048576||sql.find('\0')!=string::npos) throw runtime_error("SQL tidak sah");
        vector<Param> params;
        if(args.size()==3){
            if(args[2].items.size()>1024) throw runtime_error("Maksimum 1024 parameter");
            size_t bytes=0;
            for(auto& arg:args[2].items){
                params.emplace_back(arg);
                bytes+=params.back().text.size();
                if(bytes>1048576) throw runtime_error("Parameter melebihi 1 MiB");
            }
        }
        if(pg){
            static Postgres driver;
            return driver.run(cfg,sql,params,query);
        }
        static Maria driver;
        return driver.run(cfg,sql,params,query);
    }catch(const runtime_error& e){fail(t,"R315",e.what());}
}
}
