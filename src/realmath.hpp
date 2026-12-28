#pragma once
// Shared binary64 helpers so interpreter and freestanding native runtime agree
// bit-for-bit without linking libm.
namespace realmath {
inline unsigned long bits(double x){return __builtin_bit_cast(unsigned long,x);}
inline double fromBits(unsigned long b){return __builtin_bit_cast(double,b);}
inline double sqrt(double x){
    double r;
    asm("sqrtsd %1,%0":"=x"(r):"x"(x));
    return r;
}
inline double trunc(double x){
    if(x!=x) return x;
    if(x>=9.22e18||x<=-9.22e18) return x;
    return (double)(long long)x;
}
inline double floor(double x){
    double t=trunc(x);
    return t>x?t-1:t;
}
inline double ceil(double x){
    double t=trunc(x);
    return t<x?t+1:t;
}
inline double round(double x){
    double t=trunc(x),f=x-t;
    if(f>=0.5) return t+1;
    if(f<=-0.5) return t-1;
    return t;
}
inline double log(double x){
    if(x<=0) return __builtin_huge_val();
    unsigned long b=bits(x);
    int k=int((b>>52)&2047)-1023;
    b=(b&((1UL<<52)-1))|(1023UL<<52);
    double m=fromBits(b);
    if(m>1.4142135623730951){m*=0.5;++k;}
    double y=(m-1)/(m+1),y2=y*y,term=y,sum=0;
    for(int n=1;n<99;n+=2){
        sum+=term/n;
        term*=y2;
    }
    return 2*sum+k*0.693147180559945309417232121458176568;
}
inline double exp(double x){
    if(x>709.782712893384) return __builtin_huge_val();
    if(x<-745.1332191019411) return 0;
    double kd=floor(x*1.4426950408889634+0.5);
    int k=(int)kd;
    double r=x-kd*0.693147180559945309417232121458176568;
    double sum=1,term=1;
    for(int i=1;i<28;++i){
        term*=r/i;
        sum+=term;
    }
    for(;k>0;--k) sum*=2;
    for(;k<0;++k) sum*=0.5;
    return sum;
}
inline double pow(double x,double y){
    if(y==0) return 1;
    if(x==1) return 1;
    if(x==-1){
        double t=trunc(y);
        if(t!=y) return __builtin_huge_val();
        long long n=(long long)t;
        return (n&1)?-1:1;
    }
    double t=trunc(y);
    if(t==y&&y>=-1024&&y<=1024){
        long long n=(long long)t;
        bool neg=n<0;
        if(neg) n=-n;
        double result=1,base=x;
        while(n){
            if(n&1) result*=base;
            n>>=1;
            if(n) base*=base;
        }
        return neg?1/result:result;
    }
    if(x<0) return __builtin_huge_val();
    if(x==0) return y>0?0:__builtin_huge_val();
    return exp(y*log(x));
}
}
