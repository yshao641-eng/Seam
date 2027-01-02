#pragma once
#include "engine.hpp"
namespace seam {
// TSF preedit state. All mutations are made on a proposed copy first, then
// applied only when the host application's edit session accepts the change.
enum class Key {Character,Space,Backspace,Accept,Literal,Cancel,Boundary,Finish,ForceSpace,External,Submit};
struct Stroke {
    Key key;
    wchar_t typed=0;
};
struct Edit {
    wstring text;
    bool finish=false;
    bool consume=true;
};
class Keyboard {
    string raw;
    wstring accepted;
    size_t acceptedLength=0;
    History history;
    bool verbatim=false;
    bool code=false;
    unsigned dot=0;
    wstring shown;
    void resetInput();
public:
    bool active()const{return !raw.empty();}
    bool pending()const{return active()&&raw.back()==' ';}
    bool paused()const{return verbatim||code;}
    void protectToken(){clear();verbatim=true;}
    const string& input() const{return raw;}
    const History& left()const{return history;}
    void setNearby(std::shared_ptr<const Nearby> context){history.nearby=std::move(context);}
    const wstring& display()const{return shown;}
    void clear(){*this=Keyboard{};}
    static bool marker(wchar_t c);
    bool resolution(Stroke key)const;
    Edit press(const Dictionary& dict,Stroke key,const Choice &answer={},int index=0,bool keepSpace=false);
};
}
