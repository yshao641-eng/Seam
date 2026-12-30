#include "predict.hpp"
#include "util.hpp"
int main(int argc,char**argv) {
    if(argc<2)return 64;
    auto buffer=loadBytes(argv[1]);
    Dictionary dictionary(buffer.data());
    Predictor model(dictionary);
    for(int i=2;i<argc;i++){
        auto args=split(argv[i],':');
        auto start=Clock::now();
        const auto answers=model.predict(args.at(0),args.size()>1?utf8(args[1]):L"");
        printf("%s %.1fms",args[0].c_str(),elapsed(start));
        for(size_t j=0;j<answers.size()&&j<5;j++){
            const auto &r=answers[j];
            printf(" %s%s %.2f(%.2f/%.1f)",bytes(r.text).c_str(),r.corrected.empty()?"":"*",r.score,r.neural,r.chat);
        }
        puts("");
    }
}
