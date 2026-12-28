#pragma once
#include "engine.hpp"
#include <sstream>

// Lower checked AST nodes to C++ statements. Every expression gets a temporary
// so Orku's left-to-right evaluation never depends on C++ argument order.
struct Codegen {
    Engine& engine;
    ostream& out;
    string result;
    int serial=0;
    string fresh() { return "t"+to_string(++serial); }
    void line(string s) { out<<s<<'\n'; }
    string temp(string init) {
        string id=fresh();
        line("auto "+id+" = "+init+";");
        return id;
    }
    static string quote(const string& s) {
        // Fixed-width octal also preserves embedded NULs and UTF-8 bytes.
        string r="\"";
        for(unsigned char c:s){
            r+='\\';
            r+=char('0'+(c>>6));
            r+=char('0'+((c>>3)&7));
            r+=char('0'+(c&7));
        }
        return r+"\"";
    }
    static string pos(Token t) {
        return "Pos{"+to_string(t.line)+","+to_string(t.col)+"}";
    }
    static string literal(string s) {
        return "stringValue("+quote(s)+","+to_string(s.size())+")";
    }
    string interpolate(Token t) {
        string s=t.s, chunk;
        string v=temp(literal(""));
        auto flush=[&](){
            if(!chunk.empty()) line(v+".append("+literal(chunk)+","+pos(t)+");");
            chunk.clear();
        };
        // The checker has already validated escapes and each interpolation path.
        for(size_t i=1;i<s.size()-1;++i){
            char c=s[i];
            if(c=='\\'){
                c=s[++i];
                chunk+=c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':c;
            }else if((c=='{'||c=='}')&&s[i+1]==c){
                chunk+=c;
                ++i;
            }else if(c=='{'){
                flush();
                auto end=s.find('}',i);
                istringstream path(s.substr(i+1,end-i-1));
                string part;
                getline(path,part,'.');
                string ref="Place{v"+part+".p}";
                while(getline(path,part,'.')) ref+=".field("+quote(part)+")";
                line(v+".append("+ref+".read(),"+pos(t)+");");
                i=end;
            }else chunk+=c;
        }
        flush();
        return v;
    }
    string place(const Node& a,bool writing) {
        if(a.op=="id") return "Place{v"+a.t.s+".p}";
        string base=writing?place(a[0],true):"Place{"+expr(a[0])+".p}";
        if(a.op=="field") return temp(base+".field("+quote(a.t.s)+")");
        auto index=expr(a[1]);
        return temp(base+".index("+index+","+pos(a.t)+")");
    }
    string expr(const Node& a,string hint="\"\"") {
        auto op=a.op,s=a.t.s,p=pos(a.t);
        if(op=="id") return temp("v"+s);
        if(op=="lit"){
            if(s[0]=='"') return interpolate(a.t);
            if(digit(s[0])) return temp("number("+quote(s)+","+hint+",false,"+p+")");
            return temp("boolean("+s+")");
        }
        if(op=="ask") return temp("ask("+interpolate(a[0].t)+","+p+")");
        if(op=="field"||op=="index") return temp(place(a,false)+".read()");
        if(op=="unary"){
            auto& x=a[0];
            if(s=="-"&&x.op=="lit"&&digit(x.t.s[0])&&!x.t.s.ends_with('s'))
                return temp("number("+quote(x.t.s)+","+hint+",true,"+pos(x.t)+")");
            return temp("unary("+quote(s)+","+expr(x,hint)+","+p+")");
        }
        if(op=="binary"){
            if(priority.at(s)<=6) hint="\"\"";
            auto left=expr(a[0],hint);
            if(s=="and"||s=="or"){
                line("if ("+string(s=="or"?"!":"")+left+".truth()) {");
                auto right=expr(a[1]);
                line(left+"="+right+"; }");
                return left;
            }
            auto right=expr(a[1],left+".type()");
            if(a[0].op=="lit"&&digit(a[0].t.s[0])&&a[0].t.s.find('.')==string::npos)
                left=expr(a[0],right+".type()");
            return temp("binaryOp("+quote(s)+","+left+","+right+","+p+")");
        }
        if(op=="list"){
            auto list=temp("listValue("+hint+")");
            for(auto& item:a.kids){
                auto x=expr(item,list+".elementType()");
                line(list+".push("+x+");");
            }
            return list;
        }
        if(op=="new"){
            auto v=temp("recordValue("+quote(s)+")");
            for(auto& item:a.kids){
                for(auto& field:engine.records.at(s)->kids) if(field.t.s==item.t.s){
                    auto x=expr(item[0],quote(canonical(field.type)));
                    line(v+".put("+quote(field.t.s)+","+x+");");
                }
            }
            return v;
        }
        if(op=="call"){
            auto name=engine.callee(a[0]);
            auto f=engine.functions.count(name)?engine.functions.at(name):nullptr;
            vector<string> args;
            for(size_t i=1;i<a.kids.size();i++)
                args.push_back(expr(a[i],f?quote(canonical((*f)[i-1].type)):"\"\""));
            if(!f) return temp("builtinCall("+quote(name)+","+args.at(0)+","+
                               (args.size()==2?args[1]+",true":"V{},false")+","+p+")");
            string call="fn"+name+"(";
            for(size_t i=0;i<args.size();i++) call+=(i?",":"")+args[i];
            return temp(call+")");
        }
        throw runtime_error("Unsupported expression: "+op);
    }
    void stmt(const Node& a) {
        auto op=a.op,s=a.t.s,p=pos(a.t);
        if(op=="fn"||op=="type"||op=="use") return;
        if(op=="block"||op=="root"){
            for(auto& child:a.kids) stmt(child);
        }else if(op=="var"||op=="const"||op=="set"){
            bool assign=op=="set";
            auto dest=assign?temp(place(a[0],true)):"";
            auto& rhs=a[assign?1:0];
            auto x=expr(rhs,assign?dest+".type()":quote(canonical(a.type)));
            if(engine.fallible(rhs)){
                line("if ("+x+".failed()) {");
                if(a.kids.size()>(assign?2u:1u)) stmt(a.kids.back());
                else line("unhandled("+pos(rhs.t)+");");
                line("}");
            }
            line(assign?dest+".set("+x+");":"V v"+s+" = "+x+";");
        }else if(op=="out") line("output("+expr(a[0])+","+p+");");
        else if(op=="call") expr(a);
        else if(op=="give") line("return "+(a.kids.empty()?string("V{}"):expr(a[0],quote(result)))+";");
        else if(op=="stop") line("stop("+(a.kids.empty()?string("V{}"):expr(a[0]))+","+p+");");
        else if(op=="wait") line("waitFor("+expr(a[0])+");");
        else if(op=="when"){
            line("if ("+expr(a[0])+".truth()) {");
            stmt(a[1]);
            if(a.kids.size()==3){line("} else {");stmt(a[2]);}
            line("}");
        }else if(op=="check"){
            auto x=expr(a[0]);
            auto matched=temp("false");
            for(size_t i=1;i+1<a.kids.size();++i){
                auto& arm=a[i];
                line("if (!"+matched+") {");
                auto y=expr(arm[0],x+".type()");
                line("if (binaryOp("+quote(arm.t.s)+","+x+","+y+","+pos(arm.t)+").truth()) {");
                line(matched+"=true;");
                stmt(arm[1]);
                line("}}");
            }
            line("if (!"+matched+") {");stmt(a.kids.back());line("}");
        }else if(op=="break") line("break;");
        else if(op=="next") line("continue;");
        else if(op=="loop"){line("for (;;) {");stmt(a[0]);line("}");}
        else if(op=="each"||op=="times"){
            auto x=expr(a[0]);
            auto n=temp(x+".count("+p+")");
            auto i=fresh();
            line("for (Count "+i+"=0; "+i+"<"+n+"; ++"+i+") {");
            if(op=="each") line("V v"+s+"="+x+".item("+i+");");
            stmt(a.kids.back());line("}");
        }else throw runtime_error("Unsupported statement: "+op);
    }
    string signature(const Node& fn) {
        string sig="V fn"+fn.t.s+"(";
        for(size_t i=0;i+1<fn.kids.size();i++) sig+=(i?",V v":"V v")+fn[i].t.s;
        return sig+")";
    }
    void generate(const Node& root,const string& path) {
        for(auto& [name,f]:engine.functions) line(signature(*f)+";");
        for(auto& [name,f]:engine.functions){
            result=canonical(f->type);
            line(signature(*f)+" { Frame frame("+pos(f->t)+");");
            auto& body=f->kids.back();
            if(body.op=="block"){stmt(body);line("return V{};");}
            else line("return "+expr(body,quote(result))+";");
            line("}");
        }
        line("void entry() {");
        stmt(root);
        line("}");
        line("int main() { return launch(entry,"+quote(path)+"); }");
    }
};
