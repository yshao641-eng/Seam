#include "net.hpp"
#include <cstdio>
#include <chrono>
#include <fstream>
using namespace duet;
int main(int argc,char **argv) {
    if(argc<2)return 64;
    std::ifstream f(argv[1],std::ios::binary);
    vector<Byte> input(pack::size);
    if(!f.read((char*)input.data(),input.size()))return 1;
    Network net(input.data());
    vector<wstring> tests={L"我想打羽毛球了",L"我的发胶",L"面团在发酵",L"今年我十六岁了",L"哎呦我去"};
    // Independently scored by the original WASM model with scores.js.
    // Allow a small tolerance for SIMD and activation quantization.
    constexpr double reference[]={-3.9069,-5.1518,-5.9232,-3.6296,-4.8261};
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<12;i++){
        net.clear();
        auto totals=net.totals({},tests);
        for(size_t j=0;j<tests.size();j++){
            const auto score=totals[j]/tests[j].size();
            if(!i)printf("%.5f ",score);
            if(!std::isfinite(score)||std::abs(score-reference[j])>.01)return 2;
        }
    }
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    printf("\n%.3f ms per token\n",ms/12/net.size());
}
