#pragma once
// Shared by the interpreter and freestanding backend. All lengths are bytes.
namespace textops {
inline bool space(char c) { return c==' '||(c>='\t'&&c<='\r'); }

inline unsigned long transform(const char* s,unsigned long n,bool quote,char* dst){
    unsigned long count=0;
    auto put=[&](char c){if(dst) dst[count]=c; ++count;};
    if(!quote){
        while(n&&space(*s)){++s;--n;}
        while(n&&space(s[n-1])) --n;
        for(unsigned long i=0;i<n;i++) put(s[i]);
    }else{
        const char* digits="0123456789abcdef";
        put('"');
        for(unsigned long i=0;i<n;i++){
            unsigned char c=s[i];
            if(c<32){
                put('\\');put('u');put('0');put('0');put(digits[c/16]);put(digits[c%16]);
            }else{
                if(c=='"'||c=='\\') put('\\');
                put(c);
            }
        }
        put('"');
    }
    return count;
}
}
