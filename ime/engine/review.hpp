#pragma once
#include "engine.hpp"

namespace seam {
// One live span, split at its actual rendered boundaries. An explicit edit
// can replace the middle only. Surrounding text stays exactly as displayed.
struct Reading {
    wstring before,after;
    string keys;
    Choice values;
    explicit operator bool()const{return !values.text.empty()&&!keys.empty();}
    wstring replace(const wstring& word)const{return before+word+after;}
};

struct SavedName {
    string spelling;
    wstring text;
};
using Names=vector<SavedName>;
constexpr size_t MaxSaved=128;
vector<string> readings(const Dictionary&,wchar_t);
wstring characters(const Dictionary&,string_view sound);
void retainSpaces(const Dictionary&,string_view keys,Choice&);
bool spellingsMatch(const Dictionary&,string_view,wstring_view);
bool validName(const Dictionary&,const SavedName&);
void preferNames(const Dictionary&,const Names&,const string&,Choice&);
Reading selectedReading(const Dictionary&,wstring_view visible);
Reading liveReading(const wstring& rendered,const string& raw,const Choice& answer,size_t suffix=0);

class Review {
public:
    enum class Mode {Words,Parts,Characters,Range,Edit};
    struct Part {
        size_t start=0,length=0;
        string spelling;
        vector<wstring> choices;
    };
    vector<Part> parts;
    size_t partIndex=0;
    bool wordEdited=false;
    Reading span;
    wstring draft;
    Choice menu;
    Mode mode=Mode::Words;
    size_t focus=0,extent=0;
    bool grouped=false,converted=false;
    int selection=0;
    string buffer;
    size_t cursor=0;
    bool selectAll=false;
    Mode returnMode=Mode::Words;
    string originalKeys;
    bool changed=false;
    string sound;
    bool remember=false,saved=false;
    bool fromSelection=false;
    void open(const Dictionary&,Reading entry,const Names& names,bool selection=false);
    void updateName(const Dictionary&,const Names&);
    SavedName name(const Dictionary&)const;
    bool part(size_t index);
    void rankOptions();
    bool movePart(int direction);
    bool hasWordRow()const{return !parts.empty()&&(parts.size()>1||parts[0].length<draft.size());}
    bool wordRow()const{return hasWordRow()&&(mode==Mode::Words||mode==Mode::Parts||grouped);}
    bool point(const Dictionary&,size_t index,bool inWordRow=false);
    bool range(const Dictionary&,size_t first,size_t last);
    bool step(const Dictionary&,int direction,bool wrap=true);
    bool move(const Dictionary&,int direction);
    bool pick(const Dictionary&,int i);
    void words();
    void editKeys(bool replaceAll=false);
    bool editedKeys()const{return mode==Mode::Edit&&!buffer.empty()&&buffer!=originalKeys;}
    Reading editSpan()const;
    void backFromEdit();
    void insert(char c);
    void erase(bool forward);
    void moveKey(int amount);
    bool active()const{return !draft.empty();}
    bool hasPendingEdit()const{return active()&&mode!=Mode::Edit&&(converted||changed||remember!=saved);}
    int count()const{return menu.text.empty()?0:1+(int)menu.options.size();}
    wstring value(int i)const;
    bool hasCharacters()const;
    bool literal()const{return span.values.text==widen(span.keys);}
};
}
