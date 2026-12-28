// Freestanding Linux x86-64 runtime. No headers from the host language runtime.
#include "native_api.hpp"
#include "corelib.hpp"
using U=unsigned long;
using I=__int128;
using UI=unsigned __int128;
using Byte=unsigned char;
using V=Cell;
using D=const Args;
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
// The emitter keeps the active frame in r12 across primitive calls.
register V* current asm("r12");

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
struct Handler {Handler* outer;U address,stack,dest;};
struct Job {long pid,fd;};
struct Group {Job jobs[16];U count;};
struct Report {int line,col;char code[4];};
struct Frame {V* caller;U count,depth,dest;Handler* handler;Group* group;long report;};
static Frame* frameOf(V* f){return ((Frame*)f)-1;}
static void dropHandler(V* f,bool rollback){
    Frame* frame=frameOf(f);
    Handler* h=frame->handler;
    auto saved=(V*)(h+1);
    for(U i=0;i<frame->count;i++){
        if(rollback) replace(f[i],saved[i]);
        else release(saved[i]);
    }
    frame->handler=h->outer;
    sys(11,long(h),sizeof(Handler)+frame->count*sizeof(V));
}
static V* dropFrame(V* f){
    Frame* frame=frameOf(f);
    V* caller=frame->caller;
    while(frame->handler) dropHandler(f,false);
    for(U i=0;i<frame->count;i++) release(f[i]);
    sys(11,long(frame),sizeof(Frame)+frame->count*sizeof(V));
    return caller;
}
extern "C" void rtBeginTry(V* f,D* d,U address,U stack){
    Frame* frame=frameOf(f);
    auto h=(Handler*)allocate(sizeof(Handler)+frame->count*sizeof(V));
    *h={frame->handler,address,stack,U(d->dst)};
    frame->handler=h;
    auto saved=(V*)(h+1);
    for(U i=0;i<frame->count;i++) copy(saved[i],f[i]);
}
OP(EndTry){(void)d;dropHandler(f,false);}

// Only generated Orku code is resumed. Its live state consists of the
// frame slots and stack pointer. Runtime helpers never own C++ destructors.
[[noreturn]] static void resume(V* f,V message){
    while(!frameOf(f)->handler) f=dropFrame(f);
    Handler saved=*frameOf(f)->handler;
    dropHandler(f,true);
    replace(f[saved.dest],message);
    current=f;
    asm volatile("mov %0,%%rsp; jmp *%1"::"r"(saved.stack),"r"(saved.address):"memory");
    __builtin_unreachable();
}
[[noreturn]] static void error(D* d,const char* code,const char* msg,const char* suffix="",U size=~0UL,V owned={}){
    if(size==~0UL) size=len(msg);
    if(*code=='R'){
        for(V* f=current;f;f=frameOf(f)->caller){
            if(!frameOf(f)->handler) continue;
            U tail=len(suffix);
            V caught=scalar(0,String);
            caught.heap=block(6+size+tail);
            caught.heap->size=5+size+tail;
            char* p=data(caught.heap);
            bytes(p,code,4);p[4]=' ';bytes(p+5,msg,size);bytes(p+5+size,suffix,tail);
            release(owned);
            resume(current,caught);
        }
    }
    // Child diagnostics are delivered by the parent after all joins.
    if(current&&frameOf(current)->report>=0){
        long fd=frameOf(current)->report;
        Report r{d->line,d->col,{}};
        bytes(r.code,code,4);
        if(writeAll(fd,(char*)&r,sizeof r)&&writeAll(fd,msg,size)&&writeAll(fd,suffix,len(suffix))) quit(127);
        quit(128);
    }
    logText(code);logText("  ");logText(d->path);logText(":");logNum(d->line);
    logText(":");logNum(d->col);logText("  ");writeAll(2,msg,size);logText(suffix);logText("\n");
    quit(*code=='E'?2:1);
}
OP(Raise){
    Block* message=f[d->a].heap;
    error(d,"R308",data(message),"",message->size);
}
extern "C" V* rtEnter(V* f,D* d){
    auto frame=(Frame*)allocate(sizeof(Frame)+sizeof(V)*d->imm);
    U depth=f?((Frame*)f)[-1].depth+1:0;
    if(depth>192) error(d,"E010","Struktur terlalu dalam");
    *frame={f,d->imm,depth,U(d->dst),nullptr,nullptr,f?frameOf(f)->report:-1};
    auto slots=(V*)(frame+1);
    for(int i=0;i<d->b;i++) copy(slots[i],f[d->a+i]);
    return slots;
}
extern "C" V* rtLeave(V* f,D* d){
    auto frame=((Frame*)f)-1;
    V* caller=frame->caller;
    if(!caller) quit(0);
    if(d->a>=0) copy(caller[frame->dest],f[d->a]);
    return dropFrame(f);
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
    if(a.kind==List&&op==Add){
        U m=a.heap->size,n=b.heap->size;
        if(m>~U(0)-n||m+n>(~U(0)-sizeof(Block))/sizeof(Entry))
            error(d,"R302","List terlalu besar");
        V v=scalar(0,List);
        v.heap=block((m+n)*sizeof(Entry));
        v.heap->size=m+n;
        for(U i=0;i<m+n;i++){
            auto& item=entries(v.heap)[i];
            item=i<m?entries(a.heap)[i]:entries(b.heap)[i-m];
            retain(item.value);
        }
        return v;
    }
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
static V format(V v){
    if(v.kind==String){retain(v);return v;}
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
    // Keep a short output line in one write even across forked tasks.
    auto b=v.heap;
    bool ok;
    if(b->capacity>b->size){
        auto p=data(b);
        char saved=p[b->size];
        p[b->size]='\n';
        ok=writeAll(1,p,b->size+1);
        p[b->size]=saved;
    }else ok=writeAll(1,data(b),b->size)&&writeAll(1,"\n",1);
    release(v);
    if(!ok) error(d,"R305","Output gagal");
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
    if(frameOf(f)->report>=0) error(d,"R309","ask tidak tersedia dalam tugas");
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
OP(Builtin){
    if(d->mode==Now){
        long ts[2]={};
        sys(228,0,long(ts));
        replace(f[d->dst],scalar(ts[0]*1000+ts[1]/1000000));
        return;
    }
    V a=f[d->a],v{};
    if(d->mode==ValueOr){
        copy(f[d->dst],a.heap->size?entries(a.heap)[0].value:f[d->b]);
        return;
    }
    if(d->mode==Present) v=scalar(a.heap->size!=0,Bool);
    else if(d->mode==Sign) v=scalar((integer(a)>0)-(integer(a)<0));
    else if(d->mode>=Upper){
        auto s=data(a.heap);
        U n=a.heap->size,l=0,r=n;
        switch(d->mode){
        case Upper: case LowerCase:
            v=text(s,n);
            for(U i=0;i<n;i++) data(v.heap)[i]=corelib::changeCase(s[i],d->mode==Upper);
            break;
        case Trim:
            while(l<r&&corelib::space(s[l])) ++l;
            while(r>l&&corelib::space(s[r-1])) --r;
            v=text(s+l,r-l);break;
        case CharAt:
            corelib::character(s,n,f[d->b].bits,l,r);
            if(l==r) error(d,"R303","Indeks di luar batas");
            v=text(s+l,r-l);break;
        case Contains:{
            auto b=f[d->b].heap;
            v=scalar(corelib::contains(s,n,data(b),b->size),Bool);break;
        }
        case JsonValid:v=scalar(corelib::Json{s,n}.valid(),Bool);break;
        case JsonQuote:
            v=scalar(0,String);v.heap=block(n*6+3);
            v.heap->size=corelib::quote(s,n,data(v.heap));break;
        case Exists:v=scalar(len(s)==n&&sys(21,long(s),0)==0,Bool);break;
        case CreateFile:{
            auto b=f[d->b].heap;
            long fd=len(s)==n?sys(2,long(s),1|64|128,0600):-1;
            bool ok=fd>=0&&writeAll(fd,data(b),b->size);
            if(fd>=0&&sys(3,fd)!=0) ok=false;
            v=scalar(ok,Bool);break;
        }
        }
    }else if(d->mode==Length){
        U n=a.heap->size;
        if(a.kind==String) for(U i=0;i<a.heap->size;i++) n-=(data(a.heap)[i]&192)==128;
        v=scalar(n);
    }else if(d->mode==ParseInt) v=parse(a.heap);
    else if(d->mode==ReadFile){
        auto path=data(a.heap);
        long fd=len(path)==a.heap->size?sys(2,long(path)):-1;
        v=fd<0?failure():input(fd,false);
        if(fd>=0) sys(3,fd);
    }else if(d->mode==Abs) v=checked(integer(a)<0?-integer(a):integer(a),I64,d);
    else{
        V b=f[d->b];
        v=(d->mode==Min?integer(a)<integer(b):integer(a)>integer(b))?a:b;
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

// Linux fork supplies an isolated copy-on-write snapshot of all Orku values.
// Each job has a private anonymous file, so even a long error cannot block
// a writer while the parent waits for a different job.
extern "C" long rtSpawn(V* f,D* d){
    Frame* frame=frameOf(f);
    if(frame->report>=0) error(d,"R309","together bertingkat tidak didukung");
    if(!frame->group) frame->group=(Group*)allocate(sizeof(Group));
    Group* group=frame->group;
    long fd=sys(319,long("orku-task"),1); // memfd_create, CLOEXEC
    long pid=fd<0?-1:sys(57);
    if(pid==0){
        for(U i=0;i<group->count;i++) if(group->jobs[i].fd>=0) sys(3,group->jobs[i].fd);
        // The outer try belongs to the parent. The task can set its own handlers.
        for(V* cur=f;cur;cur=frameOf(cur)->caller) frameOf(cur)->handler=nullptr;
        frame->report=fd;
        frame->group=nullptr;
        return 1;
    }
    group->jobs[group->count++]={pid,fd};
    return 0;
}
OP(TaskDone){(void)f;(void)d;quit(126);}
OP(Join){
    Frame* frame=frameOf(f);
    Group* group=frame->group;
    int first=126;
    long report=-1;
    for(U i=0;i<group->count;i++){
        auto job=group->jobs[i];
        int status=0;
        long result=-1;
        if(job.pid>0){
            do{result=sys(61,job.pid,long(&status));}while(result==-4); // wait4
        }
        int code=result<=0||(status&127)?128:(status>>8)&255;
        if(first==126&&code!=126){
            first=code;
            if(code==127){report=job.fd;continue;}
        }
        if(job.fd>=0) sys(3,job.fd);
    }
    frame->group=nullptr;
    sys(11,long(group),sizeof(Group));
    if(first==126) return;
    if(first<=125) quit(first); // explicit stop, including stop 0
    if(report>=0){
        Report header{};
        bool readHeader=sys(8,report,0,0)==0&&sys(0,report,long(&header),sizeof header)==sizeof header;
        V message=readHeader?input(report,false):failure();
        sys(3,report);
        if(!message.failed){
            Args origin=*d;
            origin.line=header.line;origin.col=header.col;
            char code[5]={};bytes(code,header.code,4);
            error(&origin,code,data(message.heap),"",message.heap->size,message);
        }
    }
    error(d,"R309","Tugas tidak dapat diselesaikan");
}
