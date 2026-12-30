#pragma once
#include "keyboard.hpp"
#include "proof.hpp"
namespace duet {
// The decoder owns its raw spelling and linguistic look-ahead. Writer owns
// a small editable phrase so spaces, a/an and punctuation can be fixed
// before it leaves the composition. It never reaches into committed text.
class Writer {
    Keyboard keys;
    Sentence sentence;
    std::shared_ptr<const Nearby> snapshot;
    wstring prefix,visible,original,previousText;
    wstring dotted,beforeDot;
    wstring liveHead;
    size_t liveLength=0;
    unsigned held=0;
    bool spaced=false;
    bool domain(const string& label)const;
    Edit show(wstring text);
    Edit end(wstring text,bool consume=true);
    Edit finish(const Dictionary& dict,wstring raw,End action,bool consume,bool carry=false);
    void dropHead(){liveHead.clear();liveLength=0;}
public:
    bool active()const{return keys.active()||!prefix.empty();}
    bool pending()const{return keys.pending()||(!keys.active()&&!prefix.empty());}
    bool composingWord()const{return keys.active()&&!keys.pending();}
    bool paused()const{return keys.paused();}
    const string &input()const{return keys.input();}
    const History& left()const{return keys.left();}
    const wstring& display()const{return visible;}
    void setNearby(std::shared_ptr<const Nearby> context);
    void clear(){*this=Writer{};}
    bool resolution(Stroke key)const{return keys.resolution(key);}
    Edit preview(const Dictionary& dict,const Choice& answer);
    Edit press(const Dictionary& dict,Stroke key,const Choice& answer={},int index=0);
};
}
