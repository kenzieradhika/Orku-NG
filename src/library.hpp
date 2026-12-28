#pragma once
#include "value.hpp"
#include "native_api.hpp"
#include "corelib.hpp"
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

struct Operation {int op; string result; vector<string> inputs;};
const map<string,Operation> operations={
    {"string.upper",{Upper,"String",{"String"}}},
    {"string.lower",{LowerCase,"String",{"String"}}},
    {"string.at",{CharAt,"String",{"String","Int"}}},
    {"string.contains",{Contains,"Bool",{"String","String"}}},
    {"string.trim",{Trim,"String",{"String"}}},
    {"math.sign",{Sign,"Int",{"Int"}}},
    {"time.now",{Now,"Int",{}}},
    {"file.exists",{Exists,"Bool",{"String"}}},
    {"file.create",{CreateFile,"Bool",{"String","String"}}},
    {"json.valid",{JsonValid,"Bool",{"String"}}},
    {"json.quote",{JsonQuote,"String",{"String"}}}
};

inline Value libraryCall(const Operation& spec,const vector<Value>& args,Token t,bool checking){
    require(args.size()==spec.inputs.size(),t,"Jumlah argumen salah");
    for(size_t i=0;i<args.size();++i) require(args[i].type==spec.inputs[i],t);
    Value v(spec.result);
    if(checking) return v;
    if(spec.op==Now){
        v.n=chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
        return v;
    }
    auto& s=args[0].str;
    size_t l=0,r=s.size();
    switch(spec.op){
    case Upper: case LowerCase:
        for(char c:s) v.str+=corelib::changeCase(c,spec.op==Upper);
        break;
    case Trim:
        while(l<r&&corelib::space(s[l])) ++l;
        while(r>l&&corelib::space(s[r-1])) --r;
        v.str=s.substr(l,r-l);break;
    case CharAt:
        corelib::character(s.data(),s.size(),args[1].n,l,r);
        if(l==r) fail(t,"R303","Indeks di luar batas");
        v.str=s.substr(l,r-l);break;
    case Contains:v.n=s.find(args[1].str)!=string::npos;break;
    case Sign:v.n=(args[0].n>0)-(args[0].n<0);break;
    case JsonValid:v.n=corelib::Json{s.data(),s.size()}.valid();break;
    case JsonQuote:
        v.str.resize(6*s.size()+2);
        v.str.resize(corelib::quote(s.data(),s.size(),v.str.data()));break;
#ifdef _WIN32
    case Exists:v.n=s.find('\0')==string::npos&&_access(s.c_str(),0)==0;break;
    case CreateFile:{
        if(s.find('\0')!=string::npos) break;
        int fd=_open(s.c_str(),_O_CREAT|_O_EXCL|_O_WRONLY|_O_BINARY,0600);
#else
    case Exists:v.n=s.find('\0')==string::npos&&access(s.c_str(),F_OK)==0;break;
    case CreateFile:{
        if(s.find('\0')!=string::npos) break;
        int fd=open(s.c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);
#endif
        if(fd<0) break;
        auto& body=args[1].str;
        size_t pos=0;
        while(pos<body.size()){
#ifdef _WIN32
            auto k=_write(fd,body.data()+pos,(unsigned)min<size_t>(1<<20,body.size()-pos));
#else
            auto k=write(fd,body.data()+pos,body.size()-pos);
#endif
            if(k<0&&errno==EINTR) continue;
            if(k<=0) break;
            pos+=k;
        }
#ifdef _WIN32
        v.n=_close(fd)==0&&pos==body.size();break;
#else
        v.n=close(fd)==0&&pos==body.size();break;
#endif
    }
    }
    return v;
}
