#pragma once
#include "project.hpp"
#include "repl.hpp"
#ifndef ORKU_PORTABLE
#include <sys/wait.h>
#endif

namespace dev {
inline void diagnostic(const string& path,const Error& e){
    cerr<<e.code<<"  "<<path<<':'<<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
}

// Retain physical lines and comments. Token equivalence includes significant
// line breaks and all string contents, including interpolations.
inline vector<string> spelling(const string& text){
    vector<string> words;
    for(auto& t:lex(text)) if(!t.s.empty()) words.push_back(t.s);
    if(!words.empty()&&words.back()=="\n") words.pop_back();
    return words;
}
inline bool closing(const string& s){return s=="}"||s=="]"||s==")";}
inline bool opening(const string& s){return s=="{"||s=="["||s=="(";}
inline bool attached(const string& s,const string& prev,bool unary){
    if(prev.empty()||unary||s==","||s==":"||s=="."||s=="]"||s==")"||
       prev=="."||prev=="["||prev=="("||(prev=="{"&&s=="}")) return true;
    if(s!="("&&s!="[") return false;
    return (ident(prev[0])&&!words.count(prev)&&prev!="raise"&&prev!="catch")||prev==")"||prev=="]";
}
inline string format(string text){
    if(text.starts_with("\xef\xbb\xbf")) text.erase(0,3);
    auto tokens=lex(text);
    Parser{tokens}.block(true);
    istringstream input(text);
    string line,out;
    int number=0,depth=0;
    size_t i=0;
    bool blank=false;
    while(getline(input,line)){
        ++number;
        if(line.ends_with('\r')) line.pop_back();
        string row,prev;
        size_t offset=0;
        bool unary=false;
        int indent=depth;
        while(i<tokens.size()&&tokens[i].line==number){
            auto& s=tokens[i++].s;
            if(s.empty()||s=="\n") continue;
            auto pos=line.find(s,offset);
            if(pos==string::npos) throw runtime_error("Token tidak ditemukan saat format");
            offset=pos+s.size();
            if(closing(s)){
                --depth;
                if(row.empty()) indent=depth;
            }
            if(opening(s)) ++depth;
            if(!attached(s,prev,unary)) row+=' ';
            unary=s=="-"&&(prev.empty()||opening(prev)||priority.count(prev)||prev==","||
                prev==":"||prev=="="||prev==":="||prev=="::"||prev=="->"||prev=="=>"||
                prev=="out"||prev=="give"||prev=="stop"||prev=="not"||prev=="when");
            row+=s;prev=s;
        }
        auto comment=line.find("//",offset);
        if(comment!=string::npos){
            if(!row.empty()) row+=' ';
            row+=line.substr(comment);
        }
        if(row.empty()){blank=!out.empty();continue;}
        if(blank) out+='\n';
        blank=false;
        out+=string(size_t(max(0,indent))*4,' ')+row+'\n';
    }
    if(spelling(out)!=spelling(text)) throw runtime_error("Format dibatalkan karena token berubah");
    return out;
}
inline int fmt(fs::path path,const string& mode){
    string source=path=="-"?string(istreambuf_iterator<char>(cin),{}):project::read(path);
    auto result=format(source);
    if(mode.empty()){cout<<result;return 0;}
    if(mode=="--check"){
        if(result==source) return 0;
        cerr<<path.string()<<" perlu diformat\n";return 1;
    }
    if(path=="-"||path.extension()!=".ork"||fs::is_symlink(path)||fs::hard_link_count(path)!=1)
        throw runtime_error("Gunakan satu berkas .ork biasa tanpa tautan");
    if(source==result) return 0;
    Staging stage(fs::absolute(path).parent_path());
    auto tmp=stage.path/"formatted";
    ofstream file(tmp,ios::binary);
    file<<result;file.close();
    if(!file) throw runtime_error("Gagal menyimpan hasil format");
    fs::permissions(tmp,fs::status(path).permissions());
    if(fs::is_symlink(path)||project::read(path)!=source) throw runtime_error("Berkas berubah saat format");
    fs::rename(tmp,path);
    return 0;
}

inline int lint(const Node& node,const string& path){
    int warnings=0;
    auto warn=[&](Token t,string code,string msg){diagnostic(path,Error{t,code,msg});++warnings;};
    if(node.op=="set"&&node[0].op=="id"&&node[1].op=="id"&&node[0].t.s==node[1].t.s)
        warn(node.t,"W101","Penugasan ke diri sendiri");
    if(node.op=="when"&&node[0].op=="lit")
        warn(node.t,"W102","Kondisi selalu "+node[0].t.s);
    bool terminal=false;
    for(auto& child:node.kids){
        if(terminal){warn(child.t,"W103","Kode setelah perintah keluar");break;}
        warnings+=lint(child,path);
        if(node.op=="root"||node.op=="block"){
            auto& op=child.op;
            terminal=op=="stop"||op=="give"||op=="raise"||op=="break"||op=="next";
        }
    }
    return warnings;
}
inline void doc(const Node& root,const string& source){
    vector<string> lines(1);
    istringstream in(source);
    string line;
    while(getline(in,line)) lines.push_back(line);
    cout<<"# API Orku\n";
    for(auto& n:root.kids){
        if(n.op!="fn"&&n.op!="type") continue;
        cout<<"\n## `"<<n.t.s<<"`\n\n";
        int start=n.t.line;
        while(start>1&&lines[start-1].starts_with("///")) --start;
        for(int i=start;i<n.t.line;++i) cout<<lines[i].substr(3)<<'\n';
        if(start!=n.t.line) cout<<'\n';
        cout<<"```ork\n";
        if(n.op=="type"){
            cout<<(n.type=="enum"?"enum ":"type ")<<n.t.s<<" {\n";
            for(auto& field:n.kids){
                cout<<"    "<<field.t.s;
                if(!field.type.empty()) cout<<' '<<field.type;
                cout<<'\n';
            }
            cout<<"}\n";
        }else{
            cout<<n.t.s;
            if(!n.generic.empty()) cout<<'['<<n.generic<<']';
            cout<<'(';
            for(size_t i=0;i+1<n.kids.size();i++){
                if(i) cout<<", ";
                cout<<n[i].t.s;
                if(!n[i].type.empty()) cout<<": "<<n[i].type;
            }
            cout<<')';
            if(!n.type.empty()) cout<<": "<<n.type;
            cout<<" -> ...\n";
        }
        cout<<"```\n";
    }
}

#ifndef ORKU_PORTABLE
inline int runChild(const fs::path& file,bool quiet){
    cout.flush();cerr.flush();
    auto pid=fork();
    if(pid<0) throw runtime_error("Gagal membuat proses");
    if(!pid){
        int fd=open("/dev/null",O_RDWR);
        if(fd<0||dup2(fd,0)<0||(quiet&&dup2(fd,1)<0)) _exit(126);
        if(fd>2) close(fd);
        execl("/proc/self/exe","orku","run",file.c_str(),(char*)nullptr);
        _exit(126);
    }
    int status=0;
    while(waitpid(pid,&status,0)<0) if(errno!=EINTR) throw runtime_error("Gagal menunggu proses");
    return WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
}
inline int test(fs::path target){
    vector<fs::path> files;
    if(fs::is_directory(target)){
        for(auto& e:fs::recursive_directory_iterator(target)){
            if(e.is_regular_file()&&!e.is_symlink()&&e.path().string().ends_with("_test.ork"))
                files.push_back(e.path());
        }
    }else if(fs::is_regular_file(target)&&target.extension()==".ork") files.push_back(target);
    if(files.empty()) throw runtime_error("Tidak ada berkas *_test.ork");
    sort(files.begin(),files.end());
    size_t passed=0;
    for(auto& path:files){
        int status=runChild(path,false);
        if(!status) ++passed;
        cout<<(status?"GAGAL ":"LULUS ")<<path.string()<<" ("<<status<<")\n";
    }
    cout<<passed<<'/'<<files.size()<<" lulus\n";
    return passed!=files.size();
}
inline int bench(fs::path target,int runs){
    if(!fs::is_regular_file(target)) throw runtime_error("Berkas tidak ditemukan");
    vector<double> elapsed;
    using Clock=chrono::steady_clock;
    for(int i=0;i<runs;i++){
        auto start=Clock::now();
        int status=runChild(target,true);
        if(status){cerr<<"Benchmark gagal, status "<<status<<'\n';return 1;}
        elapsed.push_back(chrono::duration<double,milli>(Clock::now()-start).count());
    }
    sort(elapsed.begin(),elapsed.end());
    cout<<"run x"<<runs<<" (ms) min="<<elapsed.front()<<" median="
        <<(elapsed[(runs-1)/2]+elapsed[runs/2])/2<<" max="<<elapsed.back()<<'\n';
    return 0;
}
#endif
}

namespace dev {
inline int positive(const string& s,int maxValue){
    int value=0;
    auto end=s.data()+s.size();
    auto result=from_chars(s.data(),end,value);
    if(result.ec!=errc()||result.ptr!=end||value<1||value>maxValue)
        throw runtime_error("Angka harus 1–"+to_string(maxValue));
    return value;
}
struct Debugger {
    set<int> breaks;
    bool stepping=true;
    void pause(const Node& n,const Env& env,const vector<string>& scope){
        if(!stepping&&!breaks.count(n.t.line)) return;
        cerr<<(scope.empty()?"<main>":scope.front())<<':'<<n.t.line<<"  "<<n.op<<'\n';
        for(string line;;){
            cerr<<"debug> "<<flush;
            if(!getline(cin,line)) throw Exit{0};
            istringstream in(line);
            string op,arg;
            in>>op>>arg;
            if(op=="q") throw Exit{0};
            if(op=="s"||op=="c"){stepping=op=="s";return;}
            if(op=="b"||op=="d"){
                try{
                    int number=positive(arg,2147483647);
                    if(op=="b") breaks.insert(number);else breaks.erase(number);
                }catch(const exception& e){cerr<<e.what()<<'\n';}
                continue;
            }
            if(op=="vars"||op=="p"){
                if(op=="p"&&!env.count(arg)) cerr<<"Nama tidak dikenal "<<arg<<'\n';
                for(auto& [name,b]:env) if(op=="vars"||name==arg)
                    cerr<<name<<" : "<<b.val.type<<" = "<<inspectValue(b.val,{},true)<<'\n';
                continue;
            }
            cerr<<"s langkah, c lanjut, b N pasang breakpoint, d N hapus breakpoint, "
                "vars semua nilai, p nama lihat nilai, q keluar\n";
        }
    }
};
inline int debug(Engine& engine,const Node& root){
    Debugger debugger;
    engine.beforeStatement=[&](const Node& n,const Env& env,const vector<string>& scope){
        debugger.pause(n,env,scope);
    };
    return engine.run(root);
}
}
