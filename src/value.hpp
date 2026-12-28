#pragma once
#include "parser.hpp"

using Wide=__int128_t;
const set<string> integers={"Int","u8","u16","u32","u64","i8","i16","i32"};
const set<string> primitives={"String","Bool","Duration","Range","Float","Unit","Json"};
enum JsonKind { JNull, JBool, JInt, JFloat, JString, JArray, JObject };
struct Value {
    string type;
    Wide n=0;
    string str;
    double real=0;
    vector<Value> items;
    map<string,Value> fields;
    bool failed=false;
    int jkind=JNull;
    Value(string type="Unit",Wide n=0,string str=""):type(type),n(n),str(move(str)){}
};
void require(bool ok,Token t,string msg="Tipe tidak cocok"){
    if(!ok) fail(t,"E200",msg);
}
bool isList(string ty){return ty.starts_with("[");}
string inner(string ty){return ty.substr(1,ty.size()-2);}
string canonical(string ty){
    if(isList(ty)) return "["+canonical(inner(ty))+"]";
    return ty=="i64"?"Int":ty=="f64"?"Float":ty;
}
Value checked(Token t,string ty,Wide n,string code="R302"){
    int bits=ty=="Int"||ty=="Duration"?64:stoi(ty.substr(1));
    bool sign=ty[0]!='u';
    Wide top=Wide(1)<<(bits-sign);
    if(n>=top||n<(sign&&ty!="Duration"?-top:0)) fail(t,code,"Angka di luar jangkauan "+ty);
    return {ty,n};
}
Value floating(Token t,double d,string code="R302"){
    if(!isfinite(d)) fail(t,code,"Float tidak finit");
    Value v("Float");v.real=d;return v;
}
namespace jsonv {
inline Value nullValue(){Value v("Json");v.jkind=JNull;return v;}
inline void escapeInto(const string& s,string& out){
    static const char* hex="0123456789abcdef";
    out+='"';
    for(unsigned char c:s){
        if(c=='"') out+="\\\"";
        else if(c=='\\') out+="\\\\";
        else if(c=='\b') out+="\\b";
        else if(c=='\f') out+="\\f";
        else if(c=='\n') out+="\\n";
        else if(c=='\r') out+="\\r";
        else if(c=='\t') out+="\\t";
        else if(c<0x20){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}
        else out+=(char)c;
    }
    out+='"';
}
inline bool stringify(const Value& v,string& out){
    switch(v.jkind){
        case JNull: out+="null"; return true;
        case JBool: out+=v.n?"true":"false"; return true;
        case JInt:
            out+=v.n<0?to_string((long long)v.n):to_string((unsigned long long)v.n);
            return true;
        case JFloat:{
            if(v.real==0){out+="0.0";return true;}
            char buf[1450];
            auto r=to_chars(buf,buf+sizeof(buf),v.real,chars_format::fixed);
            if(r.ec!=errc()) return false;
            out.append(buf,r.ptr-buf);
            return true;
        }
        case JString: escapeInto(v.str,out); return true;
        case JArray:
            out+='[';
            for(size_t i=0;i<v.items.size();i++){
                if(i) out+=',';
                if(!stringify(v.items[i],out)) return false;
            }
            out+=']';
            return true;
        case JObject:{
            out+='{';
            bool first=true;
            for(auto& [k,item]:v.fields){
                if(!first) out+=',';
                first=false;
                escapeInto(k,out);
                out+=':';
                if(!stringify(item,out)) return false;
            }
            out+='}';
            return true;
        }
    }
    return false;
}
struct Reader {
    const string& s;
    size_t i=0;
    void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\n'||s[i]=='\r')) ++i;}
    bool hex4(unsigned& cp){
        if(i+4>s.size()) return false;
        cp=0;
        for(int k=0;k<4;k++){
            char c=s[i++];
            cp<<=4;
            if(c>='0'&&c<='9') cp+=c-'0';
            else if(c>='a'&&c<='f') cp+=c-'a'+10;
            else if(c>='A'&&c<='F') cp+=c-'A'+10;
            else return false;
        }
        return true;
    }
    static void utf8(string& out,unsigned cp){
        if(cp<0x80) out+=(char)cp;
        else if(cp<0x800){out+=(char)(0xC0|(cp>>6));out+=(char)(0x80|(cp&63));}
        else if(cp<0x10000){
            out+=(char)(0xE0|(cp>>12));out+=(char)(0x80|((cp>>6)&63));out+=(char)(0x80|(cp&63));
        }else{
            out+=(char)(0xF0|(cp>>18));out+=(char)(0x80|((cp>>12)&63));
            out+=(char)(0x80|((cp>>6)&63));out+=(char)(0x80|(cp&63));
        }
    }
    bool parseString(Value& out){
        if(i>=s.size()||s[i]!='"') return false;
        ++i;
        string r;
        while(i<s.size()){
            unsigned char c=(unsigned char)s[i++];
            if(c=='"'){
                out=Value("Json");out.jkind=JString;out.str=move(r);return true;
            }
            if(c<0x20) return false;
            if(c!='\\'){r+=(char)c;continue;}
            if(i>=s.size()) return false;
            char e=s[i++];
            if(e=='"'||e=='\\'||e=='/') r+=e;
            else if(e=='b') r+='\b';
            else if(e=='f') r+='\f';
            else if(e=='n') r+='\n';
            else if(e=='r') r+='\r';
            else if(e=='t') r+='\t';
            else if(e=='u'){
                unsigned cp;
                if(!hex4(cp)) return false;
                if(cp>=0xD800&&cp<=0xDBFF){
                    if(i+2>s.size()||s[i]!='\\'||s[i+1]!='u') return false;
                    i+=2;
                    unsigned low;
                    if(!hex4(low)||low<0xDC00||low>0xDFFF) return false;
                    cp=0x10000+((cp-0xD800)<<10)+(low-0xDC00);
                }else if(cp>=0xDC00&&cp<=0xDFFF) return false;
                utf8(r,cp);
            }else return false;
        }
        return false;
    }
    bool parseNumber(Value& out){
        size_t start=i;
        if(i<s.size()&&s[i]=='-') ++i;
        if(i>=s.size()) return false;
        if(s[i]=='0') ++i;
        else if(s[i]>='1'&&s[i]<='9'){while(i<s.size()&&digit(s[i])) ++i;}
        else return false;
        bool integral=true;
        if(i<s.size()&&s[i]=='.'){
            integral=false;++i;
            if(i>=s.size()||!digit(s[i])) return false;
            while(i<s.size()&&digit(s[i])) ++i;
        }
        if(i<s.size()&&(s[i]=='e'||s[i]=='E')){
            integral=false;++i;
            if(i<s.size()&&(s[i]=='+'||s[i]=='-')) ++i;
            if(i>=s.size()||!digit(s[i])) return false;
            while(i<s.size()&&digit(s[i])) ++i;
        }
        string t=s.substr(start,i-start);
        if(integral){
            long long n=0;
            auto r=from_chars(t.data(),t.data()+t.size(),n);
            if(r.ec==errc()&&r.ptr==t.data()+t.size()){
                out=Value("Json");out.jkind=JInt;out.n=n;return true;
            }
        }
        char* end=nullptr;
        double d=strtod(t.c_str(),&end);
        if(end!=t.c_str()+t.size()||!isfinite(d)) return false;
        out=Value("Json");out.jkind=JFloat;out.real=d;return true;
    }
    bool value(Value& out,int depth){
        if(depth>128) return false;
        ws();
        if(i>=s.size()) return false;
        char c=s[i];
        if(c=='n'){
            if(s.compare(i,4,"null")!=0) return false;
            i+=4;out=nullValue();return true;
        }
        if(c=='t'){
            if(s.compare(i,4,"true")!=0) return false;
            i+=4;out=Value("Json");out.jkind=JBool;out.n=1;return true;
        }
        if(c=='f'){
            if(s.compare(i,5,"false")!=0) return false;
            i+=5;out=Value("Json");out.jkind=JBool;out.n=0;return true;
        }
        if(c=='"') return parseString(out);
        if(c=='-'||digit(c)) return parseNumber(out);
        if(c=='['){
            ++i;
            Value v("Json");v.jkind=JArray;
            ws();
            if(i<s.size()&&s[i]==']'){++i;out=move(v);return true;}
            while(true){
                Value item;
                if(!value(item,depth+1)) return false;
                v.items.push_back(move(item));
                ws();
                if(i<s.size()&&s[i]==','){++i;continue;}
                if(i<s.size()&&s[i]==']'){++i;out=move(v);return true;}
                return false;
            }
        }
        if(c=='{'){
            ++i;
            Value v("Json");v.jkind=JObject;
            ws();
            if(i<s.size()&&s[i]=='}'){++i;out=move(v);return true;}
            while(true){
                ws();
                Value key;
                if(!parseString(key)) return false;
                ws();
                if(i>=s.size()||s[i]!=':') return false;
                ++i;
                Value item;
                if(!value(item,depth+1)) return false;
                v.fields[key.str]=move(item);
                ws();
                if(i<s.size()&&s[i]==','){++i;continue;}
                if(i<s.size()&&s[i]=='}'){++i;out=move(v);return true;}
                return false;
            }
        }
        return false;
    }
};
inline bool parse(const string& s,Value& out){
    Reader r{s};
    r.ws();
    Value v;
    if(!r.value(v,0)) return false;
    r.ws();
    if(r.i!=s.size()) return false;
    out=move(v);
    return true;
}
}

string display(const Value& v,Token t){
    if(v.type=="Json"){
        string s;
        if(jsonv::stringify(v,s)) return s;
        fail(t,"R302","JSON tidak bisa ditampilkan");
    }
    if(v.type=="Bool") return v.n?"true":"false";
    if(v.type=="String") return v.str;
    if(v.type=="Float"){
        if(v.real==0) return "0.0";
        char buf[400];
        auto r=to_chars(buf,buf+sizeof(buf),v.real,chars_format::fixed);
        string s(buf,r.ptr);
        return s.find('.')==string::npos?s+".0":s;
    }
    if(v.type=="Duration") return to_string((long long)v.n)+"ms";
    if(integers.count(v.type)) return v.n<0?to_string((long long)v.n):to_string((unsigned long long)v.n);
    fail(t,"E200","Nilai tidak bisa ditampilkan");
}
Value numeric(Token t,string expected,bool negative=false){
    string s=t.s;
    if(s.find('.')!=string::npos){
        double d=0;
        if(from_chars(s.data(),s.data()+s.size(),d).ec!=errc()) fail(t,"E201","Float di luar jangkauan");
        return floating(t,negative?-d:d,"E201");
    }
    Wide n=0;
    for(char c:s){
        if(!digit(c)) break;
        n=n*10+c-'0';
        if(n>(Wide(1)<<64)) fail(t,"E201","Integer terlalu besar");
    }
    if(s.ends_with("s")) return checked(t,"Duration",s.ends_with("ms")?n:n*1000,"E201");
    return checked(t,integers.count(expected)?expected:"Int",negative?-n:n,"E201");
}
Value binary(Token t,const Value& a,const Value& b,bool check){
    string op=t.s,ty=a.type;
    require(ty==b.type,t,ty+" dan "+b.type+" tidak cocok");
    if(op=="and"||op=="or"){
        require(ty=="Bool",t);
        return {"Bool",op=="and"?a.n&&b.n:a.n||b.n};
    }
    if(op==".."){
        require(ty=="Int",t);
        Value v("Range");v.items={a,b};return v;
    }
    bool fp=ty=="Float",num=integers.count(ty)||fp;
    if(priority.at(op)==4||priority.at(op)==5){
        require(num||ty=="Duration"||(priority.at(op)==4&&(ty=="String"||ty=="Bool")),t);
        auto compare=[&](const auto& x,const auto& y){
            if(op=="==") return x==y;
            if(op=="!=") return x!=y;
            if(op=="<") return x<y;
            if(op==">") return x>y;
            if(op=="<=") return x<=y;
            return x>=y;
        };
        return {"Bool",ty=="String"?compare(a.str,b.str):fp?compare(a.real,b.real):compare(a.n,b.n)};
    }
    if(op=="+"&&ty=="String") return {"String",0,check?"":a.str+b.str};
    require(num&&(!fp||op!="%"),t);
    if(check) return Value(ty);
    if((op=="/"||op=="%")&&(fp?b.real==0:b.n==0)) fail(t,"R301","Pembagi nol");
    if(fp){
        double x=a.real,y=b.real;
        return floating(t,op=="+"?x+y:op=="-"?x-y:op=="*"?x*y:x/y);
    }
    Wide x=a.n,y=b.n,z;
    if(op=="*"){
        if(__builtin_mul_overflow(x,y,&z)) fail(t,"R302","Overflow perkalian");
    }else z=op=="+"?x+y:op=="-"?x-y:op=="/"?x/y:x%y;
    return checked(t,ty,z);
}
