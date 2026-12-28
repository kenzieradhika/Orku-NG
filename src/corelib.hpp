#pragma once
// Shared by the interpreter and freestanding runtime. Strings are UTF-8.
namespace corelib {
using Size=unsigned long;
inline bool space(char c){return c==' '||c=='\t'||c=='\n'||c=='\r';}
inline char changeCase(char c,bool upper){
    if(upper&&c>='a'&&c<='z') return c-32;
    if(!upper&&c>='A'&&c<='Z') return c+32;
    return c;
}
inline void character(const char* s,Size n,Size index,Size& start,Size& end){
    start=0;
    while(start<n&&index){
        ++start; if(start==n||(s[start]&192)!=128) --index;
    }
    end=start;
    if(start<n) do{++end;}while(end<n&&(s[end]&192)==128);
}
inline bool contains(const char* s,Size n,const char* sub,Size m){
    if(m>n) return false;
    for(Size i=0;i<=n-m;++i){
        Size j=0;
        while(j<m&&s[i+j]==sub[j]) ++j;
        if(j==m) return true;
    }
    return false;
}
inline Size quote(const char* s,Size n,char* out){
    Size j=0;
    out[j++]='"';
    for(Size i=0;i<n;i++){
        unsigned char c=s[i];
        if(c=='"'||c=='\\') out[j++]='\\';
        if(c<32){
            out[j++]='\\';out[j++]='u';out[j++]='0';out[j++]='0';
            out[j++]='0'+(c>>4);out[j++]="0123456789abcdef"[c&15];
        }else out[j++]=c;
    }
    out[j++]='"';
    return j;
}
struct Json {
    const char* s;
    Size n,i=0;
    char peek() const {return i<n?s[i]:0;}
    bool eat(char c){if(peek()!=c) return false; ++i;return true;}
    void skip(){while(space(peek())) ++i;}
    bool digits(){
        Size start=i;
        while(peek()>='0'&&peek()<='9') ++i;
        return start<i;
    }
    bool literal(const char* p){while(*p) if(!eat(*p++)) return false;return true;}
    bool quoted(){
        if(!eat('"')) return false;
        while(!eat('"')){
            if((unsigned char)peek()<32) return false;
            if(!eat('\\')){++i;continue;}
            if(eat('u')){
                for(int k=0;k<4;k++){
                    char c=changeCase(peek(),false);
                    if(!(c>='0'&&c<='9')&&!(c>='a'&&c<='f')) return false;
                    ++i;
                }
            }else if(!(eat('"')||eat('\\')||eat('/')||eat('b')||eat('f')||eat('n')||eat('r')||eat('t'))) return false;
        }
        return true;
    }
    bool value(int depth){
        if(depth>128) return false;
        skip();
        if(peek()=='"') return quoted();
        if(peek()=='t') return literal("true");
        if(peek()=='f') return literal("false");
        if(peek()=='n') return literal("null");
        bool object=eat('{');
        if(object||eat('[')){
            char close=object?'}':']';
            skip();
            if(eat(close)) return true;
            do{
                skip();
                if(object){
                    if(!quoted()) return false;
                    skip();
                    if(!eat(':')) return false;
                }
                if(!value(depth+1)) return false;
                skip();
            }while(eat(','));
            return eat(close);
        }
        eat('-');
        if(!eat('0')&&!digits()) return false;
        if(eat('.')&&!digits()) return false;
        if(eat('e')||eat('E')){
            if(!eat('+')) eat('-');
            if(!digits()) return false;
        }
        return true;
    }
    bool valid(){if(!value(0)) return false;skip();return i==n;}
};
}
