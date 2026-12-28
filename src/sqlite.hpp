#pragma once
#include "json.hpp"
#include <dlfcn.h>
#include <climits>

namespace db {
struct sqlite3;
struct sqlite3_stmt;
using Handle=sqlite3*;
using Statement=sqlite3_stmt*;
using Cleanup=void(*)(void*);
using Authorizer=int(*)(void*,int,const char*,const char*,const char*,const char*);

// Load the stable SQLite C ABI only when executing a database operation.
// No driver is loaded by check, build or programs that don't access SQLite.
struct Driver {
    void* lib=dlopen("libsqlite3.so.0",RTLD_LOCAL|RTLD_NOW);
    template<typename Fn> Fn symbol(const char* name){
        auto p=lib?dlsym(lib,name):nullptr;
        if(!p) throw runtime_error("SQLite 3 tidak tersedia");
        return reinterpret_cast<Fn>(p);
    }
#define SQL(name,ret,...) using name##_fn=ret(*)(__VA_ARGS__); name##_fn name=symbol<name##_fn>("sqlite3_" #name)
    SQL(open_v2,int,const char*,Handle*,int,const char*);
    SQL(close_v2,int,Handle);
    SQL(errmsg,const char*,Handle);
    SQL(prepare_v2,int,Handle,const char*,int,Statement*,const char**);
    SQL(finalize,int,Statement);
    SQL(step,int,Statement);
    SQL(stmt_readonly,int,Statement);
    SQL(bind_parameter_count,int,Statement);
    SQL(bind_text,int,Statement,int,const char*,int,Cleanup);
    SQL(bind_int64,int,Statement,int,long long);
    SQL(bind_double,int,Statement,int,double);
    SQL(bind_null,int,Statement,int);
    SQL(column_count,int,Statement);
    SQL(column_type,int,Statement,int);
    SQL(column_name,const char*,Statement,int);
    SQL(column_text,const unsigned char*,Statement,int);
    SQL(column_bytes,int,Statement,int);
    SQL(column_int64,long long,Statement,int);
    SQL(column_double,double,Statement,int);
    SQL(changes,int,Handle);
    SQL(last_insert_rowid,long long,Handle);
    SQL(busy_timeout,int,Handle,int);
    SQL(set_authorizer,int,Handle,Authorizer,void*);
#undef SQL
};
inline Driver& driver(){static Driver api;return api;}
inline string identifier(const string& key){
    if(key.empty()||!ident(key[0])||!all_of(key.begin(),key.end(),[](char c){return ident(c)||digit(c);}))
        throw runtime_error("Nama tabel atau kolom tidak sah");
    return "\""+key+"\"";
}
struct Connection {
    Driver& api=driver();
    Handle h=nullptr;
    explicit Connection(const string& path,bool readOnly){
        if(path.empty()||path.find('\0')!=string::npos||path==":memory:") throw runtime_error("Gunakan jalur berkas SQLite");
        if(api.open_v2(path.c_str(),&h,readOnly?1:6,nullptr)!=0){
            if(h) api.close_v2(h);
            throw runtime_error("Tidak dapat membuka SQLite");
        }
        api.busy_timeout(h,2000);
    }
    Connection(const Connection&)=delete;
    ~Connection(){api.close_v2(h);}
    void check(int rc){if(rc) throw runtime_error(api.errmsg(h));}
};
struct Query {
    Connection& db;
    Driver& api;
    Statement s=nullptr;
    Query(Connection& c,const string& sql):db(c),api(c.api){
        if(sql.size()>1048576||sql.find('\0')!=string::npos) throw runtime_error("Ukuran atau isi SQL tidak sah");
        const char* end=nullptr;
        db.check(api.prepare_v2(db.h,sql.data(),int(sql.size()),&s,&end));
        if(!s||!all_of(end,sql.data()+sql.size(),corelib::space)){
            api.finalize(s);
            throw runtime_error("Gunakan satu pernyataan SQL");
        }
    }
    Query(const Query&)=delete;
    ~Query(){api.finalize(s);}
    void bind(int i,const Value& v){
        if(v.type=="String"||v.variant){
            if(v.str.size()>INT_MAX) throw runtime_error("Parameter terlalu panjang");
            // Caller owns the arguments until the statement has been finalized.
            db.check(api.bind_text(s,i,v.str.c_str(),int(v.str.size()),nullptr));
        }else if(v.type=="Bool"||integers.count(v.type)){
            if(v.n>LLONG_MAX) throw runtime_error("Nilai terlalu besar untuk SQLite");
            db.check(api.bind_int64(s,i,(long long)v.n));
        }else if(v.type=="Float") db.check(api.bind_double(s,i,v.real));
        else if(optionalType(v.type)){
            if(v.items.empty()) db.check(api.bind_null(s,i));
            else bind(i,v.items.front());
        }else throw runtime_error("Parameter SQLite bukan skalar");
    }
    void arguments(const vector<Value>& args){
        if(int(args.size())!=api.bind_parameter_count(s)) throw runtime_error("Jumlah parameter SQL salah");
        for(size_t i=0;i<args.size();++i) bind(int(i)+1,args[i]);
    }
    bool row(){
        int rc=api.step(s);
        if(rc==100) return true;
        if(rc!=101) db.check(rc);
        return false;
    }
    void execute(){
        if(api.column_count(s)!=0) throw runtime_error("Gunakan query untuk membaca baris");
        row();
    }
    string text(int i){
        auto p=api.column_text(s,i);
        if(!p) throw runtime_error("Kolom teks tidak tersedia");
        string result(reinterpret_cast<const char*>(p),api.column_bytes(s,i));
        if(!validUTF(result)) throw runtime_error("Kolom bukan UTF-8");
        return result;
    }
    string rows(){
        if(!api.stmt_readonly(s)||!api.column_count(s)) throw runtime_error("query memerlukan SQL baca");
        string result="[";
        vector<string> keys;
        set<string> names;
        for(int i=0;i<api.column_count(s);++i){
            const char* name=api.column_name(s,i);
            if(!name||!validUTF(name)||!names.insert(name).second) throw runtime_error("Gunakan alias kolom unik");
            keys.push_back(structured::quote(name));
        }
        while(row()){
            if(result.size()>1) result+=',';
            result+='{';
            for(int i=0;i<int(keys.size());++i){
                if(i) result+=',';
                result+=keys[i]+":";
                switch(api.column_type(s,i)){
                case 1: result+=to_string(api.column_int64(s,i));break;
                case 2: result+=display(floating({},api.column_double(s,i)),{});break;
                case 3: result+=structured::quote(text(i));break;
                case 5: result+="null";break;
                default: throw runtime_error("Kolom BLOB belum didukung");
                }
                if(result.size()>4*1024*1024) throw runtime_error("Hasil query melebihi 4 MiB");
            }
            result+='}';
        }
        return result+"]";
    }
};
inline int migrationGuard(void*,int action,const char*,const char*,const char*,const char*){
    // Disallow explicit transaction, savepoint, attach, detach and PRAGMA.
    return action==22||action==32||action==24||action==25||action==19;
}
inline bool migrate(Connection& c,const Value& key,const vector<Value>& sql){
    if(key.str.empty()||sql.empty()) throw runtime_error("Migrasi perlu nama dan SQL");
    string source;
    for(auto& v:sql) source+=to_string(v.str.size())+":"+v.str;
    Query(c,"BEGIN IMMEDIATE").execute();
    // Closing the connection rolls back the complete migration on any failure.
    Query(c,"CREATE TABLE IF NOT EXISTS _orku_migrations(name TEXT PRIMARY KEY, source TEXT NOT NULL)").execute();
    bool applied=false;
    {
        Query existing(c,"SELECT source FROM _orku_migrations WHERE name=?");
        existing.bind(1,key);
        if(existing.row()){
            if(existing.text(0)!=source) throw runtime_error("Isi migrasi berubah");
            applied=true;
        }
    }
    if(!applied){
        c.check(c.api.set_authorizer(c.h,migrationGuard,nullptr));
        for(auto& v:sql) Query(c,v.str).execute();
        c.check(c.api.set_authorizer(c.h,nullptr,nullptr));
        Value body("String",0,move(source));
        Query record(c,"INSERT INTO _orku_migrations VALUES (?,?)");
        record.bind(1,key);record.bind(2,body);record.execute();
    }
    Query(c,"COMMIT").execute();
    return !applied;
}
inline Value call(const string& name,const vector<Value>& args,Token t,bool checking){
    bool migration=name=="sqlite.migrate",insert=name=="sqlite.insert",all=name=="sqlite.all";
    bool query=name=="sqlite.query";
    if(!migration&&!insert&&!query&&!all&&name!="sqlite.exec") fail(t,"E101","Operasi SQLite tidak dikenal");
    require(args.size()>=2&&args.size()<=3&&args[0].type=="String"&&args[1].type=="String",t);
    if(migration) require(args.size()==3&&args[2].type=="[String]",t);
    else if(insert) require(args.size()==3&&!primitives.count(args[2].type)&&!integers.count(args[2].type)
                        &&!optionalType(args[2].type)&&!isList(args[2].type)&&!args[2].variant,t,"Diperlukan record");
    else if(all) require(args.size()==2,t);
    else if(args.size()==3) require(isList(args[2].type),t);
    Value result(migration?"Bool":(query||all)?"String":"Int");
    if(checking) return result;
    try{
        Connection c(args[0].str,all||query);
        Query(c,"PRAGMA foreign_keys=ON").execute();
        string sql=args[1].str;
        if(migration) result.n=migrate(c,args[1],args[2].items);
        else if(insert){
            string names,params;
            for(auto& [key,v]:args[2].fields){
                if(!names.empty()){names+=',';params+=',';}
                names+=identifier(key);params+='?';
            }
            Query q(c,"INSERT INTO "+identifier(sql)+" ("+names+") VALUES ("+params+")");
            int i=0;
            for(auto& field:args[2].fields) q.bind(++i,field.second);
            q.execute();
            result.n=c.api.last_insert_rowid(c.h);
        }else{
            if(all) sql="SELECT * FROM "+identifier(sql);
            Query q(c,sql);
            if(args.size()==3) q.arguments(args[2].items);else q.arguments({});
            if(query||all) result.str=q.rows();
            else {q.execute();result.n=c.api.changes(c.h);}
        }
        return result;
    }catch(const runtime_error& e){fail(t,"R311",e.what());}
}
// Record mapping for a single table with integer primary key "id". Column
// names come from the Orku declaration and values always use bound parameters.
inline Value mapped(const string& name,const vector<Value>& args,Token t,bool checking,
                    const map<string,const Node*>& records,const map<string,set<string>>& enums){
    bool find=name=="sqlite.find",rows=name=="sqlite.rows",update=name=="sqlite.update";
    bool read=find||rows;
    require(args.size()==(find||update?4u:3u)&&args[0].type=="String"&&args[1].type=="String",t);
    if(!rows) require(args[2].type=="Int",t);
    string ty=args.back().type;
    if(read||update) require(records.count(ty)&&!enums.count(ty)&&!records.at(ty)->kids.empty(),t,"Diperlukan record");
    string list="["+ty+"]";
    Value result(read?(find?"Option["+ty+"]":list):"Int");
    if(checking) return result;
    try{
        string table=identifier(args[1].str);
        Connection c(args[0].str,read);
        Query(c,"PRAGMA foreign_keys=ON").execute();
        if(read){
            string cols;
            for(auto& f:records.at(ty)->kids){
                if(!cols.empty()) cols+=',';
                cols+=identifier(f.t.s);
            }
            string sql="SELECT "+cols+" FROM "+table+(find?" WHERE id=? LIMIT 1":" ORDER BY id");
            Query q(c,sql);
            if(find) q.bind(1,args[2]);
            auto raw=q.rows();
            auto decoded=structured::Decoder(raw,records,enums).decode(list);
            if(decoded.items.empty()) throw runtime_error("Kolom tidak cocok dengan tipe record");
            if(!find) return move(decoded.items.front());
            result.items=move(decoded.items.front().items);
            return result;
        }
        if(update){
            string assignments;
            for(auto& [key,value]:args[3].fields){
                if(key=="id") continue;
                if(!assignments.empty()) assignments+=',';
                assignments+=identifier(key)+"=?";
            }
            if(assignments.empty()) throw runtime_error("Tidak ada kolom untuk diubah");
            Query q(c,"UPDATE "+table+" SET "+assignments+" WHERE id=?");
            int i=0;
            for(auto& [key,value]:args[3].fields) if(key!="id") q.bind(++i,value);
            q.bind(++i,args[2]);q.execute();
        }else{
            Query q(c,"DELETE FROM "+table+" WHERE id=?");
            q.bind(1,args[2]);q.execute();
        }
        result.n=c.api.changes(c.h);
        return result;
    }catch(const runtime_error& e){fail(t,"R311",e.what());}
}

// Resolve relationships in one SELECT. A belongsTo relation can use an
// optional foreign key. hasMany and manyToMany use the source record's id.
inline Value relation(const string& name,const vector<Value>& args,Token t,bool checking,
                      const map<string,const Node*>& records,const map<string,set<string>>& enums){
    bool one=name=="sqlite.belongsTo",join=name=="sqlite.manyToMany";
    size_t index=join?5:3;
    require(args.size()==index+2,t,"Jumlah argumen relasi salah");
    for(size_t i=0;i<index;i++) require(args[i].type=="String",t);
    auto& source=args[index];
    auto& ty=args.back().type;
    for(auto& type:{source.type,ty})
        require(records.count(type)&&!enums.count(type)&&!records.at(type)->kids.empty(),t,"Relasi memerlukan record");
    if(!one){
        auto& fields=records.at(source.type)->kids;
        require(any_of(fields.begin(),fields.end(),[](auto& f){return f.t.s=="id"&&canonical(f.type)=="Int";}),
                t,"Record sumber memerlukan id Int");
    }
    Value result(one?"Option["+ty+"]":"["+ty+"]");
    if(checking) return result;
    try{
        const auto& fields=source.fields;
        string key=one?args[2].str:"id";
        if(!fields.count(key)) throw runtime_error("Field relasi tidak ditemukan");
        const Value* id=&fields.at(key);
        if(one&&id->type=="Option[Int]"){
            if(id->items.empty()) return result;
            id=&id->items.front();
        }
        if(id->type!="Int") throw runtime_error("Kunci relasi harus Int");
        string sql="SELECT ";
        bool first=true;
        for(auto& field:records.at(ty)->kids){
            if(!first) sql+=',';
            first=false;
            sql+="dst."+identifier(field.t.s);
        }
        sql+=" FROM "+identifier(args[1].str)+" AS dst";
        if(join){
            sql+=" JOIN "+identifier(args[2].str)+" AS link ON link."+identifier(args[4].str)+"=dst.id";
            sql+=" WHERE link."+identifier(args[3].str)+"=? ORDER BY dst.id";
        }else if(one) sql+=" WHERE dst.id=? LIMIT 1";
        else sql+=" WHERE dst."+identifier(args[2].str)+"=? ORDER BY dst.id";
        Connection c(args[0].str,true);
        Query q(c,sql);
        q.bind(1,*id);
        auto text=q.rows();
        auto decoded=structured::Decoder(text,records,enums).decode("["+ty+"]");
        if(decoded.items.empty()) throw runtime_error("Kolom relasi tidak cocok dengan tipe record");
        result.items=move(decoded.items.front().items);
        return result;
    }catch(const runtime_error& e){fail(t,"R311",e.what());}
}
}
