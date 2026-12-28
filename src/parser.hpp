#pragma once
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cctype>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>
using namespace std;

struct Token {
    string s;
    int line=1, col=1;
};
struct Error { Token at; string code, message; };
[[noreturn]] void fail(Token t,string code,string msg) { throw Error{t,code,msg}; }
bool ident(char c) { return isalpha((unsigned char)c)||c=='_'; }
bool digit(char c) { return c>='0'&&c<='9'; }
bool validUTF(const string& s) {
    size_t i=0;
    while(i<s.size()){
        unsigned char c=s[i++];
        if(c<128) continue;
        int n=c<194?-1:c<224?1:c<240?2:c<245?3:-1;
        if(n<0||i+n>s.size()) return false;
        unsigned char d=s[i];
        if((c==224&&d<160)||(c==237&&d>=160)||(c==240&&d<144)||(c==244&&d>=144)) return false;
        while(n--) if((s[i++]&192)!=128) return false;
    }
    return true;
}
const map<string,int> priority={
    {"|>",1},{"or",2},{"and",3},{"==",4},{"!=",4},{"<",5},{">",5},{"<=",5},{">=",5},
    {"..",6},{"+",7},{"-",7},{"*",8},{"/",8},{"%",8}
};
const set<string> words={"use","type","out","ask","give","when","otherwise","check","times","each",
    "together","loop","wait","stop","break","next","else","true","false","and","or","not","_"};
vector<Token> lex(string s){
    if(!validUTF(s)) fail({},"E001","UTF-8 tidak sah");
    if(s.starts_with("\xef\xbb\xbf")) s.erase(0,3);
    vector<Token> ts;
    vector<char> nesting;
    int line=1,col=1;
    size_t i=0;
    while(i<s.size()){
        size_t start=i;
        Token t{"",line,col};
        char c=s[i++];
        if(c=='\r'&&s[i]=='\n') c=s[i++];
        if(c=='\n'){
            ++line; col=1;
            if(ts.empty()||(!nesting.empty()&&nesting.back()!='{')) continue;
            auto p=ts.back().s;
            if(p=="\n"||p=="{"||p==","||p=="."||priority.count(p)||p=="="||p==":="||p=="::"||p=="=>"||p=="->"||p==":"||p=="not") continue;
            t.s="\n"; ts.push_back(t); continue;
        }
        if(c==' '||c=='\t'){++col;continue;}
        if(c=='/'&&s[i]=='/'){while(i<s.size()&&s[i]!='\n') ++i;continue;}
        if(ident(c)){
            while(ident(s[i])||digit(s[i])) ++i;
        } else if(digit(c)){
            while(digit(s[i])) ++i;
            bool decimal=s[i]=='.'&&digit(s[i+1]);
            if(decimal){++i;while(digit(s[i])) ++i;}
            size_t unit=i;
            while(ident(s[i])||digit(s[i])) ++i;
            auto u=s.substr(unit,i-unit);
            if(!u.empty()&&(decimal||(u!="s"&&u!="ms"))) fail(t,"E001","Unit angka tidak dikenal");
        } else if(c=='"'){
            while(i<s.size()&&s[i]!='"'){
                if(s[i]=='\n'||s[i]=='\r') fail(t,"E001","String melewati akhir baris");
                if(s[i]=='\\'){
                    if(++i>=s.size()||string("\\\"nrt").find(s[i])==string::npos) fail(t,"E001","Escape tidak sah");
                }
                ++i;
            }
            if(i==s.size()) fail(t,"E001","String belum ditutup");
            ++i;
        } else {
            static const set<string> pairs={":=","::","->","=>","|>","..","==","!=","<=",">="};
            if(pairs.count(s.substr(start,2))) ++i;
            else if(string("{}[](),.:=+-*/%<>").find(c)==string::npos) fail(t,"E001","Karakter tidak dikenal");
            if(c=='{'||c=='('||c=='[') nesting.push_back(c);
            if((c=='}'||c==')'||c==']')&&!nesting.empty()) nesting.pop_back();
        }
        t.s=s.substr(start,i-start);
        if(((t.s=="catch"&&ts.size()>1&&ts[ts.size()-2].s=="}")||t.s=="otherwise"||t.s=="else"||t.s=="|>"||t.s=="}")&&!ts.empty()&&ts.back().s=="\n") ts.pop_back();
        if(t.s=="send"||t.s=="unsafe"||t.s=="pub") fail(t,"E020","Fitur di luar Core");
        ts.push_back(t);
        for(char ch:t.s) if((ch&192)!=128) ++col;
    }
    ts.push_back({"",line,col});
    return ts;
}

// A node carries its original token for diagnostics and ordered child nodes.
struct Node {
    string op;
    Token t;
    vector<Node> kids;
    string type;
    string generic;
    Node(string op="",Token t={},vector<Node> kids={},string type=""):op(op),t(t),kids(move(kids)),type(type){}
    const Node& operator[](size_t i) const {return kids.at(i);}
};
struct Depth {
    int& level;
    Depth(int& n,Token t):level(n){if(++level>192) fail(t,"E010","Struktur terlalu dalam");}
    ~Depth(){--level;}
};
struct Parser {
    vector<Token> tokens;
    size_t pos=0;
    bool interactive=false;
    int depth=0;
    Token peek(size_t k=0) const {return tokens[min(pos+k,tokens.size()-1)];}
    Token take(){auto t=peek();if(t.s.empty()) fail(t,"E010","Akhir berkas tidak terduga");++pos;return t;}
    bool eat(string s){if(peek().s!=s) return false;take();return true;}
    void need(string s){if(!eat(s)) fail(peek(),"E010","Diharapkan "+(s=="\n"?string("baris baru"):s));}
    Token name(){
        auto t=take();
        if(!ident(t.s[0])||words.count(t.s)) fail(t,"E010","Nama tidak sah");
        return t;
    }
    string type(){
        Depth guard(depth,peek());
        if(peek().s=="Option"&&peek(1).s=="["){
            take();take();auto element=type();need("]");
            return "Option["+element+"]";
        }
        if(!eat("[")) return name().s;
        string a=type();need("]");return "["+a+"]";
    }
    bool end(){return peek().s==""||peek().s=="\n"||peek().s=="}";}
    Node expr(int minPrec=1,bool header=false){
        Depth guard(depth,peek());
        auto t=take();string s=t.s;
        Node a("lit",t);
        if(s=="("){a=expr();need(")");}
        else if(s=="-"||s=="not") a=Node("unary",t,{expr(9,header)});
        else if(s=="ask"){
            if(peek().s[0]!='"') fail(t,"E010","Prompt perlu string");
            a=Node("ask",t,{Node("lit",take())});
        } else if(s=="["){
            a.op="list";
            if(!eat("]")){do a.kids.push_back(expr());while(eat(","));need("]");}
        } else if(ident(s[0])&&s!="true"&&s!="false"){
            if(words.count(s)) fail(t,"E010","Ekspresi tidak sah");
            a.op="id";
            if(!header&&isupper(s[0])&&eat("{")){
                a.op="new";
                while(!eat("}")){
                    auto f=name();need(":");
                    a.kids.emplace_back("field",f,vector<Node>{expr()});
                    if(peek().s!="}") need("\n");
                }
            }
        } else if(!digit(s[0])&&s[0]!='"'&&s!="true"&&s!="false") fail(t,"E010","Diharapkan ekspresi");
        int last=0;
        for(int count=0;;count++){
            if(count>192) fail(t,"E010","Ekspresi terlalu panjang");
            if(eat(".")){a=Node("field",name(),{a});continue;}
            if(eat("[")){auto b=expr();need("]");a=Node("index",a.t,{a,b});continue;}
            if(eat("(")){
                a=Node("call",a.t,{a});
                if(!eat(")")){do a.kids.push_back(expr());while(eat(","));need(")");}
                continue;
            }
            auto it=priority.find(peek().s);
            if(it==priority.end()||it->second<minPrec) break;
            int p=it->second;
            if(p==last&&p>=4&&p<=6) fail(peek(),"E010","Operator tidak bisa dirangkai");
            last=p;
            auto op=take();
            if(p==1){
                if(eat("out")){a=Node("out",op,{a});break;}
                Node fn("id",name());
                while(eat(".")) fn=Node("field",name(),{fn});
                a=Node("call",fn.t,{fn,a});
                if(eat("(")&&!eat(")")){do a.kids.push_back(expr());while(eat(","));need(")");}
            }else a=Node("binary",op,{a,expr(p+1,header)});
        }
        return a;
    }
    Node block(bool root=false){
        Depth guard(depth,peek());
        Node b(root?"root":"block",peek());
        if(!root) need("{");
        while(root?!peek().s.empty():peek().s!="}"){
            b.kids.push_back(stmt(root));
            if(root?peek().s!="":peek().s!="}") need("\n");
        }
        if(!root) need("}");
        return b;
    }
    bool functionAhead(){
        if(!ident(peek().s[0])) return false;
        size_t start=peek(1).s=="["&&peek(3).s=="]"?4:1;
        if(peek(start).s!="(") return false;
        int n=0;
        for(size_t i=start;!peek(i).s.empty();++i){
            if(peek(i).s=="(") ++n;
            if(peek(i).s==")"&&!--n) return peek(i+1).s=="->"||peek(i+1).s==":";
        }
        return false;
    }
    Node stmt(bool root=false){
        Depth guard(depth,peek());
        Token t=peek();string s=t.s;
        Node a(s,t);
        if(root&&eat("use")) return Node("use",peek().s.starts_with('"')?take():name());
        if(root&&s=="enum"&&peek(2).s=="{"){
            take();a.op="type";a.type="enum";a.t=name();
            if(!isupper(a.t.s[0])) fail(a.t,"E010","Nama enum harus dimulai huruf besar");
            need("{");
            do{
                a.kids.emplace_back("variant",name());
                if(peek().s!="}"&&!eat(",")) need("\n");
            }while(!eat("}"));
            return a;
        }
        if(root&&(eat("type")||(s=="struct"&&peek(2).s=="{"&&eat("struct")))){
            a.op="type";
            a.t=name();
            if(!isupper(a.t.s[0])) fail(a.t,"E010","Nama tipe harus dimulai huruf besar");
            need("{");
            while(!eat("}")){
                Node f("param",name());f.type=type();a.kids.push_back(f);
                if(peek().s!="}") need("\n");
            }
            return a;
        }
        if(root&&!words.count(s)&&functionAhead()){
            a.op="fn";a.t=name();
            if(eat("[")){
                a.generic=name().s;
                if(!isupper(a.generic.front())) fail(t,"E010","Parameter tipe harus dimulai huruf besar");
                need("]");
            }
            need("(");
            if(!eat(")")){
                do{
                    Node p("param",name());
                    if(eat(":")) p.type=type();
                    a.kids.push_back(p);
                }while(eat(","));
                need(")");
            }
            if(eat(":")) a.type=type();
            need("->");
            a.kids.push_back(peek().s=="{"?block():expr());
            return a;
        }
        if(eat("together")){
            auto body=block();
            if(body.kids.empty()||body.kids.size()>16) fail(t,"E020","together memerlukan 1 sampai 16 panggilan");
            for(auto& child:body.kids) if(child.op!="call") fail(child.t,"E010","Tugas harus berupa panggilan");
            return Node("together",t,move(body.kids));
        }
        if(s=="try"&&peek(1).s=="{"){
            take();auto body=block();need("catch");auto id=name();
            return Node("try",t,{move(body),Node("error",id),block()});
        }
        if(s=="raise"&&peek(1).s!="("&&peek(1).s!=":="&&peek(1).s!="="&&peek(1).s!="::"&&peek(1).s!=":"){
            take();return Node("raise",t,{expr()});
        }
        if(eat("out")||eat("wait")){a.kids.push_back(expr());return a;}
        if(eat("give")||eat("stop")){if(!end()) a.kids.push_back(expr());return a;}
        if(eat("next")||eat("break")) return a;
        if(eat("loop")) return Node(s,t,{block()});
        if(eat("when")){
            a.kids.push_back(expr(1,true));a.kids.push_back(block());
            if(eat("otherwise")) a.kids.push_back(block());
            return a;
        }
        if(eat("check")){
            a.kids.push_back(expr(1,true));need("{");
            while(!eat("_")){
                if(eat("}")){
                    a.type="exhaustive";
                    a.kids.emplace_back("block",t);
                    return a;
                }
                Token op=peek();
                if(set<string>{"==","!=","<",">","<=",">="}.count(op.s)) take();else op.s="==";
                auto pattern=expr();need("=>");
                a.kids.emplace_back("arm",op,vector<Node>{pattern,peek().s=="{"?block():stmt()});
                if(peek().s!="}") need("\n");
            }
            need("=>");a.kids.push_back(peek().s=="{"?block():stmt());need("}");
            return a;
        }
        if(peek(1).s==":"||peek(1).s=="::"||peek(1).s==":="){
            a.t=name();
            if(eat(":")) a.type=type();
            if(eat("::")) a.op="const";else{need(":=");a.op="var";}
            if(a.op=="var"&&isupper(a.t.s[0])) fail(t,"E010","Nama variabel harus dimulai huruf kecil atau _");
        }else{
            auto x=expr();
            if(eat("each")){auto id=name();return Node("each",id,{x,block()});}
            if(eat("times")) return Node("times",t,{x,block()});
            if(!eat("=")){
                if(root&&interactive&&x.op!="out") return Node("echo",t,{x});
                if(x.op!="out"&&x.op!="call") fail(t,"E010","Pernyataan tidak sah");
                return x;
            }
            a=Node("set",t,{x});
        }
        a.kids.push_back(expr());
        if(a.op!="const"&&eat("else")) a.kids.push_back(block());
        return a;
    }
};
