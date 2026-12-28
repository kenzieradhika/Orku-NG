#pragma once
#include "engine.hpp"
#include "native_api.hpp"
#include <bit>
#include <sstream>

using Signature=vector<string>;
struct Ins {
    Op op;
    Args x;
    int target;
    string text;
};
struct Function {
    int slots=0;
    vector<Ins> code;
    string name;
};
using Program=vector<Function>;
inline int kindOf(const string& s){
    static const map<string,int> kinds={{"Int",I64},{"i8",I8},{"i16",I16},{"i32",I32},
        {"u8",U8},{"u16",U16},{"u32",U32},{"u64",U64},{"Duration",Duration},
        {"Bool",Bool},{"Float",Float}};
    return kinds.at(s);
}
inline int mathOp(string op){
    static const map<string,int> ops={{"+",Add},{"-",Sub},{"*",Mul},{"/",Div},{"%",Rem},
        {"==",Equal},{"!=",NotEqual},{"<",Less},{"<=",LessEq},{">",Greater},{">=",GreaterEq},{"..",Span}};
    return ops.at(op);
}

// Each specialization gets a frame. Slot numbers are local to that function.
// Labels denote basic-block boundaries, including short circuit joins.
struct Lower {
    Engine& engine;
    map<Signature,int> ids;
    map<string,int> fields,locals;
    vector<pair<int,int>> loops;
    // Each variable name maps to a stable slot until the enclosing scope exits.
    Signature key;
    Function fn;
    int labels=0;

    explicit Lower(Engine& e):engine(e){
        ids[{}]=0;
        for(auto& [sig,_]:e.signatures) ids.emplace(sig,ids.size());
    }
    int field(string name){return fields.emplace(name,fields.size()+1).first->second;}
    int slot(){return fn.slots++;}
    int label(){return ++labels;}
    int emit(Op op,Token t={},int dst=-1,int a=-1,int b=-1,int mode=0,
             unsigned long imm=0,int target=0,string text={}){
        fn.code.push_back({op,{dst,a,b,mode,imm,nullptr,nullptr,t.line,t.col,-1},target,move(text)});
        return dst;
    }
    void jump(Op op,int target,int value=-1){emit(op,{},-1,value,-1,0,0,target);}
    void mark(int id){jump(Label,id);}
    string type(const Node& a){return engine.inferred.at(key).at(&a);}
    int literal(Token t,string ty,bool neg=false){
        auto v=numeric(t,ty,neg);
        auto bits=v.type=="Float"?bit_cast<unsigned long>(v.real):(unsigned long)v.n;
        return emit(Literal,t,slot(),-1,-1,kindOf(v.type),bits);
    }
    int stringLit(Token t){
        string s=t.s,chunk;
        int value=-1;
        auto append=[&](int part){
            value=value<0?part:emit(Binary,t,slot(),value,part,Add);
        };
        auto flush=[&](){
            if(!chunk.empty()) append(emit(Text,t,slot(),chunk.size(),-1,0,0,0,chunk));
            chunk.clear();
        };
        for(size_t i=1;i<s.size()-1;++i){
            char c=s[i];
            if(c=='\\'){
                c=s[++i];chunk+=c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':c;
            }else if((c=='{'||c=='}')&&s[i+1]==c){chunk+=c;++i;}
            else if(c=='{'){
                flush();
                auto end=s.find('}',i);
                istringstream path(s.substr(i+1,end-i-1));
                string part;getline(path,part,'.');
                int ref=locals.at(part);
                while(getline(path,part,'.')) ref=emit(Get,t,slot(),ref,-1,0,field(part));
                append(emit(Format,t,slot(),ref));i=end;
            }else chunk+=c;
        }
        flush();
        return value<0?emit(Text,t,slot(),0):value;
    }
    int access(const Node& a,bool write){
        if(a.op=="id") return emit(Address,a.t,slot(),locals.at(a.t.s));
        int base=write?access(a[0],true):expr(a[0]);
        int index=a.op=="index"?expr(a[1]):-1;
        return emit(write?Address:Get,a.t,slot(),base,index,1,index<0?field(a.t.s):0);
    }
    int expr(const Node& a){
        auto t=a.t;auto s=t.s,op=a.op;
        if(op=="lit"){
            if(s[0]=='"') return stringLit(t);
            if(digit(s[0])) return literal(t,type(a));
            return emit(Literal,t,slot(),-1,-1,Bool,s=="true");
        }
        if(op=="id") return locals.at(s);
        if(op=="ask") return emit(Read,t,slot(),stringLit(a[0].t));
        if(op=="field"||op=="index") return access(a,false);
        if(op=="unary"){
            if(s=="-"&&a[0].op=="lit"&&digit(a[0].t.s[0])) return literal(a[0].t,type(a),true);
            return emit(Neg,t,slot(),expr(a[0]));
        }
        if(op=="binary"){
            int l=expr(a[0]);
            if(s=="and"||s=="or"){
                int val=emit(Copy,t,slot(),l),end=label();
                jump(IfZero,end,s=="and"?val:emit(Neg,t,slot(),val));
                emit(Copy,t,val,expr(a[1]));mark(end);
                return val;
            }
            int r=expr(a[1]);
            if(a[0].op=="lit"&&type(a[0])=="Int"&&integers.count(type(a[1]))&&type(a[1])!="Int")
                l=literal(a[0].t,type(a[1]));
            return emit(Binary,t,slot(),l,r,mathOp(s));
        }
        if(op=="list"||op=="new"){
            int v=emit(Collection,t,slot(),a.kids.size(),-1,op=="list"?List:Record);
            for(auto& x:a.kids){
                int item=expr(op=="list"?x:x[0]);
                emit(Put,t,v,item,-1,0,op=="list"?0:field(x.t.s));
            }
            return v;
        }
        if(op=="call"){
            string name=engine.callee(a[0]);
            Signature sig{name};
            vector<int> args;
            for(size_t i=1;i<a.kids.size();++i){
                args.push_back(expr(a[i]));sig.push_back(type(a[i]));
            }
            if(engine.functions.count(name)){
                int first=fn.slots;
                for(int arg:args) emit(Copy,t,slot(),arg);
                return emit(Call,t,slot(),first,args.size(),0,0,ids.at(sig));
            }
            static const map<string,int> lib={{"len",Length},{"int",ParseInt},{"str",ToString},
                {"file.read",ReadFile},{"file.write",FileWrite},{"file.append",FileAppend},
                {"file.exists",FileExists},{"math.abs",Abs},{"math.min",Min},{"math.max",Max},
                {"math.gcd",Gcd},{"math.lcm",Lcm},{"math.sign",Sign},{"time.now",TimeNow},
                {"time.monotonic",TimeMonotonic},{"text.trim",TextTrim},{"text.upper",TextUpper},
                {"text.lower",TextLower},{"text.contains",TextContains},{"text.starts",TextStarts},
                {"text.ends",TextEnds},{"text.split",TextSplit},{"text.join",TextJoin},
                {"text.replace",TextReplace},{"list.reverse",ListReverse},
                {"list.append",ListAppend},{"list.slice",ListSlice},
                {"list.sortInt",ListSortInt},{"list.sortString",ListSortString},
                {"list.contains",ListContains},{"path.join",PathJoin},
                {"path.dirname",PathDirname},{"path.basename",PathBasename},
                {"path.ext",PathExt},{"path.isAbs",PathIsAbs},{"os.env",OsEnv},
                {"os.cwd",OsCwd},{"hex.encode",HexEncode},{"hex.decode",HexDecode},
                {"file.remove",FileRemove},{"base64.encode",Base64Encode},
                {"base64.decode",Base64Decode},{"url.encode",UrlEncode},
                {"url.decode",UrlDecode},{"text.indexOf",TextIndexOf},
                {"text.count",TextCount},{"text.chars",TextChars},
                {"list.concat",ListConcat},{"list.sum",ListSum},
                {"list.flatten",ListFlatten},{"list.unique",ListUnique},
                {"list.indexOf",ListIndexOf},{"math.powInt",MathPowInt},
                {"math.isqrt",MathIsqrt},{"text.repeat",TextRepeat},
                {"file.isDir",FileIsDir},{"file.size",FileSize},
                {"file.rename",FileRename},{"text.slice",TextSlice},
                {"text.lines",TextLines},{"file.mkdir",FileMkdir},
                {"file.removeDir",FileRemoveDir},{"file.listDir",FileListDir},
                {"json.parse",JsonParse},{"json.stringify",JsonStringify},
                {"json.kind",JsonKind},{"json.get",JsonGet},{"json.at",JsonAt},
                {"json.len",JsonLen},{"json.has",JsonHas},
                {"json.asString",JsonAsString},{"json.asInt",JsonAsInt},
                {"json.asFloat",JsonAsFloat},{"json.asBool",JsonAsBool},
                {"file.copy",FileCopy},{"file.lines",FileLines},
                {"text.padStart",TextPadStart},{"text.padEnd",TextPadEnd},
                {"text.words",TextWords},
                {"math.floor",MathFloor},{"math.ceil",MathCeil},{"math.round",MathRound},
                {"math.trunc",MathTrunc},{"math.sqrt",MathSqrt},{"math.clamp",MathClamp},
                {"math.pow",MathPow},{"time.nowSeconds",TimeNowSeconds},
                {"time.sleep",TimeSleep},{"time.iso",TimeIso},{"time.parseIso",TimeParseIso},
                {"text.trimStart",TextTrimStart},{"text.trimEnd",TextTrimEnd},
                {"text.replaceFirst",TextReplaceFirst},{"text.replaceAll",TextReplaceAll},
                {"text.normalize",TextNormalize},{"text.compare",TextCompare},
                {"text.equalsIgnoreCase",TextEqualsIgnoreCase},{"text.splitLines",TextSplitLines},
                {"list.min",ListMin},{"list.max",ListMax},{"list.insert",ListInsert},
                {"list.removeAt",ListRemoveAt},{"list.chunk",ListChunk},
                {"list.sortFloat",ListSortFloat},{"list.sortIntDesc",ListSortIntDesc},
                {"list.sortStringDesc",ListSortStringDesc},{"list.sortFloatDesc",ListSortFloatDesc},
                {"list.binarySearch",ListBinarySearch},{"os.args",OsArgs},
                {"os.setEnv",OsSetEnv},{"os.unsetEnv",OsUnsetEnv},{"os.chdir",OsChdir},
                {"random.seed",RandomSeed},{"random.bool",RandomBool},
                {"random.int",RandomInt},{"random.float",RandomFloat},
                {"file.walk",FileWalk},{"file.glob",FileGlob}};
            int id=emit(Builtin,t,slot(),args.empty()?-1:args[0],
                        args.size()>1?args[1]:-1,lib.at(name));
            if(args.size()>2) fn.code.back().x.c=args[2];
            return id;
        }
        throw runtime_error("IR expression "+op);
    }
    void scoped(const Node& a){
        auto before=locals;stmt(a);locals=move(before);
    }
    void stmt(const Node& a){
        auto t=a.t;auto op=a.op;
        if(op=="fn"||op=="type"||op=="use") return;
        if(op=="block"||op=="root"){
            for(auto& x:a.kids) stmt(x);
        }else if(op=="compound"){
            int addr=access(a[0],true);
            int old=emit(Load,t,slot(),addr);
            auto& rhs=a[1];
            int x=expr(rhs);
            if(engine.fallible(rhs)){
                int ok=label();jump(IfOk,ok,x);
                if(a.kids.size()>2) scoped(a.kids[2]);
                else emit(Unhandled,rhs.t);
                mark(ok);
            }
            int val=emit(Binary,t,slot(),old,x,mathOp(t.s));
            emit(Store,t,addr,val);
        }else if(op=="var"||op=="const"||op=="set"){
            bool set=op=="set";
            int dest=set?access(a[0],true):slot();
            auto& rhs=a[set?1:0];
            int x=expr(rhs);
            if(engine.fallible(rhs)){
                int ok=label();jump(IfOk,ok,x);
                if(a.kids.size()>(set?2u:1u)) scoped(a.kids.back());
                else emit(Unhandled,rhs.t);
                mark(ok);
            }
            emit(set?Store:Copy,t,dest,x);
            if(!set) locals[t.s]=dest;
        }else if(op=="call") expr(a);
        else if(op=="give"||op=="stop"||op=="wait"||op=="out"){
            int v=a.kids.empty()?-1:expr(a[0]);
            emit(op=="give"?Ret:op=="stop"?Stop:op=="wait"?Wait:Print,t,-1,v);
        }else if(op=="when"){
            int no=label(),end=label();
            jump(IfZero,no,expr(a[0]));scoped(a[1]);jump(JumpTo,end);
            mark(no);if(a.kids.size()==3) scoped(a[2]);mark(end);
        }else if(op=="check"){
            int x=expr(a[0]),end=label();
            for(size_t i=1;i+1<a.kids.size();++i){
                auto& arm=a[i];
                int next=label(),pattern=expr(arm[0]);
                jump(IfZero,next,emit(Binary,arm.t,slot(),x,pattern,mathOp(arm.t.s)));
                scoped(arm[1]);jump(JumpTo,end);mark(next);
            }
            scoped(a.kids.back());mark(end);
        }else if(op=="break"||op=="next"){
            jump(JumpTo,op=="break"?loops.back().second:loops.back().first);
        }else if(op=="loop"||op=="each"||op=="times"){
            int begin=label(),end=label();
            auto before=locals;
            if(op!="loop"){
                int snapshot=emit(Copy,t,slot(),expr(a[0]));
                int iter=emit(Iter,t,slot(),snapshot);
                int item=op=="each"?slot():-1;
                if(item>=0) locals[t.s]=item;
                mark(begin);emit(Advance,t,item,snapshot,iter,0,0,end);
            }else mark(begin);
            loops.emplace_back(begin,end);
            stmt(a.kids.back());
            loops.pop_back();jump(JumpTo,begin);mark(end);locals=move(before);
        }else throw runtime_error("IR statement "+op);
    }
    Program lower(const Node& root){
        Program p(ids.size());
        for(auto& [sig,id]:ids){
            key=sig;fn={};locals.clear();
            fn.name=id?sig[0]:"<entry>";
            if(!id) stmt(root);
            else{
                auto& f=*engine.functions.at(sig[0]);
                for(size_t i=0;i+1<f.kids.size();++i) locals[f[i].t.s]=slot();
                auto& body=f.kids.back();
                if(body.op=="block") stmt(body);
                else emit(Ret,body.t,-1,expr(body));
            }
            emit(Ret);p[id]=move(fn);
        }
        return p;
    }
};
