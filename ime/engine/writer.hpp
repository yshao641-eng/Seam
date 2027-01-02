#pragma once
#include "keyboard.hpp"
#include "proof.hpp"
#include "review.hpp"
namespace seam {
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
    Reading recent;
    Edit handle(const Dictionary&,Stroke,const Choice&,int index);
    size_t liveLength=0;
    unsigned held=0;
    bool spaced=false,keepSpace=true,search=false;
    static bool searchPunctuation(wchar_t c){
        return contains(wstring_view(L",;!?\"()[]{}"),c);
    }
    Edit searchKey(const Dictionary&,Stroke,const Choice&);
    Polished render(const Dictionary& d,wstring_view text,End action=End::Keep)const{
        return polish(d,sentence,text,action,keepSpace);
    }
    bool domain(const string& label)const;
    Edit show(wstring text);
    Edit end(wstring text,bool consume=true);
    Edit finish(const Dictionary& dict,wstring raw,End action,bool consume,bool carry=false);
    void dropHead(){liveHead.clear();liveLength=0;}
public:
    void setKeepSpace(bool v){keepSpace=v;}
    void setSearch(bool v){search=v;}
    bool searching()const{return search;}
    bool active()const{return keys.active()||!prefix.empty();}
    bool pending()const{return keys.pending()||(!keys.active()&&!prefix.empty());}
    bool composingWord()const{return keys.active()&&!keys.pending();}
    bool paused()const{return keys.paused();}
    const string &input()const{return keys.input();}
    const History& left()const{return keys.left();}
    const wstring& display()const{return visible;}
    void setNearby(std::shared_ptr<const Nearby> context);
    void clear(){*this=Writer{};}
    bool canReview()const{return composingWord()||bool(recent);}
    string spelling()const{return composingWord()?keys.input():recent.keys;}
    Reading inspect(const Dictionary&,const Choice&)const;
    bool hasPreview()const{return liveLength>0;}
    bool resolution(Stroke key)const{
        if(search&&key.key==Key::Boundary&&!searchPunctuation(key.typed))return false;
        return keys.resolution(key);
    }
    bool rollover(Stroke key)const;
    Edit preview(const Dictionary& dict,const Choice& answer);
    Edit press(const Dictionary& dict,Stroke key,const Choice& answer={},int index=0);
};
}
