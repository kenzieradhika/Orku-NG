#pragma once
#include "ir.hpp"

inline const char* opName(Op op){
#define ITEM(n) #n,
    static const char* names[]={ORKU_OPS(ITEM) "Label","Jump","IfZero","IfOk","Call","Ret"};
#undef ITEM
    return names[op];
}
inline void dumpIR(const Program& p,ostream& out){
    for(size_t i=0;i<p.size();++i){
        out<<"fn "<<i<<" "<<p[i].name<<" slots="<<p[i].slots<<"\n";
        for(auto& ins:p[i].code){
            auto& x=ins.x;
            out<<"  "<<opName(ins.op)<<" "<<x.dst<<" "<<x.a<<" "<<x.b
               <<" mode="<<x.mode<<" imm="<<x.imm<<" target="<<ins.target
               <<" @"<<x.line<<":"<<x.col<<"\n";
        }
    }
}

// Discard frame holes left by constant folding and reachability analysis.
// Parameters retain their ABI positions, including unused arguments. A Call
// references a contiguous span. Text and Collection use a as a size, not a slot.
inline void compactSlots(Function& fn){
    vector<int> index(fn.slots,-1);
    for(int i=0;i<fn.parameters;i++) index[i]=0;
    auto visit=[&](Ins& ins,auto slot){
        auto& x=ins.x;
        if(x.dst>=0) slot(x.dst);
        if(ins.op==Call){
            if(x.b) slot(x.a);
            else x.a=0;
            return;
        }
        if(ins.op!=Text&&ins.op!=Collection&&x.a>=0) slot(x.a);
        if(x.b>=0) slot(x.b);
    };
    for(auto& ins:fn.code){
        visit(ins,[&](int n){index.at(n)=0;});
        if(ins.op==Call)
            for(int i=1;i<ins.x.b;++i) index.at(ins.x.a+i)=0;
    }
    int count=0;
    for(auto& n:index) if(n>=0) n=count++;
    for(auto& ins:fn.code) visit(ins,[&](int& n){n=index.at(n);});
    fn.slots=count;
}

// Only literal temporaries are immutable. Never propagate through mutable
// bindings or evaluate a failing operation on an unselected path.
inline void optimize(Program& p){
    static const string symbols[]={"+","-","*","/","%","==","!=","<","<=",">",">="};
    for(auto& f:p){
        auto& code=f.code;
        map<int,Value> known;
        map<int,size_t> labels;
        for(size_t pc=0;pc<code.size();++pc){
            auto& ins=code[pc];auto& x=ins.x;
            if(ins.op==Label) labels[ins.target]=pc;
            if(ins.op==Binary&&x.mode<Span&&known.count(x.a)&&known.count(x.b)){
                try{
                    auto val=binary({symbols[x.mode]},known.at(x.a),known.at(x.b),false);
                    ins.op=Literal;x.a=x.b=-1;x.mode=kindOf(val.type);x.imm=(unsigned long)val.n;
                }catch(const Error&){ /* preserve runtime trap and its source location */ }
            }
            if(ins.op==Literal&&(x.mode==I64||x.mode==Bool))
                known.emplace(x.dst,Value(x.mode==Bool?"Bool":"Int",long(x.imm)));
            if(ins.op==IfZero&&known.count(x.a)){
                if(!known.at(x.a).n){ins.op=JumpTo;x.a=-1;}
                else {ins.op=Label;ins.target=0;}
            }
        }
        vector<bool> live(code.size());
        vector<size_t> work{0};
        while(!work.empty()){
            size_t i=work.back();work.pop_back();
            if(i==code.size()||live[i]) continue;
            live[i]=true;
            auto& ins=code[i];auto op=ins.op;
            if(op==JumpTo||op==IfZero||op==IfOk||op==Advance||op==BeginTry||op==Spawn)
                work.push_back(labels.at(ins.target));
            if(op!=JumpTo&&op!=Stop&&op!=Unhandled&&op!=Raise&&op!=TaskDone&&op!=Ret) work.push_back(i+1);
        }
        set<int> read;
        for(size_t i=0;i<code.size();i++) if(live[i]){
            auto& ins=code[i];
            if(ins.op!=Text&&ins.op!=Collection) read.insert(ins.x.a);
            read.insert(ins.x.b);
        }
        vector<Ins> kept;
        for(size_t i=0;i<code.size();i++){
            auto& ins=code[i];
            if(!live[i]||(ins.op==Literal&&!read.count(ins.x.dst))||(ins.op==Label&&!ins.target)) continue;
            kept.push_back(move(ins));
        }
        code=move(kept);
        compactSlots(f);
    }
}
