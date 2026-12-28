// Export the production scanner's token spellings for differential tests.
#include "../src/parser.hpp"
#include "../src/corelib.hpp"
int main(){
    try{
        for(const auto& t:lex(string(istreambuf_iterator<char>(cin),{}))){
            if(t.s.empty()) continue;
            string quoted(6*t.s.size()+2,0);
            quoted.resize(corelib::quote(t.s.data(),t.s.size(),quoted.data()));
            cout<<quoted<<'\n';
        }
    }catch(const Error& e){
        cout<<e.code<<'\n';
        return 2;
    }
}
