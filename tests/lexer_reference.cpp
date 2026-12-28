// Export token spellings or a preorder tree from the production frontend.
#include "../src/parser.hpp"
#include "../src/corelib.hpp"

static void printText(const string& text){
    string quoted(6*text.size()+2,0);
    quoted.resize(corelib::quote(text.data(),text.size(),quoted.data()));
    cout<<quoted<<'\n';
}
static size_t width(const Node& node){
    size_t size=1;
    for(auto& child:node.kids) size+=width(child);
    return size;
}
static void printTree(const Node& node){
    printText(node.op);
    printText(node.t.s);
    printText(node.type);
    printText(node.generic);
    cout<<width(node)<<'\n';
    for(auto& child:node.kids) printTree(child);
}
int main(int argc,char**){
    try{
        auto tokens=lex(string(istreambuf_iterator<char>(cin),{}));
        if(argc==2) printTree(Parser{move(tokens)}.block(true));
        else for(const auto& t:tokens) if(!t.s.empty()) printText(t.s);
    }catch(const Error& e){
        cout<<e.code<<'\n';
        return 2;
    }
}
