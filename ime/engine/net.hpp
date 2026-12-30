#pragma once
#include "text.hpp"
#include <deque>
#include <atomic>

namespace duet {
// One instance per active keyboard context. All immutable weights are shared
// through the read-only file mapping. Only evaluated prefixes allocate states.
class Network {
    static constexpr int D=256, Layers=6, Batch=8, Limit=768;
    struct State {
        int parent,depth;
        float k[Layers][D], v[Layers][D], out[D];
    };
    struct Matrix {const int16_t *w;const float *bias;float scale;};
    struct Block {const float *n1,*b1,*n2,*b2;Matrix qkv,proj,up,down;};
    Bytes data;
    const uint16_t *ids;
    float characterScale,positionScale;
    Block blocks[Layers];
    std::unordered_map<wstring,int> slots;
    std::deque<State> states;
    State *batch[Batch];
    int pending=0;
    // The UI thread can supersede one spelling while its prefixes are
    // being scored. Only this atomic generation crosses threads.
    const std::atomic<uint32_t>* generation=nullptr;
    uint32_t expected=0;
    alignas(16) float x[Batch][D],y[Batch][D],proj[Batch][D],qkv[Batch][3*D],wide[Batch][4*D];
    alignas(16) int16_t input[Batch][4*D];
    const float *floats(uint32_t pos) const {return reinterpret_cast<const float*>(data+pos);}
    int id(wchar_t c) const {return static_cast<unsigned>(c)<65536?ids[static_cast<unsigned>(c)]:1;}
    void project(Matrix m,const float *src,int n,float *out,int cols,int count,int pitch);
    void attention(int b,int layer);
    void flush();
    float score(int slot,int token) const;
    void add(const wstring &text);
public:
    explicit Network(Bytes image);
    void watch(const std::atomic<uint32_t>& current,uint32_t job){generation=&current;expected=job;}
    bool stale()const{return generation&&generation->load(std::memory_order_relaxed)!=expected;}
    void clear();
    size_t size() const {return states.size();}
    vector<double> totals(const wstring& context,const vector<wstring> &texts);
};
}
