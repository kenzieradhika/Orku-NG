#pragma once
#include "build.hpp"
#include <fcntl.h>

inline string readSource(const fs::path& path){
    ifstream input(path,ios::binary);
    if(!input||!fs::is_regular_file(path))
        throw invalid_argument("Gagal membuka "+path.string());
    return string(istreambuf_iterator<char>(input),{});
}

inline Node parseSource(const string& text,const string& name){
    try{
        auto tokens=lex(text);
        for(auto& t:tokens) t.source=name;
        return Parser{move(tokens)}.block(true);
    }catch(Error& e){
        e.at.source=name;
        throw;
    }
}

// Modules contribute declarations to one compilation unit. Never run their
// top-level code. Canonical paths identify diamonds and cycles independently.
struct Sources {
    set<fs::path> visiting,done;
    set<string> builtins;
    vector<Node> imports,definitions;
    Node root{"root"};

    void load(const fs::path& path,Token at={},bool entry=true){
        if(!fs::is_regular_file(path)){
            if(entry) throw invalid_argument("Gagal membuka "+path.string());
            fail(at,"E101","Modul tidak ditemukan "+path.string());
        }
        auto key=fs::canonical(path);
        if(done.count(key)) return;
        if(visiting.size()>=64||!visiting.insert(key).second)
            fail(at,"E105","Impor melingkar atau terlalu dalam");
        auto tree=parseSource(readSource(path),path.string());
        set<string> local;
        bool declarations=false;
        for(auto& a:tree.kids){
            if(a.op=="use"||a.op=="include"){
                if(declarations) fail(a.t,"E010","Urutan deklarasi salah");
                if(!local.insert(a.t.s).second) fail(a.t,"E102","Nama duplikat");
                if(a.op=="use"){
                    if(builtins.insert(a.t.s).second) imports.push_back(move(a));
                }else{
                    fs::path file=a.t.s.substr(1,a.t.s.size()-2);
                    if(file.is_absolute()||file.extension()!=".ork"||
                       file.string().find_first_of("\\{}")!=string::npos||
                       file.string().find('\0')!=string::npos)
                        fail(a.t,"E010","Gunakan jalur relatif .ork tanpa escape atau interpolasi");
                    load((path.parent_path()/file).lexically_normal(),a.t,false);
                }
            }else{
                declarations=true;
                if(entry) root.kids.push_back(move(a));
                else if(a.op=="enum"||a.op=="fn"||a.op=="type") definitions.push_back(move(a));
                else fail(a.t,"E106","Modul hanya boleh berisi impor, enum, tipe dan fungsi");
            }
        }
        visiting.erase(key);
        done.insert(key);
    }
    Node program(const fs::path& entry){
        load(entry);
        root.kids.insert(root.kids.begin(),make_move_iterator(definitions.begin()),make_move_iterator(definitions.end()));
        root.kids.insert(root.kids.begin(),make_move_iterator(imports.begin()),make_move_iterator(imports.end()));
        return move(root);
    }
};

inline string trimSpace(string line){
    auto start=line.find_first_not_of(" \t\r");
    if(start==string::npos) return {};
    return line.substr(start,line.find_last_not_of(" \t\r")-start+1);
}

inline fs::path projectEntry(){
    if(!fs::exists("orku.toml")) return "main.ork";
    istringstream config(readSource("orku.toml"));
    string line,entry;
    while(getline(config,line)){
        line=trimSpace(line);
        if(line.empty()||line.front()=='#') continue;
        auto sep=line.find('=');
        if(sep==string::npos||trimSpace(line.substr(0,sep))!="entry"||!entry.empty())
            throw invalid_argument("orku.toml hanya mendukung satu kunci entry");
        auto value=trimSpace(line.substr(sep+1));
        if(value.size()<3||value.front()!='"'||value.back()!='"')
            throw invalid_argument("entry harus berupa string");
        entry=value.substr(1,value.size()-2);
    }
    fs::path file=entry;
    if(file.is_absolute()||file.extension()!=".ork"||entry.find_first_of("\\\"")!=string::npos||
       entry.find('\0')!=string::npos||file.lexically_normal().begin()->string()=="..")
        throw invalid_argument("entry harus berupa jalur relatif .ork dalam proyek");
    return file;
}

inline void createFile(const fs::path& path,const string& body){
    int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0644);
    if(fd<0) throw invalid_argument("Tidak dapat membuat "+path.string());
    auto written=write(fd,body.data(),body.size());
    if(close(fd)||written!=ssize_t(body.size())) throw runtime_error("Gagal menulis "+path.string());
}

inline void initProject(fs::path dir){
    if(fs::exists(dir/"orku.toml")) throw invalid_argument("orku.toml sudah ada");
    if(!fs::exists(dir/"main.ork")) createFile(dir/"main.ork","out \"Halo dari Orku!\"\n");
    if(!fs::is_regular_file(dir/"main.ork")) throw invalid_argument("main.ork tidak valid");
    createFile(dir/"orku.toml","entry = \"main.ork\"\n");
}
