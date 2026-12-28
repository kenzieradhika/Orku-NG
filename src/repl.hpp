#pragma once
#include "engine.hpp"
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

string inspectValue(const Value& v,Token at,bool nested=false){
    if(v.variant) return v.str;
    if(optionalType(v.type)) return v.items.empty()?"none()":"some("+inspectValue(v.items.front(),at,true)+")";
    if(v.type=="Range") return display(v.items.at(0),at)+".."+display(v.items.at(1),at);
    if(isList(v.type)){
        string result="[";
        for(auto& item:v.items){
            if(result.size()>1) result+=", ";
            result+=inspectValue(item,at,true);
        }
        return result+"]";
    }
    if(!primitives.count(v.type)&&!integers.count(v.type)){
        string result=v.type+" {";
        for(auto& [key,item]:v.fields){
            if(result.back()!='{') result+=", ";
            result+=key+": "+inspectValue(item,at,true);
        }
        return result+"}";
    }
    if(nested&&v.type=="String"){
        string result="\"";
        for(char c:v.str){
            if(c=='"'||c=='\\') result+='\\';
            if(c=='\n') result+="\\n";
            else if(c=='\t') result+="\\t";
            else if(c=='\r') result+="\\r";
            else result+=c;
        }
        return result+'"';
    }
    return display(v,at);
}

// Only definitions survive as syntax. Never replay old statements or their I/O.
struct Session {
#ifndef ORKU_PORTABLE
    web::App app;
#endif
    Node definitions{"root"};
    Env types,values;

    void submit(vector<Token> tokens){
        Parser parser{move(tokens)};
        parser.interactive=true;
        auto input=parser.block(true);
        if(input.kids.empty()) return;
        auto& node=input.kids.front();
        bool definition=node.op=="use"||node.op=="type"||node.op=="fn";
        Node next=definitions;
        if(definition){
            if(types.count(node.t.s)) fail(node.t,"E102","Nama sudah dipakai "+node.t.s);
            if(node.op=="use") next.kids.insert(next.kids.begin(),node);
            else next.kids.push_back(node);
        }
        Engine engine;
#ifndef ORKU_PORTABLE
        engine.app=app;
#endif
        // A generic function may receive its first arguments in a later entry.
        engine.check(next,true);
        if(definition){
            definitions=move(next);
            return;
        }
        // Commit both environments together only after successful execution.
        Env checked=types,live=values;
        if(node.op=="echo"){
            auto type=engine.eval(node[0],checked).type;
            engine.checking=false;
            auto value=engine.eval(node[0],live);
            if(type!="Unit") cout<<inspectValue(value,node.t)<<'\n';
        }else{
            engine.exec(input,checked);
            engine.checking=false;
            engine.exec(input,live);
        }
#ifndef ORKU_PORTABLE
        app=move(engine.app);
#endif
        types=move(checked);
        values=move(live);
    }
};

// Use lexer tokens so delimiters inside comments and strings are ignored.
bool incomplete(const vector<Token>& tokens){
    string expected;
    for(auto& token:tokens){
        auto& s=token.s;
        if(s=="("||s=="["||s=="{") expected+=s=="("?')':s=="["?']':'}';
        if(s==")"||s=="]"||s=="}"){
            if(expected.empty()||expected.back()!=s[0]) return false;
            expected.pop_back();
        }
    }
    return !expected.empty()||(tokens.size()>1&&tokens[tokens.size()-2].s!="\n");
}

int repl(){
    Session session;
#ifdef _WIN32
    bool terminal=_isatty(0);
#else
    bool terminal=isatty(STDIN_FILENO);
#endif
    string source,line;
    if(terminal) cout<<"Orku REPL  |  :help untuk bantuan\n";
    while(true){
        if(terminal) cout<<(source.empty()?"orku> ":"... ")<<flush;
        if(!getline(cin,line)){
            if(source.empty()) return 0;
            cerr<<"E010  <repl>  Masukan belum lengkap\n";
            return 2;
        }
        if(line.ends_with('\r')) line.pop_back();
        if(line==":quit") return 0;
        if(line==":reset"){session=Session{};source.clear();continue;}
        if(line==":cancel"){source.clear();continue;}
        if(line==":vars"){
            for(auto& [name,binding]:session.values)
                cout<<name<<" : "<<binding.val.type<<" = "<<inspectValue(binding.val,{},true)<<'\n';
            continue;
        }
        if(line==":help"){
            cout<<":vars lihat nilai, :cancel batalkan input, :reset hapus sesi, :quit keluar\n";
            continue;
        }
        source+=line+"\n";
        try{
            auto tokens=lex(source);
            if(incomplete(tokens)) continue;
            session.submit(move(tokens));
        }catch(const Exit& e){return e.status;}
        catch(const Error& e){
            cerr<<e.code<<"  <repl>:"<<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
        }catch(const exception& e){
            cerr<<"Kesalahan internal: "<<e.what()<<'\n';
        }
        source.clear();
    }
}
