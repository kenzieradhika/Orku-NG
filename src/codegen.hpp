#pragma once
#include "optimizer.hpp"
#include <elf.h>
#include <cstring>
#include <climits>
#include <cstddef>
#if !defined(__linux__) || !defined(__x86_64__)
#error Orku native currently requires Linux x86-64
#endif

extern "C" const char _binary_build_runtime_bin_start[], _binary_build_runtime_bin_end[];

// Linux x86-64. r12 holds the current activation. Runtime primitives use
// SysV (rdi = slots, rsi = immutable operands). All calls/branches are rel32.
struct X64 {
    static constexpr unsigned long base=0x400000, runtime=4096;
    vector<unsigned char> image;
    map<pair<int,int>,size_t> labels;
    struct Fix {size_t offset; int fn,label;};
    vector<Fix> fixes;
    vector<pair<size_t,Ins>> constants;
    int fn=0;
    void bytes(initializer_list<unsigned char> b){image.insert(image.end(),b);}
    template<class T> void append(T v){
        auto p=reinterpret_cast<const unsigned char*>(&v);
        image.insert(image.end(),p,p+sizeof(T));
    }
    void patch(size_t at,size_t target){
        long delta=long(target)-long(at+4);
        if(delta<INT_MIN||delta>INT_MAX) throw runtime_error("rel32 overflow");
        int value=int(delta);memcpy(image.data()+at,&value,4);
    }
    void branch(int function,int label){
        fixes.push_back({image.size(),function,label});append(0);
    }
    void primitive(Op op,const Ins& ins){
        bytes({0x4c,0x89,0xe7,0x48,0x8d,0x35}); // mov rdi,r12 ; lea rsi,[rip+disp]
        constants.emplace_back(image.size(),ins);append(0);
        bytes({0xe8});append(0);patch(image.size()-4,runtime+5*op);
    }
    void instruction(Ins ins,const Program& p){
        Op op=ins.op;
        if(op==Label){labels[{fn,ins.target}]=image.size();return;}
        if(op==JumpTo){bytes({0xe9});branch(fn,ins.target);return;}
        if(op==IfZero||op==IfOk){
            if(op==IfZero) bytes({0x49,0x83,0xbc,0x24}); // cmp qword [r12+disp],0
            else bytes({0x41,0x83,0xbc,0x24}); // cmp dword failed,0
            append(int(ins.x.a*sizeof(Cell)+(op==IfOk?offsetof(Cell,failed):0)));
            bytes({0,0x0f,0x84});branch(fn,ins.target);return;
        }
        if(op==Call){
            ins.x.imm=p.at(ins.target).slots;
            primitive(Enter,ins);
            bytes({0x49,0x89,0xc4,0xe8});branch(ins.target,0);
        }else if(op==Ret){
            primitive(Leave,ins);
            bytes({0x49,0x89,0xc4,0x48,0x83,0xc4,8,0xc3});
        }else{
            primitive(op,ins);
            if(op==Advance){bytes({0x48,0x85,0xc0,0x0f,0x84});branch(fn,ins.target);}
        }
    }
    void generate(const Program& p,const string& path,const string& source,ostream& out){
        image.resize(runtime);
        image.insert(image.end(),_binary_build_runtime_bin_start,_binary_build_runtime_bin_end);
        size_t entry=image.size();
        bytes({0x48,0x89,0xe7,0xe8}); // mov rdi,rsp ; save process argc/argv
        append(0);patch(image.size()-4,runtime+5*InitArgs);
        bytes({0x45,0x31,0xe4}); // xor r12d,r12d
        Ins start{Enter,{-1,0,0,0,(unsigned long)p.at(0).slots,nullptr,nullptr,1,1,-1},0,{}};
        primitive(Enter,start);
        bytes({0x49,0x89,0xc4});
        for(fn=0;fn<int(p.size());++fn){
            labels[{fn,0}]=image.size();
            if(fn) bytes({0x48,0x83,0xec,8}); // align stack after call
            for(auto& ins:p[fn].code) instruction(ins,p);
        }
        for(auto fix:fixes) patch(fix.offset,labels.at({fix.fn,fix.label}));
        size_t ro=(image.size()+4095)&~size_t(4095);
        image.resize(ro);
        image.insert(image.end(),path.begin(),path.end());bytes({0});
        size_t sourceAt=image.size();
        image.insert(image.end(),source.begin(),source.end());bytes({0});
        for(auto& [at,ins]:constants){
            Args x=ins.x;
            x.path=reinterpret_cast<const char*>(base+ro);
            x.source=reinterpret_cast<const char*>(base+sourceAt);
            if(ins.op==Text){
                x.imm=base+image.size();
                image.insert(image.end(),ins.text.begin(),ins.text.end());
            }
            while(image.size()%8) bytes({0});
            patch(at,image.size());append(x);
        }
        Elf64_Ehdr e{};
        memcpy(e.e_ident,ELFMAG,SELFMAG);
        e.e_ident[EI_CLASS]=ELFCLASS64;e.e_ident[EI_DATA]=ELFDATA2LSB;
        e.e_ident[EI_VERSION]=EV_CURRENT;e.e_type=ET_EXEC;e.e_machine=EM_X86_64;
        e.e_version=EV_CURRENT;e.e_entry=base+entry;e.e_phoff=sizeof e;
        if(base+image.size()>0x800000) throw runtime_error("image terlalu besar");
        e.e_ehsize=sizeof e;e.e_phentsize=sizeof(Elf64_Phdr);e.e_phnum=4;
        Elf64_Phdr headers[]={
            {PT_LOAD,PF_R|PF_X,0,base,base,ro,ro,4096},
            {PT_LOAD,PF_R,ro,base+ro,base+ro,image.size()-ro,image.size()-ro,4096},
            {PT_LOAD,PF_R|PF_W,0,0x800000,0x800000,0,4096,4096},
            {PT_GNU_STACK,PF_R|PF_W,0,0,0,0,0,16}
        };
        memcpy(image.data(),&e,sizeof e);
        memcpy(image.data()+sizeof e,headers,sizeof headers);
        out.write((const char*)image.data(),image.size());
    }
};
