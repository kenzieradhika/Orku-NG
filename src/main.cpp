#include "build.hpp"

static void usage(ostream& out){
    out<<"Usage: orku run main.ork [args...]\n"
       <<"       orku check main.ork\n"
       <<"       orku ir main.ork\n"
       <<"       orku build main.ork [-o target]\n"
       <<"       orku --version | --help\n";
}

int main(int argc,char** argv){
    string cmd=argc>1?argv[1]:"";
    if(cmd=="--version"||cmd=="-V"||cmd=="version"){
        cout<<"orku 0.1.0-alpha.10\n";return 0;
    }
    if(cmd=="--help"||cmd=="-h"||cmd=="help"){usage(cout);return 0;}
    bool dump=cmd=="ir"&&argc==3;
    bool build=cmd=="build"&&argc>=3;
    bool run=cmd=="run"&&argc>=3;
    bool check=cmd=="check"&&argc==3;
    if(!dump&&!run&&!check&&
       !(build&&(argc==3||(argc==5&&string(argv[3])=="-o"&&argv[4][0])))){
        usage(cerr);return 2;
    }
    string source;
    try{
        ifstream input(argv[2],ios::binary);
        if(!input){cerr<<"Gagal membuka "<<argv[2]<<'\n';return 2;}
        source.assign(istreambuf_iterator<char>(input),{});
        auto root=Parser{lex(source)}.block(true);
        Engine engine;
        if(run) for(int i=3;i<argc;i++) engine.programArgs.emplace_back(argv[i]);
        engine.check(root);
        if(build||dump){
            auto program=Lower(engine).lower(root);
            optimize(program);
            if(dump){dumpIR(program,cout);return 0;}
            buildNative(program,argv[2],source,argc==5?argv[4]:"");
            return 0;
        }
        return cmd=="check"?0:engine.run(root);
    }catch(Error& e){
        cerr<<e.code<<"  "<<argv[2]<<':'<<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
        if(validUTF(source)&&e.at.line>0&&e.at.col>0){
            size_t begin=0;
            for(int l=1;l<e.at.line&&begin<source.size();++l){
                auto nl=source.find('\n',begin);
                if(nl==string::npos){begin=source.size();break;}
                begin=nl+1;
            }
            if(begin<source.size()){
                auto nl=source.find('\n',begin);
                string line=source.substr(begin,nl==string::npos?string::npos:nl-begin);
                if(line.ends_with('\r')) line.pop_back();
                size_t caret=min<size_t>((size_t)e.at.col-1,line.size());
                if(line.size()>240){
                    if(caret>240) caret=240;
                    line.resize(240);
                }
                string pad;
                for(size_t i=0;i<caret;i++) pad+=line[i]=='\t'?'\t':' ';
                cerr<<line<<'\n'<<pad<<"^\n";
            }
        }
        return e.code[0]=='E'?2:1;
    }catch(exception& e){
        cerr<<(build?"Build gagal: ":"Kesalahan internal: ")<<e.what()<<'\n';return 1;
    }
}
