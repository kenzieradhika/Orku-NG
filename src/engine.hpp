#pragma once
#include "value.hpp"
#include "realmath.hpp"
#include <filesystem>
#include <cstdio>
#include <cstdlib>

struct Binding { Value val; bool fixed=false,constant=false; };
using Env=map<string,Binding>;
struct Return { Value value; };
struct Jump { string kind; };
struct Exit {int status;};

struct Engine {
    map<string,const Node*> functions,records;
    set<string> modules,active,called;
    map<vector<string>,string> signatures;
    // Inferred types are kept separately for each specialization.
    vector<string> scopeKey;
    map<vector<string>,map<const Node*,string>> inferred;
    bool checking=true,constant=false,inFunction=false;
    int loops=0,depth=0;
    string result;
    vector<string> programArgs;
    unsigned long long rng=0x9E3779B97F4A7C15ULL;

    void validType(string ty,Token t,bool unit=false){
        if(ty.empty()) return;
        if(isList(ty)){validType(inner(ty),t);return;}
        require((primitives.count(ty)&&(unit||ty!="Unit"))||integers.count(ty)||records.count(ty),t,"Tipe tidak dikenal "+ty);
    }
    void bind(Env& env,Token t,Value v,bool fixed=false,bool isConst=false){
        string s=t.s;
        if(!isConst&&isupper(s[0])) fail(t,"E010","Nama nilai harus dimulai huruf kecil atau _");
        if(env.count(s)||functions.count(s)||records.count(s)||modules.count(s)||s=="len"||s=="int"||s=="str"||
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
        require(records.count(v.type),t,"Diperlukan record");
        if(checking){
            for(auto& f:records.at(v.type)->kids) if(f.t.s==t.s) return Value(canonical(f.type));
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
    Value builtin(string name,Token t,const vector<Value>& args){
        static const set<string> known={"math.min","math.max","math.abs","math.gcd","math.lcm",
            "math.sign","file.read","file.write","file.append","file.exists","file.remove",
            "text.trim","text.upper","text.lower","text.contains","text.starts","text.ends",
            "text.split","text.join","text.replace","time.now","time.monotonic","len","int","str",
            "list.reverse","list.append","list.slice","list.sortInt","list.sortString",
            "list.contains","path.join","path.dirname","path.basename","path.ext","path.isAbs",
            "os.env","os.cwd","hex.encode","hex.decode","base64.encode","base64.decode",
            "url.encode","url.decode","text.indexOf","text.count","text.chars","text.repeat",
            "text.slice","text.lines","list.concat","list.sum","list.flatten","list.unique",
            "list.indexOf","math.powInt","math.isqrt","file.isDir","file.size","file.rename",
            "file.mkdir","file.removeDir","file.listDir","file.copy","file.lines",
            "text.padStart","text.padEnd","text.words","json.parse","json.stringify",
            "json.kind","json.get","json.at","json.len","json.has","json.asString",
            "json.asInt","json.asFloat","json.asBool","math.floor","math.ceil",
            "math.round","math.trunc","math.sqrt","math.clamp","math.pow",
            "time.nowSeconds","time.sleep","time.iso","time.parseIso",
            "text.trimStart","text.trimEnd","text.replaceFirst","text.replaceAll",
            "text.normalize","text.compare","text.equalsIgnoreCase","text.splitLines",
            "list.min","list.max","list.insert","list.removeAt","list.chunk",
            "list.sortFloat","list.sortIntDesc","list.sortStringDesc","list.sortFloatDesc",
            "list.binarySearch","os.args","os.setEnv","os.unsetEnv","os.chdir",
            "random.seed","random.bool","random.int","random.float","file.walk","file.glob"};
        if(!known.count(name)) fail(t,"E101","Fungsi tidak ditemukan "+name);
        if(name=="os.cwd"){
            require(args.empty(),t);
            Value v("String");
            if(checking) return v;
            error_code ec;
            auto cwd=std::filesystem::current_path(ec);
            if(ec||!validUTF(cwd.string())){v.failed=true;return v;}
            v.str=cwd.string();
            return v;
        }
        if(name=="time.now"||name=="time.monotonic"){
            require(args.empty(),t);
            if(checking) return Value("Int");
            long long ms;
            if(name=="time.now")
                ms=chrono::duration_cast<chrono::milliseconds>(
                    chrono::system_clock::now().time_since_epoch()).count();
            else
                ms=chrono::duration_cast<chrono::milliseconds>(
                    chrono::steady_clock::now().time_since_epoch()).count();
            return checked(t,"Int",(Wide)ms);
        }
        if(name=="time.nowSeconds"){
            require(args.empty(),t);
            if(checking) return Value("Int");
            long long s=chrono::duration_cast<chrono::seconds>(
                chrono::system_clock::now().time_since_epoch()).count();
            return checked(t,"Int",(Wide)s);
        }
        if(name=="time.sleep"){
            require(args.size()==1&&args[0].type=="Int",t);
            if(checking) return Value("Unit");
            if(args[0].n<0) fail(t,"R304","Durasi tidur negatif");
            this_thread::sleep_for(chrono::milliseconds((long long)args[0].n));
            return Value("Unit");
        }
        if(name=="time.iso"){
            require(args.size()==1&&args[0].type=="Int",t);
            if(checking) return Value("String");
            long long total=(long long)args[0].n;
            long long secs=total>=0?total/1000:(total-999)/1000;
            long long milli=total-secs*1000;
            long long days=secs/86400,rem=secs%86400;
            if(rem<0){rem+=86400;--days;}
            long long h=rem/3600,mi=(rem%3600)/60,se=rem%60;
            long long z=days+719468;
            long long era=(z>=0?z:z-146096)/146097;
            long long doe=z-era*146097;
            long long yoe=(doe-doe/1460+doe/36524-doe/146096)/365;
            long long y=yoe+era*400;
            long long doy=doe-(365*yoe+yoe/4-yoe/100);
            long long mp=(5*doy+2)/153;
            long long d=doy-(153*mp+2)/5+1;
            long long mo=mp+(mp<10?3:-9);
            y+=mo<=2;
            char buf[96];
            snprintf(buf,sizeof buf,"%04lld-%02lld-%02lldT%02lld:%02lld:%02lld.%03lldZ",
                y,mo,d,h,mi,se,milli);
            return {"String",0,buf};
        }
        if(name=="time.parseIso"){
            require(args.size()==1&&args[0].type=="String",t);
            Value v("Int");
            if(checking) return v;
            auto& str=args[0].str;
            auto dig=[&](size_t at,int n,long long& out){
                if(at+(size_t)n>str.size()) return false;
                long long r=0;
                for(int i=0;i<n;i++){
                    char c=str[at+i];
                    if(c<'0'||c>'9') return false;
                    r=r*10+(c-'0');
                }
                out=r;return true;
            };
            if(str.size()!=20&&str.size()!=24){v.failed=true;return v;}
            long long Y,mo,d,h,mi,se,ms=0;
            if(str[4]!='-'||str[7]!='-'||(str[10]!='T'&&str[10]!='t')||
               str[13]!=':'||str[16]!=':'){
                v.failed=true;return v;
            }
            if(!dig(0,4,Y)||!dig(5,2,mo)||!dig(8,2,d)||!dig(11,2,h)||
               !dig(14,2,mi)||!dig(17,2,se)){
                v.failed=true;return v;
            }
            if(str.size()==24){
                if(str[19]!='.'||(str[23]!='Z'&&str[23]!='z')||!dig(20,3,ms)){
                    v.failed=true;return v;
                }
            }else if(str[19]!='Z'&&str[19]!='z'){
                v.failed=true;return v;
            }
            bool leap=(Y%4==0&&(Y%100!=0||Y%400==0));
            static const int mdays[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
            if(mo<1||mo>12||h>23||mi>59||se>59||d<1||
               d>(mo==2?(leap?29:28):mdays[mo])){
                v.failed=true;return v;
            }
            long long yy=Y-(mo<=2);
            long long era=(yy>=0?yy:yy-399)/400;
            long long yoe=yy-era*400;
            long long doy=(153*(mo+(mo>2?-3:9))+2)/5+d-1;
            long long doe=yoe*365+yoe/4-yoe/100+doy;
            long long days=era*146097+doe-719468;
            long long total=((days*86400+h*3600+mi*60+se)*1000+ms);
            v.n=total;
            return v;
        }
        if(name=="os.args"){
            require(args.empty(),t);
            if(checking) return Value("[String]");
            Value v("[String]");
            for(auto& arg:programArgs) v.items.emplace_back("String",0,arg);
            return v;
        }
        if(name=="random.bool"||name=="random.float"){
            require(args.empty(),t);
            if(checking) return Value(name=="random.float"?"Float":"Bool");
            auto next=[&](){
                rng+=0x9E3779B97F4A7C15ULL;
                unsigned long long z=rng;
                z=(z^(z>>30))*0xBF58476D1CE4E5B9ULL;
                z=(z^(z>>27))*0x94D049BB133111EBULL;
                return z^(z>>31);
            };
            if(name=="random.bool") return {"Bool",(next()>>63)!=0};
            double d=(double)(next()>>11)*(1.0/9007199254740992.0);
            return floating(t,d);
        }
        require(!args.empty(),t);
        auto& a=args[0];
        if(name=="math.min"||name=="math.max"){
            require(args.size()==2&&(a.type=="Int"||a.type=="Float")&&a.type==args[1].type,t);
            if(a.type=="Int") return {"Int",name=="math.min"?min(a.n,args[1].n):max(a.n,args[1].n)};
            if(checking) return Value("Float");
            return floating(t,name=="math.min"?min(a.real,args[1].real):max(a.real,args[1].real));
        }
        if(name=="math.gcd"||name=="math.lcm"){
            require(args.size()==2&&a.type=="Int"&&args[1].type=="Int",t);
            if(checking) return Value("Int");
            auto mag=[](Wide n)->unsigned __int128{return n<0?(unsigned __int128)(-n):(unsigned __int128)n;};
            auto x=mag(a.n),y=mag(args[1].n),u=x,v=y;
            while(v){auto r=u%v;u=v;v=r;}
            if(name=="math.gcd") return checked(t,"Int",(Wide)u);
            if(!x||!y) return {"Int",0};
            auto product=(x/u)*y;
            if(product>=((unsigned __int128)1<<63)) fail(t,"R302","Overflow lcm");
            return {"Int",(Wide)product};
        }
        if(name=="math.sign"){
            require(args.size()==1&&a.type=="Int",t);
            return checking?Value("Int"):Value("Int",a.n<0?-1:a.n>0?1:0);
        }
        if(name=="math.powInt"){
            require(args.size()==2&&a.type=="Int"&&args[1].type=="Int",t);
            if(checking) return Value("Int");
            long long base=(long long)a.n,e=(long long)args[1].n;
            if(e<0) fail(t,"R302","Eksponen negatif");
            long long result=1;
            while(e>0){
                if(e&1){
                    if(__builtin_mul_overflow(result,base,&result)) fail(t,"R302","Overflow pangkat");
                }
                e>>=1;
                if(e&&__builtin_mul_overflow(base,base,&base)) fail(t,"R302","Overflow pangkat");
            }
            return {"Int",result};
        }
        if(name=="math.isqrt"){
            require(args.size()==1&&a.type=="Int",t);
            if(checking) return Value("Int");
            if(a.n<0) fail(t,"R302","Angka negatif");
            unsigned long long n=(unsigned long long)a.n,lo=0,hi=1ULL<<32;
            while(lo<hi){
                auto mid=(lo+hi+1)/2;
                if(mid<=n/mid) lo=mid;else hi=mid-1;
            }
            return {"Int",(Wide)lo};
        }
        if(name=="math.floor"||name=="math.ceil"||name=="math.round"||name=="math.trunc"){
            require(args.size()==1&&a.type=="Float",t);
            if(checking) return Value("Float");
            double r=name=="math.floor"?realmath::floor(a.real):
                     name=="math.ceil"?realmath::ceil(a.real):
                     name=="math.round"?realmath::round(a.real):realmath::trunc(a.real);
            return floating(t,r);
        }
        if(name=="math.sqrt"){
            require(args.size()==1&&a.type=="Float",t);
            Value v("Float");
            if(checking) return v;
            if(a.real<0){v.failed=true;return v;}
            return floating(t,realmath::sqrt(a.real));
        }
        if(name=="math.pow"){
            require(args.size()==2&&a.type=="Float"&&args[1].type=="Float",t);
            Value v("Float");
            if(checking) return v;
            double x=a.real,y=args[1].real;
            if(x<0&&realmath::trunc(y)!=y){v.failed=true;return v;}
            if(x==0&&y<0){v.failed=true;return v;}
            double r=realmath::pow(x,y);
            if(!isfinite(r)){v.failed=true;return v;}
            v.real=r;return v;
        }
        if(name=="math.clamp"){
            require(args.size()==3&&(a.type=="Int"||a.type=="Float")&&
                    a.type==args[1].type&&a.type==args[2].type,t);
            if(a.type=="Int"){
                if(args[1].n>args[2].n) fail(t,"R304","Rentang clamp tidak sah");
                return {"Int",min(max(a.n,args[1].n),args[2].n)};
            }
            if(checking) return Value("Float");
            if(args[1].real>args[2].real) fail(t,"R304","Rentang clamp tidak sah");
            return floating(t,min(max(a.real,args[1].real),args[2].real));
        }
        if(name=="text.contains"||name=="text.starts"||name=="text.ends"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            if(checking) return Value("Bool");
            auto& b=args[1].str;
            bool r=name=="text.contains"?a.str.find(b)!=string::npos:
                   name=="text.starts"?a.str.size()>=b.size()&&a.str.compare(0,b.size(),b)==0:
                   a.str.size()>=b.size()&&a.str.compare(a.str.size()-b.size(),b.size(),b)==0;
            return {"Bool",r};
        }
        if(name=="text.split"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            Value v("[String]");
            if(checking) return v;
            if(args[1].str.empty()){v.failed=true;return v;}
            size_t pos=0;
            while(true){
                auto next=a.str.find(args[1].str,pos);
                if(next==string::npos){v.items.emplace_back("String",0,a.str.substr(pos));break;}
                v.items.emplace_back("String",0,a.str.substr(pos,next-pos));
                pos=next+args[1].str.size();
            }
            return v;
        }
        if(name=="text.join"){
            require(args.size()==2&&isList(a.type)&&inner(a.type)=="String"&&args[1].type=="String",t);
            if(checking) return Value("String");
            string r;
            for(size_t i=0;i<a.items.size();++i){if(i) r+=args[1].str;r+=a.items[i].str;}
            return {"String",0,move(r)};
        }
        if(name=="text.replace"||name=="text.replaceAll"||name=="text.replaceFirst"){
            require(args.size()==3&&a.type=="String"&&args[1].type=="String"&&args[2].type=="String",t);
            if(checking) return Value("String");
            auto& old=args[1].str;auto& fresh=args[2].str;
            if(old.empty()) return {"String",0,a.str};
            string r;
            size_t pos=0;
            bool once=name=="text.replaceFirst";
            while(true){
                auto next=a.str.find(old,pos);
                if(next==string::npos){r.append(a.str,pos,string::npos);break;}
                r.append(a.str,pos,next-pos);r+=fresh;pos=next+old.size();
                if(once){r.append(a.str,pos,string::npos);break;}
            }
            return {"String",0,move(r)};
        }
        if(name=="text.trim"||name=="text.trimStart"||name=="text.trimEnd"||
           name=="text.upper"||name=="text.lower"){
            require(args.size()==1&&a.type=="String",t);
            if(checking) return Value("String");
            string r=a.str;
            if(name=="text.trim"||name=="text.trimStart"||name=="text.trimEnd"){
                auto ws=[](unsigned char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';};
                size_t i=0,j=r.size();
                if(name!="text.trimEnd") while(i<j&&ws((unsigned char)r[i])) ++i;
                if(name!="text.trimStart") while(j>i&&ws((unsigned char)r[j-1])) --j;
                return {"String",0,r.substr(i,j-i)};
            }
            for(auto& c:r){
                unsigned char u=(unsigned char)c;
                if(name=="text.upper"&&u>='a'&&u<='z') c=char(u-32);
                else if(name=="text.lower"&&u>='A'&&u<='Z') c=char(u+32);
            }
            return {"String",0,move(r)};
        }
        if(name=="text.normalize"){
            require(args.size()==1&&a.type=="String",t);
            if(checking) return Value("String");
            auto ws=[](unsigned char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';};
            string r;
            bool pending=false;
            for(unsigned char c:a.str){
                if(ws(c)){if(!r.empty()) pending=true;continue;}
                if(pending){r+=' ';pending=false;}
                r+=(char)c;
            }
            return {"String",0,move(r)};
        }
        if(name=="text.splitLines"){
            require(args.size()==1&&a.type=="String",t);
            if(checking) return Value("[String]");
            Value v("[String]");
            auto push=[&](size_t start,size_t len){
                if(len&&a.str[start+len-1]=='\r') --len;
                v.items.emplace_back("String",0,a.str.substr(start,len));
            };
            if(a.str.empty()) return v;
            size_t start=0;
            while(start<a.str.size()){
                auto nl=a.str.find('\n',start);
                if(nl==string::npos){push(start,a.str.size()-start);break;}
                push(start,nl-start);start=nl+1;
            }
            return v;
        }
        if(name=="text.compare"||name=="text.equalsIgnoreCase"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            if(name=="text.compare"){
                if(checking) return Value("Int");
                int c=a.str<args[1].str?-1:a.str>args[1].str?1:0;
                return {"Int",c};
            }
            if(checking) return Value("Bool");
            if(a.str.size()!=args[1].str.size()) return {"Bool",false};
            for(size_t i=0;i<a.str.size();i++){
                unsigned char x=(unsigned char)a.str[i],y=(unsigned char)args[1].str[i];
                if(x>='A'&&x<='Z') x=char(x+32);
                if(y>='A'&&y<='Z') y=char(y+32);
                if(x!=y) return {"Bool",false};
            }
            return {"Bool",true};
        }
        if(name=="text.indexOf"||name=="text.count"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            if(checking) return Value("Int");
            auto& needle=args[1].str;
            if(name=="text.count"){
                if(needle.empty()) return {"Int",0};
                Wide n=0;size_t pos=0;
                while((pos=a.str.find(needle,pos))!=string::npos){++n;pos+=needle.size();}
                return {"Int",n};
            }
            auto pos=a.str.find(needle);
            if(pos==string::npos) return {"Int",-1};
            Wide idx=0;
            for(size_t i=0;i<pos;i++) if(((unsigned char)a.str[i]&192)!=128) ++idx;
            return {"Int",idx};
        }
        if(name=="text.chars"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            for(size_t i=0;i<a.str.size();){
                unsigned char c=(unsigned char)a.str[i];
                size_t len=c<128?1:c<224?2:c<240?3:4;
                if(i+len>a.str.size()) len=a.str.size()-i;
                v.items.emplace_back("String",0,a.str.substr(i,len));
                i+=len;
            }
            return v;
        }
        if(name=="text.repeat"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="Int",t);
            if(checking) return Value("String");
            if(args[1].n<0) fail(t,"R304","Jumlah pengulangan negatif");
            size_t count=(size_t)args[1].n;
            if(a.str.empty()||!count) return {"String",0,""};
            if(count>(size_t)-1/a.str.size()) fail(t,"R302","String terlalu besar");
            string r;r.reserve(a.str.size()*count);
            for(size_t i=0;i<count;i++) r+=a.str;
            return {"String",0,move(r)};
        }
        if(name=="text.slice"){
            require(args.size()==3&&a.type=="String"&&args[1].type=="Int"&&args[2].type=="Int",t);
            Value v("String");
            if(checking) return v;
            vector<size_t> cuts;
            cuts.push_back(0);
            for(size_t i=0;i<a.str.size();){
                unsigned char c=(unsigned char)a.str[i];
                size_t len=c<128?1:c<224?2:c<240?3:4;
                if(i+len>a.str.size()) len=a.str.size()-i;
                i+=len;cuts.push_back(i);
            }
            Wide lo=args[1].n,hi=args[2].n,n=(Wide)cuts.size()-1;
            if(lo<0) lo+=n;
            if(hi<0) hi+=n;
            if(lo<0||hi<lo||hi>n){v.failed=true;return v;}
            v.str=a.str.substr(cuts[(size_t)lo],cuts[(size_t)hi]-cuts[(size_t)lo]);
            return v;
        }
        if(name=="text.padStart"||name=="text.padEnd"){
            require((args.size()==2||args.size()==3)&&a.type=="String"&&args[1].type=="Int"&&
                    (args.size()==2||args[2].type=="String"),t);
            Value v("String");
            if(checking) return v;
            if(args[1].n<0){v.failed=true;return v;}
            if(args.size()==3&&args[2].str.empty()){v.failed=true;return v;}
            Wide cur=0;
            for(unsigned char c:a.str) cur+=(c&192)!=128;
            if(args[1].n<=cur) return a;
            const string& fill=args.size()==3?args[2].str:string(" ");
            Wide need=args[1].n-cur;
            string pad;
            for(size_t fi=0,added=0;added<(Wide)need;){
                unsigned char c=(unsigned char)fill[fi];
                size_t n=c<128?1:c<224?2:c<240?3:4;
                if(fi+n>fill.size()) n=fill.size()-fi;
                pad.append(fill,fi,n);
                fi+=n;if(fi>=fill.size()) fi=0;
                ++added;
            }
            v.str=name=="text.padStart"?pad+a.str:a.str+pad;
            return v;
        }
        if(name=="text.words"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            auto ws=[](char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';};
            size_t i=0;
            while(i<a.str.size()){
                while(i<a.str.size()&&ws(a.str[i])) ++i;
                size_t j=i;
                while(j<a.str.size()&&!ws(a.str[j])) ++j;
                if(j>i) v.items.emplace_back("String",0,a.str.substr(i,j-i));
                i=j;
            }
            return v;
        }
        if(name=="text.lines"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            auto push=[&](size_t start,size_t len){
                if(len&&a.str[start+len-1]=='\r') --len;
                v.items.emplace_back("String",0,a.str.substr(start,len));
            };
            if(a.str.empty()) return v;
            size_t start=0;
            while(start<a.str.size()){
                auto nl=a.str.find('\n',start);
                if(nl==string::npos){push(start,a.str.size()-start);break;}
                push(start,nl-start);start=nl+1;
            }
            return v;
        }
        if(name=="list.reverse"){
            require(args.size()==1&&isList(a.type),t);
            if(checking) return Value(a.type);
            Value v=a;reverse(v.items.begin(),v.items.end());return v;
        }
        if(name=="list.concat"){
            require(args.size()==2&&isList(a.type)&&a.type==args[1].type,t);
            if(checking) return Value(a.type);
            Value v=a;v.items.insert(v.items.end(),args[1].items.begin(),args[1].items.end());return v;
        }
        if(name=="list.sum"){
            require(args.size()==1&&a.type=="[Int]",t);
            if(checking) return Value("Int");
            Wide sum=0;for(auto& x:a.items) sum+=x.n;
            return checked(t,"Int",sum);
        }
        if(name=="list.flatten"){
            require(args.size()==1&&isList(a.type)&&isList(inner(a.type)),t);
            if(checking) return Value(inner(a.type));
            Value v(inner(a.type));
            for(auto& sub:a.items)
                v.items.insert(v.items.end(),sub.items.begin(),sub.items.end());
            return v;
        }
        if(name=="list.unique"||name=="list.indexOf"){
            auto ty=name=="list.unique"?inner(a.type):args.size()==2?args[1].type:"";
            auto eqType=[&](const string& k){
                return integers.count(k)||k=="Float"||k=="Bool"||k=="String"||k=="Duration";
            };
            require(isList(a.type)&&inner(a.type)==ty&&eqType(ty)&&
                    (name=="list.unique"?args.size()==1:args.size()==2),t);
            if(checking) return name=="list.unique"?Value(a.type):Value("Int");
            auto eq=[&](const Value& x,const Value& y){
                return ty=="String"?x.str==y.str:ty=="Float"?x.real==y.real:x.n==y.n;
            };
            if(name=="list.indexOf"){
                for(size_t i=0;i<a.items.size();++i)
                    if(eq(a.items[i],args[1])) return {"Int",(Wide)i};
                return {"Int",-1};
            }
            Value v(a.type);
            for(auto& item:a.items){
                bool seen=false;
                for(auto& kept:v.items) if(eq(kept,item)){seen=true;break;}
                if(!seen) v.items.push_back(item);
            }
            return v;
        }
        if(name=="list.append"){
            require(args.size()==2&&isList(a.type)&&args[1].type==inner(a.type),t);
            if(checking) return Value(a.type);
            Value v=a;v.items.push_back(args[1]);return v;
        }
        if(name=="list.slice"){
            require(args.size()==3&&isList(a.type)&&args[1].type=="Int"&&args[2].type=="Int",t);
            Value v(a.type);
            if(checking) return v;
            Wide lo=args[1].n,hi=args[2].n,n=(Wide)a.items.size();
            if(lo<0||hi<lo||hi>n){v.failed=true;return v;}
            v.items.assign(a.items.begin()+(ptrdiff_t)lo,a.items.begin()+(ptrdiff_t)hi);
            return v;
        }
        if(name=="list.sortInt"||name=="list.sortString"){
            require(args.size()==1&&(a.type=="[Int]"||a.type=="[String]"),t);
            if(checking) return Value(a.type);
            Value v=a;
            if(name=="list.sortInt")
                stable_sort(v.items.begin(),v.items.end(),[](auto& x,auto& y){return x.n<y.n;});
            else
                stable_sort(v.items.begin(),v.items.end(),[](auto& x,auto& y){return x.str<y.str;});
            return v;
        }
        if(name=="list.contains"){
            auto ty=args.size()==2?args[1].type:"";
            require(args.size()==2&&isList(a.type)&&inner(a.type)==ty&&
                    (integers.count(ty)||ty=="Float"||ty=="Bool"||ty=="String"||ty=="Duration"),t);
            if(checking) return Value("Bool");
            for(auto& item:a.items){
                bool eq=ty=="String"?item.str==args[1].str:
                        ty=="Float"?item.real==args[1].real:item.n==args[1].n;
                if(eq) return {"Bool",true};
            }
            return {"Bool",false};
        }
        if(name=="list.min"||name=="list.max"){
            require(args.size()==1&&(a.type=="[Int]"||a.type=="[Float]"),t);
            Value v(inner(a.type));
            if(checking) return v;
            if(a.items.empty()){v.failed=true;return v;}
            auto best=a.items[0];
            for(auto& it:a.items){
                bool better=a.type=="[Float]"?
                    (name=="list.min"?it.real<best.real:it.real>best.real):
                    (name=="list.min"?it.n<best.n:it.n>best.n);
                if(better) best=it;
            }
            return best;
        }
        if(name=="list.binarySearch"){
            require(args.size()==2&&a.type=="[Int]"&&args[1].type=="Int",t);
            if(checking) return Value("Int");
            long long lo=0,hi=(long long)a.items.size()-1;
            while(lo<=hi){
                long long mid=lo+(hi-lo)/2;
                if(a.items[(size_t)mid].n<args[1].n) lo=mid+1;
                else if(a.items[(size_t)mid].n>args[1].n) hi=mid-1;
                else return {"Int",(Wide)mid};
            }
            return {"Int",-1};
        }
        if(name=="list.insert"){
            require(args.size()==3&&isList(a.type)&&args[1].type=="Int"&&
                    inner(a.type)==args[2].type,t);
            Value v(a.type);
            if(checking) return v;
            Wide idx=args[1].n,n=(Wide)a.items.size();
            if(idx<0||idx>n){v.failed=true;return v;}
            v.items=a.items;
            v.items.insert(v.items.begin()+(ptrdiff_t)idx,args[2]);
            return v;
        }
        if(name=="list.removeAt"){
            require(args.size()==2&&isList(a.type)&&args[1].type=="Int",t);
            Value v(a.type);
            if(checking) return v;
            Wide idx=args[1].n,n=(Wide)a.items.size();
            if(idx<0||idx>=n){v.failed=true;return v;}
            v.items=a.items;
            v.items.erase(v.items.begin()+(ptrdiff_t)idx);
            return v;
        }
        if(name=="list.chunk"){
            require(args.size()==2&&isList(a.type)&&args[1].type=="Int",t);
            Value v("["+a.type+"]");
            if(checking) return v;
            Wide size=args[1].n;
            if(size<=0){v.failed=true;return v;}
            for(size_t i=0;i<a.items.size();i+=(size_t)size){
                Value part(a.type);
                size_t end=min(a.items.size(),i+(size_t)size);
                part.items.assign(a.items.begin()+(ptrdiff_t)i,a.items.begin()+(ptrdiff_t)end);
                v.items.push_back(move(part));
            }
            return v;
        }
        if(name=="list.sortFloat"||name=="list.sortFloatDesc"||
           name=="list.sortIntDesc"||name=="list.sortStringDesc"){
            bool fl=name=="list.sortFloat"||name=="list.sortFloatDesc";
            string want=fl?"[Float]":name=="list.sortStringDesc"?"[String]":"[Int]";
            require(args.size()==1&&a.type==want,t);
            if(checking) return Value(a.type);
            Value v=a;
            bool desc=name.ends_with("Desc");
            if(fl)
                stable_sort(v.items.begin(),v.items.end(),[desc](auto& x,auto& y){
                    return desc?x.real>y.real:x.real<y.real;});
            else if(want=="[String]")
                stable_sort(v.items.begin(),v.items.end(),[desc](auto& x,auto& y){
                    return desc?x.str>y.str:x.str<y.str;});
            else
                stable_sort(v.items.begin(),v.items.end(),[desc](auto& x,auto& y){
                    return desc?x.n>y.n:x.n<y.n;});
            return v;
        }
        if(name=="path.join"||name=="path.dirname"||name=="path.basename"||
           name=="path.ext"||name=="path.isAbs"){
            if(name=="path.join")
                require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            else
                require(args.size()==1&&a.type=="String",t);
            if(checking) return Value(name=="path.isAbs"?"Bool":"String");
            if(name=="path.isAbs") return {"Bool",!a.str.empty()&&a.str[0]=='/'};
            if(name=="path.dirname"){
                auto p=a.str.find_last_of('/');
                if(p==string::npos) return {"String",0,"."};
                if(p==0) return {"String",0,"/"};
                return {"String",0,a.str.substr(0,p)};
            }
            if(name=="path.basename"){
                auto p=a.str.find_last_of('/');
                return {"String",0,p==string::npos?a.str:a.str.substr(p+1)};
            }
            if(name=="path.ext"){
                auto base=a.str.find_last_of('/');
                base=base==string::npos?0:base+1;
                auto dot=a.str.find_last_of('.');
                if(dot==string::npos||dot<base||dot==base) return {"String",0,""};
                return {"String",0,a.str.substr(dot)};
            }
            auto& b=args[1].str;
            if(a.str.empty()) return {"String",0,b};
            if(b.empty()) return {"String",0,a.str};
            bool xs=a.str.back()=='/',ys=b.front()=='/';
            if(xs&&ys) return {"String",0,a.str+b.substr(1)};
            if(!xs&&!ys) return {"String",0,a.str+"/"+b};
            return {"String",0,a.str+b};
        }
        if(name=="os.env"){
            require(args.size()==1&&a.type=="String",t);
            Value v("String");
            if(!checking){
                if(a.str.empty()||a.str.find('\0')!=string::npos||
                   a.str.find('=')!=string::npos){v.failed=true;return v;}
                const char* raw=getenv(a.str.c_str());
                if(!raw||!validUTF(raw)){v.failed=true;return v;}
                v.str=raw;
            }
            return v;
        }
        if(name=="os.setEnv"||name=="os.unsetEnv"){
            require(args.size()==(name=="os.setEnv"?2:1)&&a.type=="String"&&
                    (name=="os.unsetEnv"||args[1].type=="String"),t);
            Value v("Bool");
            if(checking) return v;
            auto badName=[](const string& k){
                return k.empty()||k.find('\0')!=string::npos||k.find('=')!=string::npos;
            };
            if(badName(a.str)||(name=="os.setEnv"&&args[1].str.find('\0')!=string::npos)){
                v.failed=true;return v;
            }
            int rc=name=="os.setEnv"?setenv(a.str.c_str(),args[1].str.c_str(),1)
                                    :unsetenv(a.str.c_str());
            if(rc==0) v.n=1;else v.failed=true;
            return v;
        }
        if(name=="os.chdir"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.empty()||a.str.find('\0')!=string::npos){v.failed=true;return v;}
                error_code ec;
                std::filesystem::current_path(std::filesystem::path(a.str),ec);
                if(ec) v.failed=true;else v.n=1;
            }
            return v;
        }
        if(name=="random.seed"){
            require(args.size()==1&&a.type=="Int",t);
            if(checking) return Value("Bool");
            rng=(unsigned long long)a.n;
            return {"Bool",true};
        }
        if(name=="random.int"){
            require(args.size()==2&&a.type=="Int"&&args[1].type=="Int",t);
            if(checking) return Value("Int");
            auto next=[&](){
                rng+=0x9E3779B97F4A7C15ULL;
                unsigned long long z=rng;
                z=(z^(z>>30))*0xBF58476D1CE4E5B9ULL;
                z=(z^(z>>27))*0x94D049BB133111EBULL;
                return z^(z>>31);
            };
            Wide lo=args[0].n,hi=args[1].n;
            Value v("Int");
            if(lo>hi){v.failed=true;return v;}
            unsigned long long span=(unsigned long long)hi-(unsigned long long)lo+1ULL;
            unsigned long long offset=span?next()%span:next();
            v.n=(Wide)((unsigned __int128)lo+offset);
            return v;
        }
        if(name=="hex.encode"||name=="hex.decode"){
            require(args.size()==1&&a.type=="String",t);
            if(name=="hex.encode"){
                if(checking) return Value("String");
                static const char* digits="0123456789abcdef";
                string r(a.str.size()*2,'0');
                for(size_t i=0;i<a.str.size();i++){
                    unsigned char c=(unsigned char)a.str[i];
                    r[2*i]=digits[c>>4];r[2*i+1]=digits[c&15];
                }
                return {"String",0,move(r)};
            }
            Value v("String");
            if(checking) return v;
            if(a.str.size()%2){v.failed=true;return v;}
            auto nib=[](char c)->int{
                if(c>='0'&&c<='9') return c-'0';
                if(c>='a'&&c<='f') return c-'a'+10;
                if(c>='A'&&c<='F') return c-'A'+10;
                return -1;
            };
            string r(a.str.size()/2,'0');
            for(size_t i=0;i<r.size();i++){
                int hi=nib(a.str[2*i]),lo=nib(a.str[2*i+1]);
                if(hi<0||lo<0){v.failed=true;return v;}
                r[i]=char((hi<<4)|lo);
            }
            if(!validUTF(r)){v.failed=true;return v;}
            v.str=move(r);
            return v;
        }
        if(name=="base64.encode"||name=="base64.decode"){
            require(args.size()==1&&a.type=="String",t);
            if(name=="base64.encode"){
                if(checking) return Value("String");
                static const char* tab="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
                string r;r.reserve(((a.str.size()+2)/3)*4);
                for(size_t i=0;i<a.str.size();i+=3){
                    unsigned x=(unsigned char)a.str[i]<<16;
                    bool b1=i+1<a.str.size(),b2=i+2<a.str.size();
                    if(b1) x|=(unsigned char)a.str[i+1]<<8;
                    if(b2) x|=(unsigned char)a.str[i+2];
                    r+=tab[(x>>18)&63];r+=tab[(x>>12)&63];
                    r+=b1?tab[(x>>6)&63]:'=';r+=b2?tab[x&63]:'=';
                }
                return {"String",0,move(r)};
            }
            Value v("String");
            if(checking) return v;
            if(a.str.size()%4){v.failed=true;return v;}
            auto val=[](char c)->int{
                if(c>='A'&&c<='Z') return c-'A';
                if(c>='a'&&c<='z') return c-'a'+26;
                if(c>='0'&&c<='9') return c-'0'+52;
                if(c=='+') return 62;
                if(c=='/') return 63;
                return -1;
            };
            string r;r.reserve(a.str.size()/4*3);
            for(size_t i=0;i<a.str.size();i+=4){
                char c2=a.str[i+2],c3=a.str[i+3];
                bool p2=c2=='=',p3=c3=='=';
                if((p2&&!p3)||((p2||p3)&&i+4!=a.str.size())){v.failed=true;return v;}
                int x0=val(a.str[i]),x1=val(a.str[i+1]);
                int x2=p2?0:val(c2),x3=p3?0:val(c3);
                if(x0<0||x1<0||x2<0||x3<0){v.failed=true;return v;}
                unsigned x=(x0<<18)|(x1<<12)|(x2<<6)|x3;
                r+=char((x>>16)&255);
                if(!p2) r+=char((x>>8)&255);
                if(!p3) r+=char(x&255);
            }
            if(!validUTF(r)){v.failed=true;return v;}
            v.str=move(r);
            return v;
        }
        if(name=="url.encode"||name=="url.decode"){
            require(args.size()==1&&a.type=="String",t);
            if(name=="url.encode"){
                if(checking) return Value("String");
                static const char* hd="0123456789ABCDEF";
                string r;
                for(unsigned char c:a.str){
                    if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||
                       c=='-'||c=='_'||c=='.'||c=='~') r+=char(c);
                    else{r+='%';r+=hd[c>>4];r+=hd[c&15];}
                }
                return {"String",0,move(r)};
            }
            Value v("String");
            if(checking) return v;
            auto nib=[](char c)->int{
                if(c>='0'&&c<='9') return c-'0';
                if(c>='a'&&c<='f') return c-'a'+10;
                if(c>='A'&&c<='F') return c-'A'+10;
                return -1;
            };
            string r;
            for(size_t i=0;i<a.str.size();){
                if(a.str[i]=='%'){
                    if(i+2>=a.str.size()){v.failed=true;return v;}
                    int hi=nib(a.str[i+1]),lo=nib(a.str[i+2]);
                    if(hi<0||lo<0){v.failed=true;return v;}
                    r+=char((hi<<4)|lo);i+=3;
                }else r+=a.str[i++];
            }
            if(!validUTF(r)){v.failed=true;return v;}
            v.str=move(r);
            return v;
        }
        if(name=="file.write"||name=="file.append"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                ofstream f(a.str,ios::binary|(name=="file.append"?ios::app:ios::trunc));
                if(!f) v.failed=true;
                else{
                    f.write(args[1].str.data(),(streamsize)args[1].str.size());
                    f.close();
                    if(f.fail()) v.failed=true;else v.n=1;
                }
            }
            return v;
        }
        if(name=="file.exists"){
            require(args.size()==1&&a.type=="String",t);
            if(checking) return Value("Bool");
            if(a.str.find('\0')!=string::npos) return {"Bool",false};
            error_code ec;
            return {"Bool",std::filesystem::exists(std::filesystem::path(a.str),ec)&&!ec};
        }
        if(name=="file.remove"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                if(std::remove(a.str.c_str())==0) v.n=1;else v.failed=true;
            }
            return v;
        }
        if(name=="file.isDir"){
            require(args.size()==1&&a.type=="String",t);
            if(checking) return Value("Bool");
            if(a.str.find('\0')!=string::npos) return {"Bool",false};
            error_code ec;
            return {"Bool",std::filesystem::is_directory(std::filesystem::path(a.str),ec)&&!ec};
        }
        if(name=="file.size"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Int");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                error_code ec;
                auto sz=std::filesystem::file_size(std::filesystem::path(a.str),ec);
                if(ec||sz>(uintmax_t)numeric_limits<long long>::max()){v.failed=true;return v;}
                v.n=(Wide)sz;
            }
            return v;
        }
        if(name=="file.rename"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos||
                   args[1].str.find('\0')!=string::npos){v.failed=true;return v;}
                if(std::rename(a.str.c_str(),args[1].str.c_str())==0) v.n=1;else v.failed=true;
            }
            return v;
        }
        if(name=="file.mkdir"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                error_code ec;
                std::filesystem::create_directory(std::filesystem::path(a.str),ec);
                if(ec){v.failed=true;return v;}
                error_code ec2;
                if(std::filesystem::is_directory(std::filesystem::path(a.str),ec2)&&!ec2) v.n=1;
                else v.failed=true;
            }
            return v;
        }
        if(name=="file.removeDir"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
                error_code ec;
                auto st=std::filesystem::symlink_status(std::filesystem::path(a.str),ec);
                if(ec||!std::filesystem::is_directory(st)||std::filesystem::is_symlink(st)){
                    v.failed=true;return v;
                }
                error_code ec2;
                bool removed=std::filesystem::remove(std::filesystem::path(a.str),ec2);
                if(ec2||!removed) v.failed=true;else v.n=1;
            }
            return v;
        }
        if(name=="file.listDir"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
            error_code ec;
            if(!std::filesystem::is_directory(std::filesystem::path(a.str),ec)||ec){
                v.failed=true;return v;
            }
            vector<string> names;
            for(std::filesystem::directory_iterator it(std::filesystem::path(a.str),ec),end;
                !ec&&it!=end;it.increment(ec)){
                string name=it->path().filename().string();
                if(!validUTF(name)){v.failed=true;return v;}
                names.push_back(move(name));
            }
            if(ec){v.failed=true;return v;}
            sort(names.begin(),names.end());
            for(auto& name:names) v.items.emplace_back("String",0,move(name));
            return v;
        }
        if(name=="file.copy"){
            require(args.size()==2&&a.type=="String"&&args[1].type=="String",t);
            Value v("Bool");
            if(!checking){
                if(a.str.find('\0')!=string::npos||args[1].str.find('\0')!=string::npos){
                    v.failed=true;return v;
                }
                error_code ec;
                std::filesystem::copy_file(std::filesystem::path(a.str),
                    std::filesystem::path(args[1].str),
                    std::filesystem::copy_options::overwrite_existing,ec);
                if(ec) v.failed=true;else v.n=1;
            }
            return v;
        }
        if(name=="file.lines"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            if(a.str.find('\0')!=string::npos){v.failed=true;return v;}
            ifstream f(a.str,ios::binary);
            if(!f){v.failed=true;return v;}
            string content;
            char buf[8192];
            while(f.read(buf,sizeof buf)||f.gcount()) content.append(buf,f.gcount());
            if(f.bad()||!validUTF(content)){v.failed=true;return v;}
            auto push=[&](size_t start,size_t len){
                if(len&&content[start+len-1]=='\r') --len;
                v.items.emplace_back("String",0,content.substr(start,len));
            };
            if(content.empty()) return v;
            size_t start=0;
            while(start<content.size()){
                auto nl=content.find('\n',start);
                if(nl==string::npos){push(start,content.size()-start);break;}
                push(start,nl-start);start=nl+1;
            }
            return v;
        }
        if(name=="file.walk"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            if(a.str.empty()||a.str.find('\0')!=string::npos||!validUTF(a.str)){
                v.failed=true;return v;
            }
            error_code ec;
            if(!std::filesystem::is_directory(std::filesystem::path(a.str),ec)||ec){
                v.failed=true;return v;
            }
            string base=a.str;
            while(base.size()>1&&base.back()=='/') base.pop_back();
            bool ok=true;
            auto rec=[&](auto&& self,const string& dir,int depth)->void{
                if(!ok) return;
                if(depth>64){ok=false;return;}
                error_code e;
                std::filesystem::directory_iterator it(std::filesystem::path(dir),e),end;
                if(e){ok=false;return;}
                for(;!e&&it!=end;it.increment(e)){
                    string name=it->path().filename().string();
                    if(!validUTF(name)){ok=false;return;}
                    string child=dir=="/"?dir+name:dir+"/"+name;
                    v.items.emplace_back("String",0,child);
                    error_code se;
                    auto st=it->symlink_status(se);
                    if(se){ok=false;return;}
                    if(std::filesystem::is_directory(st)&&!std::filesystem::is_symlink(st))
                        self(self,child,depth+1);
                }
                if(e) ok=false;
            };
            rec(rec,base,0);
            if(!ok){v.failed=true;return v;}
            sort(v.items.begin(),v.items.end(),[](auto& x,auto& y){return x.str<y.str;});
            return v;
        }
        if(name=="file.glob"){
            require(args.size()==1&&a.type=="String",t);
            Value v("[String]");
            if(checking) return v;
            if(a.str.empty()||a.str.find('\0')!=string::npos||!validUTF(a.str)){
                v.failed=true;return v;
            }
            auto slash=a.str.find_last_of('/');
            string dir=slash==string::npos?".":slash==0?"/":a.str.substr(0,slash);
            string prefix=slash==string::npos?"":a.str.substr(0,slash+1);
            string pat=slash==string::npos?a.str:a.str.substr(slash+1);
            error_code ec;
            if(pat.empty()||!std::filesystem::is_directory(std::filesystem::path(dir),ec)||ec){
                v.failed=true;return v;
            }
            auto match=[](const string& name,const string& glob){
                size_t i=0,j=0,star=string::npos,mark=0;
                while(i<name.size()){
                    if(j<glob.size()&&(glob[j]=='?'||glob[j]==name[i])){++i;++j;}
                    else if(j<glob.size()&&glob[j]=='*'){star=j++;mark=i;}
                    else if(star!=string::npos){j=star+1;i=++mark;}
                    else return false;
                }
                while(j<glob.size()&&glob[j]=='*') ++j;
                return j==glob.size();
            };
            std::filesystem::directory_iterator it(std::filesystem::path(dir),ec),end;
            if(ec){v.failed=true;return v;}
            for(;!ec&&it!=end;it.increment(ec)){
                string name=it->path().filename().string();
                if(!validUTF(name)){v.failed=true;return v;}
                if(match(name,pat)) v.items.emplace_back("String",0,prefix+name);
            }
            if(ec){v.failed=true;return v;}
            sort(v.items.begin(),v.items.end(),[](auto& x,auto& y){return x.str<y.str;});
            return v;
        }
        if(name=="json.parse"){
            require(args.size()==1&&a.type=="String",t);
            Value v("Json");
            if(checking) return v;
            Value out;
            if(!jsonv::parse(a.str,out)){v.failed=true;return v;}
            return out;
        }
        if(name=="json.stringify"){
            require(args.size()==1&&a.type=="Json",t);
            if(checking) return Value("String");
            string s;
            if(!jsonv::stringify(a,s)) fail(t,"R302","JSON tidak bisa dibuat");
            return {"String",0,move(s)};
        }
        if(name=="json.kind"){
            require(args.size()==1&&a.type=="Json",t);
            if(checking) return Value("String");
            static const char* kinds[]={"null","bool","number","number","string","array","object"};
            return {"String",0,kinds[a.jkind]};
        }
        if(name=="json.get"){
            require(args.size()==2&&a.type=="Json"&&args[1].type=="String",t);
            if(checking) return Value("Json");
            if(a.jkind==JObject){
                auto it=a.fields.find(args[1].str);
                if(it!=a.fields.end()) return it->second;
            }
            return jsonv::nullValue();
        }
        if(name=="json.at"){
            require(args.size()==2&&a.type=="Json"&&args[1].type=="Int",t);
            if(checking) return Value("Json");
            if(a.jkind==JArray&&args[1].n>=0&&args[1].n<(Wide)a.items.size())
                return a.items[(size_t)args[1].n];
            return jsonv::nullValue();
        }
        if(name=="json.len"){
            require(args.size()==1&&a.type=="Json",t);
            if(checking) return Value("Int");
            if(a.jkind==JArray) return {"Int",(Wide)a.items.size()};
            if(a.jkind==JObject) return {"Int",(Wide)a.fields.size()};
            if(a.jkind==JString){
                Wide n=0;
                for(unsigned char c:a.str) n+=(c&192)!=128;
                return {"Int",n};
            }
            return {"Int",0};
        }
        if(name=="json.has"){
            require(args.size()==2&&a.type=="Json"&&args[1].type=="String",t);
            if(checking) return Value("Bool");
            return {"Bool",a.jkind==JObject&&a.fields.count(args[1].str)!=0};
        }
        if(name=="json.asString"){
            require(args.size()==1&&a.type=="Json",t);
            Value v("String");
            if(!checking){if(a.jkind==JString) v.str=a.str;else v.failed=true;}
            return v;
        }
        if(name=="json.asInt"){
            require(args.size()==1&&a.type=="Json",t);
            Value v("Int");
            if(!checking){if(a.jkind==JInt) v.n=a.n;else v.failed=true;}
            return v;
        }
        if(name=="json.asFloat"){
            require(args.size()==1&&a.type=="Json",t);
            Value v("Float");
            if(!checking){
                if(a.jkind==JFloat) v.real=a.real;
                else if(a.jkind==JInt) v.real=(double)a.n;
                else v.failed=true;
            }
            return v;
        }
        if(name=="json.asBool"){
            require(args.size()==1&&a.type=="Json",t);
            Value v("Bool");
            if(!checking){if(a.jkind==JBool) v.n=a.n;else v.failed=true;}
            return v;
        }
        require(args.size()==1,t);
        if(name=="math.abs"){
            require(args.size()==1&&(a.type=="Int"||a.type=="Float"),t);
            if(a.type=="Float")
                return checking?Value("Float"):floating(t,a.real<0?-a.real:a.real);
            return checking?Value("Int"):checked(t,"Int",a.n<0?-a.n:a.n);
        }
        if(name=="str"){
            require(integers.count(a.type)||a.type=="Float"||a.type=="Bool"||
                    a.type=="String"||a.type=="Duration",t);
            return checking?Value("String"):Value("String",0,display(a,t));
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
        for(size_t i=0;i<args.size();i++){
            auto ty=canonical(f[i].type);
            validType(ty,f[i].t);
            require(ty.empty()||ty==args[i].type,f[i].t);
            sig.push_back(args[i].type);
            bind(local,f[i].t,args[i],true);
        }
        if(checking&&signatures.count(sig)) return Value(signatures.at(sig));
        auto old=result;
        bool was=inFunction;
        int outer=loops;
        result=canonical(f.type);validType(result,f.t,true);
        if(checking){
            called.insert(name);
            if(active.count(name)){
                if(result.empty()||any_of(f.kids.begin(),f.kids.end()-1,[](auto& p){return p.type.empty();}))
                    fail(f.t,"E202","Rekursi perlu anotasi lengkap");
                Value v(result);result=old;return v;
            }
            active.insert(name);
        }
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
        if(checking){
            require(result.empty()||result==v.type,f.t);
            signatures[sig]=v.type;active.erase(name);
        }
        scopeKey=outerKey;
        loops=outer;inFunction=was;result=old;
        return v;
    }
    string callee(const Node& a){
        if(a.op=="id") return a.t.s;
        require(a.op=="field"&&a[0].op=="id",a.t);
        if(!modules.count(a[0].t.s)) fail(a[0].t,"E101","Modul belum diimpor");
        return a[0].t.s+"."+a.t.s;
    }
    bool fallible(const Node& a){
        if(a.op!="call") return false;
        auto s=callee(a[0]);return s=="int"||s=="file.read"||s=="file.write"||s=="file.append"||
               s=="file.remove"||s=="text.split"||s=="list.slice"||s=="os.env"||s=="os.cwd"||
               s=="hex.decode"||s=="base64.decode"||s=="url.decode"||s=="file.size"||
               s=="file.rename"||s=="file.mkdir"||s=="file.removeDir"||s=="file.listDir"||
               s=="file.copy"||s=="file.lines"||s=="text.slice"||s=="text.padStart"||
               s=="text.padEnd"||s=="json.parse"||s=="json.asString"||s=="json.asInt"||
               s=="json.asFloat"||s=="json.asBool"||s=="math.sqrt"||s=="math.pow"||
               s=="time.parseIso"||s=="list.min"||s=="list.max"||s=="list.insert"||
               s=="list.removeAt"||s=="list.chunk"||s=="os.setEnv"||s=="os.unsetEnv"||
               s=="os.chdir"||s=="random.int"||s=="file.walk"||s=="file.glob";
    }
    Value eval(const Node& a,Env& env,string expected="",bool allowResult=false){
        auto value=evaluate(a,env,expected,allowResult);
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
            if(!records.count(s)) fail(t,"E101","Tipe tidak ditemukan");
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
            vector<Value> args;
            for(size_t i=1;i<a.kids.size();i++)
                args.push_back(eval(a[i],env,f&&i<f->kids.size()?canonical((*f)[i-1].type):""));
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
        if(op=="var"||op=="const"||op=="set"){
            Value tmp;
            auto ptr=op=="set"?&target(a[0],env,tmp):nullptr;
            auto& rhs=a[ptr?1:0];
            string ty=ptr?ptr->type:canonical(a.type);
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
        }else if(op=="compound"){
            Value tmp;
            auto& ref=target(a[0],env,tmp);
            string ty=ref.type;
            auto& rhs=a[1];
            Value x=eval(rhs,env,ty,true);
            if(a.kids.size()>2){
                require(fallible(rhs),t);
                if((checking||x.failed)&&!scoped(a.kids.back(),env)) fail(t,"E203","Blok else harus keluar");
            }else if(x.failed) fail(rhs.t,"R306","Operasi gagal");
            Value val=binary(t,ref,x,checking);
            if(!checking) ref=move(val);
        }else if(op=="out"){
            auto s=display(eval(a[0],env),t);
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
        }else if(op=="when"){
            auto test=eval(a[0],env);require(test.type=="Bool",t);
            bool yes=false,no=false;
            if(checking||test.n) yes=scoped(a[1],env);
            if((checking||!test.n)&&a.kids.size()==3) no=scoped(a[2],env);
            return yes&&no;
        }else if(op=="check"){
            auto v=eval(a[0],env);
            bool closed=true;
            for(size_t i=1;i+1<a.kids.size();i++){
                auto& arm=a[i];
                auto& p=arm[0];
                require(p.op=="lit"||(p.op=="id"&&lookup(env,p.t).constant)||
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
            ++loops;
            for(Wide i=start;i<limit||(!checking&&op=="loop");++i){
                auto local=env;
                if(op=="each") bind(local,t,isList(x.type)?(checking?Value(inner(x.type)):x.items[i]):Value("Int",i),true);
                bool done=false;
                try{exec(a.kids.back(),local);}
                catch(Jump& j){done=j.kind=="break";}
                if(!checking) for(auto& [key,b]:env) b=move(local.at(key));
                if(done) break;
            }
            --loops;
        }else fail(t,"E010","Pernyataan tidak dikenal");
        return false;
    }
    void validateRecord(string name,set<string>& seen){
        auto& r=*records.at(name);
        if(active.count(name)) fail(r.t,"E202","Tipe siklik");
        if(!seen.insert(name).second) return;
        active.insert(name);
        set<string> keys;
        for(auto& field:r.kids){
            if(isupper(field.t.s[0])) fail(field.t,"E010","Nama field tidak sah");
            if(!keys.insert(field.t.s).second) fail(field.t,"E102","Field duplikat");
            auto ty=canonical(field.type);validType(ty,field.t);
            while(isList(ty)) ty=inner(ty);
            if(records.count(ty)) validateRecord(ty,seen);
        }
        active.erase(name);
    }
    void check(const Node& root){
        set<string> names={"len","int","str","i64","f64"};
        int phase=0;
        for(auto& a:root.kids){
            int next=a.op=="use"?0:(a.op=="fn"||a.op=="type")?1:2;
            if(next<phase) fail(a.t,"E010","Urutan deklarasi salah");
            phase=next;
            if(next==2) continue;
            auto s=a.t.s;
            if(!names.insert(s).second||integers.count(s)||primitives.count(s)) fail(a.t,"E102","Nama duplikat");
            if(a.op=="use"){
                if(s!="file"&&s!="math"&&s!="text"&&s!="time"&&s!="list"&&s!="path"&&
                   s!="os"&&s!="hex"&&s!="base64"&&s!="url"&&s!="json"&&s!="random")
                    fail(a.t,"E101","Modul tidak ditemukan");
                modules.insert(s);
            }else if(a.op=="type") records[s]=&a;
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
            bool typed=true;
            for(size_t i=0;i+1<f->kids.size();i++){
                if((*f)[i].type.empty()) typed=false;
                args.emplace_back(canonical((*f)[i].type));
            }
            if(typed) invoke(*f,args);
        }
        for(auto& [name,f]:functions) if(!called.count(name)) fail(f->t,"E202","Tipe parameter belum diketahui");
    }
    int run(const Node& root){
        checking=false;
        Env env;
        try{exec(root,env);}catch(Exit& e){return e.status;}
        return 0;
    }
};
