#include "project.hpp"
#include <sys/resource.h>
#include <sys/wait.h>

static const char* usage=R"(orku (run|check|ir|lint|bench) [main.ork]
orku run [main.ork] --profile
orku build [main.ork] [-o target]
orku fmt [main.ork] [--check]
orku test [file.ork]
orku new folder | init | repl | doctor | explain CODE | --version
)";

static void report(const Error& e,const string& source){
    cerr<<e.code<<"  "<<(e.at.source.empty()?source:e.at.source)<<':'
        <<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
}

static int repl(){
    Env values;
    Node history("root");
    string line;
    while(true){
        if(isatty(0)) cout<<"orku> "<<flush;
        if(!getline(cin,line)||line==":quit") break;
        if(line==":reset"){history.kids.clear();values.clear();continue;}
        try{
            auto input=parseSource(line,"<repl>");
            if(input.kids.empty()) continue;
            Node candidate=history;
            for(auto& node:input.kids){
                if(node.op=="include") fail(node.t,"E010","Gunakan orku run untuk impor berkas");
                candidate.kids.push_back(move(node));
            }
            Engine engine;
            engine.check(candidate);
            engine.checking=false;
            Env next=values;
            for(size_t i=history.kids.size();i<candidate.kids.size();++i)
                engine.exec(candidate[i],next);
            values=move(next);
            history=move(candidate);
        }catch(Error& e){report(e,"<repl>");}
        catch(Exit& e){return e.status;}
    }
    return 0;
}

// Reindent without rewriting tokens, string literals or comments.
static string formatSource(const string& source){
    auto tokens=lex(source);
    istringstream lines(source);
    string line,out;
    size_t index=0;
    int depth=0,number=0;
    while(getline(lines,line)){
        ++number;
        line=trimSpace(line);
        if(!line.empty()){
            int indent=depth-(line.front()=='}'||line.front()==']'||line.front()==')');
            out+=string(4*max(indent,0),' ')+line;
        }
        out+='\n';
        while(index<tokens.size()&&tokens[index].line==number){
            auto& s=tokens[index++].s;
            if(s=="{"||s=="["||s=="(") ++depth;
            if(s=="}"||s=="]"||s==")") --depth;
        }
    }
    auto after=lex(out);
    // A final LF adds only an optional statement terminator before EOF.
    if(after.size()==tokens.size()+1&&after[after.size()-2].s=="\n")
        after.erase(after.end()-2);
    if(tokens.size()!=after.size()) throw runtime_error("Format mengubah token");
    for(size_t i=0;i<tokens.size();++i)
        if(tokens[i].s!=after[i].s) throw runtime_error("Format mengubah token");
    return out;
}

static int formatFile(const fs::path& path,bool check){
    auto source=readSource(path);
    parseSource(source,path.string());
    auto formatted=formatSource(source);
    if(formatted==source) return 0;
    if(check){cerr<<path.string()<<" perlu diformat\n";return 1;}
    if(fs::is_symlink(path)||fs::hard_link_count(path)>1)
        throw invalid_argument("Tidak memformat tautan");
    Staging temp(path.parent_path().empty()?fs::path("."):path.parent_path());
    auto result=temp.path/"formatted";
    createFile(result,formatted);
    fs::permissions(result,fs::status(path).permissions());
    fs::rename(result,path);
    return 0;
}

static int testFiles(const string& path){
    vector<string> files;
    if(!path.empty()) files.push_back(path);
    else if(fs::is_directory("tests")){
        for(auto& item:fs::recursive_directory_iterator("tests"))
            if(item.is_regular_file()&&item.path().string().ends_with("_test.ork"))
                files.push_back(item.path().string());
    }
    if(files.empty()) throw invalid_argument("Tidak ada tests/**/*_test.ork");
    sort(files.begin(),files.end());
    int passed=0;
    for(auto& file:files){
        cout<<flush;
        auto pid=fork();
        if(pid<0) throw runtime_error("fork gagal");
        if(pid==0){
            execl("/proc/self/exe","orku","run",file.c_str(),(char*)nullptr);
            _exit(127);
        }
        int status;
        while(waitpid(pid,&status,0)<0) if(errno!=EINTR) throw runtime_error("waitpid gagal");
        bool ok=WIFEXITED(status)&&WEXITSTATUS(status)==0;
        passed+=ok;
        cout<<(ok?"PASS ":"FAIL ")<<file<<'\n';
    }
    cout<<passed<<'/'<<files.size()<<" lulus\n";
    return passed==int(files.size())?0:1;
}

static int explain(const string& code){
    static const map<string,string> notes={
        {"E001","Periksa UTF-8, karakter, interpolasi dan escape dalam string."},
        {"E010","Periksa sintaks, urutan deklarasi dan kedalaman blok."},
        {"E101","Periksa ejaan nama, jalur berkas dan deklarasi use."},
        {"E102","Ganti nama yang dipakai dua kali atau hapus impor ganda."},
        {"E103","Periksa apakah target penugasan dapat diubah."},
        {"E104","Gunakan give dalam fungsi serta break dan next dalam loop."},
        {"E105","Putus siklus impor atau pendekkan rantai hingga 64 berkas."},
        {"E106","Pindahkan pernyataan dari modul ke fungsi atau berkas utama."},
        {"E200","Periksa tipe nilai, jumlah argumen dan anotasi hasil."},
        {"R301","Periksa pembagi sebelum pembagian atau modulo."},
        {"R302","Hasil di luar rentang. Periksa batas tipe angka."},
        {"R306","Tangani kegagalan operasi dengan blok else."}
    };
    if(!notes.count(code)) throw invalid_argument("Kode belum tersedia "+code);
    cout<<code<<"  "<<notes.at(code)<<'\n';
    return 0;
}

int main(int argc,char** argv){
    string cmd=argc>1?argv[1]:"",path;
    vector<string> args;
    for(int i=2;i<argc;++i) args.emplace_back(argv[i]);
    try{
        if(args.empty()){
            if(cmd=="--version"){cout<<"orku 0.1.0-alpha.3\n";return 0;}
            if(cmd=="--help"){cout<<usage;return 0;}
            if(cmd=="init"){initProject(".");return 0;}
            if(cmd=="repl") return repl();
            if(cmd=="doctor"){
                cout<<"Linux x86-64\nRuntime "<<(_binary_build_runtime_bin_end-_binary_build_runtime_bin_start)
                    <<" byte\nEntry "<<projectEntry().string()<<'\n';
                return 0;
            }
        }
        if(cmd=="new"&&args.size()==1){
            if(!fs::create_directory(args[0])) throw invalid_argument("Direktori sudah ada");
            initProject(args[0]);return 0;
        }
        if(cmd=="explain"&&args.size()==1) return explain(args[0]);
        if(cmd=="test"&&args.size()<=1) return testFiles(args.empty()?"":args[0]);
        bool profile=cmd=="bench",dry=cmd=="lint";
        auto flag=[&](string name){
            if(args.empty()||args.back()!=name) return false;
            args.pop_back();return true;
        };
        if(cmd=="run") profile=flag("--profile");
        if(cmd=="fmt") dry=flag("--check");
        string dest;
        if(cmd=="build"&&args.size()>=2&&args[args.size()-2]=="-o"&&!args.back().empty()){
            dest=args.back();args.resize(args.size()-2);
        }
        if(!set<string>{"run","check","lint","ir","build","bench","fmt"}.count(cmd)
           ||args.size()>1||(!args.empty()&&(args[0].empty()||args[0].starts_with("-")))){
            cerr<<usage;return 2;
        }
        path=args.empty()?projectEntry().string():args[0];
        if(cmd=="fmt") return formatFile(path,dry);
        auto root=Sources{}.program(path);
        Engine engine;
        engine.check(root);
        if(cmd=="check") return 0;
        if(cmd=="lint") return formatFile(path,true);
        if(cmd=="ir"||cmd=="build"){
            auto program=Lower(engine).lower(root);
            optimize(program);
            if(cmd=="ir") dumpIR(program,cout);
            else buildNative(program,path,dest);
            return 0;
        }
        auto start=chrono::steady_clock::now();
        int status=engine.run(root);
        if(profile){
            auto elapsed=chrono::steady_clock::now()-start;
            rusage stats{};
            getrusage(RUSAGE_SELF,&stats);
            cerr<<"Execution "<<chrono::duration<double,milli>(elapsed).count()
                <<" ms | Peak RSS "<<stats.ru_maxrss<<" KiB | Exit "<<status<<'\n';
        }
        return status;
    }catch(Error& e){
        report(e,path);
        return e.code[0]=='E'?2:1;
    }catch(invalid_argument& e){
        cerr<<e.what()<<'\n';return 2;
    }catch(exception& e){
        cerr<<(cmd=="build"?"Build gagal: ":"Kesalahan: ")<<e.what()<<'\n';return 1;
    }
}
