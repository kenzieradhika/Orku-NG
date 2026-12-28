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
                    if(val.type=="String"){
                        ins.op=Text;x.a=val.str.size();x.b=-1;x.mode=0;x.imm=0;
                        ins.text=move(val.str);
                    }else if(val.type=="Float"){
                        ins.op=Literal;x.a=x.b=-1;x.mode=Float;x.imm=bit_cast<unsigned long>(val.real);
                    }else{
                        ins.op=Literal;x.a=x.b=-1;x.mode=kindOf(val.type);x.imm=(unsigned long)val.n;
                    }
                }catch(const Error&){ /* preserve runtime trap and its source location */ }
            }
            if(ins.op==Neg&&known.count(x.a)){
                try{
                    auto a=known.at(x.a);Value val;
                    if(a.type=="Bool") val=Value("Bool",!a.n);
                    else if(a.type=="Float"){
                        double d=-a.real;
                        if(!isfinite(d)) throw Error{{},"R302","Float tidak finit"};
                        val=Value("Float");val.real=d;
                    }else if(a.type=="Int") val=checked({},a.type,-a.n);
                    else goto noNeg;
                    ins.op=Literal;x.a=-1;x.mode=kindOf(val.type);
                    x.imm=val.type=="Float"?bit_cast<unsigned long>(val.real):(unsigned long)val.n;
                }catch(const Error&){ /* preserve runtime trap and its source location */ }
            }
            noNeg:
            if(ins.op==Literal&&(x.mode==I64||x.mode==Bool||x.mode==Float)){
                Value v(x.mode==Float?"Float":x.mode==Bool?"Bool":"Int");
                if(x.mode==Float) v.real=bit_cast<double>(x.imm);
                else v.n=(Wide)long(x.imm);
                known.emplace(x.dst,move(v));
            }
            if(ins.op==Text) known.emplace(x.dst,Value("String",0,ins.text));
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
            if(op==JumpTo||op==IfZero||op==IfOk||op==Advance)
                work.push_back(labels.at(ins.target));
            if(op!=JumpTo&&op!=Stop&&op!=Unhandled&&op!=Ret) work.push_back(i+1);
        }
        set<int> read;
        for(size_t i=0;i<code.size();i++) if(live[i]){
            auto& ins=code[i];
            if(ins.op!=Text&&ins.op!=Collection) read.insert(ins.x.a);
            read.insert(ins.x.b);
            if(ins.op==Builtin&&ins.x.c>=0) read.insert(ins.x.c);
        }
        vector<Ins> kept;
        for(size_t i=0;i<code.size();i++){
            auto& ins=code[i];
            if(!live[i]||((ins.op==Literal||ins.op==Text)&&!read.count(ins.x.dst))||
               (ins.op==Label&&!ins.target)) continue;
            kept.push_back(move(ins));
        }
        code=move(kept);
    }
}
