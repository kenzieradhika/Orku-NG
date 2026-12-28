#pragma once
#include "build.hpp"

namespace project {
const string header="[dependencies]\n",magic="Orku local packages 1\n";
inline bool builtin(const string& s){
    return s=="file"||s=="math"||s=="json"||s=="string"||s=="time"||s=="sqlite"||s=="mysql"||s=="postgres"||s=="web"||s=="http";
}
inline string read(const fs::path& path){
    if(!fs::is_regular_file(path)) throw runtime_error("Berkas tidak ditemukan: "+path.string());
    ifstream input(path,ios::binary);
    if(!input) throw runtime_error("Gagal membuka "+path.string());
    return string(istreambuf_iterator<char>(input),{});
}
inline void save(const string& path,const string& text,bool replace=false){
    if(fs::is_symlink(path)) throw runtime_error("Target berupa symlink");
    Staging stage(fs::absolute(path).parent_path());
    auto tmp=stage.path/"contents";
    ofstream out(tmp,ios::binary);
    out<<text;out.close();
    if(!out) throw runtime_error("Gagal menulis "+path);
    if(replace) fs::rename(tmp,path);
    else fs::create_hard_link(tmp,path);
}
inline void validate(const string& key,const string& path){
    if(key.empty()||!ident(key.front())||words.count(key)||builtin(key)||
       !all_of(key.begin(),key.end(),[](char c){return ident(c)||digit(c);})||
       fs::path(path).extension()!=".ork"||path.find_first_of("\"\\\n\r\t")!=string::npos||
       path.find('\0')!=string::npos||!validUTF(path)) throw runtime_error("Nama atau jalur paket tidak sah");
}
inline map<string,string> manifest(){
    string text=read("orku.toml");
    if(!text.starts_with(header)) throw runtime_error("Format orku.toml tidak didukung");
    map<string,string> deps;
    istringstream lines(text.substr(header.size()));
    string line;
    while(getline(lines,line)){
        if(line.empty()) continue;
        auto i=line.find(" = \"");
        if(i==string::npos||line.back()!='"') throw runtime_error("Dependensi tidak sah");
        string name=line.substr(0,i),path=line.substr(i+4,line.size()-i-5);
        validate(name,path);
        if(!deps.emplace(name,path).second) throw runtime_error("Paket duplikat");
    }
    return deps;
}
inline void validateModule(const string& source){
    auto root=Parser{lex(source)}.block(true);
    for(auto& n:root.kids)
        if((n.op!="use"&&n.op!="type"&&n.op!="fn")||n.t.s.starts_with('"'))
            fail(n.t,"E010","Paket hanya boleh berisi impor bernama, fungsi, dan tipe");
}

// A registry is an ordinary directory of immutable name@major.minor.patch.ork
// entries. No install hooks or shell commands are executed.
inline bool validVersion(string version){
    for(int i=0;i<3;++i){
        size_t pos=version.find('.');
        if((pos==string::npos)!=(i==2)) return false;
        auto part=version.substr(0,pos);
        if(part.empty()||(part.size()>1&&part[0]=='0')||!all_of(part.begin(),part.end(),digit)) return false;
        if(i!=2) version.erase(0,pos+1);
    }
    return true;
}
inline string packageName(const string& spec){
    auto at=spec.find('@');
    if(at==string::npos||!validVersion(spec.substr(at+1))) throw runtime_error("Gunakan nama@1.2.3");
    auto name=spec.substr(0,at);
    validate(name,name+".ork");
    return name;
}
inline fs::path registry(const string& location){
    fs::path dir(location);
    if(!fs::is_directory(dir)) throw runtime_error("Direktori registry tidak ditemukan");
    return dir;
}
inline int command(string cmd,int argc,char** argv){
    if(cmd=="init"&&argc==2){save("orku.toml",header);return 0;}
    if(cmd=="pack"&&argc==6&&string(argv[4])=="--registry"){
        fs::path src(argv[2]);
        auto spec=src.stem().string()+"@"+argv[3];
        validate(packageName(spec),src.string());
        string source=read(src);
        validateModule(source);
        auto dest=registry(argv[5])/(spec+".ork");
        save(dest.string(),source);
        cout<<spec<<'\n';
        return 0;
    }
    if(cmd=="list"&&argc==4&&string(argv[2])=="--registry"){
        set<string> entries;
        for(auto& item:fs::directory_iterator(registry(argv[3]))){
            if(item.is_symlink()||!item.is_regular_file()||item.path().extension()!=".ork") continue;
            string spec=item.path().stem().string();
            try{packageName(spec);}catch(const runtime_error&){continue;}
            entries.insert(spec);
        }
        for(auto& entry:entries) cout<<entry<<'\n';
        return 0;
    }
    if(cmd=="add"&&(argc==3||(argc==5&&string(argv[3])=="--registry"))){
        string path=argv[2],name=fs::path(path).stem().string();
        if(argc==5){
            name=packageName(path);
            path=(registry(argv[4])/(path+".ork")).string();
            if(fs::is_symlink(path)) throw runtime_error("Paket berupa symlink");
            validateModule(read(path));
        }
        validate(name,path);
        auto deps=manifest();
        if(!deps.emplace(name,path).second) throw runtime_error("Paket sudah ada");
        read(path);
        string result=header;
        for(auto& [key,value]:deps) result+=key+" = \""+value+"\"\n";
        save("orku.toml",result,true);return 0;
    }
    if(cmd=="install"&&argc==2){
        string snapshot=magic;
        for(auto& [name,path]:manifest()){
            auto source=read(path);
            validateModule(source);
            snapshot+=name+" "+to_string(source.size())+"\n"+source+"\n";
        }
        bool exists=fs::exists("orku.lock");
        if(exists&&!read("orku.lock").starts_with(magic)) throw runtime_error("orku.lock tidak dikenal");
        save("orku.lock",snapshot,exists);return 0;
    }
    throw runtime_error("Gunakan orku init, orku add path/nama.ork, atau orku install");
}

struct Loader {
    Node root{"root"};
    vector<Node> defs;
    set<string> active,done,imports;
    map<string,string> packages;
    fs::path base;
    bool loaded=false;
    void loadPackages(Token t){
        loaded=true;
        auto path=base/"orku.lock";
        if(!fs::exists(path)) return;
        auto data=read(path);
        if(!data.starts_with(magic)) fail(t,"E010","orku.lock tidak dikenal");
        size_t pos=magic.size();
        while(pos<data.size()){
            auto sep=data.find(' ',pos),end=data.find('\n',pos);
            size_t size=0;
            if(end==string::npos||sep>=end) fail(t,"E010","orku.lock rusak");
            auto r=from_chars(data.data()+sep+1,data.data()+end,size);
            if(r.ec!=errc()||r.ptr!=data.data()+end||size>=data.size()-end-1||data[end+1+size]!='\n')
                fail(t,"E010","Ukuran paket tidak sah");
            packages.emplace(data.substr(pos,sep-pos),data.substr(end+1,size));
            pos=end+2+size;
        }
    }
    void visit(string id,const string& source,fs::path dir,bool main=false){
        auto tree=Parser{lex(source)}.block(true);
        active.insert(id);
        bool pastImports=false;
        set<string> seen;
        for(auto& node:tree.kids){
            auto t=node.t;
            if(node.op!="use"){
                pastImports=true;
                if(main) continue;
                if(node.op!="fn"&&node.op!="type") fail(t,"E010","Modul hanya berisi definisi: "+id);
                defs.push_back(move(node));continue;
            }
            if(pastImports) fail(t,"E010","Urutan deklarasi salah");
            if(!seen.insert(t.s).second) fail(t,"E102","Impor duplikat");
            if(builtin(t.s)){
                if(imports.insert(t.s).second) root.kids.push_back(node);
                continue;
            }
            bool local=t.s.starts_with('"');
            fs::path path;
            string key="package:"+t.s;
            if(local){
                auto rel=fs::path(t.s.substr(1,t.s.size()-2));
                if(rel.is_absolute()||rel.extension()!=".ork"||t.s.find('\0')!=string::npos)
                    fail(t,"E010","Gunakan jalur relatif .ork");
                path=fs::weakly_canonical(dir/rel);key=path.string();
            }else{
                if(!loaded) loadPackages(t);
                if(!packages.count(t.s)) fail(t,"E101","Modul tidak ditemukan "+t.s);
            }
            if(done.count(key)) continue;
            if(active.count(key)||active.size()>=64) fail(t,"E010","Impor siklik atau terlalu dalam: "+key);
            visit(key,local?read(path):packages.at(t.s),local?path.parent_path():base);
        }
        active.erase(id);done.insert(id);
        if(main){
            for(auto& d:defs) root.kids.push_back(move(d));
            for(auto& n:tree.kids) if(n.op!="use") root.kids.push_back(move(n));
        }
    }
    Node load(fs::path path,const string& source){
        path=fs::weakly_canonical(path);base=path.parent_path();
        visit(path.string(),source,base,true);
        return move(root);
    }
};
}
