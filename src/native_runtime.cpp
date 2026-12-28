// Freestanding Linux x86-64 runtime. No headers from the host language runtime.
#include "native_api.hpp"
#include "realmath.hpp"
using U=unsigned long;
using I=__int128;
using UI=unsigned __int128;
using Byte=unsigned char;
using V=Cell;
using D=const Args;
struct EnvSlot {char* key;U klen;char* val;U vlen;bool unset;};
struct State {U argc;char** argv;unsigned long long rng;U envCount,envCap;EnvSlot* env;};
static State* ST(){return (State*)0x800000UL;}
#define EXPORT(n) ".byte 0xe9\n.long rt" #n " - . - 4\n"
asm(".pushsection .table,\"ax\"\n" ORKU_OPS(EXPORT) ".popsection\n");
#define OP(n) extern "C" void rt##n(V* f,D* d)
static long sys(long nr,long a=0,long b=0,long c=0,long fourth=0,long fifth=0){
    register long r10 asm("r10")=fourth;
    register long r8 asm("r8")=fifth;
    register long r9 asm("r9")=0;
    asm volatile("syscall":"+a"(nr):"D"(a),"S"(b),"d"(c),"r"(r10),"r"(r8),"r"(r9):"rcx","r11","memory","cc");
    return nr;
}
[[noreturn]] static void quit(int n){sys(60,n);__builtin_unreachable();}
static bool writeAll(long fd,const char* s,U n){
    while(n){
        long k=sys(1,fd,long(s),n);
        if(k==-4) continue;
        if(k<=0) return false;
        s+=k;n-=k;
    }
    return true;
}
static U len(const char* p){U n=0;while(p[n]) ++n;return n;}
static void bytes(char* dst,const char* src,U n){while(n--) *dst++=*src++;}
static int decimal(char* p,U x){
    int n=0;
    do {p[n++]=char('0'+x%10);x/=10;} while(x);
    for(int i=0;i<n/2;i++){char c=p[i];p[i]=p[n-i-1];p[n-i-1]=c;}
    return n;
}
static void logText(const char* s){writeAll(2,s,len(s));}
static void logNum(U n){char b[32];writeAll(2,b,decimal(b,n));}
[[noreturn]] static void error(D* d,const char* code,const char* msg,const char* suffix=""){
    logText(code);logText("  ");logText(d->path);logText(":");logNum(d->line);
    logText(":");logNum(d->col);logText("  ");logText(msg);logText(suffix);logText("\n");
    const char* src=d->source;
    if(src&&d->line>0&&d->col>0){
        const char* p=src;
        long line=1;
        while(line<d->line&&*p){if(*p++=='\n') ++line;}
        if(line==d->line&&*p){
            U n=0;
            while(p[n]&&p[n]!='\n') ++n;
            U shown=n;
            if(shown&&p[shown-1]=='\r') --shown;
            U caret=U(d->col-1);
            if(caret>shown) caret=shown;
            if(shown>240){if(caret>240) caret=240;shown=240;}
            writeAll(2,p,shown);writeAll(2,"\n",1);
            for(U i=0;i<caret;i++) writeAll(2,(i<shown&&p[i]=='\t')?"\t":" ",1);
            writeAll(2,"^\n",2);
        }
    }
    quit(*code=='E'?2:1);
}

// Each call frame owns its slots. Heap blocks are shared until mutation.
// A borrowed address never escapes its assignment or owns the referenced slot.
struct Entry { U key; V value; };
struct Block {U refs,size,capacity;};
static char* data(Block* b){return reinterpret_cast<char*>(b+1);}
static Entry* entries(Block* b){return reinterpret_cast<Entry*>(b+1);}
static void* allocate(U n){
    long p=sys(9,0,n,3,34,-1);
    if(p<0){logText("Orku: memori habis\n");quit(1);}
    return (void*)p;
}
static Block* block(U n){
    auto b=(Block*)allocate(sizeof(Block)+n);
    b->refs=1;b->capacity=n;return b;
}
static void retain(V v){if(v.heap) ++v.heap->refs;}
static void release(V v){
    auto b=v.heap;
    if(!b||--b->refs) return;
    if(v.kind==List||v.kind==Record)
        for(U i=0;i<b->size;i++) release(entries(b)[i].value);
    sys(11,long(b),sizeof(Block)+b->capacity);
}
static void replace(V& dst,V owned){release(dst);dst=owned;}
static void copy(V& dst,V src){retain(src);replace(dst,src);}
static V scalar(U n,int k=I64){return V{n,0,nullptr,nullptr,k,0};}
static V text(const char* s,U n){
    V v=scalar(0,String);v.heap=block(n+1);
    if(n) bytes(data(v.heap),s,n);
    v.heap->size=n;return v;
}
static V failure(){V v{};v.failed=1;return v;}
struct Frame {V* caller;U count,depth,dest;};
extern "C" V* rtEnter(V* f,D* d){
    auto frame=(Frame*)allocate(sizeof(Frame)+sizeof(V)*d->imm);
    U depth=f?((Frame*)f)[-1].depth+1:0;
    if(depth>192) error(d,"E010","Struktur terlalu dalam");
    *frame={f,d->imm,depth,U(d->dst)};
    auto slots=(V*)(frame+1);
    for(int i=0;i<d->b;i++) copy(slots[i],f[d->a+i]);
    return slots;
}
extern "C" V* rtLeave(V* f,D* d){
    auto frame=((Frame*)f)-1;
    V* caller=frame->caller;
    if(!caller) quit(0);
    if(d->a>=0) copy(caller[frame->dest],f[d->a]);
    for(U i=0;i<frame->count;i++) release(f[i]);
    sys(11,long(frame),sizeof(Frame)+frame->count*sizeof(V));
    return caller;
}
OP(InitArgs){
    (void)d;
    auto sp=(U*)f;
    State* st=ST();
    st->argc=sp[0];
    st->argv=(char**)&sp[1];
    st->rng=0x9E3779B97F4A7C15ULL;
    st->envCount=0;st->envCap=0;st->env=nullptr;
}
OP(Literal){replace(f[d->dst],scalar(d->imm,d->mode));}
OP(Text){replace(f[d->dst],text((const char*)d->imm,d->a));}
OP(Copy){copy(f[d->dst],f[d->a]);}
OP(Collection){
    V v=scalar(0,d->mode);
    v.heap=block(sizeof(Entry)*d->a);replace(f[d->dst],v);
}
OP(Put){
    Block* b=f[d->dst].heap;
    auto& e=entries(b)[b->size++];e.key=d->imm;copy(e.value,f[d->a]);
}
static V& at(V& v,V* f,D* d,bool writing){
    auto b=v.heap;
    U i=0;
    if(d->b<0){
        while(i<b->size&&entries(b)[i].key!=d->imm) ++i;
    }else i=f[d->b].bits;
    if(i>=b->size) error(d,"R303","Indeks di luar batas");
    if(writing&&b->refs>1){
        auto fresh=block(b->capacity);
        fresh->size=b->size;
        for(U j=0;j<b->size;j++){
            entries(fresh)[j]=entries(b)[j];
            retain(entries(fresh)[j].value);
        }
        --b->refs;v.heap=b=fresh;
    }
    return entries(b)[i].value;
}
OP(Get){copy(f[d->dst],at(f[d->a],f,d,false));}
OP(Address){
    V* v=&f[d->a];
    if(v->ref) v=v->ref;
    if(d->mode) v=&at(*v,f,d,true);
    V addr{};addr.ref=v;replace(f[d->dst],addr);
}
OP(Store){copy(*f[d->dst].ref,f[d->a]);}
OP(Load){
    V* p=f[d->a].ref;
    if(!p) error(d,"E200","Alamat tidak sah");
    copy(f[d->dst],*p);
}
static I integer(V v){return v.kind>100?I(v.bits):I(long(v.bits));}
static const char* typeName(int k){
    switch(k){
        case I8:return "i8";case I16:return "i16";case I32:return "i32";
        case U8:return "u8";case U16:return "u16";case U32:return "u32";case U64:return "u64";
        default:return "Int";
    }
}
static V checked(I n,int k,D* d){
    I limit=I(1)<<(k>100?k-100:k-1);
    if(n>=limit||n<(k>100?0:-limit)) error(d,"R302","Angka di luar jangkauan ",typeName(k));
    return scalar(U(n),k);
}
static double real(V v){return __builtin_bit_cast(double,v.bits);}
static V floating(double x,D* d){
    if(!__builtin_isfinite(x)) error(d,"R302","Float tidak finit");
    return scalar(__builtin_bit_cast(U,x),Float);
}
OP(Neg){
    V v=f[d->a];
    replace(f[d->dst],v.kind==Bool?scalar(!v.bits,Bool):
        v.kind==Float?floating(-real(v),d):checked(-integer(v),v.kind,d));
}
static V operation(V a,V b,D* d){
    int op=d->mode;
    if(op==Span){V v=scalar(a.bits,Range);v.end=b.bits;return v;}
    if(a.kind==String){
        U m=a.heap->size,n=b.heap->size;
        auto x=data(a.heap),y=data(b.heap);
        if(op==Add){
            V v=scalar(0,String);v.heap=block(m+n+1);v.heap->size=m+n;
            bytes(data(v.heap),x,m);bytes(data(v.heap)+m,y,n);return v;
        }
        bool eq=m==n;
        for(U i=0;eq&&i<m;i++) eq=x[i]==y[i];
        return scalar(op==Equal?eq:!eq,Bool);
    }
    if(op>=Equal){
        auto cmp=[op](auto x,auto y){
            return op==Equal?x==y:op==NotEqual?x!=y:op==Less?x<y:
                   op==LessEq?x<=y:op==Greater?x>y:x>=y;
        };
        return scalar(a.kind==Float?cmp(real(a),real(b)):cmp(integer(a),integer(b)),Bool);
    }
    if((op==Div||op==Rem)&&(b.kind==Float?real(b)==0:!b.bits))
        error(d,"R301","Pembagi nol");
    if(a.kind==Float){
        double x=real(a),y=real(b);
        return floating(op==Add?x+y:op==Sub?x-y:op==Mul?x*y:x/y,d);
    }
    I x=integer(a),y=integer(b),z;
    if(op==Mul){
        if(__builtin_mul_overflow(x,y,&z)) error(d,"R302","Overflow perkalian");
    }else if(op==Add) z=x+y;
    else if(op==Sub) z=x-y;
    else if(a.kind>100) z=op==Div?a.bits/b.bits:a.bits%b.bits;
    else if(a.bits==(1UL<<63)&&long(b.bits)==-1) z=op==Div?I(1)<<63:0;
    else z=op==Div?long(a.bits)/long(b.bits):long(a.bits)%long(b.bits);
    return checked(z,a.kind,d);
}
OP(Binary){replace(f[d->dst],operation(f[d->a],f[d->b],d));}
OP(Iter){
    V x=f[d->a];
    if(x.kind==I64&&long(x.bits)<0) error(d,"R304","Jumlah iterasi negatif");
    V it=scalar(0);
    if(x.kind==Range){it.bits=x.bits;it.end=x.end;it.failed=long(x.bits)>long(x.end);}
    else{U count=x.kind==List?x.heap->size:x.bits;it.end=count-1;it.failed=!count;}
    replace(f[d->dst],it);
}
extern "C" long rtAdvance(V* f,D* d){
    V& it=f[d->b];
    if(it.failed) return 0;
    if(d->dst>=0){
        V v=f[d->a];
        if(v.kind==Range) replace(f[d->dst],scalar(it.bits));
        else copy(f[d->dst],entries(v.heap)[it.bits].value);
    }
    if(it.bits==it.end) it.failed=1;else ++it.bits;
    return 1;
}
#include "decimal.hpp"
static bool bufReserve(V& v,U extra){
    Block* b=v.heap;
    if(extra>U(-1)-b->size){logText("Orku: memori habis\n");quit(1);}
    U need=b->size+extra;
    if(need<=b->capacity) return true;
    U cap=b->capacity?b->capacity:64;
    while(cap<need){
        if(cap>U(-1)/2){cap=need;break;}
        cap*=2;
    }
    Block* nb=block(cap);
    nb->size=b->size;
    if(b->size) bytes(data(nb),data(b),b->size);
    sys(11,long(b),sizeof(Block)+b->capacity);
    v.heap=nb;
    return true;
}
static void bufAppend(V& v,const char* s,U n){
    if(!n) return;
    bufReserve(v,n);
    bytes(data(v.heap)+v.heap->size,s,n);
    v.heap->size+=n;
}
static void bufChar(V& v,char c){bufAppend(v,&c,1);}
static void jsonEscape(V& out,const char* s,U n){
    static const char* hx="0123456789abcdef";
    bufChar(out,'"');
    for(U i=0;i<n;i++){
        unsigned char c=(unsigned char)s[i];
        if(c=='"') bufAppend(out,"\\\"",2);
        else if(c=='\\') bufAppend(out,"\\\\",2);
        else if(c=='\b') bufAppend(out,"\\b",2);
        else if(c=='\f') bufAppend(out,"\\f",2);
        else if(c=='\n') bufAppend(out,"\\n",2);
        else if(c=='\r') bufAppend(out,"\\r",2);
        else if(c=='\t') bufAppend(out,"\\t",2);
        else if(c<0x20){
            char esc[6]={'\\','u','0','0',hx[c>>4],hx[c&15]};
            bufAppend(out,esc,6);
        }else bufChar(out,(char)c);
    }
    bufChar(out,'"');
}
static void jsonWrite(V& out,V v,int depth){
    if(depth>128){bufAppend(out,"null",4);return;}
    if(v.kind==JsonNull){bufAppend(out,"null",4);return;}
    if(v.kind==Bool){if(v.bits) bufAppend(out,"true",4);else bufAppend(out,"false",5);return;}
    if(v.kind==String){jsonEscape(out,data(v.heap),v.heap->size);return;}
    if(v.kind==Float){
        char num[1450];
        U n=U(formatFloat(num,v.bits));
        bufAppend(out,num,n);
        return;
    }
    if(v.kind==List){
        Block* b=v.heap;
        if(v.end==1){
            bufChar(out,'{');
            for(U i=0;i+1<b->size;i+=2){
                if(i) bufChar(out,',');
                V key=entries(b)[i].value;
                jsonEscape(out,data(key.heap),key.heap->size);
                bufChar(out,':');
                jsonWrite(out,entries(b)[i+1].value,depth+1);
            }
            bufChar(out,'}');
        }else{
            bufChar(out,'[');
            for(U i=0;i<b->size;i++){
                if(i) bufChar(out,',');
                jsonWrite(out,entries(b)[i].value,depth+1);
            }
            bufChar(out,']');
        }
        return;
    }
    if(v.kind>100||v.kind==I64||v.kind==I8||v.kind==I16||v.kind==I32){
        I x=integer(v);
        if(x<0) bufChar(out,'-');
        char num[32];
        int n=decimal(num,x<0?U(-x):U(x));
        bufAppend(out,num,U(n));
        return;
    }
    bufAppend(out,"null",4);
}
static V jsonStringify(V v){
    V out=scalar(0,String);
    out.heap=block(64);out.heap->size=0;
    jsonWrite(out,v,0);
    return out;
}
static V format(V v){
    if(v.kind==String){retain(v);return v;}
    if(v.kind==JsonNull||v.kind==Json||v.kind==List) return jsonStringify(v);
    if(v.kind==Bool) return v.bits?text("true",4):text("false",5);
    char buf[1450];
    if(v.kind==Float) return text(buf,formatFloat(buf,v.bits));
    bool negative=integer(v)<0;
    int n=0;
    if(negative) buf[n++]='-';
    n+=decimal(buf+n,negative?-v.bits:v.bits);
    if(v.kind==Duration){buf[n++]='m';buf[n++]='s';}
    return text(buf,n);
}
OP(Format){replace(f[d->dst],format(f[d->a]));}
OP(Print){
    V v=format(f[d->a]);
    if(!writeAll(1,data(v.heap),v.heap->size)||!writeAll(1,"\n",1))
        error(d,"R305","Output gagal");
    release(v);
}
static bool utf8(const char* s,U size){
    for(U i=0;i<size;){
        Byte c=s[i++];
        if(c<128) continue;
        if(c<194||c>244||i==size) return false;
        Byte b=s[i];
        if((c==224&&b<160)||(c==237&&b>=160)||(c==240&&b<144)||(c==244&&b>=144)) return false;
        for(int k=c<224?1:c<240?2:3;k;k--) if(i==size||(s[i++]&192)!=128) return false;
    }
    return true;
}
static V input(long fd,bool line){
    Block* b=block(4096);
    V value=scalar(0,String);value.heap=b;
    bool bad=false;
    while(true){
        if(b->size+1==b->capacity){
            auto next=block(2*b->capacity);
            bytes(data(next),data(b),b->size);next->size=b->size;
            release(value);value.heap=b=next;
        }
        auto dst=data(b)+b->size;
        long n=sys(0,fd,long(dst),line?1:b->capacity-b->size-1);
        if(n==-4) continue;
        if(n<=0){bad=n<0||(line&&!b->size);break;}
        if(line&&*dst=='\n'){
            if(b->size&&dst[-1]=='\r') --b->size;
            data(b)[b->size]=0;break;
        }
        b->size+=n;
    }
    if(bad||!utf8(data(b),b->size)){release(value);return failure();}
    return value;
}
OP(Read){
    auto b=f[d->a].heap;
    if(!writeAll(1,data(b),b->size)) error(d,"R305","Output gagal");
    V x=input(0,true);
    if(x.failed) error(d,"R305","Masukan gagal");
    replace(f[d->dst],x);
}
static V parse(Block* b){
    const char* s=data(b);
    bool neg=*s=='-';
    U i=neg||*s=='+';
    if(i>=b->size) return failure();
    U n=0;
    for(;i<b->size;i++){
        U digit=s[i]-'0';
        if(digit>9||n>((1UL<<63)-1+neg-digit)/10) return failure();
        n=n*10+digit;
    }
    return scalar(neg?-n:n);
}
static V failedKind(int kind){V v=scalar(0,kind);v.failed=1;return v;}
static bool matchAt(const char* s,const char* p,U n){
    for(U i=0;i<n;i++) if(s[i]!=p[i]) return false;
    return true;
}
static bool hasNul(Block* b){
    const char* s=data(b);
    for(U i=0;i<b->size;i++) if(!s[i]) return true;
    return false;
}
static bool containsBytes(Block* a,Block* b){
    if(!b->size) return true;
    if(b->size>a->size) return false;
    const char* s=data(a);const char* p=data(b);
    for(U i=0;i+b->size<=a->size;i++) if(matchAt(s+i,p,b->size)) return true;
    return false;
}
static bool startsBytes(Block* a,Block* b){
    return b->size<=a->size&&matchAt(data(a),data(b),b->size);
}
static bool endsBytes(Block* a,Block* b){
    return b->size<=a->size&&matchAt(data(a)+a->size-b->size,data(b),b->size);
}
static bool spaceByte(char c){
    return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';
}
static V trimText(Block* a){
    const char* s=data(a);U i=0,j=a->size;
    while(i<j&&spaceByte(s[i])) ++i;
    while(j>i&&spaceByte(s[j-1])) --j;
    return text(s+i,j-i);
}
static V caseText(Block* a,bool upper){
    V v=text(data(a),a->size);
    char* s=data(v.heap);
    for(U i=0;i<a->size;i++){
        unsigned char c=(unsigned char)s[i];
        if(upper&&c>='a'&&c<='z') s[i]=char(c-32);
        else if(!upper&&c>='A'&&c<='Z') s[i]=char(c+32);
    }
    return v;
}
static V splitText(Block* a,Block* sep){
    if(!sep->size) return failedKind(List);
    const char* s=data(a);const char* p=data(sep);
    U n=a->size,m=sep->size,count=1;
    for(U i=0;i+m<=n;){
        if(matchAt(s+i,p,m)){++count;i+=m;}else ++i;
    }
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*count);
    U start=0,idx=0;
    while(true){
        U i=idx;
        while(i+m<=n&&!matchAt(s+i,p,m)) ++i;
        auto& e=entries(v.heap)[v.heap->size++];e.key=v.heap->size-1;
        if(i+m>n){e.value=text(s+start,n-start);break;}
        e.value=text(s+start,i-start);
        idx=i+m;start=idx;
    }
    return v;
}
static V joinText(Block* list,Block* sep,D* d){
    UI total=0;U count=list->size;
    for(U i=0;i<count;i++){
        if(i) total+=sep->size;
        total+=entries(list)[i].value.heap->size;
        if(total>=(UI(1)<<64)) error(d,"R302","String terlalu besar");
    }
    U outN=U(total);
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);U pos=0;
    for(U i=0;i<count;i++){
        if(i){bytes(dst+pos,data(sep),sep->size);pos+=sep->size;}
        Block* item=entries(list)[i].value.heap;
        bytes(dst+pos,data(item),item->size);pos+=item->size;
    }
    return v;
}
static V replaceText(Block* src,Block* old,Block* fresh,D* d){
    const char* s=data(src);U n=src->size;
    if(!old->size) return text(s,n);
    const char* p=data(old);U m=old->size;
    const char* q=data(fresh);U k=fresh->size;
    U matches=0;
    for(U i=0;i+m<=n;){
        if(matchAt(s+i,p,m)){++matches;i+=m;}else ++i;
    }
    if(!matches) return text(s,n);
    UI total=UI(n)-UI(matches)*UI(m)+UI(matches)*UI(k);
    if(total>=(UI(1)<<64)) error(d,"R302","String terlalu besar");
    U outN=U(total);
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);U pos=0,start=0,i=0;
    while(i+m<=n){
        if(matchAt(s+i,p,m)){
            U chunk=i-start;bytes(dst+pos,s+start,chunk);pos+=chunk;
            bytes(dst+pos,q,k);pos+=k;
            i+=m;start=i;
        }else ++i;
    }
    U chunk=n-start;bytes(dst+pos,s+start,chunk);pos+=chunk;
    return v;
}
static U magnitude(V v){I x=integer(v);return x<0?U(-x):U(x);}
static U gcdU(U a,U b){while(b){U r=a%b;a=b;b=r;}return a;}
static V existsFile(Block* path){
    if(hasNul(path)) return scalar(0,Bool);
    return scalar(sys(21,long(data(path)),0)==0,Bool);
}
static V writeFile(Block* path,Block* content,bool append){
    if(hasNul(path)) return failedKind(Bool);
    long flags=1|64|(append?1024:512);
    long fd=sys(2,long(data(path)),flags,420);
    if(fd<0) return failedKind(Bool);
    bool ok=writeAll(fd,data(content),content->size);
    long closed=sys(3,fd);
    return ok&&closed==0?scalar(1,Bool):failedKind(Bool);
}
static V timeValue(int clock,D* d){
    long ts[2]={0,0};
    if(sys(228,clock,long(ts))<0) error(d,"R302","Waktu gagal");
    U sec=U(ts[0]),nsec=U(ts[1]);
    if(sec>=(U(-1))/1000) error(d,"R302","Waktu di luar jangkauan");
    U ms=sec*1000+nsec/1000000;
    if(ms>=(U(1)<<63)) error(d,"R302","Waktu di luar jangkauan");
    return scalar(ms);
}
static V listCopy(Block* a){
    U n=a->size;V v=scalar(0,List);v.heap=block(sizeof(Entry)*n);v.heap->size=n;
    for(U i=0;i<n;i++){
        auto& e=entries(v.heap)[i];e.key=i;e.value=entries(a)[i].value;retain(e.value);
    }
    return v;
}
static V listReverse(Block* a){
    U n=a->size;V v=scalar(0,List);v.heap=block(sizeof(Entry)*n);v.heap->size=n;
    for(U i=0;i<n;i++){
        auto& e=entries(v.heap)[i];e.key=i;e.value=entries(a)[n-1-i].value;retain(e.value);
    }
    return v;
}
static V listAppend(Block* a,V item){
    U n=a->size;V v=scalar(0,List);v.heap=block(sizeof(Entry)*(n+1));v.heap->size=n+1;
    for(U i=0;i<n;i++){
        auto& e=entries(v.heap)[i];e.key=i;e.value=entries(a)[i].value;retain(e.value);
    }
    auto& e=entries(v.heap)[n];e.key=n;e.value=item;retain(e.value);
    return v;
}
static V listSlice(Block* a,V start,V end){
    U n=a->size;long lo=long(start.bits),hi=long(end.bits);
    if(lo<0||hi<lo||hi>long(n)) return failedKind(List);
    U count=U(hi-lo);
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*count);v.heap->size=count;
    for(U i=0;i<count;i++){
        auto& e=entries(v.heap)[i];e.key=i;e.value=entries(a)[U(lo)+i].value;retain(e.value);
    }
    return v;
}
static V listSortInt(Block* a){
    V v=listCopy(a);U n=v.heap->size;Entry* es=entries(v.heap);
    for(U i=1;i<n;i++){
        Entry key=es[i];U j=i;
        while(j>0&&integer(es[j-1].value)>integer(key.value)){es[j]=es[j-1];--j;}
        es[j]=key;
    }
    return v;
}
static int textOrder(V a,V b){
    Block* x=a.heap;Block* y=b.heap;
    U n=x->size<y->size?x->size:y->size;
    const char* p=data(x);const char* q=data(y);
    for(U i=0;i<n;i++){
        if(p[i]!=q[i]) return (unsigned char)p[i]<(unsigned char)q[i]?-1:1;
    }
    return x->size==y->size?0:x->size<y->size?-1:1;
}
static V listSortString(Block* a){
    V v=listCopy(a);U n=v.heap->size;Entry* es=entries(v.heap);
    for(U i=1;i<n;i++){
        Entry key=es[i];U j=i;
        while(j>0&&textOrder(es[j-1].value,key.value)>0){es[j]=es[j-1];--j;}
        es[j]=key;
    }
    return v;
}
static bool valueEqual(V a,V b){
    if(a.kind==String)
        return a.heap->size==b.heap->size&&matchAt(data(a.heap),data(b.heap),a.heap->size);
    if(a.kind==Float) return real(a)==real(b);
    return integer(a)==integer(b);
}
static V joinPath(Block* a,Block* b){
    const char* x=data(a);const char* y=data(b);U xn=a->size,yn=b->size;
    if(!xn) return text(y,yn);
    if(!yn) return text(x,xn);
    bool xs=x[xn-1]=='/',ys=y[0]=='/';
    U skip=(xs&&ys)?1:0,sep=(!xs&&!ys)?1:0;
    U outN=xn+sep+(yn-skip);
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);U pos=0;
    bytes(dst,x,xn);pos=xn;
    if(sep) dst[pos++]='/';
    bytes(dst+pos,y+skip,yn-skip);
    return v;
}
static V dirnamePath(Block* a){
    const char* s=data(a);U n=a->size,p=n;
    while(p>0&&s[p-1]!='/') --p;
    if(p==0) return text(".",1);
    if(p==1) return text("/",1);
    return text(s,p-1);
}
static V basenamePath(Block* a){
    const char* s=data(a);U n=a->size,p=n;
    while(p>0&&s[p-1]!='/') --p;
    return text(s+p,n-p);
}
static V extPath(Block* a){
    const char* s=data(a);U n=a->size,base=0,dot=n;
    for(U i=0;i<n;i++) if(s[i]=='/') base=i+1;
    for(U i=n;i>base;i--) if(s[i-1]=='.'){dot=i-1;break;}
    if(dot==n||dot==base) return text("",0);
    return text(s+dot,n-dot);
}
static V envValue(Block* name){
    U nl=name->size;
    if(!nl||hasNul(name)) return failedKind(String);
    const char* n=data(name);
    for(U i=0;i<nl;i++) if(n[i]=='=') return failedKind(String);
    for(U i=0;i<ST()->envCount;i++){
        EnvSlot& e=ST()->env[i];
        if(e.klen==nl&&matchAt(e.key,n,nl)){
            if(e.unset) return failedKind(String);
            if(!utf8(e.val,e.vlen)) return failedKind(String);
            return text(e.val,e.vlen);
        }
    }
    long fd=sys(2,long("/proc/self/environ"),0);
    if(fd<0) return failedKind(String);
    V content=scalar(0,String);
    Block* b=block(8192);content.heap=b;
    bool bad=false;
    while(true){
        if(b->size==b->capacity){
            auto next=block(2*b->capacity);
            bytes(data(next),data(b),b->size);next->size=b->size;
            sys(11,long(b),sizeof(Block)+b->capacity);
            b=next;content.heap=b;
        }
        long r=sys(0,fd,long(data(b)+b->size),b->capacity-b->size);
        if(r==-4) continue;
        if(r<0){bad=true;break;}
        if(r==0) break;
        b->size+=U(r);
    }
    sys(3,fd);
    if(bad){release(content);return failedKind(String);}
    const char* s=data(b);U total=b->size,pos=0;
    V result=failedKind(String);
    while(pos<total){
        U end=pos;
        while(end<total&&s[end]) ++end;
        if(end-pos>nl&&matchAt(s+pos,n,nl)&&s[pos+nl]=='='){
            const char* val=s+pos+nl+1;U vlen=end-(pos+nl+1);
            if(utf8(val,vlen)) result=text(val,vlen);
            break;
        }
        pos=end+1;
    }
    release(content);
    return result;
}
static V cwdValue(){
    Block* b=block(4096);
    long r=sys(79,long(data(b)),b->capacity);
    if(r<0){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
    const char* s=data(b);U n=0;
    // getcwd writes a NUL-terminated path; size starts zero, so scan directly.
    while(n<4095&&s[n]) ++n;
    if(!utf8(s,n)){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
    V v=text(s,n);
    sys(11,long(b),sizeof(Block)+b->capacity);
    return v;
}
static char hexDigit(U x){return char(x<10?'0'+x:'a'+(x-10));}
static V hexEncode(Block* a,D* d){
    U n=a->size;
    if(n>(U(-1))/2) error(d,"R302","String terlalu besar");
    V v=scalar(0,String);v.heap=block(2*n+1);v.heap->size=2*n;
    const Byte* s=(const Byte*)data(a);char* dst=data(v.heap);
    for(U i=0;i<n;i++){dst[2*i]=hexDigit(s[i]>>4);dst[2*i+1]=hexDigit(s[i]&15);}
    return v;
}
static int hexNibble(char c){
    if(c>='0'&&c<='9') return c-'0';
    if(c>='a'&&c<='f') return c-'a'+10;
    if(c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
static V hexDecode(Block* a){
    U n=a->size;
    if(n%2) return failedKind(String);
    U outN=n/2;
    Block* b=block(outN+1);
    char* dst=data(b);const char* s=data(a);
    for(U i=0;i<outN;i++){
        int hi=hexNibble(s[2*i]),lo=hexNibble(s[2*i+1]);
        if(hi<0||lo<0){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
        dst[i]=char((hi<<4)|lo);
    }
    if(!utf8(dst,outN)){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
    V v=scalar(0,String);v.heap=b;b->size=outN;return v;
}
static V removeFile(Block* path){
    if(hasNul(path)) return failedKind(Bool);
    return sys(87,long(data(path)))==0?scalar(1,Bool):failedKind(Bool);
}
static bool statPath(Block* path,U& size,unsigned& mode,bool follow=true){
    if(hasNul(path)) return false;
    alignas(16) char st[144];
    if(sys(follow?4:6,long(data(path)),long(st))!=0) return false;
    mode=0;
    for(int i=0;i<4;i++) mode|=((unsigned char)st[24+i])<<(8*i);
    size=0;
    for(int i=0;i<8;i++) size|=U((unsigned char)st[48+i])<<(8*i);
    return true;
}
static V isDirFile(Block* path){
    U size=0;unsigned mode=0;
    if(!statPath(path,size,mode)) return scalar(0,Bool);
    return scalar((mode&0170000)==0040000,Bool);
}
static V sizeFile(Block* path){
    U size=0;unsigned mode=0;
    if(!statPath(path,size,mode)||(mode&0170000)!=0100000||size>=(U(1)<<63))
        return failedKind(I64);
    return scalar(size);
}
static V renameFile(Block* from,Block* to){
    if(hasNul(from)||hasNul(to)) return failedKind(Bool);
    return sys(82,long(data(from)),long(data(to)))==0?scalar(1,Bool):failedKind(Bool);
}
static V copyFile(Block* src,Block* dst){
    if(hasNul(src)||hasNul(dst)) return failedKind(Bool);
    U size=0;unsigned mode=0;
    if(!statPath(src,size,mode,true)||(mode&0170000)!=0100000) return failedKind(Bool);
    long in=sys(2,long(data(src)));
    if(in<0) return failedKind(Bool);
    long out=sys(2,long(data(dst)),1|64|512,420);
    if(out<0){sys(3,in);return failedKind(Bool);}
    bool ok=true;
    char buf[4096];
    while(ok){
        long n=sys(0,in,long(buf),sizeof buf);
        if(n==-4) continue;
        if(n<0){ok=false;break;}
        if(n==0) break;
        if(!writeAll(out,buf,n)){ok=false;break;}
    }
    if(sys(3,in)!=0) ok=false;
    if(sys(3,out)!=0) ok=false;
    return ok?scalar(1,Bool):failedKind(Bool);
}
static V powInt(V base,V exp,D* d){
    I e=integer(exp);
    if(e<0) error(d,"R302","Eksponen negatif");
    long long b=(long long)integer(base),result=1;
    while(e>0){
        if(e&1){
            if(__builtin_mul_overflow(result,b,&result)) error(d,"R302","Overflow pangkat");
        }
        e>>=1;
        if(e&&__builtin_mul_overflow(b,b,&b)) error(d,"R302","Overflow pangkat");
    }
    return scalar(U(result),I64);
}
static V isqrtInt(V a,D* d){
    I x=integer(a);
    if(x<0) error(d,"R302","Angka negatif");
    U n=U(x),lo=0,hi=U(1)<<32;
    while(lo<hi){
        U mid=(lo+hi+1)/2;
        if(mid<=n/mid) lo=mid;else hi=mid-1;
    }
    return scalar(lo);
}
static U findBytes(const char* s,U n,const char* p,U m){
    if(!m) return 0;
    if(m>n) return U(-1);
    for(U i=0;i+m<=n;i++) if(matchAt(s+i,p,m)) return i;
    return U(-1);
}
static V textIndexOf(Block* a,Block* needle){
    U pos=findBytes(data(a),a->size,data(needle),needle->size);
    if(pos==U(-1)) return scalar(-1);
    const char* s=data(a);U idx=0;
    for(U i=0;i<pos;i++) idx+=(s[i]&192)!=128;
    return scalar(idx);
}
static V textCount(Block* a,Block* needle){
    U m=needle->size;
    if(!m) return scalar(0);
    const char* s=data(a);const char* p=data(needle);
    U n=a->size,count=0,pos=0;
    while(pos+m<=n){
        if(matchAt(s+pos,p,m)){++count;pos+=m;}else ++pos;
    }
    return scalar(count);
}
static V textChars(Block* a){
    const char* s=data(a);U n=a->size,count=0;
    for(U i=0;i<n;i++) count+=(s[i]&192)!=128;
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*count);v.heap->size=0;
    U i=0;
    while(i<n){
        U len=((unsigned char)s[i])<128?1:((unsigned char)s[i])<224?2:((unsigned char)s[i])<240?3:4;
        if(i+len>n) len=n-i;
        auto& e=entries(v.heap)[v.heap->size];e.key=v.heap->size;e.value=text(s+i,len);
        ++v.heap->size;i+=len;
    }
    return v;
}
static void listPush(V& list,V item){
    U count=list.heap->size;
    if(count+1>list.heap->capacity/sizeof(Entry)){
        U cap=list.heap->capacity?list.heap->capacity:sizeof(Entry)*8;
        while(cap<sizeof(Entry)*(count+1)){
            if(cap>U(-1)/2){logText("Orku: memori habis\n");quit(1);}
            cap*=2;
        }
        Block* nb=block(cap);
        nb->size=count;
        if(count) bytes((char*)entries(nb),(char*)entries(list.heap),count*sizeof(Entry));
        sys(11,long(list.heap),sizeof(Block)+list.heap->capacity);
        list.heap=nb;
    }
    auto& e=entries(list.heap)[count];
    e.key=count;e.value=item;
    list.heap->size=count+1;
}
static V textRepeat(Block* a,V count,D* d){
    I c=integer(count);
    if(c<0) error(d,"R304","Jumlah pengulangan negatif");
    U n=a->size,m=U(c);
    if(!n||!m) return text("",0);
    if(m>U(-1)/n) error(d,"R302","String terlalu besar");
    U outN=n*m;
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);const char* s=data(a);
    for(U k=0;k<m;k++) bytes(dst+k*n,s,n);
    return v;
}
static V textSlice(Block* s,V lo,V hi){
    I l=integer(lo),h=integer(hi);
    const char* p=data(s);U n=s->size,total=0;
    for(U i=0;i<n;i++) total+=(p[i]&192)!=128;
    if(l<0) l+=I(total);
    if(h<0) h+=I(total);
    if(l<0||h<l||U(h)>total) return failedKind(String);
    U start=n,end=n,cp=0;
    for(U i=0;i<n;i++){
        if((p[i]&192)==128) continue;
        if(cp==U(l)) start=i;
        if(cp==U(h)){end=i;break;}
        ++cp;
    }
    U len=end-start;
    V v=scalar(0,String);v.heap=block(len+1);v.heap->size=len;
    if(len) bytes(data(v.heap),p+start,len);
    return v;
}
static V textLines(Block* s){
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*8);v.heap->size=0;
    const char* p=data(s);U n=s->size;
    if(!n) return v;
    U start=0;
    while(start<n){
        U nl=start;
        while(nl<n&&p[nl]!='\n') ++nl;
        U len=nl-start;
        if(len&&p[start+len-1]=='\r') --len;
        listPush(v,text(p+start,len));
        start=nl+1;
    }
    return v;
}
static V textPad(Block* s,V width,V* f,D* d,bool start){
    I w=integer(width);
    if(w<0) return failedKind(String);
    const char* p=data(s);
    U cur=0;
    for(U i=0;i<s->size;i++) cur+=(p[i]&192)!=128;
    if(w<=I(cur)){
        V v=scalar(0,String);v.heap=block(s->size+1);v.heap->size=s->size;
        if(s->size) bytes(data(v.heap),p,s->size);
        return v;
    }
    const char* fp=" ";U fn=1;
    if(d->c>=0){
        if(!f[d->c].heap||!f[d->c].heap->size) return failedKind(String);
        fp=data(f[d->c].heap);fn=f[d->c].heap->size;
    }
    U need=U(w)-cur;
    V pad=scalar(0,String);pad.heap=block(64);pad.heap->size=0;
    U pos=0,added=0;
    while(added<need){
        U n=((unsigned char)fp[pos])<128?1:((unsigned char)fp[pos])<224?2:((unsigned char)fp[pos])<240?3:4;
        if(pos+n>fn) n=fn-pos;
        bufAppend(pad,fp+pos,n);
        pos+=n;if(pos>=fn) pos=0;
        ++added;
    }
    U pn=pad.heap->size;
    if(pn>U(-1)-s->size){release(pad);return failedKind(String);}
    U total=pn+s->size;
    V v=scalar(0,String);v.heap=block(total+1);v.heap->size=total;
    char* dst=data(v.heap);
    if(start){
        if(pn) bytes(dst,data(pad.heap),pn);
        if(s->size) bytes(dst+pn,p,s->size);
    }else{
        if(s->size) bytes(dst,p,s->size);
        if(pn) bytes(dst+s->size,data(pad.heap),pn);
    }
    release(pad);
    return v;
}
static bool isWordSpace(char c){
    return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\v'||c=='\f';
}
static V textWords(Block* s){
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*8);v.heap->size=0;
    const char* p=data(s);U n=s->size,i=0;
    while(i<n){
        while(i<n&&isWordSpace(p[i])) ++i;
        U j=i;
        while(j<n&&!isWordSpace(p[j])) ++j;
        if(j>i) listPush(v,text(p+i,j-i));
        i=j;
    }
    return v;
}
static V fileLines(Block* path){
    if(hasNul(path)) return failedKind(List);
    long fd=sys(2,long(data(path)));
    if(fd<0) return failedKind(List);
    V content=input(fd,false);
    sys(3,fd);
    if(content.failed) return failedKind(List);
    V r=textLines(content.heap);
    release(content);
    return r;
}
static V listConcat(Block* a,Block* b){
    U an=a->size,bn=b->size,count=an+bn;
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*count);v.heap->size=count;
    for(U i=0;i<an;i++){
        auto& e=entries(v.heap)[i];e.key=i;e.value=entries(a)[i].value;retain(e.value);
    }
    for(U i=0;i<bn;i++){
        auto& e=entries(v.heap)[an+i];e.key=an+i;e.value=entries(b)[i].value;retain(e.value);
    }
    return v;
}
static V listSum(Block* a,D* d){
    I sum=0;
    for(U i=0;i<a->size;i++) sum+=integer(entries(a)[i].value);
    return checked(sum,I64,d);
}
static V listFlatten(Block* a,D* d){
    U total=0;
    for(U i=0;i<a->size;i++){
        U sub=entries(a)[i].value.heap->size;
        if(total>U(-1)-sub) error(d,"R302","String terlalu besar");
        total+=sub;
    }
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*total);v.heap->size=total;
    U pos=0;
    for(U i=0;i<a->size;i++){
        Block* sub=entries(a)[i].value.heap;
        for(U j=0;j<sub->size;j++){
            auto& e=entries(v.heap)[pos];e.key=pos;e.value=entries(sub)[j].value;retain(e.value);
            ++pos;
        }
    }
    return v;
}
static V listUnique(Block* a){
    U n=a->size;
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*n);v.heap->size=0;
    for(U i=0;i<n;i++){
        V item=entries(a)[i].value;
        bool seen=false;
        for(U j=0;j<v.heap->size;j++)
            if(valueEqual(entries(v.heap)[j].value,item)){seen=true;break;}
        if(seen) continue;
        auto& e=entries(v.heap)[v.heap->size];e.key=v.heap->size;e.value=item;
        retain(e.value);++v.heap->size;
    }
    return v;
}
static V listIndexOf(Block* a,V key){
    for(U i=0;i<a->size;i++)
        if(valueEqual(entries(a)[i].value,key)) return scalar(i);
    return scalar(-1);
}
static int b64val(char c){
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='a'&&c<='z') return c-'a'+26;
    if(c>='0'&&c<='9') return c-'0'+52;
    if(c=='+') return 62;
    if(c=='/') return 63;
    return -1;
}
static V base64Encode(Block* a,D* d){
    U n=a->size;
    if(n>U(-1)-2) error(d,"R302","String terlalu besar");
    U groups=(n+2)/3;
    if(groups>U(-1)/4) error(d,"R302","String terlalu besar");
    U outN=groups*4;
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    static const char tab[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const Byte* s=(const Byte*)data(a);char* dst=data(v.heap);U j=0;
    for(U i=0;i<n;i+=3){
        U x=U(s[i])<<16;bool b1=i+1<n,b2=i+2<n;
        if(b1) x|=U(s[i+1])<<8;
        if(b2) x|=U(s[i+2]);
        dst[j++]=tab[(x>>18)&63];dst[j++]=tab[(x>>12)&63];
        dst[j++]=b1?tab[(x>>6)&63]:'=';dst[j++]=b2?tab[x&63]:'=';
    }
    return v;
}
static V base64Decode(Block* a){
    U n=a->size;
    if(n%4) return failedKind(String);
    U groups=n/4;
    if(groups>U(-1)/3) return failedKind(String);
    U maxOut=groups*3;
    if(maxOut==U(-1)) return failedKind(String);
    Block* b=block(maxOut+1);
    char* dst=data(b);const char* s=data(a);U out=0;
    for(U i=0;i<n;i+=4){
        char c2=s[i+2],c3=s[i+3];
        bool p2=c2=='=',p3=c3=='=';
        if((p2&&!p3)||((p2||p3)&&i+4!=n)){
            sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);
        }
        int x0=b64val(s[i]),x1=b64val(s[i+1]);
        int x2=p2?0:b64val(c2),x3=p3?0:b64val(c3);
        if(x0<0||x1<0||x2<0||x3<0){
            sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);
        }
        U x=(U(x0)<<18)|(U(x1)<<12)|(U(x2)<<6)|U(x3);
        dst[out++]=char((x>>16)&255);
        if(!p2) dst[out++]=char((x>>8)&255);
        if(!p3) dst[out++]=char(x&255);
    }
    if(!utf8(dst,out)){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
    V v=scalar(0,String);v.heap=b;b->size=out;return v;
}
static bool unreserved(unsigned char c){
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~';
}
static V urlEncode(Block* a,D* d){
    static const char hd[]="0123456789ABCDEF";
    const unsigned char* s=(const unsigned char*)data(a);U n=a->size;
    UI total=0;
    for(U i=0;i<n;i++) total+=unreserved(s[i])?1:3;
    if(total>=(UI(1)<<64)) error(d,"R302","String terlalu besar");
    U outN=U(total);
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);U j=0;
    for(U i=0;i<n;i++){
        unsigned char c=s[i];
        if(unreserved(c)) dst[j++]=char(c);
        else{dst[j++]='%';dst[j++]=hd[c>>4];dst[j++]=hd[c&15];}
    }
    return v;
}
static int hexNibble(char c);
static V urlDecode(Block* a){
    U n=a->size;Block* b=block(n+1);char* dst=data(b);
    const char* s=data(a);U out=0;
    for(U i=0;i<n;){
        if(s[i]=='%'){
            if(i+2>=n){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
            int hi=hexNibble(s[i+1]),lo=hexNibble(s[i+2]);
            if(hi<0||lo<0){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
            dst[out++]=char((hi<<4)|lo);i+=3;
        }else dst[out++]=s[i++];
    }
    if(!utf8(dst,out)){sys(11,long(b),sizeof(Block)+b->capacity);return failedKind(String);}
    V v=scalar(0,String);v.heap=b;b->size=out;return v;
}
static V mkdirFile(Block* path){
    if(hasNul(path)) return failedKind(Bool);
    if(sys(83,long(data(path)),0755)==0) return scalar(1,Bool);
    U size=0;unsigned mode=0;
    if(statPath(path,size,mode,true)&&(mode&0170000)==0040000) return scalar(1,Bool);
    return failedKind(Bool);
}
static V removeDirFile(Block* path){
    if(hasNul(path)) return failedKind(Bool);
    U size=0;unsigned mode=0;
    if(!statPath(path,size,mode,false)||(mode&0170000)!=0040000) return failedKind(Bool);
    return sys(84,long(data(path)))==0?scalar(1,Bool):failedKind(Bool);
}
static V listDirFile(Block* path){
    if(hasNul(path)) return failedKind(List);
    long fd=sys(2,long(data(path)),0200000|02000000,0);
    if(fd<0) return failedKind(List);
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*8);v.heap->size=0;
    bool bad=false;
    char buf[4096];
    while(!bad){
        long r=sys(217,fd,long(buf),sizeof buf);
        if(r==-4) continue;
        if(r<0){bad=true;break;}
        if(r==0) break;
        U off=0,limit=U(r);
        while(off<limit){
            if(off+19>limit){bad=true;break;}
            U reclen=U((unsigned char)buf[off+16])|(U((unsigned char)buf[off+17])<<8);
            if(reclen<19||off+reclen>limit){bad=true;break;}
            const char* name=buf+off+19;
            U nl=0;
            while(off+19+nl<off+reclen&&name[nl]) ++nl;
            if(!(nl==1&&name[0]=='.')&&!(nl==2&&name[0]=='.'&&name[1]=='.')){
                if(!utf8(name,nl)){bad=true;break;}
                listPush(v,text(name,nl));
            }
            off+=reclen;
        }
    }
    sys(3,fd);
    if(bad){release(v);return failedKind(List);}
    Entry* es=entries(v.heap);U count=v.heap->size;
    for(U i=1;i<count;i++){
        Entry key=es[i];U j=i;
        while(j>0&&textOrder(es[j-1].value,key.value)>0){es[j]=es[j-1];--j;}
        es[j]=key;
    }
    return v;
}
struct JP {const char* s;U n,pos;};
static void jWs(JP& p){
    while(p.pos<p.n&&(p.s[p.pos]==' '||p.s[p.pos]=='\t'||p.s[p.pos]=='\n'||p.s[p.pos]=='\r'))
        ++p.pos;
}
static bool jHex4(JP& p,unsigned& cp){
    if(p.pos+4>p.n) return false;
    cp=0;
    for(int k=0;k<4;k++){
        char c=p.s[p.pos++];
        cp<<=4;
        if(c>='0'&&c<='9') cp+=c-'0';
        else if(c>='a'&&c<='f') cp+=c-'a'+10;
        else if(c>='A'&&c<='F') cp+=c-'A'+10;
        else return false;
    }
    return true;
}
static void jUtf8(V& out,unsigned cp){
    char b[4];U n=0;
    if(cp<0x80) b[n++]=(char)cp;
    else if(cp<0x800){
        b[n++]=(char)(0xC0|(cp>>6));b[n++]=(char)(0x80|(cp&63));
    }else if(cp<0x10000){
        b[n++]=(char)(0xE0|(cp>>12));b[n++]=(char)(0x80|((cp>>6)&63));b[n++]=(char)(0x80|(cp&63));
    }else{
        b[n++]=(char)(0xF0|(cp>>18));b[n++]=(char)(0x80|((cp>>12)&63));
        b[n++]=(char)(0x80|((cp>>6)&63));b[n++]=(char)(0x80|(cp&63));
    }
    bufAppend(out,b,n);
}
static bool jString(JP& p,V& out){
    if(p.pos>=p.n||p.s[p.pos]!='"') return false;
    ++p.pos;
    V tmp=scalar(0,String);tmp.heap=block(64);tmp.heap->size=0;
    while(p.pos<p.n){
        unsigned char c=(unsigned char)p.s[p.pos++];
        if(c=='"'){out=tmp;return true;}
        if(c<0x20){release(tmp);return false;}
        if(c!='\\'){bufChar(tmp,(char)c);continue;}
        if(p.pos>=p.n){release(tmp);return false;}
        char e=p.s[p.pos++];
        if(e=='"'||e=='\\'||e=='/') bufChar(tmp,e);
        else if(e=='b') bufChar(tmp,'\b');
        else if(e=='f') bufChar(tmp,'\f');
        else if(e=='n') bufChar(tmp,'\n');
        else if(e=='r') bufChar(tmp,'\r');
        else if(e=='t') bufChar(tmp,'\t');
        else if(e=='u'){
            unsigned cp;
            if(!jHex4(p,cp)){release(tmp);return false;}
            if(cp>=0xD800&&cp<=0xDBFF){
                if(p.pos+2>p.n||p.s[p.pos]!='\\'||p.s[p.pos+1]!='u'){release(tmp);return false;}
                p.pos+=2;
                unsigned low;
                if(!jHex4(p,low)||low<0xDC00||low>0xDFFF){release(tmp);return false;}
                cp=0x10000+((cp-0xD800)<<10)+(low-0xDC00);
            }else if(cp>=0xDC00&&cp<=0xDFFF){release(tmp);return false;}
            jUtf8(tmp,cp);
        }else{release(tmp);return false;}
    }
    release(tmp);return false;
}
static bool jDouble(const char* s,U n,double& out){
    U i=0;bool neg=false;
    if(i<n&&s[i]=='-'){neg=true;++i;}
    double val=0;
    while(i<n&&s[i]>='0'&&s[i]<='9'){val=val*10+(s[i]-'0');++i;}
    if(i<n&&s[i]=='.'){
        ++i;double frac=0.1;
        while(i<n&&s[i]>='0'&&s[i]<='9'){val+=(s[i]-'0')*frac;frac*=0.1;++i;}
    }
    if(i<n&&(s[i]=='e'||s[i]=='E')){
        ++i;bool eneg=false;
        if(i<n&&(s[i]=='+'||s[i]=='-')){eneg=s[i]=='-';++i;}
        int exp=0;
        while(i<n&&s[i]>='0'&&s[i]<='9'){
            if(exp<100000) exp=exp*10+(s[i]-'0');
            ++i;
        }
        for(int k=0;k<exp;k++){
            if(eneg) val/=10;else val*=10;
            if(!__builtin_isfinite(val)) return false;
        }
    }
    if(i!=n) return false;
    if(neg) val=-val;
    if(!__builtin_isfinite(val)) return false;
    out=val;return true;
}
static bool jNumber(JP& p,V& out){
    U start=p.pos;
    if(p.pos<p.n&&p.s[p.pos]=='-') ++p.pos;
    if(p.pos>=p.n) return false;
    if(p.s[p.pos]=='0') ++p.pos;
    else if(p.s[p.pos]>='1'&&p.s[p.pos]<='9'){
        while(p.pos<p.n&&p.s[p.pos]>='0'&&p.s[p.pos]<='9') ++p.pos;
    }else return false;
    bool integral=true;
    if(p.pos<p.n&&p.s[p.pos]=='.'){
        integral=false;++p.pos;
        if(p.pos>=p.n||p.s[p.pos]<'0'||p.s[p.pos]>'9') return false;
        while(p.pos<p.n&&p.s[p.pos]>='0'&&p.s[p.pos]<='9') ++p.pos;
    }
    if(p.pos<p.n&&(p.s[p.pos]=='e'||p.s[p.pos]=='E')){
        integral=false;++p.pos;
        if(p.pos<p.n&&(p.s[p.pos]=='+'||p.s[p.pos]=='-')) ++p.pos;
        if(p.pos>=p.n||p.s[p.pos]<'0'||p.s[p.pos]>'9') return false;
        while(p.pos<p.n&&p.s[p.pos]>='0'&&p.s[p.pos]<='9') ++p.pos;
    }
    U n=p.pos-start;
    const char* t=p.s+start;
    if(integral){
        bool neg=t[0]=='-';
        U i=neg?1:0,mag=0,limit=neg?(U(1)<<63):((U(1)<<63)-1);
        bool overflow=false;
        for(;i<n;i++){
            U d=U(t[i]-'0');
            if(mag>(limit-d)/10){overflow=true;break;}
            mag=mag*10+d;
        }
        if(!overflow){
            I val=neg?-I(mag):I(mag);
            out=scalar(U(val),I64);return true;
        }
    }
    double d;
    if(!jDouble(t,n,d)) return false;
    out=scalar(__builtin_bit_cast(U,d),Float);return true;
}
static void jObjectSet(V& obj,V key,V val){
    U count=obj.heap->size;
    for(U i=0;i+1<count;i+=2){
        V k=entries(obj.heap)[i].value;
        if(k.heap->size==key.heap->size&&matchAt(data(k.heap),data(key.heap),key.heap->size)){
            replace(entries(obj.heap)[i+1].value,val);
            release(key);
            return;
        }
    }
    listPush(obj,key);
    listPush(obj,val);
}
static void jObjectSort(V& obj){
    Entry* es=entries(obj.heap);U pairs=obj.heap->size/2;
    for(U i=1;i<pairs;i++){
        V key=es[2*i].value,val=es[2*i+1].value;
        U j=i;
        while(j>0&&textOrder(es[2*(j-1)].value,key)>0){
            es[2*j]=es[2*(j-1)];es[2*j+1]=es[2*(j-1)+1];--j;
        }
        es[2*j].value=key;es[2*j+1].value=val;
    }
}
static bool jValue(JP& p,V& out,int depth){
    if(depth>128) return false;
    jWs(p);
    if(p.pos>=p.n) return false;
    char c=p.s[p.pos];
    if(c=='n'){
        if(p.pos+4>p.n||!matchAt(p.s+p.pos,"null",4)) return false;
        p.pos+=4;out=scalar(0,JsonNull);return true;
    }
    if(c=='t'){
        if(p.pos+4>p.n||!matchAt(p.s+p.pos,"true",4)) return false;
        p.pos+=4;out=scalar(1,Bool);return true;
    }
    if(c=='f'){
        if(p.pos+5>p.n||!matchAt(p.s+p.pos,"false",5)) return false;
        p.pos+=5;out=scalar(0,Bool);return true;
    }
    if(c=='"') return jString(p,out);
    if(c=='-'||(c>='0'&&c<='9')) return jNumber(p,out);
    if(c=='['){
        ++p.pos;
        V arr=scalar(0,List);arr.heap=block(sizeof(Entry)*8);arr.heap->size=0;
        jWs(p);
        if(p.pos<p.n&&p.s[p.pos]==']'){++p.pos;out=arr;return true;}
        while(true){
            V item;
            if(!jValue(p,item,depth+1)){release(arr);return false;}
            listPush(arr,item);
            jWs(p);
            if(p.pos<p.n&&p.s[p.pos]==','){++p.pos;continue;}
            if(p.pos<p.n&&p.s[p.pos]==']'){++p.pos;out=arr;return true;}
            release(arr);return false;
        }
    }
    if(c=='{'){
        ++p.pos;
        V obj=scalar(0,List);obj.end=1;obj.heap=block(sizeof(Entry)*8);obj.heap->size=0;
        jWs(p);
        if(p.pos<p.n&&p.s[p.pos]=='}'){++p.pos;out=obj;return true;}
        while(true){
            jWs(p);
            V key;
            if(!jString(p,key)){release(obj);return false;}
            jWs(p);
            if(p.pos>=p.n||p.s[p.pos]!=':'){release(key);release(obj);return false;}
            ++p.pos;
            V item;
            if(!jValue(p,item,depth+1)){release(key);release(obj);return false;}
            jObjectSet(obj,key,item);
            jWs(p);
            if(p.pos<p.n&&p.s[p.pos]==','){++p.pos;continue;}
            if(p.pos<p.n&&p.s[p.pos]=='}'){++p.pos;jObjectSort(obj);out=obj;return true;}
            release(obj);return false;
        }
    }
    return false;
}
static V jParse(Block* a){
    JP p{data(a),a->size,0};
    jWs(p);
    V v;
    if(!jValue(p,v,0)) return failedKind(Json);
    jWs(p);
    if(p.pos!=p.n){release(v);return failedKind(Json);}
    return v;
}
static V jsonGet(V obj,V key){
    if(obj.kind==List&&obj.end==1){
        Block* b=obj.heap;
        for(U i=0;i+1<b->size;i+=2){
            V k=entries(b)[i].value;
            if(k.heap->size==key.heap->size&&matchAt(data(k.heap),data(key.heap),key.heap->size)){
                V r=entries(b)[i+1].value;retain(r);return r;
            }
        }
    }
    return scalar(0,JsonNull);
}
static V jsonAt(V arr,V idx){
    I i=integer(idx);
    if(arr.kind==List&&arr.end==0&&i>=0&&i<(I)arr.heap->size){
        V r=entries(arr.heap)[(U)i].value;retain(r);return r;
    }
    return scalar(0,JsonNull);
}
static V jsonLen(V v){
    if(v.kind==List) return scalar(v.end==1?v.heap->size/2:v.heap->size);
    if(v.kind==String){
        U n=0;
        for(U i=0;i<v.heap->size;i++) n+=(data(v.heap)[i]&192)!=128;
        return scalar(n);
    }
    return scalar(0);
}
static V jsonHas(V obj,V key){
    bool found=false;
    if(obj.kind==List&&obj.end==1){
        Block* b=obj.heap;
        for(U i=0;i+1<b->size&&!found;i+=2){
            V k=entries(b)[i].value;
            found=k.heap->size==key.heap->size&&matchAt(data(k.heap),data(key.heap),key.heap->size);
        }
    }
    return scalar(found,Bool);
}
static bool jsonIsInt(V v){
    return v.kind==I64||v.kind==I8||v.kind==I16||v.kind==I32;
}
static V jsonKind(V v){
    const char* name="null";
    if(v.kind==Bool) name="bool";
    else if(v.kind==Float||jsonIsInt(v)||v.kind>100) name="number";
    else if(v.kind==String) name="string";
    else if(v.kind==List) name=v.end==1?"object":"array";
    return text(name,len(name));
}
static V jsonAsString(V a){
    return a.kind==String?a:failedKind(String);
}
static V jsonAsInt(V a){
    return jsonIsInt(a)?scalar(a.bits,I64):failedKind(I64);
}
static V jsonAsFloat(V a){
    if(a.kind==Float) return a;
    if(jsonIsInt(a)){
        double d=(double)(long long)integer(a);
        return scalar(__builtin_bit_cast(U,d),Float);
    }
    return failedKind(Float);
}
static V jsonAsBool(V a){
    return a.kind==Bool?a:failedKind(Bool);
}

static V trimSide(Block* a,bool left,bool right){
    const char* s=data(a);U i=0,j=a->size;
    if(left) while(i<j&&spaceByte(s[i])) ++i;
    if(right) while(j>i&&spaceByte(s[j-1])) --j;
    return text(s+i,j-i);
}
static V normalizeText(Block* a){
    const char* s=data(a);U n=a->size;
    V v=scalar(0,String);v.heap=block(n+1);v.heap->size=0;
    bool pending=false;
    for(U i=0;i<n;i++){
        if(spaceByte(s[i])){if(v.heap->size) pending=true;continue;}
        if(pending){bufChar(v,' ');pending=false;}
        bufChar(v,s[i]);
    }
    return v;
}
static V replaceOnce(Block* src,Block* old,Block* fresh,D* d){
    const char* s=data(src);U n=src->size;
    if(!old->size) return text(s,n);
    const char* p=data(old);U m=old->size;
    const char* q=data(fresh);U k=fresh->size;
    U at=n;
    for(U i=0;i+m<=n;i++) if(matchAt(s+i,p,m)){at=i;break;}
    if(at==n) return text(s,n);
    UI total=UI(n)-UI(m)+UI(k);
    if(total>=(UI(1)<<64)) error(d,"R302","String terlalu besar");
    U outN=U(total);
    V v=scalar(0,String);v.heap=block(outN+1);v.heap->size=outN;
    char* dst=data(v.heap);
    if(at) bytes(dst,s,at);
    if(k) bytes(dst+at,q,k);
    if(n-at-m) bytes(dst+at+k,s+at+m,n-at-m);
    return v;
}
static V compareText(Block* a,Block* b){
    Block* x=a;Block* y=b;
    U n=x->size<y->size?x->size:y->size;
    const char* p=data(x);const char* q=data(y);
    int r=0;
    for(U i=0;i<n;i++) if(p[i]!=q[i]){r=(unsigned char)p[i]<(unsigned char)q[i]?-1:1;break;}
    if(!r) r=x->size==y->size?0:x->size<y->size?-1:1;
    return scalar(U(long(r)),I64);
}
static V equalsIgnoreCaseText(Block* a,Block* b){
    if(a->size!=b->size) return scalar(0,Bool);
    const char* x=data(a);const char* y=data(b);
    for(U i=0;i<a->size;i++){
        unsigned char p=(unsigned char)x[i],q=(unsigned char)y[i];
        if(p>='A'&&p<='Z') p=char(p+32);
        if(q>='A'&&q<='Z') q=char(q+32);
        if(p!=q) return scalar(0,Bool);
    }
    return scalar(1,Bool);
}
static void putDigits(char* dst,int n,long long v){
    for(int i=n-1;i>=0;i--){dst[i]=char('0'+v%10);v/=10;}
}
static V timeIso(V ms){
    long long total=(long long)integer(ms);
    long long secs=total>=0?total/1000:(total-999)/1000;
    long long milli=total-secs*1000;
    long long days=secs/86400,rem=secs%86400;
    if(rem<0){rem+=86400;--days;}
    long long h=rem/3600,mi=(rem%3600)/60,se=rem%60;
    long long z=days+719468;
    long long era=(z>=0?z:z-146096)/146097;
    long long doe=z-era*146097;
    long long yoe=(doe-doe/1460+doe/36524-doe/146096)/365;
    long long y=yoe+era*400;
    long long doy=doe-(365*yoe+yoe/4-yoe/100);
    long long mp=(5*doy+2)/153;
    long long d=doy-(153*mp+2)/5+1;
    long long mo=mp+(mp<10?3:-9);
    y+=mo<=2;
    char buf[40];
    bytes(buf,"0000-00-00T00:00:00.000Z",24);
    putDigits(buf,4,y);putDigits(buf+5,2,mo);putDigits(buf+8,2,d);
    putDigits(buf+11,2,h);putDigits(buf+14,2,mi);putDigits(buf+17,2,se);
    putDigits(buf+20,3,milli);
    return text(buf,24);
}
static bool parseDigits(const char* s,U at,int n,long long& out){
    long long r=0;
    for(int i=0;i<n;i++){
        char c=s[at+i];
        if(c<'0'||c>'9') return false;
        r=r*10+(c-'0');
    }
    out=r;return true;
}
static V timeParseIso(Block* s){
    const char* p=data(s);U n=s->size;
    if(n!=20&&n!=24) return failedKind(I64);
    long long Y,mo,d,h,mi,se,ms=0;
    if(p[4]!='-'||p[7]!='-'||(p[10]!='T'&&p[10]!='t')||p[13]!=':'||p[16]!=':')
        return failedKind(I64);
    if(!parseDigits(p,0,4,Y)||!parseDigits(p,5,2,mo)||!parseDigits(p,8,2,d)||
       !parseDigits(p,11,2,h)||!parseDigits(p,14,2,mi)||!parseDigits(p,17,2,se))
        return failedKind(I64);
    if(n==24){
        if(p[19]!='.'||(p[23]!='Z'&&p[23]!='z')||!parseDigits(p,20,3,ms))
            return failedKind(I64);
    }else if(p[19]!='Z'&&p[19]!='z') return failedKind(I64);
    bool leap=(Y%4==0&&(Y%100!=0||Y%400==0));
    static const int mdays[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(mo<1||mo>12||h>23||mi>59||se>59||d<1||
       d>(mo==2?(leap?29:28):mdays[mo])) return failedKind(I64);
    long long yy=Y-(mo<=2);
    long long era=(yy>=0?yy:yy-399)/400;
    long long yoe=yy-era*400;
    long long doy=(153*(mo+(mo>2?-3:9))+2)/5+d-1;
    long long doe=yoe*365+yoe/4-yoe/100+doy;
    long long days=era*146097+doe-719468;
    long long total=(days*86400+h*3600+mi*60+se)*1000+ms;
    return scalar(U(total),I64);
}
static U rngNext(){
    ST()->rng+=0x9E3779B97F4A7C15ULL;
    U z=ST()->rng;
    z=(z^(z>>30))*0xBF58476D1CE4E5B9ULL;
    z=(z^(z>>27))*0x94D049BB133111EBULL;
    return z^(z>>31);
}
static V randomInt(V lo,V hi){
    I l=integer(lo),h=integer(hi);
    if(l>h) return failedKind(I64);
    U span=U(h)-U(l)+1;
    U off=span?rngNext()%span:rngNext();
    I r=l+I(off);
    return scalar(U(r),I64);
}
static V randomFloat(D* d){
    U z=rngNext()>>11;
    double x=(double)(long long)z*(1.0/9007199254740992.0);
    return floating(x,d);
}
static V osArgs(){
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*8);v.heap->size=0;
    for(U i=1;i<ST()->argc;i++){
        U n=len(ST()->argv[i]);
        listPush(v,text(ST()->argv[i],n));
    }
    return v;
}
static char* dupBytes(const char* s,U n){
    char* p=(char*)allocate(n+1);
    if(n) bytes(p,s,n);
    p[n]=0;
    return p;
}
static EnvSlot* findEnv(const char* n,U nl){
    for(U i=0;i<ST()->envCount;i++)
        if(ST()->env[i].klen==nl&&matchAt(ST()->env[i].key,n,nl)) return &ST()->env[i];
    return nullptr;
}
static V setEnvNative(Block* name,Block* val){
    const char* n=data(name);U nl=name->size;
    if(!nl||hasNul(name)||hasNul(val)) return failedKind(Bool);
    for(U i=0;i<nl;i++) if(n[i]=='=') return failedKind(Bool);
    EnvSlot* e=findEnv(n,nl);
    if(!e){
        if(ST()->envCount==ST()->envCap){
            U nc=ST()->envCap?ST()->envCap*2:8;
            EnvSlot* ne=(EnvSlot*)allocate(sizeof(EnvSlot)*nc);
            if(ST()->envCount) bytes((char*)ne,(char*)ST()->env,sizeof(EnvSlot)*ST()->envCount);
            ST()->env=ne;ST()->envCap=nc;
        }
        e=&ST()->env[ST()->envCount++];
        e->key=dupBytes(n,nl);e->klen=nl;
    }
    e->val=(char*)allocate(val->size+1);
    if(val->size) bytes(e->val,data(val),val->size);
    e->val[val->size]=0;e->vlen=val->size;e->unset=false;
    return scalar(1,Bool);
}
static V unsetEnvNative(Block* name){
    const char* n=data(name);U nl=name->size;
    if(!nl||hasNul(name)) return failedKind(Bool);
    for(U i=0;i<nl;i++) if(n[i]=='=') return failedKind(Bool);
    EnvSlot* e=findEnv(n,nl);
    if(!e){
        if(ST()->envCount==ST()->envCap){
            U nc=ST()->envCap?ST()->envCap*2:8;
            EnvSlot* ne=(EnvSlot*)allocate(sizeof(EnvSlot)*nc);
            if(ST()->envCount) bytes((char*)ne,(char*)ST()->env,sizeof(EnvSlot)*ST()->envCount);
            ST()->env=ne;ST()->envCap=nc;
        }
        e=&ST()->env[ST()->envCount++];
        e->key=dupBytes(n,nl);e->klen=nl;
    }
    e->val=nullptr;e->vlen=0;e->unset=true;
    return scalar(1,Bool);
}
static V chdirNative(Block* path){
    if(!path->size||hasNul(path)) return failedKind(Bool);
    return sys(80,long(data(path)))==0?scalar(1,Bool):failedKind(Bool);
}
static V listMinMax(Block* a,bool wantMax){
    U n=a->size;
    if(!n) return failedKind(Float);
    V best=entries(a)[0].value;
    for(U i=1;i<n;i++){
        V x=entries(a)[i].value;
        bool better=best.kind==Float?(wantMax?real(x)>real(best):real(x)<real(best)):
                    (wantMax?integer(x)>integer(best):integer(x)<integer(best));
        if(better) best=x;
    }
    return scalar(best.bits,best.kind);
}
static V listInsert(Block* a,V idx,V item){
    I at=integer(idx),n=I(a->size);
    if(at<0||at>n) return failedKind(List);
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*(a->size+1));v.heap->size=a->size+1;
    Entry* es=entries(v.heap);Entry* src=entries(a);
    for(U i=0;i<a->size;i++){es[i].key=i;es[i].value=src[i].value;retain(es[i].value);}
    for(U i=a->size;i>U(at);i--) es[i]=es[i-1];
    es[U(at)].key=U(at);es[U(at)].value=item;retain(item);
    return v;
}
static V listRemoveAt(Block* a,V idx){
    I at=integer(idx),n=I(a->size);
    if(at<0||at>=n) return failedKind(List);
    U count=a->size-1;
    V v=scalar(0,List);v.heap=block(sizeof(Entry)*count);v.heap->size=count;
    Entry* es=entries(v.heap);Entry* src=entries(a);
    for(U i=0,j=0;i<a->size;i++){
        if(i==U(at)) continue;
        es[j].key=j;es[j].value=src[i].value;retain(es[j].value);++j;
    }
    return v;
}
static V listChunk(Block* a,V size){
    I sz=integer(size);
    if(sz<=0) return failedKind(List);
    U step=U(sz),n=a->size;
    V outer=scalar(0,List);outer.heap=block(sizeof(Entry)*8);outer.heap->size=0;
    for(U start=0;start<n;start+=step){
        U end=start+step;if(end>n) end=n;
        U count=end-start;
        V part=scalar(0,List);part.heap=block(sizeof(Entry)*count);part.heap->size=count;
        for(U i=0;i<count;i++){
            auto& e=entries(part.heap)[i];e.key=i;e.value=entries(a)[start+i].value;retain(e.value);
        }
        listPush(outer,part);
    }
    return outer;
}
static V listSortTyped(Block* a,bool fl,bool str,bool desc){
    V v=listCopy(a);U n=v.heap->size;Entry* es=entries(v.heap);
    for(U i=1;i<n;i++){
        Entry key=es[i];U j=i;
        while(j>0){
            V prev=es[j-1].value,x=key.value;
            bool greater;
            if(fl) greater=desc?real(prev)<real(x):real(prev)>real(x);
            else if(str) greater=desc?textOrder(prev,x)<0:textOrder(prev,x)>0;
            else greater=desc?integer(prev)<integer(x):integer(prev)>integer(x);
            if(!greater) break;
            es[j]=es[j-1];--j;
        }
        es[j]=key;
    }
    return v;
}
static V listBinarySearch(Block* a,V key){
    I k=integer(key),lo=0,hi=I(a->size)-1;
    while(lo<=hi){
        I mid=lo+(hi-lo)/2;
        I cur=integer(entries(a)[U(mid)].value);
        if(cur<k) lo=mid+1;
        else if(cur>k) hi=mid-1;
        else return scalar(U(mid));
    }
    return scalar(U(-1));
}
static V makeChild(Block* dir,const char* name,U n){
    U base=dir->size;
    bool slash=base&&data(dir)[base-1]=='/';
    V v=scalar(0,String);v.heap=block(base+n+(slash?1:2));v.heap->size=0;
    if(base) bufAppend(v,data(dir),base);
    if(!slash) bufChar(v,'/');
    bufAppend(v,name,n);
    return v;
}
static bool walkInto(Block* dir,int depth,V& out){
    long fd=sys(2,long(data(dir)),0200000|02000000,0);
    if(fd<0) return false;
    bool ok=true;
    char buf[4096];
    while(ok){
        long r=sys(217,fd,long(buf),sizeof buf);
        if(r==-4) continue;
        if(r<0){ok=false;break;}
        if(r==0) break;
        U off=0,limit=U(r);
        while(off<limit){
            if(off+19>limit){ok=false;break;}
            U reclen=U((unsigned char)buf[off+16])|(U((unsigned char)buf[off+17])<<8);
            if(reclen<19||off+reclen>limit){ok=false;break;}
            const char* name=buf+off+19;U nl=0;
            while(off+19+nl<off+reclen&&name[nl]) ++nl;
            if(!(nl==1&&name[0]=='.')&&!(nl==2&&name[0]=='.'&&name[1]=='.')){
                if(!utf8(name,nl)){ok=false;break;}
                V child=makeChild(dir,name,nl);
                U sz=0;unsigned mode=0;
                bool isdir=statPath(child.heap,sz,mode,false)&&(mode&0170000)==0040000;
                V rec=child;
                if(isdir){retain(rec);listPush(out,child);}
                else listPush(out,child);
                if(isdir){
                    if(depth>=64||!walkInto(rec.heap,depth+1,out)){release(rec);ok=false;break;}
                    release(rec);
                }
            }
            off+=reclen;
        }
    }
    sys(3,fd);
    return ok;
}
static V fileWalk(Block* root){
    if(!root->size||hasNul(root)||!utf8(data(root),root->size)) return failedKind(List);
    U sz=0;unsigned mode=0;
    if(!statPath(root,sz,mode,true)||(mode&0170000)!=0040000) return failedKind(List);
    U base=root->size;
    while(base>1&&data(root)[base-1]=='/') --base;
    V dir=text(data(root),base);
    V out=scalar(0,List);out.heap=block(sizeof(Entry)*8);out.heap->size=0;
    bool ok=walkInto(dir.heap,0,out);
    release(dir);
    if(!ok){release(out);return failedKind(List);}
    Entry* es=entries(out.heap);U n=out.heap->size;
    for(U i=1;i<n;i++){
        Entry key=es[i];U j=i;
        while(j>0&&textOrder(es[j-1].value,key.value)>0){es[j]=es[j-1];--j;}
        es[j]=key;
    }
    return out;
}
static bool globMatch(const char* s,U n,const char* p,U m){
    U i=0,j=0,star=n,mk=0;
    while(i<n){
        if(j<m&&(p[j]=='?'||p[j]==s[i])){++i;++j;}
        else if(j<m&&p[j]=='*'){star=j++;mk=i;}
        else if(star!=n){j=star+1;i=++mk;}
        else return false;
    }
    while(j<m&&p[j]=='*') ++j;
    return j==m;
}
static V fileGlob(Block* pat){
    if(!pat->size||hasNul(pat)||!utf8(data(pat),pat->size)) return failedKind(List);
    const char* p=data(pat);U n=pat->size,slash=n;
    for(U i=n;i>0;i--) if(p[i-1]=='/'){slash=i-1;break;}
    U plen;const char* pp;
    const char* prefix=nullptr;U prelen=0;
    if(slash==n){pp=p;plen=n;}
    else if(slash==0){pp=p+1;plen=n-1;prefix=p;prelen=slash+1;}
    else{pp=p+slash+1;plen=n-slash-1;prefix=p;prelen=slash+1;}
    if(!plen) return failedKind(List);
    V dir=slash==n?text(".",1):slash==0?text("/",1):text(p,slash);
    if(!utf8(data(dir.heap),dir.heap->size)){release(dir);return failedKind(List);}
    long fd=sys(2,long(data(dir.heap)),0200000|02000000,0);
    if(fd<0){release(dir);return failedKind(List);}
    V out=scalar(0,List);out.heap=block(sizeof(Entry)*8);out.heap->size=0;
    bool ok=true;
    char buf[4096];
    while(ok){
        long r=sys(217,fd,long(buf),sizeof buf);
        if(r==-4) continue;
        if(r<0){ok=false;break;}
        if(r==0) break;
        U off=0,limit=U(r);
        while(off<limit){
            if(off+19>limit){ok=false;break;}
            U reclen=U((unsigned char)buf[off+16])|(U((unsigned char)buf[off+17])<<8);
            if(reclen<19||off+reclen>limit){ok=false;break;}
            const char* name=buf+off+19;U nl=0;
            while(off+19+nl<off+reclen&&name[nl]) ++nl;
            if(!(nl==1&&name[0]=='.')&&!(nl==2&&name[0]=='.'&&name[1]=='.')){
                if(!utf8(name,nl)){ok=false;break;}
                if(globMatch(name,nl,pp,plen)){
                    V full=scalar(0,String);full.heap=block(prelen+nl+1);full.heap->size=0;
                    if(prelen) bufAppend(full,prefix,prelen);
                    bufAppend(full,name,nl);
                    listPush(out,full);
                }
            }
            off+=reclen;
        }
    }
    sys(3,fd);
    release(dir);
    if(!ok){release(out);return failedKind(List);}
    Entry* es=entries(out.heap);U cnt=out.heap->size;
    for(U i=1;i<cnt;i++){
        Entry key=es[i];U j=i;
        while(j>0&&textOrder(es[j-1].value,key.value)>0){es[j]=es[j-1];--j;}
        es[j]=key;
    }
    return out;
}
OP(Builtin){
    V v{};
    int m=d->mode;
    if(m==TimeNow||m==TimeMonotonic) v=timeValue(m==TimeNow?0:1,d);
    else if(m==OsCwd) v=cwdValue();
    else if(m==FileExists) v=existsFile(f[d->a].heap);
    else if(m==FileRemove) v=removeFile(f[d->a].heap);
    else if(m==FileIsDir) v=isDirFile(f[d->a].heap);
    else if(m==FileSize) v=sizeFile(f[d->a].heap);
    else if(m==FileRename) v=renameFile(f[d->a].heap,f[d->b].heap);
    else if(m==FileMkdir) v=mkdirFile(f[d->a].heap);
    else if(m==FileRemoveDir) v=removeDirFile(f[d->a].heap);
    else if(m==FileListDir) v=listDirFile(f[d->a].heap);
    else if(m==FileCopy) v=copyFile(f[d->a].heap,f[d->b].heap);
    else if(m==FileLines) v=fileLines(f[d->a].heap);
    else if(m==JsonParse) v=jParse(f[d->a].heap);
    else if(m==JsonStringify) v=jsonStringify(f[d->a]);
    else if(m==JsonKind) v=jsonKind(f[d->a]);
    else if(m==JsonGet) v=jsonGet(f[d->a],f[d->b]);
    else if(m==JsonAt) v=jsonAt(f[d->a],f[d->b]);
    else if(m==JsonLen) v=jsonLen(f[d->a]);
    else if(m==JsonHas) v=jsonHas(f[d->a],f[d->b]);
    else if(m==JsonAsString) v=jsonAsString(f[d->a]);
    else if(m==JsonAsInt) v=jsonAsInt(f[d->a]);
    else if(m==JsonAsFloat) v=jsonAsFloat(f[d->a]);
    else if(m==JsonAsBool) v=jsonAsBool(f[d->a]);
    else if(m==TextSlice) v=textSlice(f[d->a].heap,f[d->b],f[d->c]);
    else if(m==TextLines) v=textLines(f[d->a].heap);
    else if(m==TextPadStart) v=textPad(f[d->a].heap,f[d->b],f,d,true);
    else if(m==TextPadEnd) v=textPad(f[d->a].heap,f[d->b],f,d,false);
    else if(m==TextWords) v=textWords(f[d->a].heap);
    else if(m==FileWrite||m==FileAppend) v=writeFile(f[d->a].heap,f[d->b].heap,m==FileAppend);
    else if(m==MathFloor||m==MathCeil||m==MathRound||m==MathTrunc){
        double x=real(f[d->a]);
        double r=m==MathFloor?realmath::floor(x):m==MathCeil?realmath::ceil(x):
                 m==MathRound?realmath::round(x):realmath::trunc(x);
        v=floating(r,d);
    }
    else if(m==MathSqrt){
        double x=real(f[d->a]);
        v=x<0?failedKind(Float):floating(realmath::sqrt(x),d);
    }
    else if(m==MathPow){
        double x=real(f[d->a]),y=real(f[d->b]);
        if((x<0&&realmath::trunc(y)!=y)||(x==0&&y<0)) v=failedKind(Float);
        else{
            double r=realmath::pow(x,y);
            v=__builtin_isfinite(r)?scalar(__builtin_bit_cast(U,r),Float):failedKind(Float);
        }
    }
    else if(m==MathClamp){
        V a=f[d->a],lo=f[d->b],hi=f[d->c];
        if(a.kind==Float){
            if(real(lo)>real(hi)) error(d,"R304","Rentang clamp tidak sah");
            double x=real(a);
            if(x<real(lo)) x=real(lo);
            if(x>real(hi)) x=real(hi);
            v=scalar(__builtin_bit_cast(U,x),Float);
        }else{
            I x=integer(a),l=integer(lo),h=integer(hi);
            if(l>h) error(d,"R304","Rentang clamp tidak sah");
            if(x<l) x=l;
            if(x>h) x=h;
            v=scalar(U(x));
        }
    }
    else if(m==TimeNowSeconds){
        long ts[2]={0,0};
        if(sys(228,0,long(ts))<0||ts[0]<0||U(ts[0])>=(U(1)<<63)) error(d,"R302","Waktu gagal");
        v=scalar(U(ts[0]));
    }
    else if(m==TimeSleep){
        U ms=f[d->a].bits;
        long ts[2]={long(ms/1000),long((ms%1000)*1000000)};
        while(sys(35,long(ts),0)==-4){}
        v=scalar(0,Unit);
    }
    else if(m==TimeIso) v=timeIso(f[d->a]);
    else if(m==TimeParseIso) v=timeParseIso(f[d->a].heap);
    else if(m==TextTrimStart) v=trimSide(f[d->a].heap,true,false);
    else if(m==TextTrimEnd) v=trimSide(f[d->a].heap,false,true);
    else if(m==TextReplaceFirst) v=replaceOnce(f[d->a].heap,f[d->b].heap,f[d->c].heap,d);
    else if(m==TextReplaceAll) v=replaceText(f[d->a].heap,f[d->b].heap,f[d->c].heap,d);
    else if(m==TextNormalize) v=normalizeText(f[d->a].heap);
    else if(m==TextCompare) v=compareText(f[d->a].heap,f[d->b].heap);
    else if(m==TextEqualsIgnoreCase) v=equalsIgnoreCaseText(f[d->a].heap,f[d->b].heap);
    else if(m==TextSplitLines) v=textLines(f[d->a].heap);
    else if(m==ListMin||m==ListMax) v=listMinMax(f[d->a].heap,m==ListMax);
    else if(m==ListInsert) v=listInsert(f[d->a].heap,f[d->b],f[d->c]);
    else if(m==ListRemoveAt) v=listRemoveAt(f[d->a].heap,f[d->b]);
    else if(m==ListChunk) v=listChunk(f[d->a].heap,f[d->b]);
    else if(m==ListSortFloat||m==ListSortFloatDesc||m==ListSortIntDesc||m==ListSortStringDesc)
        v=listSortTyped(f[d->a].heap,m==ListSortFloat||m==ListSortFloatDesc,
                        m==ListSortStringDesc,m==ListSortFloatDesc||m==ListSortIntDesc||
                        m==ListSortStringDesc);
    else if(m==ListBinarySearch) v=listBinarySearch(f[d->a].heap,f[d->b]);
    else if(m==OsArgs) v=osArgs();
    else if(m==OsSetEnv) v=setEnvNative(f[d->a].heap,f[d->b].heap);
    else if(m==OsUnsetEnv) v=unsetEnvNative(f[d->a].heap);
    else if(m==OsChdir) v=chdirNative(f[d->a].heap);
    else if(m==RandomSeed){ST()->rng=f[d->a].bits;v=scalar(1,Bool);}
    else if(m==RandomBool) v=scalar((rngNext()>>63)!=0,Bool);
    else if(m==RandomInt) v=randomInt(f[d->a],f[d->b]);
    else if(m==RandomFloat) v=randomFloat(d);
    else if(m==FileWalk) v=fileWalk(f[d->a].heap);
    else if(m==FileGlob) v=fileGlob(f[d->a].heap);
    else{
        V a=f[d->a];
        if(m==Length){
            U n=a.heap->size;
            if(a.kind==String) for(U i=0;i<a.heap->size;i++) n-=(data(a.heap)[i]&192)==128;
            v=scalar(n);
        }else if(m==ParseInt) v=parse(a.heap);
        else if(m==ReadFile){
            auto path=data(a.heap);
            long fd=len(path)==a.heap->size?sys(2,long(path)):-1;
            v=fd<0?failure():input(fd,false);
            if(fd>=0) sys(3,fd);
        }else if(m==Abs){
            if(a.kind==Float){
                double x=real(a);
                v=scalar(__builtin_bit_cast(U,x<0?-x:x),Float);
            }else v=checked(integer(a)<0?-integer(a):integer(a),I64,d);
        }else if(m==Min||m==Max){
            V b=f[d->b];
            if(a.kind==Float){
                double x=real(a),y=real(b);
                v=(m==Min?x<y:x>y)?scalar(a.bits,Float):scalar(b.bits,Float);
            }else v=(m==Min?integer(a)<integer(b):integer(a)>integer(b))?a:b;
        }else if(m==ToString) v=format(a);
        else if(m==TextTrim) v=trimText(a.heap);
        else if(m==TextUpper) v=caseText(a.heap,true);
        else if(m==TextLower) v=caseText(a.heap,false);
        else if(m==TextContains) v=scalar(containsBytes(a.heap,f[d->b].heap),Bool);
        else if(m==TextStarts) v=scalar(startsBytes(a.heap,f[d->b].heap),Bool);
        else if(m==TextEnds) v=scalar(endsBytes(a.heap,f[d->b].heap),Bool);
        else if(m==TextSplit) v=splitText(a.heap,f[d->b].heap);
        else if(m==TextJoin) v=joinText(a.heap,f[d->b].heap,d);
        else if(m==TextReplace) v=replaceText(a.heap,f[d->b].heap,f[d->c].heap,d);
        else if(m==Gcd) v=checked(I(gcdU(magnitude(a),magnitude(f[d->b]))),I64,d);
        else if(m==Lcm){
            U x=magnitude(a),y=magnitude(f[d->b]);
            if(!x||!y) v=scalar(0);
            else{
                UI p=UI(x/gcdU(x,y))*y;
                if(p>=(UI(1)<<63)) error(d,"R302","Overflow lcm");
                v=scalar(U(p));
            }
        }else if(m==Sign){
            I x=integer(a);v=scalar(x<0?-1:x>0?1:0);
        }else if(m==MathPowInt) v=powInt(a,f[d->b],d);
        else if(m==MathIsqrt) v=isqrtInt(a,d);
        else if(m==TextIndexOf) v=textIndexOf(a.heap,f[d->b].heap);
        else if(m==TextCount) v=textCount(a.heap,f[d->b].heap);
        else if(m==TextChars) v=textChars(a.heap);
        else if(m==TextRepeat) v=textRepeat(a.heap,f[d->b],d);
        else if(m==ListReverse) v=listReverse(a.heap);
        else if(m==ListConcat) v=listConcat(a.heap,f[d->b].heap);
        else if(m==ListSum) v=listSum(a.heap,d);
        else if(m==ListFlatten) v=listFlatten(a.heap,d);
        else if(m==ListUnique) v=listUnique(a.heap);
        else if(m==ListIndexOf) v=listIndexOf(a.heap,f[d->b]);
        else if(m==ListAppend) v=listAppend(a.heap,f[d->b]);
        else if(m==ListSlice) v=listSlice(a.heap,f[d->b],f[d->c]);
        else if(m==ListSortInt) v=listSortInt(a.heap);
        else if(m==ListSortString) v=listSortString(a.heap);
        else if(m==ListContains){
            V key=f[d->b];bool found=false;
            for(U i=0;i<a.heap->size;i++)
                if(valueEqual(entries(a.heap)[i].value,key)){found=true;break;}
            v=scalar(found,Bool);
        }else if(m==PathJoin) v=joinPath(a.heap,f[d->b].heap);
        else if(m==PathDirname) v=dirnamePath(a.heap);
        else if(m==PathBasename) v=basenamePath(a.heap);
        else if(m==PathExt) v=extPath(a.heap);
        else if(m==PathIsAbs) v=scalar(a.heap->size>0&&data(a.heap)[0]=='/',Bool);
        else if(m==OsEnv) v=envValue(a.heap);
        else if(m==HexEncode) v=hexEncode(a.heap,d);
        else if(m==HexDecode) v=hexDecode(a.heap);
        else if(m==Base64Encode) v=base64Encode(a.heap,d);
        else if(m==Base64Decode) v=base64Decode(a.heap);
        else if(m==UrlEncode) v=urlEncode(a.heap,d);
        else if(m==UrlDecode) v=urlDecode(a.heap);
    }
    replace(f[d->dst],v);
}
OP(Unhandled){(void)f;error(d,"R306","Operasi gagal");}
OP(Stop){
    U status=d->a<0?0:f[d->a].bits;
    if(status>125) error(d,"R307","Status stop tidak sah");
    quit(status);
}
OP(Wait){
    U ms=f[d->a].bits;
    long ts[2]={long(ms/1000),long((ms%1000)*1000000)};
    while(sys(35,long(ts),long(ts))==-4){}
}
