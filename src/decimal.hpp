#pragma once
// Fixed notation, shortest fractional part which rounds back to the same
// binary64. Build exact decimal midpoint bounds with integer arithmetic.
// Digits are little endian with the units digit at index 1080.
struct Decimal {
    Byte digit[1400];
    int hi,lo;
    void make(U value,int exponent){
        hi=lo=1080;
        do {digit[hi++]=value%10;value/=10;} while(value);
        int factor=exponent<0?5:2;
        if(exponent<0){
            hi+=exponent;
            lo+=exponent;
            for(int i=lo;i<hi;i++){digit[i]=digit[i-exponent];digit[i-exponent]=0;}
        }
        for(int j=0;j<(exponent<0?-exponent:exponent);j++){
            int carry=0;
            for(int i=lo;i<hi;i++){
                int n=digit[i]*factor+carry;
                digit[i]=n%10;carry=n/10;
            }
            if(carry) digit[hi++]=carry;
        }
    }
    int compare(const Decimal& b) const {
        for(int i=1399;i>=0;--i) if(digit[i]!=b.digit[i]) return digit[i]-b.digit[i];
        return 0;
    }
};
static int formatFloat(char* buf,U bits){
    if(!(bits<<1)){bytes(buf,"0.0",3);return 3;}
    int n=0;
    if(bits>>63) buf[n++]='-';
    int order=(bits>>52)&2047;
    U mantissa=(bits&((1ULL<<52)-1))+(order?1ULL<<52:0);
    int power=(order?order:1)-1075;
    Decimal x{},low{},high{},candidate{};
    x.make(mantissa,power);
    low.make(mantissa*4-((order>1&&mantissa==(1ULL<<52))?1:2),power-2);
    high.make(mantissa*4+2,power-2);
    for(int i=1080;i<x.hi;i++) candidate.digit[i]=x.digit[i];
    int cut=1080;
    for(;cut>=x.lo;--cut){
        candidate.digit[cut]=x.digit[cut];
        bool sticky=false;
        for(int i=x.lo;i<cut-1;i++) sticky|=x.digit[i]!=0;
        bool up=x.digit[cut-1]>5||(x.digit[cut-1]==5&&(sticky||x.digit[cut]%2));
        for(int attempt=0;attempt<2;attempt++,up=!up){
            int i=cut;
            if(up){
                while(candidate.digit[i]==9) candidate.digit[i++]=0;
                ++candidate.digit[i];
            }
            if(candidate.compare(low)>=int(mantissa%2)&&candidate.compare(high)<=-int(mantissa%2))
                goto found;
            if(up) for(int k=cut;k<=i;k++) candidate.digit[k]=x.digit[k];
        }
    }
found:
    int leading=1399;
    while(leading>1080&&!candidate.digit[leading]) --leading;
    for(int i=leading;i>=1080;i--) buf[n++]='0'+candidate.digit[i];
    buf[n++]='.';
    if(cut==1080) buf[n++]='0';
    for(int i=1079;i>=cut;i--) buf[n++]='0'+candidate.digit[i];
    return n;
}
