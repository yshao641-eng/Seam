#include "keyboard.hpp"
#include "util.hpp"
using namespace duet;
// Run the actual composition state machine, including every boundary.
// This intentionally does not call the editor's whole-string conversion.
wstring type(Engine& engine,const Dictionary& d,const wstring& input,bool verbose){
    Keyboard keyboard;
    wstring written;
    for(size_t i=0;i<=input.size();i++){
        auto ch=i<input.size()?input[i]:0;
        Stroke key{Key::Boundary,(wchar_t)ch};
        if(!ch)key.key=Key::Finish;
        else if(ch==L' ')key.key=Key::Space;
        else if(ch<128&&(lower((char)ch)||upper((char)ch)||((keyboard.active()||keyboard.left().gap)&&(digit((char)ch)||ch=='\''))))key.key=Key::Character;
        else if(ch>=0x10000||(ch>=0xd800&&ch<0xe000))key.key=Key::External;
        else if(han(ch)&&!keyboard.active()){
            size_t n=i+1;while(n<input.size()&&han(input[n]))n++;
            auto run=input.substr(i,n-i);written+=run;
            keyboard.clear();
            // Native test cases with Han literals use the predictor's
            // explicit context test instead of reading another app's text.
            i=n-1;continue;
        }
        Choice prediction;
        if(keyboard.resolution(key))prediction=engine.suggest(keyboard.input(),keyboard.left());
        if(verbose&&!prediction.text.empty())std::cerr<<"["<<keyboard.input()<<"] -> "<<bytes(prediction.text)<<" "<<prediction.defer<<"\n";
        auto edit=keyboard.press(d,key,prediction);
        if(edit.finish)written+=edit.text;
        if(!edit.consume&&ch)written+=(wchar_t)ch;
    }
    return written;
}
int main(int argc,char **argv) {
    if(argc<2)return 64;
    const auto data=loadBytes(argv[1]);
    Dictionary dict(data.data());
    Engine model(dict);
    int total=0,bad=0;
    const bool verbose=std::getenv("TRACE")!=nullptr;
    auto start=Clock::now();
    auto process=[&](const string& line){
        if(line.empty()||line[0]=='#')return;
        auto parts=split(line,'|');if(parts.empty())return;
        auto text=utf8(parts[0]);
        model.clear();
        wstring result;
        size_t n=0;while(n<text.size()&&han(text[n]))n++;
        // A leading Han literal in a fixture denotes text already accepted
        // through Duet. This is a predictor-context test, not a paste test.
        size_t start=n+(n&&n<text.size()&&text[n]==L' ');
        if(n&&start<text.size()&&narrow(text.substr(start)).size()==text.size()-start){
            History h;h.consume(dict,text.substr(0,n),start>n);
            result=text.substr(0,n)+model.suggest(narrow(text.substr(start)),h).text;
        }else result=type(model,dict,text,verbose);
        auto actual=bytes(result);
        total++;
        if(parts.size()==1)std::cout<<parts[0]<<" -> "<<actual<<"\n";
        else if(std::find(parts.begin()+1,parts.end(),actual)==parts.end()){
            bad++;std::cout<<parts[0]<<" -> "<<actual<<" <> "<<parts[1]<<"\n";
        }
    };
    for(int i=2;i<argc;i++){
        if(argv[i][0]=='=')process(argv[i]+1);
        else{
            std::ifstream f(argv[i]);if(!f){std::cerr<<"missing "<<argv[i]<<"\n";return 64;}
            string line;while(std::getline(f,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();process(line);}
        }
    }
    std::cout<<(total-bad)<<" / "<<total<<" passed in "<<elapsed(start)/1000<<" s\n";
    return bad!=0;
}
