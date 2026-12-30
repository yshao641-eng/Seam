#include "engine.hpp"
#include "util.hpp"
int main(int argc,char**argv){
    if(argc<2)return 64;
    auto bytesIn=loadBytes(argv[1]);
    Dictionary dict(bytesIn.data());
    Engine engine(dict);
    for(int i=2;i<argc;i++){
        History h;
        auto start=Clock::now();
        auto strings=split(argv[i],'|');
        for(size_t k=0;k+1<strings.size();k++)h=Engine::accept(dict,h,utf8(strings[k]),true);
        auto ans=engine.suggest(strings.back(),h);
        printf("%s => [%s] %s %s %.1fms",argv[i],bytes(ans.text).c_str(),ans.corrected.c_str(),ans.defer?"hold":"",elapsed(start));
        for(auto &opt:ans.options)printf(" /%s",bytes(opt).c_str());
        puts("");
    }
}
