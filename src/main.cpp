#include "wasm.hpp"
#include "devtools.hpp"

static int usage(int status){
    auto& out=status?cerr:cout;
    out<<"Usage: orku --version | --help | repl\n"
          "       orku init | add name.ork | install\n"
          "       orku pack name.ork 1.2.3 --registry dir\n"
          "       orku add name@1.2.3 --registry dir | list --registry dir\n"
          "       orku (run|check|ir|lint|doc|debug) main.ork\n"
          "       orku check --stdin main.ork\n"
#ifdef ORKU_PORTABLE
          "       orku build --target wasm main.ork [-o target]\n"
#else
          "       orku build [--target wasm] main.ork [-o target]\n"
#endif
          "       orku fmt [--check|--write] main.ork\n"
#ifndef ORKU_PORTABLE
          "       orku test [file.ork|directory]\n"
          "       orku bench main.ork [--runs 1..1000]\n"
#endif
          ;
    return status;
}
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
    _setmode(_fileno(stderr),_O_BINARY);
#endif
    string cmd=argc>1?argv[1]:"",path=argc>2?argv[2]:"";
    if(argc==2&&cmd=="--version"){cout<<"orku 0.1.0-alpha.9-dev\n";return 0;}
    if(argc==2&&cmd=="--help") return usage(0);
    if(argc==2&&cmd=="repl") return repl();
    try{
        if(cmd=="init"||cmd=="add"||cmd=="install"||cmd=="pack"||cmd=="list") return project::command(cmd,argc,argv);
#ifndef ORKU_PORTABLE
        if(cmd=="test"&&argc<=3) return dev::test(argc==2?"tests":path);
#endif
        if(cmd=="fmt"){
            if(argc==3) return dev::fmt(path,"");
            if(argc!=4||(path!="--write"&&path!="--check")) return usage(2);
            auto flag=path;path=argv[3];
            return dev::fmt(path,flag);
        }
#ifndef ORKU_PORTABLE
        if(cmd=="bench"){
            if(argc!=3&&!(argc==5&&string(argv[3])=="--runs")) return usage(2);
            return dev::bench(path,argc==5?dev::positive(argv[4],1000):5);
        }
#endif
        bool fromStdin=cmd=="check"&&argc==4&&path=="--stdin";
        bool build=cmd=="build";
        bool wasmTarget=build&&path=="--target"&&argc>=5&&string(argv[3])=="wasm";
#ifdef ORKU_PORTABLE
        if(build&&!wasmTarget) fail({},"E022","Gunakan build --target wasm pada CLI portabel");
#endif
        if(wasmTarget){argv+=2;argc-=2;path=argv[2];}
        if(fromStdin) path=argv[3];
        else if(build){
            if(argc!=3&&!(argc==5&&string(argv[3])=="-o"&&argv[4][0])) return usage(2);
        }else if(argc!=3||!set<string>{"check","run","ir","doc","lint","debug"}.count(cmd)){
            return usage(2);
        }
        string source=fromStdin?string(istreambuf_iterator<char>(cin),{}):project::read(path);
        auto root=project::Loader{}.load(path,source);
        Engine engine;
        engine.check(root);
        if(cmd=="check") return 0;
        if(cmd=="lint") return dev::lint(Parser{lex(source)}.block(true),path)>0;
        if(cmd=="doc"){dev::doc(Parser{lex(source)}.block(true),source);return 0;}
        if(cmd=="debug") return dev::debug(engine,root);
        if(build||cmd=="ir"){
            Lower lower(engine);
            auto program=lower.lower(root);
            optimize(program);
            if(!build){dumpIR(program,cout);return 0;}
            string dest=argc==5?argv[4]:"";
            if(wasmTarget) buildArtifact(path,dest,true,[&](ostream& out){wasm::Module(program,lower).generate(out);});
#ifndef ORKU_PORTABLE
            else buildNative(program,path,dest);
#endif
            return 0;
        }
        return engine.run(root);
    }catch(const Error& e){
        dev::diagnostic(path,e);
        return e.code[0]=='E'?2:1;
    }catch(const exception& e){
        cerr<<(cmd=="build"?"Build gagal: ":"Orku: ")<<e.what()<<'\n';
        return cmd=="build"?1:2;
    }
}
