#include "review.hpp"
#include "forms.hpp"
#include "runs.hpp"
namespace seam {
namespace {
bool alpha(wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z');}
bool mark(wchar_t c){return contains(wstring_view(L".,?!:;，。！？；： "),c);}
string compact(string s){
    s.erase(std::remove_if(s.begin(),s.end(),[](char c){return c==' '||c=='\'';}),s.end());
    return s;
}
// Recover syllables in the typed order, including multiple readings of 行,
// 重 etc. A misrecognized word need not exist in the phrase dictionary.
bool align(const Dictionary& d,string_view spelling,wstring_view text,vector<string>& out){
    if(spelling.empty()||text.empty()||text.size()>192||spelling.size()>192)return false;
    auto n=spelling.size();
    vector<Byte> used((n+1)*(text.size()+1));
    used[0]=1;
    for(size_t i=0;i<text.size();i++){
        if(!han(text[i]))return false;
        for(auto& r:readings(d,text[i])){
            for(size_t j=i;j+r.size()<=n;j++){
                if(used[i*(n+1)+j]&&spelling.substr(j,r.size())==r)
                    used[(i+1)*(n+1)+j+r.size()]=(Byte)r.size();
            }
        }
    }
    if(!used.back())return false;
    size_t j=n;
    out.resize(text.size());
    for(size_t i=text.size();i>0;i--){
        auto length=used[i*(n+1)+j];
        if(!length||length>j)return false;
        j-=length;out[i-1]=string(spelling.substr(j,length));
    }
    return j==0;
}
string canonical(const Dictionary& d,wstring_view word){
    string key;
    for(auto c:word){
        if(han(c)){
            auto forms=readings(d,c);
            if(forms.empty())return {};
            key+=forms.front();
        }else if(alpha(c)||c==' '||c=='\''||(c>='0'&&c<='9'))key+=(char)c;
        else return {};
    }
    return key;
}
// Split the *displayed* reading, independently of the sentence beam. That
// beam often has no complete sequence containing the desired combination.
// Use the keys while available so e.g. 行 in 银行 keeps the right sound.
vector<Review::Part> wordParts(const Dictionary& d,const string& keys,const wstring& text){
    const size_t n=text.size();
    if(n<2||n>192||std::adjacent_find(text.begin(),text.end(),
            [](wchar_t a,wchar_t b){return han(a)&&han(b);})==text.end())return {};
    vector<string> sounds;
    if(!align(d,fold(compact(keys)),text,sounds)){
        sounds.resize(n);
        for(size_t i=0;i<n;i++)if(han(text[i]))sounds[i]=canonical(d,wstring_view(text).substr(i,1));
    }
    // Maximize coverage by editable, nonoverlapping words. For equal coverage,
    // favor ordinary short words over an obscure cross-boundary match.
    vector<double> score(n+1);
    vector<Review::Part> best(n);
    for(size_t i=n;i-->0;){
        score[i]=score[i+1];
        string key;
        for(size_t end=i;end<n&&end<i+4&&!sounds[end].empty();end++){
            key+=sounds[end];
            size_t length=end+1-i;
            if(length<2)continue;
            auto entries=dictionaryWords(d,key);
            if(entries.empty())continue;
            auto original=text.substr(i,length);
            auto match=std::find_if(entries.begin(),entries.end(),[&](auto& w){return w.text==original;});
            // Never cross a recognized word to manufacture an edit for
            // unrelated adjacent syllables. Unknown pairs remain editable
            // on their own, e.g. a name selected from the document.
            if(match==entries.end()&&length!=n)continue;
            double weight=score[end+1]+length*20+(match==entries.end()?0:match->frequency);
            if(weight<=score[i])continue;
            Review::Part candidate{i,length,key,{original}};
            for(auto& w:entries){
                if(w.text.size()!=length||w.text==original||!spellingsMatch(d,key,w.text))continue;
                if(std::find(candidate.choices.begin(),candidate.choices.end(),w.text)==candidate.choices.end())
                    candidate.choices.push_back(std::move(w.text));
            }
            // A sole dictionary reading (e.g. 教室里) must not block
            // a shorter replaceable word inside it (教室 / 教师).
            if(candidate.choices.size()>1){
                best[i]=std::move(candidate);score[i]=weight;
            }
        }
    }
    vector<Review::Part> result;
    for(size_t i=0;i<n;){
        auto& segment=best[i];
        i+=std::max(size_t(1),segment.length);
        if(segment.length)result.push_back(std::move(segment));
    }
    return result;
}
// A drag can cover several words which have no combined dictionary entry.
// Offer a single joint change only for a complete tiling by plausible
// alternatives, without enumerating products of less likely readings.
wstring joinedAlternative(const Dictionary& d,const string& keys,const wstring& original){
    auto groups=wordParts(d,keys,original);
    if(groups.size()<2)return {};
    wstring result;
    bool strong=false;
    for(auto& group:groups){
        if(group.start!=result.size())return {};
        const auto& other=group.choices[1];
        double frequency=0;
        for(const auto& entry:dictionaryWords(d,group.spelling))
            if(entry.text==other){frequency=entry.frequency;break;}
        if(frequency<6)return {};
        strong|=frequency>=8.5;
        result+=other;
    }
    return strong&&result.size()==original.size()?result:wstring{};
}
}
vector<string> readings(const Dictionary& d,wchar_t ch){
    vector<string> result;
    if(!han(ch))return result;
    const auto first=reinterpret_cast<const uint16_t*>(d.data+pack::spellFirst);
    const auto idx=reinterpret_cast<const uint16_t*>(d.data+pack::spellIndex);
    vector<uint16_t> order(idx+first[(unsigned)ch],idx+first[(unsigned)ch+1]);
    std::sort(order.begin(),order.end());
    for(auto i:order){
        string sound((const char*)(d.data+pack::pairs+10*i+2));
        if(!sound.empty()&&std::find(result.begin(),result.end(),sound)==result.end())result.push_back(sound);
    }
    return result;
}
wstring characters(const Dictionary& d,string_view sound){
    if(sound.empty()||sound.size()>7)return {};
    wstring result;
    for(size_t i=0;i<pack::pairsSize;i+=10){
        auto pair=d.data+pack::pairs+i;
        if(sound==reinterpret_cast<const char*>(pair+2)){
            uint16_t ch;std::memcpy(&ch,pair,2);
            if(han((wchar_t)ch)&&!contains(result,(wchar_t)ch))result+=(wchar_t)ch;
        }
    }
    return result;
}
void retainSpaces(const Dictionary& d,string_view keys,Choice& choice){
    // A look-ahead such as "yu mao" can disambiguate both syllables.
    // Keep each requested word break when the reading still aligns.
    if(keys.find(' ')==string_view::npos)return;
    auto joined=fold(compact(string(keys)));
    auto apply=[&](wstring& text){
        vector<string> sounds;
        if(!align(d,joined,text,sounds))return;
        wstring result;
        size_t raw=0;
        for(size_t i=0;i<text.size();i++){
            while(raw<keys.size()&&(keys[raw]==' '||keys[raw]=='\'')){
                if(keys[raw++]==' ')result+=L' ';
            }
            raw+=sounds[i].size();
            result+=text[i];
        }
        text=std::move(result);
    };
    apply(choice.text);
    for(auto& option:choice.options)apply(option);
}
bool spellingsMatch(const Dictionary& d,string_view key,wstring_view word){
    vector<string> syllables;
    return align(d,key,word,syllables);
}
bool validName(const Dictionary& d,const SavedName& name){
    return name.text.size()>=2&&name.text.size()<=6&&name.spelling.size()>=3&&name.spelling.size()<=36&&
        std::all_of(name.spelling.begin(),name.spelling.end(),lower)&&spellingsMatch(d,name.spelling,name.text);
}
void preferNames(const Dictionary& d,const Names& names,const string& raw,Choice& result){
    if(names.empty()||raw.empty()||raw.size()>192)return;
    auto spelling=compact(raw);
    auto old=result.text;
    auto draft=old;
    vector<const SavedName*> matches;
    for(auto &n:names){
        if(spelling.find(n.spelling)==string::npos||!validName(d,n))continue;
        if(spelling==n.spelling){
            draft=(!old.empty()&&old.front()==L' '?L" ":L"")+n.text;
            matches.clear();
            break;
        }
        matches.push_back(&n);
    }
    // A saved short word can also occur inside a different saved phrase.
    // Honor the longest matching range once, including when the model
    // already predicted it correctly. Protect only that occurrence.
    std::stable_sort(matches.begin(),matches.end(),[](auto a,auto b){return a->text.size()>b->text.size();});
    vector<Byte> taken(matches.size()>1?old.size():0);
    for(auto item:matches){
        const auto& n=*item;
        // A spelling that straddles two unrelated syllables must not win.
        // Accept inside a sentence only at a matching Chinese span.
        size_t offset=0;
        while(offset+n.text.size()<=draft.size()){
            auto span=wstring_view(old).substr(offset,n.text.size());
            if(han(span.front())&&(taken.empty()||std::none_of(taken.begin()+offset,
                taken.begin()+offset+span.size(),[](Byte b){return b!=0;}))&&spellingsMatch(d,n.spelling,span)){
                if(!taken.empty())std::fill_n(taken.begin()+offset,span.size(),1);
                draft.replace(offset,n.text.size(),n.text);offset+=n.text.size();
            }else ++offset;
        }
    }
    if(draft!=old){result.choose(draft);result.weakReading=false;result.corrected.clear();}
}

Reading selectedReading(const Dictionary& d,wstring_view value){
    // Explicit user selections are short and confined to one field. Decline
    // line breaks, symbols, addresses and object replacement characters.
    Reading r;
    if(value.empty()||value.size()>96)return {};
    while(!value.empty()&&mark(value.back())){r.after.insert(r.after.begin(),value.back());value.remove_suffix(1);}
    while(!value.empty()&&mark(value.front())){r.before+=value.front();value.remove_prefix(1);}
    if(value.empty())return {};
    r.keys=canonical(d,value);
    if(r.keys.empty()||r.keys.size()>192)return {};
    r.values.text=wstring(value);
    auto key=compact(r.keys);
    r.values.offer(clockReading(key));
    if(!key.empty()&&key.size()<=36){
        for(auto& row:split(d.basic(key)))r.values.offer(utf8(row.substr(row.find(':')+1)));
        for(auto& row:split(d.informal(key)))if(row.size()>=2)r.values.offer(utf8(row.substr(1)));
    }
    r.values.offer(widen(r.keys));return r;
}

Reading liveReading(const wstring& text,const string& input,const Choice& answer,size_t suffix){
    if(input.empty()||input.size()>192||answer.text.empty()||suffix>=text.size())return {};
    auto raw=input;
    while(!raw.empty()&&raw.back()==' ')raw.pop_back();
    if(raw.empty())return {};
    size_t stop=text.size()-suffix;
    while(stop&&mark(text[stop-1]))--stop;
    if(!stop)return {};
    auto candidate=answer.text;
    while(!candidate.empty()&&candidate.front()==L' ')candidate.erase(candidate.begin());
    if(candidate.empty())return {};
    auto first=stop;
    if(stop>=candidate.size()&&text.compare(stop-candidate.size(),candidate.size(),candidate)==0)
        first=stop-candidate.size();
    else{
        // Grammar or case changes can alter the length of an English token
        // (e.g. dont -> doesn't). Walk the visible final token backwards.
        size_t count=1+std::count(candidate.begin(),candidate.end(),L' ');
        for(size_t i=0;i<count&&first;i++){
            while(first&&text[first-1]==L' ')--first;
            if(first&&han(text[first-1])){
                auto n=std::min(first,candidate.size());
                while(n&&first&&han(text[first-1])){--first;--n;}
            }else{
                while(first&&(alpha(text[first-1])||text[first-1]==L'\''||
                      (text[first-1]>=L'0'&&text[first-1]<=L'9')))--first;
            }
        }
    }
    if(first==stop)return {};
    Reading r;
    r.keys=raw;r.before=text.substr(0,first);r.after=text.substr(stop);
    r.values.text=text.substr(first,stop-first);
    r.values.corrected=answer.corrected;
    for(auto option:answer.options){
        if(!option.empty()&&option.front()==L' ')option.erase(option.begin());
        r.values.offer(option);
    }
    if(candidate!=r.values.text&&candidate!=widen(raw))r.values.offer(candidate);
    r.values.offer(widen(raw));
    return r;
}

void Review::open(const Dictionary& d,Reading entry,const Names& names,bool selection){
    *this=Review{};
    span=std::move(entry);draft=span.values.text;fromSelection=selection;
    // Preserve the English decision in the document. On explicit review,
    // also look in the full Pinyin lexicon, even when the English gate
    // skipped Chinese decoding (shade / 啥的, can / 餐). Keep a differently
    // capitalized raw spelling behind the Chinese alternatives.
    if(!hasCharacters()&&span.keys.size()<=36&&span.keys.find(' ')==string::npos){
        const auto key=fold(compact(span.keys));
        if(!key.empty()&&std::all_of(key.begin(),key.end(),lower)){
            auto& options=span.values.options;
            auto at=std::find_if(options.begin(),options.end(),[](const auto& option){
                return std::none_of(option.begin(),option.end(),han);
            });
            for(const auto& word:dictionaryWords(d,key)){
                if(at-options.begin()>=8)break;
                if(word.text.empty()||std::find(options.begin(),options.end(),word.text)!=options.end()||
                   !spellingsMatch(d,key,word.text))continue;
                at=options.insert(at,word.text)+1;
            }
        }
    }
    parts=wordParts(d,span.keys,draft);
    // A single selected word needs only one click. Keep existing prediction
    // order, but include less frequent entries beyond the sentence limit.
    if(!parts.empty()&&!hasWordRow()){
        auto& options=span.values.options;
        for(auto& word:parts.front().choices){
            if(word==draft||std::find(options.begin(),options.end(),word)!=options.end())continue;
            auto literal=std::find(options.begin(),options.end(),widen(span.keys));
            options.insert(literal,word);
        }
    }
    menu=span.values;
    updateName(d,names);
}
SavedName Review::name(const Dictionary& d)const{
    // A spelling can be a sentence. If the user changed a consecutive
    // group of characters, offer to remember only that group. Never store
    // a long run of surrounding words as part of a personal entry.
    auto spelling=compact(span.keys);
    auto& original=span.values.text;
    if(wordEdited&&changed&&draft.size()==original.size()){
        // A short, self-contained phrase is safer than a global rule
        // for just one of its words. The button displays the exact entry.
        SavedName whole{spelling,draft};
        if(validName(d,whole))return whole;
        // Include unchanged characters inside each corrected word. Save a
        // short connected phrase as one preference, never each homophone.
        size_t first=draft.size(),last=0;
        for(auto& segment:parts){
            auto start=segment.start,length=segment.length;
            if(!draft.compare(start,length,original,start,length))continue;
            if(last&&last!=start)return {};
            first=std::min(first,start);last=start+length;
        }
        if(last>first&&last-first<=6&&!draft.compare(0,first,original,0,first)&&
           !draft.compare(last,wstring::npos,original,last,wstring::npos)){
            string key;
            for(auto& segment:parts)if(segment.start>=first&&segment.start<last)key+=segment.spelling;
            SavedName part{key,draft.substr(first,last-first)};
            if(validName(d,part))return part;
        }
    }
    if(changed&&draft.size()==original.size()&&draft.size()>3){
        size_t first=0,last=draft.size();
        while(first<last&&draft[first]==original[first])++first;
        while(last>first&&draft[last-1]==original[last-1])--last;
        if(last-first>=2&&last-first<=6){
            for(size_t i=first;i<last;i++)if(draft[i]==original[i])return {};
            auto text=draft.substr(first,last-first);
            vector<string> syllables;
            string sound;
            if(align(d,spelling,original,syllables)){
                for(size_t i=first;i<last;i++)sound+=syllables[i];
            }else{
                sound=canonical(d,text);
                if(sound.empty()||spelling.find(sound)==string::npos)return {};
            }
            SavedName part{sound,text};
            return validName(d,part)?part:SavedName{};
        }
        return {};
    }
    SavedName n{spelling,draft};
    return validName(d,n)?n:SavedName{};
}
void Review::updateName(const Dictionary& d,const Names& names){
    auto proposal=name(d);
    saved=!proposal.text.empty()&&std::any_of(names.begin(),names.end(),[&](auto& item){
        return item.spelling==proposal.spelling&&item.text==proposal.text;
    });
    remember=saved;
}
bool Review::hasCharacters()const{return std::any_of(draft.begin(),draft.end(),han);}
void Review::rankOptions(){
    // A reading of the *whole* selection can disambiguate a small
    // replacement, e.g. 零时 rather than 零食 between a year and minutes.
    // Only promote existing compatible choices. Never change the draft.
    for(const auto& alternative:span.values.options){
        if(alternative.size()!=draft.size()||focus+extent>alternative.size())continue;
        auto text=alternative.substr(focus,extent);
        auto found=std::find(menu.options.begin(),menu.options.end(),text);
        if(found==menu.options.end())continue;
        std::rotate(menu.options.begin(),found,found+1);
        break;
    }
    selection=menu.options.empty()?0:1;
}
bool Review::part(size_t index){
    if(index>=parts.size())return false;
    auto& segment=parts[index];
    mode=Mode::Parts;partIndex=index;focus=segment.start;extent=segment.length;grouped=false;
    sound=segment.spelling;
    menu={};
    menu.text=draft.substr(focus,segment.length);
    for(auto& option:segment.choices)if(option!=menu.text)menu.options.push_back(option);
    // The current text is already in the top row. Offer the first actual
    // replacement on Space, with the original still reachable via Home.
    rankOptions();
    return true;
}
bool Review::movePart(int direction){
    if(parts.empty())return false;
    if(mode==Mode::Characters){
        for(size_t i=0;i<parts.size();i++){
            if(parts[i].start<=focus&&focus<parts[i].start+parts[i].length)return part(i);
        }
    }
    if(mode!=Mode::Parts)return part(direction<0?parts.size()-1:0);
    return part((partIndex+(direction<0?parts.size()-1:1))%parts.size());
}
bool Review::point(const Dictionary& d,size_t index,bool inWordRow){
    if(index>=draft.size()||!han(draft[index]))return false;
    vector<string> map;
    auto forms=readings(d,draft[index]);
    if(forms.empty())return false;
    bool exact=align(d,fold(compact(span.keys)),draft,map);
    focus=index;extent=1;grouped=inWordRow;
    sound=exact?map[index]:forms.front();
    wstring all=characters(d,sound);
    // Include the other readings when correcting selected text with no
    // reliable original keystrokes, e.g. a polyphonic surname.
    if(!exact||fromSelection){
        for(auto& form:forms)if(form!=sound){
            for(auto c:characters(d,form))if(!contains(all,c))all+=c;
            sound+="/"+form;
        }
    }
    mode=Mode::Characters;menu={};selection=0;
    menu.text=wstring(1,draft[index]);
    // One syllable can also be a two-character place (线 -> 西安).
    // Keep the original spelling and allow the replacement to grow.
    if(sound.size()>=4&&sound.find('/')==string::npos){
        for(auto& w:dictionaryWords(d,sound)){
            if(w.text.size()==2&&w.frequency>=8.5&&spellingsMatch(d,sound,w.text))menu.offer(w.text);
        }
    }
    for(auto c:all)if(c!=draft[index])menu.options.emplace_back(1,c);
    rankOptions();
    return true;
}
bool Review::range(const Dictionary& d,size_t first,size_t last){
    if(last<first)std::swap(first,last);
    if(first==last)return point(d,first);
    if(last>=draft.size()||last-first>=12)return false;
    auto original=draft.substr(first,last-first+1);
    if(!std::all_of(original.begin(),original.end(),han))return false;
    vector<string> syllables;
    string spelling;
    if(align(d,fold(compact(span.keys)),draft,syllables)){
        for(size_t i=first;i<=last;++i)spelling+=syllables[i];
    }else spelling=canonical(d,original);
    if(spelling.empty())return false;
    mode=Mode::Range;grouped=false;focus=first;extent=original.size();
    menu={};menu.text=original;sound=std::move(spelling);
    for(auto& entry:dictionaryWords(d,sound))
        if(entry.text!=original&&spellingsMatch(d,sound,entry.text))menu.options.push_back(entry.text);
    if(extent>=3&&menu.options.size()<7){
        // Prefer a compatible fragment of a whole-sentence prediction.
        // A selection in an older document may have no predictions. Use
        // the bounded local decoder and preserve both sides of the span.
        auto offer=[&](const wstring& text){
            if(text!=original&&spellingsMatch(d,sound,text))menu.offer(text);
        };
        for(const auto& text:span.values.options)
            if(text.size()==draft.size())offer(text.substr(first,extent));
        History left;
        left.consume(d,wstring_view(draft).substr(0,first));
        auto local=quickReading(d,sound,left);
        offer(local.text);
        if(extent>=4)offer(joinedAlternative(d,sound,original));
        for(const auto& text:local.options)offer(text);
    }
    rankOptions();
    return true;
}
bool Review::step(const Dictionary& d,int direction,bool wrap){
    // Walk the *displayed* tokens, including isolated characters between
    // two dictionary matches and those at either end of the sentence.
    if(!hasWordRow()||draft.empty())return false;
    const int n=(int)draft.size(),delta=direction<0?-1:1;
    int at=mode==Mode::Words?(delta<0?n-1:0):
        delta<0?(int)focus-1:(int)(focus+extent);
    for(int tried=0;tried<n;tried++,at+=delta){
        if(!wrap&&(at<0||at>=n))return false;
        at=(at+n)%n;
        if(!han(draft[at]))continue;
        for(size_t i=0;i<parts.size();i++){
            auto& p=parts[i];
            if(p.start<=(size_t)at&&(size_t)at<p.start+p.length)return part(i);
        }
        if(point(d,(size_t)at,true))return true;
    }
    return false;
}
bool Review::move(const Dictionary& d,int direction){
    if(draft.empty()||!hasCharacters())return false;
    int n=(int)draft.size(),start=direction>0?-1:0;
    if(mode==Mode::Characters||mode==Mode::Range)
        start=int(focus)+(direction>0?int(extent)-1:0);
    for(int i=1;i<=n;i++){
        int pos=(start+i*(direction>0?1:-1)+n)%n;
        if(han(draft[pos])&&point(d,pos))return true;
    }
    return false;
}
wstring Review::value(int i)const{
    if(i<0||i>=count())return {};
    return i?menu.options[i-1]:menu.text;
}
bool Review::pick(const Dictionary& d,int i){
    auto next=value(i);
    if(next.empty()||!extent||focus+extent>draft.size())return false;
    if(mode==Mode::Parts&&partIndex<parts.size()){
        auto& segment=parts[partIndex];
        if(next.size()!=segment.length)return false;
        if(next!=menu.text)wordEdited=true;
        draft.replace(segment.start,segment.length,next);
        changed=draft!=span.values.text;
        if(step(d,1,false))return true;
        part(partIndex);selection=0;return true;
    }
    if((mode!=Mode::Characters&&mode!=Mode::Range)||!std::all_of(next.begin(),next.end(),han))return false;
    if(mode==Mode::Range&&next!=menu.text)wordEdited=true;
    draft.replace(focus,extent,next);changed=draft!=span.values.text;
    if(next.size()!=extent||mode==Mode::Range){
        parts=wordParts(d,span.keys,draft);partIndex=0;
        extent=next.size();
    }
    if(grouped&&step(d,1,false))return true;
    auto nextPos=focus+extent;
    if(!grouped&&nextPos<draft.size()&&han(draft[nextPos])&&point(d,nextPos))return true;
    if(!point(d,focus,grouped))words();
    selection=0;return true;
}
void Review::words(){
    mode=Mode::Words;selection=0;menu=span.values;sound.clear();grouped=false;extent=0;
    if(changed)menu.choose(draft);
}
void Review::editKeys(bool replaceAll){
    if(mode!=Mode::Edit){
        returnMode=mode;
        originalKeys=mode==Mode::Words?span.keys:sound.substr(0,sound.find('/'));
    }
    mode=Mode::Edit;buffer=originalKeys;cursor=buffer.size();selectAll=replaceAll;
}
Reading Review::editSpan()const{
    Reading entry=span;
    if(mode==Mode::Edit&&returnMode!=Mode::Words&&focus+extent<=draft.size()){
        entry.before+=draft.substr(0,focus);
        entry.after=draft.substr(focus+extent)+entry.after;
        entry.values.text=draft.substr(focus,extent);
        entry.values.options.clear();
    }
    entry.keys=buffer;
    return entry;
}
void Review::backFromEdit(){
    if(mode==Mode::Edit)mode=returnMode;
    selectAll=false;buffer.clear();originalKeys.clear();cursor=0;
}
void Review::insert(char c){
    if(selectAll){buffer.clear();cursor=0;selectAll=false;}
    if(buffer.size()>=192||cursor>buffer.size()||c<32||c>126)return;
    buffer.insert(buffer.begin()+cursor,c);cursor++;
}
void Review::erase(bool forward){
    if(selectAll){buffer.clear();cursor=0;selectAll=false;return;}
    if(!forward&&cursor>0)buffer.erase(--cursor,1);
    else if(forward&&cursor<buffer.size())buffer.erase(cursor,1);
}
void Review::moveKey(int amount){
    if(selectAll)cursor=amount<0?0:buffer.size();
    else cursor=(size_t)std::clamp((int)cursor+amount,0,(int)buffer.size());
    selectAll=false;
}
}
