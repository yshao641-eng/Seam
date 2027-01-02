#include "writer.hpp"
#include "util.hpp"
using namespace seam;
namespace {
wstring type(Engine& model,const Dictionary& dict,wstring_view input,bool trace){
    Writer keyboard;
    // ⇄ models the optional Join Pinyin preference for this test line.
    if(!input.empty()&&input.front()==L'⇄'){keyboard.setKeepSpace(false);input.remove_prefix(1);}
    wstring written;
    auto answer=[&](){
        auto result=model.suggest(keyboard.input(),keyboard.left());
        correctSpelling(dict,keyboard.left(),keyboard.input(),result);
        return result;
    };
    auto invoke=[&](Stroke key){
        Choice choice;
        if(keyboard.resolution(key))choice=answer();
        auto edit=keyboard.press(dict,key,choice);
        if(trace)std::cerr<<bytes(widen(keyboard.input()))<<" => ["<<bytes(edit.text)<<"] "<<(edit.finish?"commit":"live")<<"\n";
        if(edit.finish)written+=edit.text;
        return edit;
    };
    for(size_t i=0;i<input.size();++i){
        auto ch=input[i];
        if(ch==L'⏳'){
            if(keyboard.composingWord())keyboard.preview(dict,answer());
            continue;
        }
        if(ch==L'⏎'){invoke({Key::Submit});continue;}
        if(ch==L'⎋'){invoke({Key::Cancel});continue;}
        if(ch==L'⤷'){invoke({Key::Literal});continue;}
        if(ch==L'⌫'){invoke({Key::Backspace});continue;}
        if(ch==L'␣'){invoke({Key::ForceSpace});continue;}
        Stroke key{Key::Boundary,ch};
        if(ch==L' ')key.key=Key::Space;
        else if(ch<128&&(lower((char)ch)||upper((char)ch)||
              ((keyboard.active()||keyboard.left().gap)&&digit((char)ch))||
              (ch==L'\''&&keyboard.composingWord())))key.key=Key::Character;
        else if(ch>=0x10000||(ch>=0xd800&&ch<0xe000))key.key=Key::External;
        if(keyboard.paused()&&ch!=L' '&&ch!=96){written+=ch;continue;}
        if(!keyboard.active()&&!keyboard.paused()&&key.key==Key::Character)
            keyboard.setNearby(Nearby::collect(dict,written));
        if(keyboard.rollover(key)){
            invoke({Key::Accept});
            keyboard.setNearby(Nearby::collect(dict,written));
        }
        if(!invoke(key).consume)written+=ch;
    }
    return written+(keyboard.composingWord()?keyboard.preview(dict,answer()).text:keyboard.display());
}
}
int main(int argc,char**argv){
    if(argc<3)return 64;
    const auto data=loadBytes(argv[1]);
    Dictionary dict(data.data());Engine model(dict);
    bool trace=std::getenv("TRACE")!=nullptr;
    int total=0,good=0;
    auto run=[&](const string& line){
        if(line.empty()||line[0]=='#')return;
        auto parts=split(line,'|');if(parts.empty())return;
        model.clear();
        auto result=bytes(type(model,dict,utf8(parts[0]),trace));
        if(parts.size()==1)std::cout<<parts[0]<<" -> "<<result<<"\n";
        else{
            // Keep expected trailing spaces visible in the fixtures.
            for(size_t pos=0;(pos=parts[1].find("␠",pos))!=string::npos;pos++)
                parts[1].replace(pos,3," ");
            ++total;
            if(result==parts[1])++good;
            else std::cout<<"["<<parts[0]<<"] -> ["<<result<<"] <> ["<<parts[1]<<"]\n";
        }
    };
    for(int i=2;i<argc;i++){
        if(argv[i][0]=='=')run(argv[i]+1);
        else{
            std::ifstream file(argv[i]);if(!file)return 64;
            string line;
            while(std::getline(file,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();run(line);}
        }
    }
    std::cout<<good<<" / "<<total<<" writing checks passed\n";
    return good!=total;
}
