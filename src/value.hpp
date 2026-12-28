#pragma once
#include "parser.hpp"
#include <bit>
#include <cerrno>
#include <cstdlib>
#ifdef ORKU_PORTABLE
namespace fixed_decimal {
using Byte=unsigned char;
using U=uint64_t;
inline void bytes(char* out,const char* in,size_t size){copy_n(in,size,out);}
#include "decimal.hpp"
}
#endif

// Some libc++ targets provide only integer overloads of from_chars.
// The lexer or JSON grammar has already checked the decimal spelling.
inline bool parseReal(const char* begin,const char* end,double& number){
#ifdef ORKU_PORTABLE
    string input(begin,end);
    char* last=nullptr;
    errno=0;
    number=strtod(input.c_str(),&last);
    return last==input.c_str()+input.size()&&last!=input.c_str()&&isfinite(number)&&
           !(errno==ERANGE&&number==0);
#else
    auto r=from_chars(begin,end,number);
    return r.ec==errc()&&r.ptr==end&&isfinite(number);
#endif
}

using Wide=__int128_t;
const set<string> integers={"Int","u8","u16","u32","u64","i8","i16","i32"};
const set<string> primitives={"String","Bool","Duration","Range","Float","Unit"};
struct Value {
    string type;
    Wide n=0;
    string str;
    double real=0;
    vector<Value> items;
    map<string,Value> fields;
    bool failed=false,variant=false;
    Value(string type="Unit",Wide n=0,string str=""):type(type),n(n),str(move(str)){}
};
void require(bool ok,Token t,string msg="Tipe tidak cocok"){
    if(!ok) fail(t,"E200",msg);
}
bool isList(string ty){return ty.starts_with("[");}
bool optionalType(const string& ty){return ty.starts_with("Option[");}
string elementOf(const string& ty){return ty.substr(7,ty.size()-8);}
bool wrapsType(string ty,const string& name){
    if(name.empty()) return false;
    while(isList(ty)||optionalType(ty)) ty=isList(ty)?ty.substr(1,ty.size()-2):elementOf(ty);
    return ty==name;
}
string inner(string ty){return ty.substr(1,ty.size()-2);}
string canonical(string ty){
    if(optionalType(ty)) return "Option["+canonical(elementOf(ty))+"]";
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
string display(const Value& v,Token t){
    if(v.variant) return v.str;
    if(v.type=="Bool") return v.n?"true":"false";
    if(v.type=="String") return v.str;
    if(v.type=="Float"){
        if(v.real==0) return "0.0";
        char buf[400];
#ifdef ORKU_PORTABLE
        int len=fixed_decimal::formatFloat(buf,bit_cast<uint64_t>(v.real));
        return string(buf,len);
#else
        auto r=to_chars(buf,buf+sizeof(buf),v.real,chars_format::fixed);
        string s(buf,r.ptr);
        return s.find('.')==string::npos?s+".0":s;
#endif
    }
    if(v.type=="Duration") return to_string((long long)v.n)+"ms";
    if(integers.count(v.type)) return v.n<0?to_string((long long)v.n):to_string((unsigned long long)v.n);
    fail(t,"E200","Nilai tidak bisa ditampilkan");
}
Value numeric(Token t,string expected,bool negative=false){
    string s=t.s;
    if(s.find('.')!=string::npos){
        double d=0;
        if(!parseReal(s.data(),s.data()+s.size(),d)) fail(t,"E201","Float di luar jangkauan");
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
        require(num||ty=="Duration"||(priority.at(op)==4&&(ty=="String"||ty=="Bool"||a.variant)),t);
        auto compare=[&](const auto& x,const auto& y){
            if(op=="==") return x==y;
            if(op=="!=") return x!=y;
            if(op=="<") return x<y;
            if(op==">") return x>y;
            if(op=="<=") return x<=y;
            return x>=y;
        };
        return {"Bool",(ty=="String"||a.variant)?compare(a.str,b.str):fp?compare(a.real,b.real):compare(a.n,b.n)};
    }
    if(op=="+"&&isList(ty)){
        if(check) return Value(ty);
        Value result=a;
        result.items.insert(result.items.end(),b.items.begin(),b.items.end());
        return result;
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
