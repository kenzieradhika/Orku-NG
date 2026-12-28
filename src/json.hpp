#pragma once
#include "value.hpp"
#include "corelib.hpp"

namespace structured {
inline string quote(const string& s){
    string result(6*s.size()+2,0);
    result.resize(corelib::quote(s.data(),s.size(),result.data()));
    return result;
}
inline string encode(const Value& v,Token t,int depth=0){
    if(depth>128) fail(t,"R310","JSON terlalu dalam");
    if(v.type=="String"||v.variant) return quote(v.str);
    if(v.type=="Bool"||integers.count(v.type)||v.type=="Float") return display(v,t);
    if(optionalType(v.type)) return v.items.empty()?"null":encode(v.items.front(),t,depth+1);
    if(isList(v.type)){
        string out="[";
        for(auto& item:v.items){
            if(out.size()>1) out+=',';
            out+=encode(item,t,depth+1);
        }
        return out+"]";
    }
    if(primitives.count(v.type)) fail(t,"R310","Tipe JSON tidak didukung");
    string out="{";
    for(auto& [name,item]:v.fields){
        if(out.size()>1) out+=',';
        out+=quote(name)+":"+encode(item,t,depth+1);
    }
    return out+"}";
}

// The syntax validator runs first. Decode against the declared shape, without
// coercing strings or truncating numbers. Duplicate/unknown fields are errors.
struct Invalid {};
struct Decoder {
    const string& source;
    const map<string,const Node*>& records;
    const map<string,set<string>>& enums;
    corelib::Json cursor;
    Decoder(const string& s,const map<string,const Node*>& r,const map<string,set<string>>& e)
        :source(s),records(r),enums(e),cursor{s.data(),s.size()}{}
    void need(char c){
        cursor.skip();
        if(!cursor.eat(c)) throw Invalid{};
    }
    unsigned hex4(){
        unsigned value=0;
        for(int i=0;i<4;i++){
            char c=corelib::changeCase(source.at(cursor.i++),false);
            value=value*16+(digit(c)?c-'0':c-'a'+10);
        }
        return value;
    }
    string stringValue(){
        need('"');
        string out;
        while(!cursor.eat('"')){
            char c=source.at(cursor.i++);
            if(c!='\\'){out+=c;continue;}
            c=source.at(cursor.i++);
            if(c!='u'){
                out+=c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':c=='b'?'\b':c=='f'?'\f':c;
                continue;
            }
            auto cp=hex4();
            if(cp>=0xd800&&cp<0xdc00){
                if(!cursor.eat('\\')||!cursor.eat('u')) throw Invalid{};
                auto low=hex4();
                if(low<0xdc00||low>0xdfff) throw Invalid{};
                cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);
            }else if(cp>=0xdc00&&cp<=0xdfff) throw Invalid{};
            if(cp<128) out+=char(cp);
            else{
                int count=cp<2048?1:cp<65536?2:3;
                out+=char((count==1?192:count==2?224:240)|(cp>>(6*count)));
                while(count) out+=char(128|((cp>>(6*--count))&63));
            }
        }
        return out;
    }
    Value parse(string ty,int depth=0){
        if(depth>128) throw Invalid{};
        cursor.skip();
        Value v(ty);
        if(optionalType(ty)){
            if(cursor.peek()=='n') cursor.i+=4;
            else v.items.push_back(parse(elementOf(ty),depth+1));
        }else if(ty=="String"||enums.count(ty)){
            v.str=stringValue();
            if(ty!="String"){
                if(!v.str.starts_with(ty+".")||!enums.at(ty).count(v.str.substr(ty.size()+1))) throw Invalid{};
                v.variant=true;
            }
        }else if(ty=="Bool"){
            if(cursor.peek()=='t'){cursor.i+=4;v.n=1;}
            else if(cursor.peek()=='f') cursor.i+=5;
            else throw Invalid{};
        }else if(integers.count(ty)||ty=="Float"){
            size_t begin=cursor.i;
            if(!digit(cursor.peek())&&cursor.peek()!='-') throw Invalid{};
            if(!cursor.value(depth)) throw Invalid{};
            auto first=source.data()+begin,last=source.data()+cursor.i;
            if(ty=="Float"){
                auto r=from_chars(first,last,v.real);
                if(r.ec!=errc()||r.ptr!=last||!isfinite(v.real)) throw Invalid{};
            }else{
                bool negative=*first=='-';
                unsigned long long n=0;
                auto r=from_chars(first+negative,last,n);
                if(r.ec!=errc()||r.ptr!=last) throw Invalid{};
                try{v=checked({},ty,negative?-Wide(n):Wide(n));}
                catch(const Error&){throw Invalid{};}
            }
        }else if(isList(ty)){
            need('[');cursor.skip();
            if(!cursor.eat(']')){
                do{v.items.push_back(parse(inner(ty),depth+1));cursor.skip();}while(cursor.eat(','));
                need(']');
            }
        }else if(records.count(ty)){
            need('{');cursor.skip();
            auto& fields=records.at(ty)->kids;
            if(!cursor.eat('}')){
                do{
                    string key=stringValue();
                    auto field=find_if(fields.begin(),fields.end(),[&](auto& f){return f.t.s==key;});
                    if(field==fields.end()||v.fields.count(key)) throw Invalid{};
                    need(':');
                    v.fields.emplace(key,parse(canonical(field->type),depth+1));
                    cursor.skip();
                }while(cursor.eat(','));
                need('}');
            }
            for(auto& f:fields) if(!v.fields.count(f.t.s)){
                if(!optionalType(f.type)) throw Invalid{};
                v.fields.emplace(f.t.s,Value(canonical(f.type)));
            }
        }else throw Invalid{};
        return v;
    }
    Value decode(const string& ty){
        Value result("Option["+ty+"]");
        if(!corelib::Json{source.data(),source.size()}.valid()) return result;
        try{result.items.push_back(parse(ty));}catch(const Invalid&){}
        return result;
    }
};
}
