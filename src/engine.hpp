#pragma once
#include "value.hpp"
#include "library.hpp"
#include "json.hpp"
#ifndef ORKU_PORTABLE
#include "http.hpp"
#include "sqlite.hpp"
#include "remote_db.hpp"
#include "web.hpp"
#endif
#include <future>
#include <functional>
#include <mutex>
inline mutex outputLock;

struct Binding { Value val; bool fixed=false,constant=false; };
using Env=map<string,Binding>;
struct Return { Value value; };
struct Jump { string kind; };
struct Exit {int status;};

struct Engine {
#ifndef ORKU_PORTABLE
    web::App app;
#endif
    function<void(const Node&,const Env&,const vector<string>&)> beforeStatement;
    map<string,const Node*> functions,records;
    set<string> modules,active,called;
    map<string,set<string>> enums;
    bool variant(const Node& n) const {
        return n.op=="field"&&n[0].op=="id"&&enums.count(n[0].t.s);
    }
    bool method(const Node& n) const {
        return n.op=="field"&&functions.count(n.t.s)&&
            (n[0].op!="id"||!modules.count(n[0].t.s));
    }
    Value typed(Value v) const {
        v.variant=enums.count(v.type);
        return v;
    }
    map<vector<string>,string> signatures;
    // Inferred types are kept separately for each specialization.
    vector<string> scopeKey;
    map<vector<string>,map<const Node*,string>> inferred;
    bool worker=false,checking=true,constant=false,inFunction=false;
    int loops=0,depth=0;
    string result;
    string typeVariable,concreteType;

    void validType(string ty,Token t,bool unit=false){
        if(ty.empty()) return;
        if(optionalType(ty)){validType(elementOf(ty),t);return;}
        if(isList(ty)){validType(inner(ty),t);return;}
        require((primitives.count(ty)&&(unit||ty!="Unit"))||integers.count(ty)||records.count(ty),t,"Tipe tidak dikenal "+ty);
    }
    void bind(Env& env,Token t,Value v,bool fixed=false,bool isConst=false){
        string s=t.s;
        if(!isConst&&isupper(s[0])) fail(t,"E010","Nama nilai harus dimulai huruf kecil atau _");
        if(env.count(s)||functions.count(s)||records.count(s)||modules.count(s)||s=="len"||s=="int"||s=="some"||s=="none"||s=="present"||s=="valueOr"||
           integers.count(canonical(s))||primitives.count(canonical(s))) fail(t,"E102","Nama sudah dipakai "+s);
        require(v.type!="Unit",t);
        env.emplace(s,Binding{move(v),fixed,isConst});
    }
    Binding& lookup(Env& env,Token t){
        if(!env.count(t.s)) fail(t,"E101","Nama tidak dikenal "+t.s);
        auto& b=env.at(t.s);
        if(constant&&!b.constant) fail(t,"E204","Diperlukan konstanta");
        return b;
    }
    Value field(const Value& v,Token t){
        require(records.count(v.type)&&!enums.count(v.type),t,"Diperlukan record");
        if(checking){
            for(auto& f:records.at(v.type)->kids) if(f.t.s==t.s) return typed(Value(canonical(f.type)));
        }
        require(v.fields.count(t.s),t,"Field tidak dikenal "+t.s);
        return v.fields.at(t.s);
    }
    Value text(Token t,Env& env){
        string s=t.s,r;
        for(size_t i=1;i<s.size()-1;i++){
            char c=s[i];
            if(c=='\\'){
                c=s[++i];r+=c=='n'?'\n':c=='t'?'\t':c=='r'?'\r':c;
            }else if((c=='{'||c=='}')&&s[i+1]==c){r+=c;++i;}
            else if(c=='}') fail(t,"E001","Kurawal tidak berpasangan");
            else if(c=='{'){
                if(constant) fail(t,"E204","Interpolasi dalam konstanta");
                Value v;
                bool first=true;
                do {
                    size_t start=++i;
                    if(!ident(s[i])) fail(t,"E001","Nama interpolasi tidak sah");
                    while(ident(s[i])||digit(s[i])) ++i;
                    Token key{s.substr(start,i-start),t.line,t.col+(int)start};
                    v=first?lookup(env,key).val:field(v,key);
                    first=false;
                }while(s[i]=='.');
                if(s[i]!='}') fail(t,"E001","Interpolasi belum ditutup");
                r+=display(v,t);
            }else r+=c;
        }
        return {"String",0,r};
    }
#ifndef ORKU_PORTABLE
    Value registerWeb(const Node& call,Env& env,bool filter,bool socket){
        Token t=call.t;
        require(call.kids.size()==(filter?2u:socket?3u:4u),t,"Jumlah argumen salah");
        auto& name=call.kids.back();
        require(name.op=="id"&&functions.count(name.t.s),t,"Diperlukan nama fungsi");
        Value method,path;
        if(!filter){
            method=socket?Value("String",0,"WS"):eval(call[1],env);
            path=eval(call[socket?1:2],env);
            require(method.type=="String"&&path.type=="String",t);
        }
        if(checking){
            auto result=invoke(*functions.at(name.t.s),{Value("String"),Value("String")});
            require(result.type==(filter?"Bool":"String"),t,"Tipe hasil callback tidak cocok");
        }else{
            if(app.active||inFunction) fail(t,"R312","Daftarkan callback di tingkat program");
            if(filter) app.filters.push_back(name.t.s);
            else app.add(method.str,path.str,name.t.s,t);
        }
        return {};
    }
    Value webCall(const string& name,Token t,const vector<Value>& args){
        if(name=="web.requireBearer"){
            require(args.size()==1&&args[0].type=="String",t);
            if(!checking){
                if(app.active||inFunction||args[0].str.empty()) fail(t,"R314","Konfigurasi bearer tidak sah");
                app.bearerEnv=args[0].str;
            }
            return {};
        }
        if(name=="web.serve"||name=="web.https"){
            bool tls=name=="web.https";
            require(args.size()==(tls?4u:2u)&&args[0].type=="Int"&&args[1].type=="Int",t);
            if(tls) require(args[2].type=="String"&&args[3].type=="String",t);
            if(checking) return Value("Int");
            if(args[0].n<1||args[0].n>65535||args[1].n<1||args[1].n>1000000)
                fail(t,"R312","Port atau batas permintaan tidak sah");
            web::Context ctx(nullptr,SSL_CTX_free);
            if(tls) ctx=web::serverContext(args[2].str,args[3].str,t);
            return Value("Int",app.serve(int(args[0].n),int(args[1].n),t,ctx.get(),
                [&](const string& handler,const string& a,const string& b){
                    return invoke(*functions.at(handler),{Value("String",0,a),Value("String",0,b)});
                }));
        }
        if(name=="web.render"){
            require(args.size()==2&&args[0].type=="String"&&records.count(args[1].type)&&!args[1].variant,t);
            if(checking) return Value("String");
            if(app.active) app.response.type="text/html; charset=utf-8";
            return Value("String",0,web::render(args[0].str,args[1],t));
        }
        if(name=="web.json"){
            require(args.size()==1&&args[0].type!="Unit",t);
            if(checking) return Value("String");
            if(app.active) app.response.type="application/json; charset=utf-8";
            return Value("String",0,structured::encode(args[0],t));
        }
        if(name=="web.header"){
            require(args.size()==1&&args[0].type=="String",t);
            if(checking) return Value("String");
            if(!app.active) fail(t,"R312","Tidak ada permintaan aktif");
            auto key=web::lowercase(args[0].str);
            return Value("String",0,app.request.headers.count(key)?app.request.headers.at(key):"");
        }
        if(name=="web.status"){
            require(args.size()==1&&args[0].type=="Int",t);
            if(!checking){
                auto code=args[0].n;
                if(!app.active||code<200||code>599||!web::reasons.count(int(code))) fail(t,"R312","Status respons tidak sah");
                app.response.status=int(code);
            }
            return {};
        }
        fail(t,"E101","Operasi web tidak dikenal");
    }
#endif
    Value builtin(string name,Token t,const vector<Value>& args){
#ifndef ORKU_PORTABLE
        if(name.starts_with("postgres.")||name.starts_with("mysql.")) return remote_db::call(name,args,t,checking);
        if(name.starts_with("web.")) return webCall(name,t,args);
        if(name=="sqlite.belongsTo"||name=="sqlite.hasMany"||name=="sqlite.manyToMany")
            return db::relation(name,args,t,checking,records,enums);
        if(name=="sqlite.find"||name=="sqlite.rows"||name=="sqlite.update"||name=="sqlite.delete")
            return db::mapped(name,args,t,checking,records,enums);
        if(name.starts_with("sqlite.")) return db::call(name,args,t,checking);
#endif
        if(name=="json.encode"){
            require(args.size()==1&&args[0].type!="Unit"&&args[0].type!="Range"&&args[0].type!="Duration",t);
            return Value("String",0,checking?"":structured::encode(args[0],t));
        }
        if(name=="json.decode"){
            require(args.size()==2&&args[0].type=="String"&&args[1].type!="Unit"&&args[1].type!="Range"&&args[1].type!="Duration",t);
            if(checking) return Value("Option["+args[1].type+"]");
            return structured::Decoder(args[0].str,records,enums).decode(args[1].type);
        }
#ifndef ORKU_PORTABLE
        if(name=="http.get"||name=="http.serve"){
            require(args.size()==2&&args[0].type=="Int"&&args[1].type=="String",t);
            bool server=name=="http.serve";
            Value v(server?"Bool":"String");
            if(!checking){
                auto port=args[0].n;
                bool ok=port>0&&port<=65535&&local_http::exchange(int(port),args[1].str,server,v.str);
                if(server) v.n=ok;
                else v.failed=!ok||!validUTF(v.str);
            }
            return v;
        }
#endif
        if(operations.count(name)) return libraryCall(operations.at(name),args,t,checking);
        if(name!="math.min"&&name!="math.max"&&name!="math.abs"&&name!="file.read"&&name!="len"&&name!="int")
            fail(t,"E101","Fungsi tidak ditemukan "+name);
        require(!args.empty(),t);
        auto& a=args[0];
        if(name=="math.min"||name=="math.max"){
            require(args.size()==2&&a.type=="Int"&&args[1].type=="Int",t);
            return {"Int",name=="math.min"?min(a.n,args[1].n):max(a.n,args[1].n)};
        }
        require(args.size()==1,t);
        if(name=="math.abs"){
            require(a.type=="Int",t);
            return checking?Value("Int"):checked(t,"Int",a.n<0?-a.n:a.n);
        }
        if(name=="len"){
            if(isList(a.type)) return {"Int",(Wide)a.items.size()};
            require(a.type=="String",t);
            return {"Int",count_if(a.str.begin(),a.str.end(),[](char c){return (c&192)!=128;})};
        }
        if(name=="int"){
            require(a.type=="String",t);
            Value v("Int");
            if(!checking){
                auto p=a.str.data(),end=p+a.str.size();
                if(p!=end&&*p=='+') ++p;
                long long n=0;
                auto r=from_chars(p,end,n);
                v.failed=r.ec!=errc()||r.ptr!=end||a.str.starts_with("+-");v.n=n;
            }
            return v;
        }
        if(name=="file.read"){
            require(a.type=="String",t);
            Value v("String");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                ifstream f(a.str,ios::binary);
                if(!f) v.failed=true;
                else{
                    char buf[8192];
                    while(f.read(buf,sizeof buf)||f.gcount()) v.str.append(buf,f.gcount());
                    v.failed=f.bad()||!validUTF(v.str);
                }
            }
            return v;
        }
        fail(t,"E101","Fungsi tidak ditemukan "+name);
    }
    Value invoke(const Node& f,const vector<Value>& args){
        Depth guard(depth,f.t);
        string name=f.t.s;
        vector<string> sig{name};
        Env local;
        require(args.size()+1==f.kids.size(),f.t,"Jumlah argumen salah");
        string concrete;
        auto specialize=[&](string pattern){
            if(wrapsType(pattern,f.generic)){
                if(concrete.empty()) fail(f.t,"E202","Parameter tipe tidak dapat disimpulkan");
                pattern.replace(pattern.rfind(f.generic),f.generic.size(),concrete);
            }
            return canonical(pattern);
        };
        for(size_t i=0;i<args.size();i++){
            if(wrapsType(f[i].type,f.generic)&&concrete.empty()){
                auto pattern=f[i].type;
                concrete=args[i].type;
                while(pattern!=f.generic){
                    if(isList(pattern)){
                        require(isList(concrete),f[i].t);
                        concrete=inner(concrete);pattern=inner(pattern);
                    }else{
                        require(optionalType(concrete),f[i].t);
                        concrete=elementOf(concrete);pattern=elementOf(pattern);
                    }
                }
            }
            auto ty=specialize(f[i].type);
            validType(ty,f[i].t);
            require(ty.empty()||ty==args[i].type,f[i].t);
            sig.push_back(args[i].type);
            bind(local,f[i].t,args[i],true);
        }
        if(checking&&signatures.count(sig)) return Value(signatures.at(sig));
        auto old=result;
        bool was=inFunction;
        int outer=loops;
        result=specialize(f.type);validType(result,f.t,true);
        if(checking){
            called.insert(name);
            if(active.count(name)){
                if(!f.generic.empty()&&scopeKey!=sig) fail(f.t,"E202","Rekursi generik harus memakai tipe yang sama");
                if(result.empty()||any_of(f.kids.begin(),f.kids.end()-1,[](auto& p){return p.type.empty();}))
                    fail(f.t,"E202","Rekursi perlu anotasi lengkap");
                Value v(result);result=old;return v;
            }
            active.insert(name);
        }
        auto savedVariable=typeVariable,savedType=concreteType;
        typeVariable=f.generic;concreteType=concrete;
        auto outerKey=scopeKey;
        scopeKey=sig;
        loops=0;inFunction=true;
        Value v;
        auto& body=f.kids.back();
        try{
            if(body.op=="block"){
                bool closed=exec(body,local);
                if(result.empty()) result="Unit";
                if(checking&&!closed&&result!="Unit") fail(f.t,"E203","Jalur tanpa give");
                v=Value(result);
            }else v=eval(body,local,result);
        }catch(Return& r){v=r.value;}
        catch(...){
            typeVariable=move(savedVariable);concreteType=move(savedType);
            scopeKey=move(outerKey);loops=outer;inFunction=was;result=move(old);
            throw;
        }
        if(checking){
            require(result.empty()||result==v.type,f.t);
            signatures[sig]=v.type;active.erase(name);
        }
        typeVariable=move(savedVariable);concreteType=move(savedType);
        scopeKey=outerKey;
        loops=outer;inFunction=was;result=old;
        return v;
    }
    string callee(const Node& a){
        if(a.op=="id"||method(a)) return a.t.s;
        require(a.op=="field"&&a[0].op=="id",a.t);
        if(!modules.count(a[0].t.s)) fail(a[0].t,"E101","Modul belum diimpor");
        return a[0].t.s+"."+a.t.s;
    }
    bool fallible(const Node& a){
        if(a.op!="call") return false;
        auto s=callee(a[0]);return s=="int"||s=="file.read"||s=="http.get";
    }
    Value eval(const Node& a,Env& env,string expected="",bool allowResult=false){
        auto value=typed(evaluate(a,env,expected,allowResult));
        if(checking) inferred[scopeKey][&a]=value.type;
        return value;
    }
    Value evaluate(const Node& a,Env& env,string expected,bool allowResult){
        Depth guard(depth,a.t);
        auto t=a.t;auto s=t.s;auto op=a.op;
        if(op=="lit"){
            if(s[0]=='"') return text(t,env);
            if(digit(s[0])) return numeric(t,expected);
            return {"Bool",s=="true"};
        }
        if(op=="id") return lookup(env,t).val;
        if(op=="ask"){
            if(constant) fail(t,"E204","Input dalam konstanta");
            auto prompt=text(a[0].t,env);
            if(checking) return Value("String");
            if(worker) fail(t,"R309","ask tidak tersedia dalam tugas");
            cout<<prompt.str<<flush;
            string line;
            if(!getline(cin,line)||!validUTF(line)) fail(t,"R305","Masukan gagal");
            if(!cin.eof()&&line.ends_with('\r')) line.pop_back();
            return {"String",0,line};
        }
        if(op=="unary"){
            if(s=="-"&&a[0].op=="lit"&&digit(a[0].t.s[0])&&!a[0].t.s.ends_with("s")){
                require(!expected.starts_with("u"),t);
                return numeric(a[0].t,expected,true);
            }
            auto v=eval(a[0],env,expected);
            if(s=="not"){require(v.type=="Bool",t);return {"Bool",!v.n};}
            if(v.type=="Float") return floating(t,-v.real);
            require(integers.count(v.type)&&v.type[0]!='u',t);
            return checking?v:checked(t,v.type,-v.n);
        }
        if(op=="binary"){
            if(priority.at(s)<=6) expected="";
            auto l=eval(a[0],env,expected);
            if(!checking&&((s=="and"&&!l.n)||(s=="or"&&l.n))) return l;
            auto r=eval(a[1],env,l.type);
            if(a[0].op=="lit"&&l.type=="Int"&&integers.count(r.type)&&r.type!="Int") l=numeric(a[0].t,r.type);
            return binary(t,l,r,checking);
        }
        if(op=="list"){
            string ty=isList(expected)?inner(expected):"";
            Value v;
            for(auto& item:a.kids){
                auto x=eval(item,env,ty);
                if(ty.empty()) ty=x.type;
                require(ty==x.type&&ty!="Unit",t);
                if(!checking) v.items.push_back(move(x));
            }
            if(ty.empty()) fail(t,"E202","List kosong perlu tipe");
            v.type="["+ty+"]";return v;
        }
        if(op=="new"){
            if(!records.count(s)||enums.count(s)) fail(t,"E101","Tipe record tidak ditemukan");
            Value v(s);
            auto& fs=records.at(s)->kids;
            for(auto& item:a.kids){
                auto key=item.t.s;
                auto p=find_if(fs.begin(),fs.end(),[&](auto& f){return f.t.s==key;});
                require(p!=fs.end()&&!v.fields.count(key),item.t);
                auto ty=canonical(p->type);
                auto x=eval(item[0],env,ty);require(x.type==ty,item.t);
                v.fields.emplace(key,move(x));
            }
            require(v.fields.size()==fs.size(),t,"Field belum lengkap");
            return v;
        }
        if(variant(a)){
            auto ty=a[0].t.s;
            if(!enums.at(ty).count(s)) fail(t,"E101","Varian tidak dikenal "+ty+"."+s);
            return Value(ty,0,ty+"."+s);
        }
        if(op=="field") return field(eval(a[0],env),t);
        if(op=="index"){
            auto v=eval(a[0],env),i=eval(a[1],env);
            require(isList(v.type)&&i.type=="Int",t);
            if(checking) return Value(inner(v.type));
            if(i.n<0||i.n>=(Wide)v.items.size()) fail(t,"R303","Indeks di luar batas");
            return v.items[i.n];
        }
        if(op=="call"){
            if(constant) fail(t,"E204","Panggilan dalam konstanta");
            if(!allowResult&&fallible(a)) fail(t,"E200","Result perlu disimpan");
            auto name=callee(a[0]);
            auto f=functions.count(name)?functions.at(name):nullptr;
#ifndef ORKU_PORTABLE
            if(name=="web.route"||name=="web.before"||name=="web.socket")
                return registerWeb(a,env,name=="web.before",name=="web.socket");
#endif
            if(name=="none"){
                require(a.kids.size()==1&&optionalType(expected),t,"none() perlu tipe Option[T]");
                return Value(expected);
            }
            if(name=="some"){
                require(a.kids.size()==2,t);
                auto x=eval(a[1],env,optionalType(expected)?elementOf(expected):"");
                require(x.type!="Unit",t);
                Value option("Option["+x.type+"]");
                if(!checking) option.items.push_back(move(x));
                return option;
            }
            if(name=="present"||name=="valueOr"){
                require(a.kids.size()==(name=="present"?2u:3u),t);
                auto option=eval(a[1],env);
                require(optionalType(option.type),t);
                if(name=="present") return Value("Bool",!option.items.empty());
                auto ty=elementOf(option.type);
                auto fallback=eval(a[2],env,ty);
                require(fallback.type==ty,t);
                return option.items.empty()?fallback:option.items.front();
            }
            vector<Value> args;
            if(method(a[0])) args.push_back(eval(a[0][0],env));
            for(size_t i=1;i<a.kids.size();i++){
                string hint;
                if(f&&args.size()+1<f->kids.size()&&!wrapsType((*f)[args.size()].type,f->generic))
                    hint=canonical((*f)[args.size()].type);
                args.push_back(eval(a[i],env,hint));
            }
            return f?invoke(*f,args):builtin(name,t,args);
        }
        fail(t,"E200","Diperlukan nilai");
    }
    // During the static pass only the target type matters. No list access is performed.
    Value& target(const Node& a,Env& env,Value& tmp){
        if(a.op=="id"){
            auto& b=lookup(env,a.t);
            if(b.fixed) fail(a.t,"E103","Target hanya baca");
            return b.val;
        }
        if(a.op!="index"&&a.op!="field") fail(a.t,"E103","Target tidak sah");
        auto& base=target(a[0],env,tmp);
        if(a.op=="field"){
            if(checking){tmp=field(base,a.t);return tmp;}
            return base.fields.at(a.t.s);
        }
        auto i=eval(a[1],env);
        require(isList(base.type)&&i.type=="Int",a.t);
        if(checking){tmp=Value(inner(base.type));return tmp;}
        if(i.n<0||i.n>=(Wide)base.items.size()) fail(a.t,"R303","Indeks di luar batas");
        return base.items[i.n];
    }
    bool scoped(const Node& a,Env& env){
        auto local=env;
        bool closed=false;
        try { closed=exec(a,local); }
        catch(Jump&){
            for(auto& [key,b]:env) b=move(local.at(key));
            throw;
        }
        if(!checking) for(auto& [key,b]:env) b=move(local.at(key));
        return closed;
    }
    bool exec(const Node& a,Env& env){
        auto op=a.op;auto t=a.t;
        if(op=="root"||op=="block"){
            bool closed=false;
            for(auto& x:a.kids) closed=exec(x,env)||closed;
            return closed;
        }
        if(op=="type"||op=="fn"||op=="use") return false;
        if(!checking&&!worker&&beforeStatement) beforeStatement(a,env,scopeKey);
        if(op=="var"||op=="const"||op=="set"){
            Value tmp;
            auto ptr=op=="set"?&target(a[0],env,tmp):nullptr;
            auto& rhs=a[ptr?1:0];
            string annotation=a.type;
            if(wrapsType(annotation,typeVariable))
                annotation.replace(annotation.rfind(typeVariable),typeVariable.size(),concreteType);
            string ty=ptr?ptr->type:canonical(annotation);
            validType(ty,t);
            Value x;
            if(op=="const"){
                bool prev=checking;
                constant=true;
                try{
                    if(prev) eval(rhs,env,ty);
                    checking=false;
                    x=eval(rhs,env,ty);
                }catch(Error& e){
                    if(e.code[0]=='R') fail(t,"E204","Evaluasi konstanta gagal");
                    throw;
                }
                constant=false;checking=prev;
            }else x=eval(rhs,env,ty,true);
            require((ty.empty()||ty==x.type)&&x.type!="Unit",t);
            if(a.kids.size()>(ptr?2u:1u)){
                require(fallible(rhs),t);
                if((checking||x.failed)&&!scoped(a.kids.back(),env)) fail(t,"E203","Blok else harus keluar");
            }else if(x.failed) fail(rhs.t,"R306","Operasi gagal");
            if(ptr){if(!checking) *ptr=move(x);}
            else bind(env,t,move(x),op=="const",op=="const");
        }else if(op=="out"){
            auto s=display(eval(a[0],env),t);
            lock_guard lock(outputLock);
            if(!checking&&!(cout<<s<<'\n')) fail(t,"R305","Output gagal");
        }else if(op=="call") eval(a,env);
        else if(op=="give"){
            if(!inFunction) fail(t,"E104","give di luar fungsi");
            auto v=a.kids.empty()?Value():eval(a[0],env,result);
            if(!checking) throw Return{v};
            if(result.empty()) result=v.type;
            require(result==v.type,t);
            return true;
        }else if(op=="stop"||op=="wait"){
            auto x=a.kids.empty()?Value("Int"):eval(a[0],env);
            if(op=="stop"){
                require(x.type=="Int",t);
                if(checking) return true;
                if(x.n<0||x.n>125) fail(t,"R307","Status stop tidak sah");
                throw Exit{(int)x.n};
            }
            require(x.type=="Duration",t);
            if(!checking){
                while(x.n>0){
                    auto ms=min<Wide>(x.n,86400000);
                    this_thread::sleep_for(chrono::milliseconds((long long)ms));
                    x.n-=ms;
                }
            }
        }else if(op=="raise"){
            auto message=eval(a[0],env);
            require(message.type=="String",t);
            if(!checking) fail(t,"R308",message.str);
            return true;
        }else if(op=="try"){
            auto handler=[&](string message){
                Env local=env;
                bind(local,a[1].t,Value("String",0,move(message)),true);
                bool closed=false;
                try{closed=scoped(a[2],local);}
                catch(const Jump&){
                    for(auto& [name,b]:env) b=move(local.at(name));
                    throw;
                }
                if(!checking) for(auto& [name,b]:env) b=move(local.at(name));
                return closed;
            };
            if(checking){
                bool normal=scoped(a[0],env);
                return handler("")&&normal;
            }
            try{return scoped(a[0],env);}
            catch(const Error& e){
                if(!e.code.starts_with("R")) throw;
                return handler(e.code+" "+e.message);
            }
        }else if(op=="together"){
            if(checking){
                for(auto& task:a.kids) exec(task,env);
            }else{
                if(worker) fail(t,"R309","together bertingkat tidak didukung");
                vector<future<void>> jobs;
                for(auto& task:a.kids){
                    jobs.push_back(async(launch::async,[copy=*this,local=env,node=&task]() mutable {
                        copy.worker=true;
                        copy.exec(*node,local);
                    }));
                }
                // Join in source order, even when a task failed.
                exception_ptr first;
                for(auto& job:jobs){
                    try{job.get();}
                    catch(...){if(!first) first=current_exception();}
                }
                if(first) rethrow_exception(first);
            }
        }else if(op=="when"){
            auto test=eval(a[0],env);require(test.type=="Bool",t);
            bool yes=false,no=false;
            if(checking||test.n) yes=scoped(a[1],env);
            if((checking||!test.n)&&a.kids.size()==3) no=scoped(a[2],env);
            return yes&&no;
        }else if(op=="check"){
            auto v=eval(a[0],env);
            bool closed=true;
            set<string> covered;
            if(a.type=="exhaustive"&&!enums.count(v.type)) fail(t,"E010","Cabang _ diperlukan");
            for(size_t i=1;i+1<a.kids.size();i++){
                auto& arm=a[i];
                auto& p=arm[0];
                if(variant(p)){
                    require(arm.t.s=="==",arm.t);
                    if(!covered.insert(p.t.s).second) fail(p.t,"E102","Pola enum duplikat");
                }
                require(variant(p)||p.op=="lit"||(p.op=="id"&&lookup(env,p.t).constant)||
                        (p.op=="unary"&&p.t.s=="-"&&p[0].op=="lit"),p.t);
                if(p.op=="lit"&&p.t.s[0]=='"'){
                    for(size_t k=0;k<p.t.s.size();++k) if(p.t.s[k]=='{'){
                        if(p.t.s[++k]!='{') fail(p.t,"E010","Pola tidak boleh diinterpolasi");
                    }
                }
                auto match=binary(arm.t,v,eval(p,env,v.type),checking);
                if(checking) closed=scoped(arm[1],env)&&closed;
                else if(match.n) return scoped(arm[1],env);
            }
            if(a.type=="exhaustive"){
                if(covered!=enums.at(v.type)) fail(t,"E203","Varian enum belum lengkap");
                return closed;
            }
            return scoped(a.kids.back(),env)&&closed;
        }else if(op=="next"||op=="break"){
            if(!loops) fail(t,"E104","Perintah di luar loop");
            if(!checking) throw Jump{op};
        }else if(op=="each"||op=="loop"||op=="times"){
            auto x=op=="loop"?Value("Int"):eval(a[0],env);
            if(op=="times"){
                require(x.type=="Int",t);
                if(!checking&&x.n<0) fail(t,"R304","Jumlah iterasi negatif");
            }
            if(op=="each") require(isList(x.type)||x.type=="Range",t);
            Wide start=0,limit=1;
            if(!checking){
                if(isList(x.type)) limit=x.items.size();
                else if(x.type=="Range"){start=x.items[0].n;limit=x.items[1].n+1;}
                else limit=x.n;
            }
            struct LoopScope {
                int& level;
                explicit LoopScope(int& n):level(n){++level;}
                ~LoopScope(){--level;}
            } loopScope(loops);
            for(Wide i=start;i<limit||(!checking&&op=="loop");++i){
                auto local=env;
                if(op=="each") bind(local,t,isList(x.type)?(checking?Value(inner(x.type)):x.items[i]):Value("Int",i),true);
                bool done=false;
                try{exec(a.kids.back(),local);}
                catch(Jump& j){done=j.kind=="break";}
                if(!checking) for(auto& [key,b]:env) b=move(local.at(key));
                if(done) break;
            }
        }else fail(t,"E010","Pernyataan tidak dikenal");
        return false;
    }
    void validateRecord(string name,set<string>& seen){
        if(enums.count(name)) return;
        auto& r=*records.at(name);
        if(active.count(name)) fail(r.t,"E202","Tipe siklik");
        if(!seen.insert(name).second) return;
        active.insert(name);
        set<string> keys;
        for(auto& field:r.kids){
            if(isupper(field.t.s[0])) fail(field.t,"E010","Nama field tidak sah");
            if(!keys.insert(field.t.s).second) fail(field.t,"E102","Field duplikat");
            auto ty=canonical(field.type);validType(ty,field.t);
            while(isList(ty)||optionalType(ty)) ty=isList(ty)?inner(ty):elementOf(ty);
            if(records.count(ty)) validateRecord(ty,seen);
        }
        active.erase(name);
    }
    void check(const Node& root,bool allowUnusedGeneric=false){
        set<string> names={"len","int","i64","f64","some","none","present","valueOr","Option"};
        int phase=0;
        for(auto& a:root.kids){
            int next=a.op=="use"?0:(a.op=="fn"||a.op=="type")?1:2;
            if(next<phase) fail(a.t,"E010","Urutan deklarasi salah");
            phase=next;
            if(next==2) continue;
            auto s=a.t.s;
            if(!names.insert(s).second||integers.count(s)||primitives.count(s)) fail(a.t,"E102","Nama duplikat");
            if(a.op=="use"){
                if(s!="file"&&s!="math"&&s!="string"&&s!="time"&&s!="json"&&s!="sqlite"&&s!="mysql"&&s!="postgres"&&s!="web"&&s!="http") fail(a.t,"E101","Modul tidak ditemukan");
#ifdef ORKU_PORTABLE
                if(s=="web"||s=="http"||s=="mysql"||s=="postgres"||s=="sqlite")
                    fail(a.t,"E022","Modul "+s+" belum tersedia di CLI portabel");
#endif
                modules.insert(s);
            }else if(a.op=="type"){
                records[s]=&a;
                if(a.type=="enum"){
                    for(auto& item:a.kids)
                        if(!enums[s].insert(item.t.s).second) fail(item.t,"E102","Varian duplikat");
                }
            }
            else {
                if(isupper(s[0])) fail(a.t,"E010","Nama fungsi harus dimulai huruf kecil atau _");
                functions[s]=&a;
            }
        }
        set<string> seen;
        for(auto& [name,r]:records) validateRecord(name,seen);
        Env env;
        exec(root,env);
        for(auto& [name,f]:functions){
            vector<Value> args;
            if(!f->generic.empty()){
                auto& param=f->generic;
                if(records.count(param)||primitives.count(param)||param=="Option") fail(f->t,"E102","Parameter tipe bertabrakan");
                if(none_of(f->kids.begin(),f->kids.end()-1,[&](auto& p){return wrapsType(p.type,param);}))
                    fail(f->t,"E202","Parameter tipe tidak dipakai sebagai masukan");
                continue;
            }
            bool typed=true;
            for(size_t i=0;i+1<f->kids.size();i++){
                if((*f)[i].type.empty()) typed=false;
                args.emplace_back(canonical((*f)[i].type));
            }
            if(typed) invoke(*f,args);
        }
        for(auto& [name,f]:functions) if(!allowUnusedGeneric&&f->generic.empty()&&!called.count(name)) fail(f->t,"E202","Tipe parameter belum diketahui");
    }
    int run(const Node& root){
        checking=false;
        Env env;
        try{exec(root,env);}catch(Exit& e){return e.status;}
        return 0;
    }
};
