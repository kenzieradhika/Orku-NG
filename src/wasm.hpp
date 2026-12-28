#pragma once
#include "optimizer.hpp"

// WebAssembly 1.0 binary encoding. Function arguments, return values and
// scalar locals use i64. The dispatcher index is the only i32 local.
namespace wasm {
struct Bytes {
    string s;
    void byte(int b){s+=char(b);}
    void u(unsigned n){
        while(n>=128){byte((n&127)|128);n>>=7;}
        byte(n);
    }
    void number(int64_t n){
        for(;;){
            int b=n&127;n>>=7;
            if((n==0&&b<64)||(n==-1&&b>=64)){byte(b);return;}
            byte(b|128);
        }
    }
    void blob(const string& v){u(v.size());s+=v;}
    void section(int id,const Bytes& b){byte(id);blob(b.s);}
    void op(int b,int arg){byte(b);u(arg);}
    void get(int slot){op(0x20,slot);}
    void put(int slot){op(0x21,slot);}
    void constant(int64_t n){byte(0x42);number(n);}
    void call(int id){op(0x10,id);}
};
enum Host { LiteralText, Concat, Render, Output, Multiply, Fault, Quit, Size, Up, Down, At, Has, Strip, New, Append, Lookup, Replace, LengthOf, Default, Checked, Ask, Parse, File, Succeeded, Combine, Count };
struct Module {
    const Program& program;
    vector<Signature> signatures;
    vector<string> returns;
    const Lower& lower;
    vector<string> composites;
    string data;
    explicit Module(const Program& p,const Lower& lower):program(p),signatures(p.size()),returns(p.size(),"Unit"),lower(lower){
        for(auto& [sig,id]:lower.ids) if(id){
            signatures[id]=sig;
            returns[id]=lower.engine.signatures.at(sig);
        }
    }
    static constexpr int composite=256;
    int scalar(const string& ty){
        if(ty=="Unit") return Unit;
        if(ty=="String"||lower.engine.enums.count(ty)) return String;
        if(ty=="Range"||ty.find("Range]")!=string::npos) return -1;
        if(isList(ty)||optionalType(ty)||lower.engine.records.count(ty)){
            auto pos=find(composites.begin(),composites.end(),ty);
            if(pos!=composites.end()) return composite+int(pos-composites.begin());
            composites.push_back(ty);
            return composite+int(composites.size())-1;
        }
        return kindOf(ty);
    }
    int member(int kind,unsigned field){
        auto ty=composites.at(kind-composite);
        if(isList(ty)) return scalar(inner(ty));
        if(optionalType(ty)) return scalar(elementOf(ty));
        for(auto& f:lower.engine.records.at(ty)->kids){
            auto it=lower.fields.find(f.t.s);
            if(it!=lower.fields.end()&&unsigned(it->second)==field) return scalar(canonical(f.type));
        }
        return -1;
    }
    Bytes body(int id){
        auto& f=program.at(id);
        Bytes b;
        int pc=f.slots*3;
        // Range slots carry a second endpoint and an exhausted flag.
        auto end=[&](int n){return n+f.slots;};
        auto done=[&](int n){return n+2*f.slots;};
        vector<int> types(f.slots,-1);
        vector<const Args*> refs(f.slots,nullptr);
        for(int i=0;i<f.parameters;i++) types[i]=scalar(signatures[id].at(i+1));
        if(scalar(returns[id])<0||find(types.begin(),types.begin()+f.parameters,-1)!=types.begin()+f.parameters)
            fail({f.name},"E021","Tipe fungsi belum didukung di WebAssembly");
        b.u(2);b.u(pc-f.parameters);b.byte(0x7e);b.u(1);b.byte(0x7f);
        // Each label begins a block. A jump updates pc and branches to the
        // enclosing loop. Sequential blocks fall through without dispatch.
        map<int,int> labels;
        int blocks=1;
        for(auto& ins:f.code) if(ins.op==Label) labels[ins.target]=blocks++;
        if(blocks>1024) fail({f.name},"E021","Terlalu banyak blok WebAssembly");
        b.op(0x03,0x40);
        for(int i=0;i<blocks;i++) b.op(0x02,0x40);
        b.get(pc);b.op(0x0e,blocks);
        for(int i=0;i<blocks;i++) b.u(i);
        b.u(0);b.byte(0x0b);
        int depth=blocks-1;
        for(auto& ins:f.code){
            auto x=ins.x;
            int a=x.a,r=x.b,d=x.dst,m=x.mode;
            auto reject=[&](){
                fail({opName(ins.op),x.line,x.col},"E021",string(opName(ins.op))+" belum didukung di WebAssembly");
            };
            auto branch=[&](bool condition){
                if(condition) b.op(0x04,0x40);
                b.byte(0x41);b.number(labels.at(ins.target));b.put(pc);
                b.op(0x0c,depth+int(condition));
                if(condition) b.byte(0x0b);
            };
            auto errorIf=[&](int code){
                b.op(0x04,0x40);b.constant(code);b.call(Fault);b.byte(0x00);b.byte(0x0b);
            };
            auto save=[&](int kind){
                if(kind<0) reject();
                types.at(d)=kind;b.put(d);
            };
            auto index=[&](const Args& path){
                if(path.b>=0) b.get(path.b);
                else b.constant(path.imm);
            };
            auto copy=[&](int to){
                types.at(to)=types.at(a);b.get(a);b.put(to);
                if(types[a]==Range){b.get(end(a));b.put(end(to));}
            };
            switch(ins.op){
            case Label:b.byte(0x0b);--depth;break;
            case JumpTo:branch(false);break;
            case IfZero:b.get(a);b.byte(0x50);branch(true);break;
            case Literal:
                b.constant(int64_t(x.imm));save(m);break;
            case Text:
                b.constant(data.size());b.constant(ins.text.size());b.call(LiteralText);
                data+=ins.text;save(String);break;
            case Collection:
                b.constant(m);b.call(New);save(scalar(ins.text));break;
            case Put:
                b.get(d);b.constant(x.imm);b.get(a);b.call(Append);b.put(d);break;
            case Address:case Get:
                if(ins.op==Address){
                    refs.at(d)=&ins.x;
                    if(!m){copy(d);break;}
                }
                b.get(a);index(x);b.call(Lookup);save(member(types.at(a),x.imm));break;
            case Store:{
                // Rebuild only the modified path. Other copies keep the old handles.
                auto path=refs.at(d);
                if(!path->mode){copy(path->a);break;}
                b.get(a);b.put(d);
                while(path->mode){
                    b.get(path->a);index(*path);b.get(d);b.call(Replace);b.put(d);
                    path=refs.at(path->a);
                }
                b.get(d);b.put(path->a);
                break;
            }
            case Copy:copy(d);break;
            case Call:
                for(int i=0;i<r;i++) b.get(a+i);
                b.call(Count+ins.target);save(scalar(returns.at(ins.target)));break;
            case Ret:
                if(a<0) b.constant(0);else b.get(a);
                b.byte(0x0f);break;
            case Stop:
                if(a<0) b.constant(0);else b.get(a);
                b.call(Quit);b.byte(0x00);break;
            case Format:case Print:
                if(types.at(a)>=composite||types[a]==Range||types[a]==Unit) reject();
                b.get(a);b.constant(types[a]);b.call(ins.op==Format?Render:Output);
                if(ins.op==Format) save(String);else b.byte(0x1a);
                break;
            case Read:b.get(a);b.call(Ask);save(String);break;
            case IfOk:b.call(Succeeded);b.byte(0xa7);branch(true);break;
            case Unhandled:b.constant(306);b.call(Fault);b.byte(0x00);break;
            case Builtin:
                if(m==ParseInt||m==ReadFile){
                    // The next IR instruction checks the status before any other call.
                    b.get(a);b.call(m==ParseInt?Parse:File);save(m==ParseInt?I64:String);
                }else if(m==Present||(m==Length&&types.at(a)>=composite)){
                    b.get(a);b.call(LengthOf);save(m==Present?Bool:I64);
                }else if(m==ValueOr){
                    b.get(a);b.get(r);b.call(Default);save(types.at(r));
                }else if(m==Min||m==Max){
                    b.get(a);b.get(r);b.get(a);b.get(r);b.byte(m==Min?0x53:0x55);
                    b.byte(0x1b);save(I64);
                }else if(m==Abs){
                    b.get(a);b.constant(INT64_MIN);b.byte(0x51);errorIf(302);
                    b.constant(0);b.get(a);b.byte(0x7d);b.get(a);
                    b.get(a);b.constant(0);b.byte(0x53);b.byte(0x1b);save(I64);
                }else if(m==Sign){
                    b.get(a);b.constant(0);b.byte(0x55);b.byte(0xad);
                    b.get(a);b.constant(0);b.byte(0x53);b.byte(0xad);b.byte(0x7d);save(I64);
                }else{
                    static const map<int,int> textOps={{Length,Size},{Upper,Up},{LowerCase,Down},
                        {Trim,Strip},{CharAt,At},{Contains,Has}};
                    if(!textOps.count(m)||types.at(a)!=String) reject();
                    b.get(a);
                    if(r>=0) b.get(r);
                    b.call(textOps.at(m));save(m==Length?I64:m==Contains?Bool:String);
                }
                break;
            case Neg:
                if(types.at(a)==Float){
                    b.get(a);b.byte(0xbf);b.byte(0x9a);b.byte(0xbd);save(Float);
                }else if(types[a]>=I8&&types[a]!=I64){
                    b.constant(0);b.get(a);b.constant(Sub);b.constant(types[a]);b.call(Checked);save(types[a]);
                }else if(types.at(a)==Bool){b.get(a);b.byte(0x50);b.byte(0xad);save(Bool);}
                else{
                    b.get(a);b.constant(INT64_MIN);b.byte(0x51);errorIf(302);
                    b.constant(0);b.get(a);b.byte(0x7d);save(I64);
                }
                break;
            case Binary:{
                if(m==Span){b.get(a);save(Range);b.get(r);b.put(end(d));break;}
                if(types.at(a)==Float){
                    auto real=[&](int slot){b.get(slot);b.byte(0xbf);};
                    if(m==Div){
                        real(r);b.constant(0);b.byte(0xbf);b.byte(0x61);errorIf(301);
                    }
                    real(a);real(r);
                    if(m>=Equal){
                        static const int compare[]={0x61,0x62,0x63,0x65,0x64,0x66};
                        b.byte(compare[m-Equal]);b.byte(0xad);save(Bool);
                    }else{
                        b.byte(0xa0+m);b.byte(0xbd);save(Float);
                        // Exponent 0x7ff denotes infinity or NaN.
                        b.get(d);b.constant(0x7ff0000000000000L);b.byte(0x83);
                        b.constant(0x7ff0000000000000L);b.byte(0x51);errorIf(302);
                    }
                    break;
                }
                if(types[a]>=composite&&m==Add){
                    b.get(a);b.get(r);b.call(Combine);save(types[a]);break;
                }
                if(types[a]>=I8&&types[a]!=I64){
                    b.get(a);b.get(r);b.constant(m);b.constant(types[a]);b.call(Checked);
                    save(m>=Equal?int(Bool):types[a]);break;
                }
                if(m==Div||m==Rem){
                    b.get(r);b.byte(0x50);errorIf(301);
                    if(m==Div){
                        b.get(a);b.constant(INT64_MIN);b.byte(0x51);
                        b.get(r);b.constant(-1);b.byte(0x51);b.byte(0x71);errorIf(302);
                    }
                }
                b.get(a);b.get(r);
                if(m>=Equal){
                    static const int compare[]={0x51,0x52,0x53,0x57,0x55,0x59};
                    b.byte(compare[m-Equal]);b.byte(0xad);save(Bool);
                }else if(types.at(a)==String){b.call(Concat);save(String);}
                else{
                    if(m==Mul) b.call(Multiply);
                    else b.byte(m==Add?0x7c:m==Sub?0x7d:m==Div?0x7f:0x81);
                    save(I64);
                    if(m==Add||m==Sub){
                        // Signed overflow iff the sign bit of both XORs is set.
                        b.get(a);b.get(d);b.byte(0x85);
                        b.get(r);b.get(m==Add?d:a);b.byte(0x85);b.byte(0x83);
                        b.constant(0);b.byte(0x53);errorIf(302);
                    }
                }
                break;
            }
            case Iter:
                if(types.at(a)>=composite){
                    b.constant(0);save(I64);
                }else if(types.at(a)==Range){
                    b.get(a);save(I64);b.get(a);b.get(end(a));b.byte(0x55);b.byte(0xad);b.put(done(d));
                }else{
                    b.get(a);b.constant(0);b.byte(0x53);errorIf(304);
                    b.constant(0);save(I64);
                }
                break;
            case Advance:
                if(types.at(a)>=composite){
                    b.get(r);b.get(a);b.call(LengthOf);b.byte(0x59);branch(true);
                    b.get(a);b.get(r);b.call(Lookup);save(member(types[a],0));
                }else if(types.at(a)==Range){
                    b.get(done(r));b.byte(0xa7);branch(true);
                    b.get(r);save(I64);
                    b.get(r);b.get(end(a));b.byte(0x51);b.byte(0xad);b.put(done(r));
                }else{b.get(r);b.get(a);b.byte(0x59);branch(true);}
                b.get(r);b.constant(1);b.byte(0x7c);b.put(r);break;
            default:reject();
            }
        }
        b.byte(0x0b);b.byte(0x00);b.byte(0x0b);
        return b;
    }
    void generate(ostream& out){
        Bytes mod,types,imports,functions,memory,exports,code,segments;
        mod.s=string("\0asm\1\0\0\0",8);
        const pair<string,int> host[]={{"text",2},{"concat",2},{"format",2},{"out",2},{"mul",2},{"fault",1},{"stop",1},
            {"length",1},{"upper",1},{"lower",1},{"at",2},{"contains",2},{"trim",1},
            {"new",1},{"put",3},{"lookup",2},{"replace",3},{"lengthOf",1},{"fallback",2},{"checked",4},
            {"ask",1},{"parse",1},{"file",1},{"ok",0},{"combine",2}};
        auto signature=[&](int n){
            types.op(0x60,n);types.s.append(n,char(0x7e));types.op(1,0x7e);
        };
        types.u(Count+program.size());imports.u(Count);
        for(int i=0;i<Count;i++){
            signature(host[i].second);imports.blob("orku");imports.blob(host[i].first);imports.op(0,i);
        }
        functions.u(program.size());code.u(program.size());
        for(size_t i=0;i<program.size();i++){
            signature(program[i].parameters);functions.u(Count+i);code.blob(body(i).s);
        }
        memory.u(1);memory.byte(0);memory.u((data.size()+65535)/65536);
        exports.u(2);exports.blob("run");exports.op(0,Count);exports.blob("memory");exports.op(2,0);
        segments.u(1);segments.byte(0);segments.op(0x41,0);segments.byte(0x0b);segments.blob(data);
        mod.section(1,types);mod.section(2,imports);mod.section(3,functions);mod.section(5,memory);
        mod.section(7,exports);mod.section(10,code);mod.section(11,segments);
        Bytes marker;marker.blob("Orku-NG wasm v1");mod.section(0,marker);
        out<<mod.s;
    }
};
}
