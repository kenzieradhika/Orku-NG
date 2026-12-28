#pragma once
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace std::string_literals;

inline std::string seed_read(const std::string& name){
    std::ifstream f(name,std::ios::binary);
    if(!f) throw std::runtime_error("input.ork tidak terbaca");
    return {std::istreambuf_iterator<char>(f),{}};
}
inline long long seed_length(const std::string& s){
    long long n=0;
    for(unsigned char c:s) if((c&192)!=128) ++n;
    return n;
}
inline std::string seed_at(const std::string& s,long long index){
    size_t start=0;
    while(start<s.size()){
        size_t end=start+1;
        while(end<s.size()&&(s[end]&192)==128) ++end;
        if(index--==0) return s.substr(start,end-start);
        start=end;
    }
    throw std::out_of_range("string.at");
}
inline bool seed_contains(const std::string& s,const std::string& part){
    return s.find(part)!=std::string::npos;
}
template<class T> void seed_print(const T& x){std::cout<<std::boolalpha<<x<<'\n';}
