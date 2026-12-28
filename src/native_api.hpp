// ABI shared by generated translation units and the precompiled runtime.
using Count = __int128_t;
struct Pos { int line, col; };
struct Value;
struct V {
    Value* p;
    V();
    explicit V(Value);
    V(const V&);
    V& operator=(const V&);
    ~V();
    const char* type() const;
    const char* elementType() const;
    bool truth() const;
    bool failed() const;
    void append(const V&, Pos);
    void push(const V&);
    void put(const char*, const V&);
    Count count(Pos) const;
    V item(Count) const;
};
struct Place {
    Value* p;
    Place field(const char*) const;
    Place index(const V&, Pos) const;
    const char* type() const;
    V read() const;
    void set(const V&) const;
};
struct Frame {
    explicit Frame(Pos);
    ~Frame();
};
V number(const char*, const char*, bool, Pos);
V boolean(bool);
V stringValue(const char*, unsigned long);
V recordValue(const char*);
V listValue(const char*);
V unary(const char*, const V&, Pos);
V binaryOp(const char*, const V&, const V&, Pos);
V builtinCall(const char*, const V&, const V&, bool, Pos);
V ask(const V&, Pos);
void output(const V&, Pos);
void stop(const V&, Pos);
void waitFor(const V&);
void unhandled(Pos);
int launch(void(*)(), const char*);
