#include "native_api.hpp"
#include "engine.hpp"

// No parser, AST or instruction dispatch is needed by generated programs.
// Reuse checked arithmetic, formatting and library contracts from the interpreter.
static Token token(Pos pos, string s = {}) { return {move(s), pos.line, pos.col}; }

V::V(): p(new Value) {}
V::V(Value v): p(new Value(move(v))) {}
V::V(const V& v): V(*v.p) {}
V& V::operator=(const V& v) { *p = *v.p; return *this; }
V::~V() { delete p; }
const char* V::type() const { return p->type.c_str(); }
const char* V::elementType() const {
    static thread_local string hint;
    hint = isList(p->type) ? inner(p->type) : "";
    return hint.c_str();
}
bool V::truth() const { return p->n != 0; }
bool V::failed() const { return p->failed; }
void V::append(const V& x, Pos pos) { p->str += display(*x.p,token(pos)); }
void V::put(const char* name, const V& x) { p->fields[name] = *x.p; }
void V::push(const V& x) {
    if (p->items.empty()) p->type = "[" + x.p->type + "]";
    p->items.push_back(*x.p);
}
Count V::count(Pos pos) const {
    if (p->type=="Range") return p->items[1].n-p->items[0].n+1;
    if (isList(p->type)) return p->items.size();
    if (p->n<0) fail(token(pos),"R304","Jumlah iterasi negatif");
    return p->n;
}
V V::item(Count i) const {
    if (p->type=="Range") return V(Value("Int",p->items[0].n+i));
    return V(p->items.at(i));
}
Place Place::field(const char* name) const { return {&p->fields.at(name)}; }
Place Place::index(const V& i, Pos pos) const {
    if (i.p->n<0 || i.p->n>=Count(p->items.size()))
        fail(token(pos),"R303","Indeks di luar batas");
    return {&p->items[i.p->n]};
}
const char* Place::type() const { return p->type.c_str(); }
V Place::read() const { return V(*p); }
void Place::set(const V& x) const { *p = *x.p; }

static int frames;
Frame::Frame(Pos pos) {
    if (++frames>192) fail(token(pos),"E010","Struktur terlalu dalam");
}
Frame::~Frame() { --frames; }

V number(const char* s, const char* hint, bool neg, Pos pos) {
    return V(numeric(token(pos,s),hint,neg));
}
V boolean(bool b) { return V(Value("Bool",b)); }
V stringValue(const char* s, unsigned long len) { return V(Value("String",0,string(s,len))); }
V recordValue(const char* type) { return V(Value(type)); }
V listValue(const char* type) { return V(Value(type)); }
V unary(const char* op, const V& x, Pos pos) {
    if (*op=='n') return boolean(!x.truth());
    if (x.p->type=="Float") return V(floating(token(pos),-x.p->real));
    return V(checked(token(pos),x.type(),-x.p->n));
}
V binaryOp(const char* op, const V& x, const V& y, Pos pos) {
    return V(binary(token(pos,op),*x.p,*y.p,false));
}
V builtinCall(const char* name,const V& a,const V& b,bool two,Pos pos) {
    Engine library;
    library.checking=false;
    vector<Value> args{*a.p};
    if (two) args.push_back(*b.p);
    return V(library.builtin(name,token(pos),args));
}
V ask(const V& prompt,Pos pos) {
    cout << prompt.p->str << flush;
    string line;
    if (!getline(cin,line)||!validUTF(line)) fail(token(pos),"R305","Masukan gagal");
    if (!cin.eof()&&line.ends_with('\r')) line.pop_back();
    return V(Value("String",0,move(line)));
}
void output(const V& v,Pos pos) {
    if (!(cout << display(*v.p,token(pos)) << '\n')) fail(token(pos),"R305","Output gagal");
}
void stop(const V& v,Pos pos) {
    if (v.p->n<0||v.p->n>125) fail(token(pos),"R307","Status stop tidak sah");
    throw Exit{int(v.p->n)};
}
void waitFor(const V& v) {
    Count n=v.p->n;
    while (n>0) {
        auto ms=min<Count>(n,86400000);
        this_thread::sleep_for(chrono::milliseconds((long long)ms));
        n-=ms;
    }
}
void unhandled(Pos pos) { fail(token(pos),"R306","Operasi gagal"); }
int launch(void (*entry)(),const char* path) {
    try { entry(); return 0; }
    catch (Exit& e) { return e.status; }
    catch (Error& e) {
        cerr<<e.code<<"  "<<path<<':'<<e.at.line<<':'<<e.at.col<<"  "<<e.message<<'\n';
        return e.code[0]=='E'?2:1;
    }
    catch (exception& e) { cerr<<"Kesalahan internal: "<<e.what()<<'\n'; return 1; }
}
