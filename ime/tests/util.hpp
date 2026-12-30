#pragma once
#include "text.hpp"
#include <fstream>
#include <iostream>
#include <chrono>
using namespace duet;
inline vector<Byte> loadBytes(const char *file){
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    if(!f.good()||f.tellg()!=std::streampos(pack::size)){std::cerr<<"Need Duet.dat\n";exit(1);}
    f.seekg(0);
    vector<Byte> b(pack::size);f.read((char*)b.data(),b.size());return b;
}
inline string bytes(wstring_view text) {
    string out;
    for(size_t i=0;i<text.size();i++){
        unsigned c=text[i];
        if(c>=0xd800&&c<0xdc00&&i+1<text.size()&&text[i+1]>=0xdc00&&text[i+1]<0xe000)
            c=0x10000+((c-0xd800)<<10)+(text[++i]-0xdc00);
        if(c<0x80)out.push_back((char)c);
        else {
            if(c<0x800)out.push_back((char)(0xc0|(c>>6)));
            else {
                if(c<65536)out.push_back((char)(0xe0|(c>>12)));
                else {out.push_back((char)(0xf0|(c>>18)));out.push_back((char)(0x80|((c>>12)&63)));}
                out.push_back((char)(0x80|((c>>6)&63)));
            }
            out.push_back((char)(0x80|(c&63)));
        }
    }
    return out;
}
using Clock=std::chrono::steady_clock;
inline double elapsed(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
