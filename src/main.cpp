#include "build.hpp"

int main(int argc,char** argv){
    if(argc==2&&string(argv[1])=="--version"){
        cout<<"orku 0.1.0-alpha.9\n";return 0;
    }
    bool dump=argc==3&&string(argv[1])=="ir";
    bool build=argc>=3&&string(argv[1])=="build";
    bool run=argc>=3&&string(argv[1])=="run";
    bool check=argc==3&&string(argv[1])=="check";
    if(!dump&&!run&&!check&&
       !(build&&(argc==3||(argc==5&&string(argv[3])=="-o"&&argv[4][0])))){
        cerr<<"Usage: orku (run|check|ir) main.ork\n       orku build main.ork [-o target]\n";return 2;
    }
    try{
        ifstream input(argv[2],ios::binary);
        if(!input){cerr<<"Gagal membuka "<<argv[2]<<'\n';return 2;}
        string source((istreambuf_iterator<char>(input)),{});
        auto root=Parser{lex(source)}.block(true);
        Engine engine;
        if(run) for(int i=3;i<argc;i++) engine.programArgs.emplace_back(argv[i]);
        engine.check(root);
        if(build||dump){
            auto program=Lower(engine).lower(root);
            optimize(program);
            if(dump){dumpIR(program,cout);return 0;}
            buildNative(program,argv[2],argc==5?argv[4]:"");
            return 0;
        }
        return string(argv[1])=="check"?0:engine.run(root);
    }catch(Error& e){
        cerr<<e.code<<"  "<<argv[2]<<':'<<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
        return e.code[0]=='E'?2:1;
    }catch(exception& e){
        cerr<<(build?"Build gagal: ":"Kesalahan internal: ")<<e.what()<<'\n';return 1;
    }
}
