#include "engine.hpp"
#include "runs.hpp"
#include "util.hpp"
using namespace seam;
int main(int argc,char **argv){
    if(argc<3)return 64;
    const bool fallback=string_view(argv[2])=="--fallback";
    if(fallback&&argc<4)return 64;
    const auto data=loadBytes(argv[1]);
    Dictionary dict(data.data());Engine model(dict);
    int good=0,total=0;
    bool trace=std::getenv("TRACE")!=nullptr;
    auto process=[&](const string& line){
        if(line.empty()||line[0]=='#')return;
        auto parts=split(line,'|');
        if(parts.size()<2){std::cerr<<"Bad context fixture\n";exit(64);}
        auto field=parts[0]=="-"?wstring{}:utf8(parts[0]);
        std::replace(field.begin(),field.end(),L'¶',L'\n');
        History h;h.nearby=Nearby::collect(dict,field);
        model.clear();
        auto selection=fallback?quickReading(dict,parts[1],h):model.suggest(parts[1],h);
        auto result=bytes(selection.text);
        bool pass=parts.size()<3||result==parts[2];
        if(parts.size()>=4)for(auto& alt:split(parts[3]))if(alt!=result&&
           std::find(selection.options.begin(),selection.options.end(),utf8(alt))==selection.options.end())pass=false;
        if(!pass||trace||parts.size()<3){
            std::cout<<parts[0]<<" | "<<parts[1]<<" -> "<<result;
            if(!pass)std::cout<<" <> "<<parts[2];
            for(auto &opt:selection.options)std::cout<<" / "<<bytes(opt);
            std::cout<<"\n";
        }
        if(parts.size()>2){total++;if(pass)good++;}
    };
    for(int index=fallback?3:2;index<argc;index++){
        if(argv[index][0]=='=')process(argv[index]+1);
        else{
            std::ifstream f(argv[index]);if(!f)return 64;
            string line;while(std::getline(f,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();process(line);}
        }
    }
    std::cout<<good<<" / "<<total<<" context checks passed\n";
    return good==total?0:1;
}
