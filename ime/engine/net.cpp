// Native runner for the same variable-length msime 8M Transformer used in
// Duet 3. A row in each SIMD block contains four interleaved dot products.
#include "net.hpp"
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#include <emmintrin.h>
#endif

namespace duet {
Network::Network(Bytes image):data(image),ids(reinterpret_cast<const uint16_t*>(data+pack::tokens)) {
    characterScale=*floats(pack::charactersScale);
    positionScale=*floats(pack::positionsScale);
    for(int l=0;l<Layers;l++){
        const float *p=floats(pack::layers+l*pack::stride);
        auto take=[&](int n){auto r=p;p+=n;return r;};
        auto matrix=[&](int n,int m){
            Matrix block;
            block.scale=*take(16);block.bias=take(m);
            block.w=reinterpret_cast<const int16_t*>(take(n*m/2));
            return block;
        };
        blocks[l]={take(D),take(D),take(D),take(D),matrix(D,3*D),matrix(D,D),matrix(D,4*D),matrix(4*D,D)};
    }
}
void Network::clear(){slots.clear();states.clear();pending=0;}

#if defined(__aarch64__) || defined(_M_ARM64)
using Vec=int32x4_t;
inline Vec madd(Vec sum,int16x8_t row,const int16_t *weight) {
    int16x8_t w=vld1q_s16(weight);
    return vmlal_high_s16(vmlal_s16(sum,vget_low_s16(row),vget_low_s16(w)),row,w);
}
inline void quant(int16_t *dst,const float *s,float factor) {
    vst1q_s16(dst,vcombine_s16(vmovn_s32(vcvtnq_s32_f32(vmulq_n_f32(vld1q_f32(s),factor))),
                                vmovn_s32(vcvtnq_s32_f32(vmulq_n_f32(vld1q_f32(s+4),factor)))));
}
inline int hsum(Vec v){return vaddvq_s32(v);}
inline int16x8_t read8(const int16_t *p){return vld1q_s16(p);}
#else
using Vec=__m128i;
inline __m128i read8(const int16_t *p){return _mm_loadu_si128((const __m128i*)p);}
inline Vec madd(Vec sum,Vec row,const int16_t *weight){
    return _mm_add_epi32(sum,_mm_madd_epi16(row,read8(weight)));
}
inline void quant(int16_t *dst,const float *s,float factor){
    auto f=_mm_set1_ps(factor);
    auto a=_mm_cvtps_epi32(_mm_mul_ps(_mm_loadu_ps(s),f));
    auto b=_mm_cvtps_epi32(_mm_mul_ps(_mm_loadu_ps(s+4),f));
    _mm_storeu_si128((__m128i*)dst,_mm_packs_epi32(a,b));
}
inline int hsum(Vec v) {
    v=_mm_add_epi32(v,_mm_srli_si128(v,8));
    return _mm_cvtsi128_si32(_mm_add_epi32(v,_mm_srli_si128(v,4)));
}
#endif

void Network::project(Matrix mat,const float *src,int n,float *out,int m,int count,int pitch) {
    float scale[Batch];
    for(int b=0;b<count;b++){
        const float *s=src+b*pitch;
        float maximum=1e-8f;
        for(int i=0;i<n;i++)maximum=std::max(maximum,std::abs(s[i]));
        const float inv=8191.0f/maximum;
        for(int i=0;i<n;i+=8)quant(input[b]+i,s+i,inv);
        scale[b]=mat.scale/inv;
    }
    for(int j=0;j<m;j+=4){
        const int16_t *block=mat.w+j*n;
        for(int b=0;b<count;b+=2){
            Vec a{},c{},d{},e{},a2{},c2{},d2{},e2{};
            for(int i=0;i<n;i+=8){
                const int16_t *w=block+4*i;
                auto v=read8(input[b]+i);
                a=madd(a,v,w);c=madd(c,v,w+8);d=madd(d,v,w+16);e=madd(e,v,w+24);
                if(b+1<count){
                    auto v2=read8(input[b+1]+i);
                    a2=madd(a2,v2,w);c2=madd(c2,v2,w+8);d2=madd(d2,v2,w+16);e2=madd(e2,v2,w+24);
                }
            }
            auto write=[&](int k,Vec f,Vec g,Vec h,Vec i) {
                auto dest=out+k*m+j;
                dest[0]=mat.bias[j]+hsum(f)*scale[k];dest[1]=mat.bias[j+1]+hsum(g)*scale[k];
                dest[2]=mat.bias[j+2]+hsum(h)*scale[k];dest[3]=mat.bias[j+3]+hsum(i)*scale[k];
            };
            write(b,a,c,d,e);
            if(b+1<count)write(b+1,a2,c2,d2,e2);
        }
    }
}
static void norm(float *out,const float *s,const float *w,const float *b) {
    float mean=0,variance=0;
    for(int i=0;i<256;i++)mean+=s[i];
    mean/=256;
    for(int i=0;i<256;i++){float d=s[i]-mean;variance+=d*d;}
    float r=1.0f/std::sqrt(variance/256+1e-5f);
    for(int i=0;i<256;i++)out[i]=(s[i]-mean)*r*w[i]+b[i];
}
static inline float dot(const float *a,const float *b,int n){
    float result=0;for(int i=0;i<n;i++)result+=a[i]*b[i];return result;
}
static inline float gelu(float z){
    float x=0.7978845608f*z*(1.0f+0.044715f*z*z);
    x=std::clamp(x,-4.97f,4.97f);
    float u=x*x;
    float top=x*(135135.0f+u*(17325.0f+u*(378.0f+u)));
    float bot=135135.0f+u*(62370.0f+u*(3150.0f+28.0f*u));
    return 0.5f*z*(1.0f+top/bot);
}
void Network::attention(int b,int layer) {
    State *s=batch[b];
    float values[D];
    const State *route[D];
    const int n=s->depth+1;
    for(int i=0;i<n;i++){
        route[i]=s;if(i+1<n)s=&states[s->parent];
    }
    for(int head=0;head<D;head+=64){
        float peak=-1e30f,sum=0;
        for(int i=0;i<n;i++){
            float a=dot(qkv[b]+head,route[i]->k[layer]+head,64)*0.125f;
            values[i]=a;peak=std::max(peak,a);
        }
        for(int i=0;i<n;i++){values[i]=std::exp(values[i]-peak);sum+=values[i];}
        float *dest=y[b]+head;
        std::fill_n(dest,64,0.f);
        for(int i=0;i<n;i++){
            const float *v=route[i]->v[layer]+head;
            float weight=values[i]/sum;
            for(int j=0;j<64;j++)dest[j]+=weight*v[j];
        }
    }
}
void Network::flush() {
    int count=pending;pending=0;
    if(!count)return;
    for(int l=0;l<Layers;l++){
        const auto &layer=blocks[l];
        for(int b=0;b<count;b++)norm(y[b],x[b],layer.n1,layer.b1);
        project(layer.qkv,y[0],D,qkv[0],3*D,count,D);
        for(int b=0;b<count;b++){
            std::copy_n(qkv[b]+D,D,batch[b]->k[l]);
            std::copy_n(qkv[b]+2*D,D,batch[b]->v[l]);
            attention(b,l);
        }
        project(layer.proj,y[0],D,proj[0],D,count,D);
        for(int b=0;b<count;b++){
            for(int i=0;i<D;i++)x[b][i]+=proj[b][i];
            norm(y[b],x[b],layer.n2,layer.b2);
        }
        project(layer.up,y[0],D,wide[0],4*D,count,D);
        for(int b=0;b<count;b++)for(float &v:wide[b])v=gelu(v);
        project(layer.down,wide[0],4*D,y[0],D,count,4*D);
        for(int b=0;b<count;b++)for(int i=0;i<D;i++)x[b][i]+=y[b][i];
    }
    for(int b=0;b<count;b++)norm(batch[b]->out,x[b],floats(pack::lastWeight),floats(pack::lastBias));
}
void Network::add(const wstring &text) {
    const int parent=text.empty()?-1:slots.at(text.substr(0,text.size()-1));
    const int token=text.empty()?2:id(text.back());
    slots.emplace(text,(int)states.size());
    auto &state=states.emplace_back();
    state.parent=parent;
    state.depth=(int)text.size();
    const Byte *ch=data+pack::characters+token*D,*pos=data+pack::positions+state.depth*D;
    const float *off=floats(pack::shift);
    for(int i=0;i<D;i++){
        float a=((int)ch[i]-(int)pack::charactersZero)*characterScale;
        float b=((int)pos[i]-(int)pack::positionsZero)*positionScale;
        x[pending][i]=a+off[i]+b;
    }
    batch[pending++]=&state;
    if(pending==Batch)flush();
}
float Network::score(int slot,int token) const {
    if(token==1)return -6.5f;
    const Byte *ch=data+pack::characters+token*D;
    const auto &output=states[slot].out;
    float sum=0;
    for(int i=0;i<D;i++)sum+=output[i]*(((int)ch[i]-(int)pack::charactersZero)*characterScale);
    return sum;
}
vector<double> Network::totals(const wstring &context,const vector<wstring> &texts) {
    if(texts.empty())return {};
    if(stale())return vector<double>(texts.size(),-1e5);
    const wstring left=context.size()>64?context.substr(context.size()-64):context;
    vector<wstring> needed;
    std::unordered_set<wstring> seen;
    for(const auto &h:texts) {
        if (h.empty()||h.size()+left.size()>D)return vector<double>(texts.size(),-1e5);
        auto s=left+h;
        for(;;) {
            s.pop_back();
            if (slots.count(s)||!seen.insert(s).second)break;
            needed.push_back(s);
            if(s.empty())break;
        }
    }
    if(needed.size()+slots.size()>Limit){
        if(!slots.empty()) {clear();return totals(context,texts);}
        auto mid=texts.begin()+texts.size()/2;
        auto a=totals(context,vector<wstring>(texts.begin(),mid));
        auto b=totals(context,vector<wstring>(mid,texts.end()));
        a.insert(a.end(),b.begin(),b.end());return a;
    }
    std::stable_sort(needed.begin(),needed.end(),[](const auto& a,const auto& b){return a.size()<b.size();});
    for(const auto& s:needed){
        // Keep only complete batches in the reusable cache. A partial
        // batch must be flushed before its prefix can be scored again.
        if(!pending&&stale())return vector<double>(texts.size(),-1e5);
        add(s);
    }
    flush();
    vector<double> result;
    for(const auto &h:texts) {
        wstring prefix=left;
        double sum=0;
        for(auto c:h) {sum+=score(slots.at(prefix),id(c));prefix+=c;}
        result.push_back(sum);
    }
    return result;
}
}
