#pragma once
#include "pack.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace seam {
using std::string;
using std::wstring;
using std::string_view;
using std::wstring_view;
using std::vector;
using Byte=unsigned char;
using Bytes=const Byte*;

template<class T> inline bool contains(const T& collection, typename T::value_type c) {
    return collection.find(c)!=T::npos;
}
inline bool oneOf(string_view key,string_view list) {
    if (key.empty()) return false;
    while (!list.empty()) {
        const auto i=list.find(' ');
        if (list.substr(0,i)==key) return true;
        if (i==list.npos) return false;
        list.remove_prefix(i+1);
    }
    return false;
}
template<class T> inline bool ends(const T& s, std::basic_string_view<typename T::value_type> end){
    return s.size()>=end.size() && s.compare(s.size()-end.size(),end.size(),end)==0;
}
inline bool endsAny(wstring_view s,std::initializer_list<wstring_view> options) {
    for (auto item:options) if (ends(s,item)) return true;
    return false;
}
inline bool han(wchar_t ch) {return ch>=0x3400 && ch<=0x9fff;}
inline bool lower(char c) {return c>='a' && c<='z';}
inline bool adjacent(char a,char b){
    if(!lower(a)||!lower(b))return false;
    constexpr string_view rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    int x=0,y=0,u=0,v=0;
    for(int j=0;j<3;j++){
        const int offset=j==0?0:j==1?1:3;
        if(auto i=rows[j].find(a);i!=string_view::npos){x=(int)i*4+offset;y=j;}
        if(auto i=rows[j].find(b);i!=string_view::npos){u=(int)i*4+offset;v=j;}
    }
    return std::abs(x-u)<=4&&std::abs(y-v)<=1;
}
inline bool upper(char c) {return c>='A' && c<='Z';}
inline bool digit(char c) {return c>='0' && c<='9';}
inline string fold(string s) {for(char& c:s) if(upper(c)) c+=32;return s;}
inline wstring widen(string_view s) {return wstring(s.begin(),s.end());}
inline string narrow(wstring_view s) {
    string out;
    for(wchar_t c:s) { if(static_cast<unsigned>(c)>=128) return ""; out.push_back(static_cast<char>(c));}
    return out;
}
// Tables contain canonical UTF-8. Values from the Windows document never pass
// through this decoder. Those stay in UTF-16 from the TSF boundary onward.
inline wstring utf8(string_view text) {
    wstring out;
    for (size_t i=0;i<text.size();) {
        unsigned cp=(Byte)text[i++];
        if (cp>=128) {
            int n=cp<224?1:cp<240?2:3;
            cp&=(1u<<(6-n))-1;
            while (n-- && i<text.size()) cp=(cp<<6)|((Byte)text[i++]&63);
        }
        if constexpr(sizeof(wchar_t)==2) {
            if (cp>=65536) {
                cp-=65536;out.push_back((wchar_t)(0xd800+(cp>>10)));
                cp=0xdc00+(cp&1023);
            }
        }
        out.push_back((wchar_t)cp);
    }
    return out;
}
inline vector<string> split(string_view s,char separator=' ') {
    vector<string> out;
    while (!s.empty()) {
        auto end=s.find(separator);
        if (end) out.emplace_back(s.substr(0,end));
        if (end==s.npos) break;
        s.remove_prefix(end+1);
    }
    return out;
}
inline int parseInt(string_view v) {
    int n=0;
    for(char c:v) {if (!digit(c)) break;n=10*n+(c-'0');}
    return n;
}
struct Table {
    const uint32_t *offsets;
    const char *values;
    uint32_t count;
    Table(Bytes p,uint32_t i,uint32_t content,uint32_t entries):
        offsets(reinterpret_cast<const uint32_t*>(p+i)), values((const char*)p+content),count(entries/4){}
    const char* at(uint32_t i) const {return values+offsets[i];}
    string_view operator()(string_view key) const {
        uint32_t a=0,b=count;
        while (a<b) {
            const auto i=(a+b)/2;
            const char *k=at(i);
            const int compare=key.compare(k);
            if (!compare) return k+key.size()+1;
            if (compare<0)b=i;
            else a=i+1;
        }
        return {};
    }
};
#define SEAM_TABLE(name) Table name{data,pack::name,pack::name##Data,pack::name##Size}
struct Dictionary {
    Bytes data;
    SEAM_TABLE(basic);
    SEAM_TABLE(english);
    SEAM_TABLE(syllables);
    SEAM_TABLE(informal);
    SEAM_TABLE(shortcuts);
    SEAM_TABLE(gloss);
    SEAM_TABLE(topics);
    SEAM_TABLE(verbs);
    SEAM_TABLE(tags);
    SEAM_TABLE(contractions);
    SEAM_TABLE(odds);
    SEAM_TABLE(proof);
    explicit Dictionary(Bytes p):data(p){}
    int rank(string_view text)const {return parseInt(english(text));}
    wstring cue(wstring_view word)const {
        if (word.empty()) return {};
        const string ascii=narrow(word);
        if (ascii.empty())return wstring(word);
        return utf8(gloss(fold(ascii)));
    }
};
#undef SEAM_TABLE
}
