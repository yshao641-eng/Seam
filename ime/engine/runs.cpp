#include "runs.hpp"
#include "review.hpp"
#include "forms.hpp"
namespace seam {
namespace {
constexpr int Zh=0,En=1,Other=2;
struct Cell {
    double cost=1e6;
    int prev=-1,from=0;
};
using Row=std::array<Cell,3>;
constexpr string_view terms=
    "openai anthropic claude gmail google microsoft powerpoint onedrive "
    "macos ipad iphone ios android wechat alipay tiktok weibo xiaohongshu bilibili "
    "github gitlab whatsapp instagram facebook youtube discord slack reddit twitter notion "
    "netflix airpods starbucks mcdonalds spotify doordash photoshop vscode python javascript typescript "
    "hamburger pizza icecream coffee sandwich chocolate dinner lunch breakfast restaurant wifi ppt pdf bbq dna asap omg wtf btw idk lol tbh okay ugh lmao tmr brb bro zoom apps ai "
    "deadline feedback download upload bug bugs plugin hardware website code update "
    "meeting email ok english pinyin";
constexpr string_view shortWords=
    "ok hi ai are egg tea cat dog cup hot job gym boy red bus and the why how you can ask got see use try "
    "ice new old bad dry big lab day eat buy run fun pay car key all get too app bug map pdf ppt fan "
    "tax pen yes now but for its wow lol bro hey pls tmr omg tbh btw idk";
constexpr string_view loose=
    "wo ni ta chi hao xiang yao zai shi you qu yong he mai kan lai kai hui dui zhe hen shuo xie ting "
    "jiao na ge gei jiu hai ye tai zhen ba ma le de ne ya a la bei wan da dao xue shang xia zai zhu jian";
constexpr string_view functionWords="hi ok ai im go is to am my at by in of or if an it we be do me us as on";
constexpr string_view endings="le ma ba ne de ya la a wa o ha";
bool special(string_view s){return oneOf(s,terms)||oneOf(s,typingContext)||oneOf(s,browserNames);}
bool locative(const string& key){
    return ends(key,"qu")||ends(key,"zai")||ends(key,"dao");
}
bool isWord(const Dictionary& d,const string& key){
    return d.rank(key)||special(key)||!d.proof("w:"+key).empty()||!d.contractions(key).empty();
}
bool caps(string_view s){
    return s.size()>=2&&std::all_of(s.begin(),s.end(),upper);
}
bool englishForm(const Dictionary& d,const string& key){
    if(key.size()<6)return false;
    auto root=key.substr(0,key.size()-1);
    return (ends(key,"s")&&d.rank(root))||
        (ends(key,"ed")&&d.rank(root))||(ends(key,"ly")&&d.rank(key.substr(0,key.size()-2)))||
        (ends(key,"ing")&&(d.rank(key.substr(0,key.size()-3))||d.rank(key.substr(0,key.size()-3)+"e")));
}
bool pinyinWord(const Dictionary& d,string_view s) {
    return !d.basic(s).empty()||!d.syllables(s).empty()||!d.informal(s).empty();
}
bool distinctive(string_view s){
    return oneOf(s,"wo ni ta le ma ba ne ya shi chi qu zai yao hen lai zhen tai jiao gei shuo xiang xie yong mai ting xue kan");
}
// Lexical evidence for keeping a run of at least two syllables. A stray
// letter in an English word must not become a Chinese particle by itself.
bool strongChinese(const Dictionary& d,const string& s){
    if(s.size()<4)return false;
    if(d.rank(s)&&d.rank(s)<9000&&s!="women")return false;
    if(!d.syllables(s).empty())return distinctive(s);
    if(!d.basic(s).empty()||!d.informal(s).empty())return true;
    // Two uncommon syllables are weak evidence next to an otherwise
    // English word. Require a dictionary compound or a longer run.
    if(s.size()<=4)return false;
    for(size_t j=2;j<=6&&j<s.size();j++)
        if(distinctive(s.substr(0,j))||distinctive(s.substr(s.size()-j)))return true;
    return s.size()>=7;
}
// A mistyped English word can have a perfectly legal Pinyin spelling.
// Test cheap English alternatives before we split or repair a Latin run.
bool nearEnglish(const Dictionary& d,const string& word){
    if(word.size()<7||word.size()>23||!std::all_of(word.begin(),word.end(),lower))return false;
    auto known=[&](const string& s){return isWord(d,s)||englishForm(d,s);};
    if(known(word))return true;
    auto changed=word;
    for(size_t i=1;i<word.size();++i){
        if(known(word.substr(0,i)+word.substr(i+1)))return true;
        if(word[i]!=word[i-1]){
            std::swap(changed[i],changed[i-1]);
            if(known(changed))return true;
            std::swap(changed[i],changed[i-1]);
            if(known(word.substr(0,i)+word.substr(i-1)))return true;
        }
    }
    return false;
}
}

vector<Run> partition(const Dictionary& d,const string& raw,bool recovery){
    const int n=(int)raw.size();
    if(n<4||n>192||raw.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ'")!=string::npos)return {};
    const string key=fold(raw);
    if(!recovery&&(isWord(d,key)||!d.informal(key).empty()||!d.shortcuts(key).empty()||
        englishForm(d,key)||!d.basic(raw).empty()))return {};
    // A duplicated key is much likelier than an unexpected switch when
    // removing that duplicate restores a common English spelling.
    if(!recovery&&n<=18&&raw==key){
        for(int i=1;i<n;i++)if(raw[i]==raw[i-1]){
            int rank=d.rank(key.substr(0,i)+key.substr(i+1));
            if(rank>0&&rank<18000)return {};
        }
    }
    vector<Row> dp(n+1);
    for(auto& s:dp[0])s.cost=0;
    for(int i=0;i<n;i++){
        auto edge=[&](int end,int to,double cost){
            auto& t=dp[end][to];
            for(int j=0;j<3;j++){
                auto price=dp[i][j].cost+cost;
                if(i&&j!=to)price+=1.65;
                if(i&&j==Other&&to==Other)price-=9.5;
                if(price<t.cost)t={price,j,i};
            }
        };
        // Continuations of unknown text are cheap. This prevents a stretch
        // of unfamiliar Latin letters being carved up into isolated Han.
        edge(i+1,Other,12.7);
        bool lowercase=true;
        for(int len=1;len<=22&&i+len<=n;len++){
            const int end=i+len;
            lowercase&=lower(raw[end-1]);
            const auto part=string_view(key).substr(i,len);
            if(lowercase&&len<=18){
                auto base=d.basic(part);
                if(!base.empty()){
                    auto first=base.substr(0,base.find(' '));
                    const int rank=parseInt(first);
                    double c=4.55-.027*rank;
                    if(len==1)c+=2;
                    if(len>=5&&first.size()-first.find(':')>4)c-=.48;
                    edge(end,Zh,c);
                }else if(len<=6&&!d.syllables(part).empty())edge(end,Zh,len==1?6.5:4.9);
                else if(len>=5&&!d.informal(part).empty())edge(end,Zh,3.);
            }
            if(len<2)continue;
            const auto spelling=string_view(raw).substr(i,len);
            bool acronym=caps(spelling);
            if(len==2&&!oneOf(part,functionWords)&&!acronym)continue;
            int rank=d.rank(part);
            bool possessive=len>=5&&ends(part,"'s")&&
                            (special(part.substr(0,len-2))||d.rank(part.substr(0,len-2)));
            bool product=(len>=3||!lowercase)&&(special(part)||possessive);
            if(len==3&&!oneOf(part,shortWords)&&!acronym&&!product&&part.find('\'')==part.npos)continue;
            bool apostrophe=part.find('\'')!=part.npos;
            bool contraction=apostrophe?(oneOf(part,"i'm i'd i'll i've we're we'll you're you'll they'll he's she's it's don't didn't can't won't doesn't isn't aren't that's what's let's")):
                !d.contractions(part).empty();
            if(apostrophe&&!contraction&&!possessive)continue;
            if(!acronym&&!product&&!contraction&&(!rank||rank>30000))continue;
            if(!lowercase&&!acronym&&!product&&!upper(raw[i]))continue;
            bool afterEnglish=i&&dp[i][En].cost<dp[i][Zh].cost+1.;
            bool bound=len==2&&afterEnglish&&oneOf(part,functionWords);
            if(lowercase&&pinyinWord(d,part)&&!product&&!bound&&!oneOf(part,"you can fan are"))continue;
            double c=product?3.6:contraction?3.2:acronym?3.75:2.7+.31*std::log(1.+rank);
            if(!lowercase)c-=1.6;
            if(part=="you"&&i>=5&&key.compare(i-5,5,"thank")==0)c=-2;
            if(part=="are"&&i>=3&&key.compare(i-3,3,"how")==0)c=-3;
            if(part=="you"&&i>=3&&oneOf(key.substr(i-3,3),"are can for see ask did"))c=-3;
            if(len<=3)c+=1.35;
            if(bound)c-=3.1;
            if(part=="you"&&!i&&len+3<=n&&oneOf(key.substr(len,3),"wan hav nee lik sho can"))c=.45;
            if(rank>12500&&!product)c+=1.3;
            if(part=="rice"&&i){
                auto prior=string_view(key).substr(0,i);
                if(ends(prior,"chi")||ends(prior,"chide")||ends(prior,"shi")||
                   ends(prior,"yao")||ends(prior,"mai")||ends(prior,"wan")||ends(prior,"haiyou"))c=.65;
            }
            edge(end,En,c);
        }
    }
    const auto &last=dp.back();
    int f=0;
    for(int j=1;j<3;j++)if(last[j].cost<last[f].cost)f=j;
    vector<Run> result;
    for(int j=n;j;){
        const auto& s=dp[j][f];
        if(s.prev<0||s.from>=j)return {};
        auto part=raw.substr(s.from,j-s.from);
        Script label=f==Zh?Script::Pinyin:f==En?Script::English:Script::Unknown;
        if(!result.empty()&&result.back().script==label&&label!=Script::English)
            result.back().raw=part+result.back().raw;
        else result.push_back({label,part});
        f=s.prev;j=s.from;
    }
    std::reverse(result.begin(),result.end());
    return result;
}

bool plausibleSwitch(const Dictionary& d,const vector<Run>& parts,const History& h){
    if(parts.size()<2||parts.size()>16)return false;
    size_t pinyin=0,english=0;
    bool strong=false,distinct=false,visibleCase=false,tail=false;
    for(size_t i=0;i<parts.size();i++){
        const auto &s=parts[i].raw;
        if(parts[i].script==Script::Unknown)return false;
        if(parts[i].script==Script::Pinyin){
            bool word=strongChinese(d,s);
            if(!word&&s.size()>=5&&pinyin>=4&&!d.rank(s))word=true;
            if(!word&&!oneOf(s,loose))return false;
            if(s.size()<=5&&i>0&&parts[i-1].raw.size()<3&&s!="nihao"&&
               !(i>1&&parts[i-2].script==Script::English&&oneOf(s,endings)))return false;
            strong|=word;
            pinyin+=s.size();
            tail=i+1==parts.size()&&oneOf(s,endings);
        }else{
            string lo=fold(s);
            visibleCase|=lo!=s;
            int rank=d.rank(lo);
            bool linked=(i&&parts[i-1].script==Script::English)||
                        (i+1<parts.size()&&parts[i+1].script==Script::English);
            if(s.size()<=2&&s==lo&&!linked&&!oneOf(s,"hi ai ok my"))return false;
            if(i&&lo=="hi"&&!linked)return false;
            if(i==0&&s.size()==2&&s=="hi"&&parts.size()==2&&parts[1].raw.rfind("ni",0)!=0&&
               parts[1].raw.rfind("wo",0)!=0)return false;
            if(i==0&&upper(s.front())&&parts.size()==2&&parts.back().raw.size()<=5&&
               !special(lo)&&!oneOf(parts.back().raw,"nihao hao ma ba le zai wo ni"))return false;
            distinct|=special(lo)||!d.contractions(lo).empty()||lo.find('\'')!=lo.npos||
                      (rank&&rank<14000&&(lo.size()>=4||oneOf(lo,shortWords)))||caps(s);
            // A known but less common proper noun can be surrounded by
            // Pinyin. Require a visible case change or strong evidence
            // from the words on both sides of a place or product.
            if(i&&i+1<parts.size()&&rank&&s.size()>=4&&
               parts[i-1].script==Script::Pinyin&&parts[i+1].script==Script::Pinyin){
                const auto& before=parts[i-1].raw;
                if(upper(s.front())||(s.size()>=5&&(locative(before)||ends(before,"yong"))&&
                   strongChinese(d,before)&&strongChinese(d,parts[i+1].raw)))distinct=true;
            }
            english+=s.size();
        }
    }
    if(!pinyin||!english||!distinct)return false;
    if(strong)return true;
    if(parts.size()>2&&pinyin>=4&&english>=4)return true;
    if(parts.size()>=3&&pinyin>=3&&english>=7){
        for(auto& part:parts)if(part.script==Script::Pinyin&&distinctive(part.raw))return true;
    }
    if(visibleCase&&english>=2)return pinyin>=2;
    if(tail&&parts.size()>2&&english>=7)return true;
    if(tail&&parts.size()==2){
        auto &word=parts.front().raw;
        // English typos ending in "de"/"a" are particularly frequent.
        if(oneOf(parts.back().raw,"de a o ha wa"))return false;
        return word.size()>=5||(word.size()>=3&&(h.englishRun||h.gap));
    }
    if(parts.size()==2&&parts.front().script==Script::Pinyin&&distinctive(parts.front().raw)&&
       !oneOf(parts.front().raw,endings))
        return english>=4||oneOf(parts.back().raw,"egg tea app ppt pdf ai");
    return false;
}

namespace {
// A bounded dictionary-only path for a late prediction. The UI can finish
// a boundary immediately without waiting for another neural pass.
wstring fastHan(const Dictionary& d,const string& raw){
    if(raw.empty())return {};
    vector<double> c(raw.size()+1,1e6);
    vector<wstring> path(raw.size()+1);
    c[0]=0;
    for(size_t i=0;i<raw.size();i++)if(c[i]<1e6){
        for(size_t j=i+1;j<=raw.size()&&j<=i+30;j++){
            auto a=d.basic(string_view(raw).substr(i,j-i));
            if(a.empty())continue;
            a=a.substr(0,a.find(' '));
            auto cost=c[i]+108-parseInt(a);
            if(cost<c[j]){
                c[j]=cost;
                path[j]=path[i]+utf8(a.substr(a.find(':')+1));
            }
        }
    }
    return path.back();
}
// Parallel clauses can repeat an action on either side of an English word.
// Only repair a single adjacent key when both time cues and the grammatical
// ending agree. A different object, such as 出的题, must keep its own verb.
void repeatAction(const Dictionary& d,Predictor& predictor,const wstring& cue,
                  const string& keys,wstring& text){
    if(text.size()<3||!ends(keys,"deshi")||!endsAny(text,{L"的是",L"的事",L"得是"}))return;
    const auto at=cue.rfind(L"的是");
    if(at==wstring::npos||at<3)return;
    auto timed=[](wstring_view left){
        return endsAny(left,{L"昨天",L"今天",L"明天",L"早上",L"上午",L"中午",L"下午",L"晚上",
                             L"早餐",L"午餐",L"晚餐",L"早饭",L"午饭",L"晚饭"});
    };
    if(!timed(wstring_view(cue).substr(0,at-1)))return;
    const auto prior=cue[at-1];
    if(!contains(wstring_view(L"吃喝看听读写学练用穿买点做"),prior))return;
    for(const auto& sound:readings(d,prior)){
        const auto length=sound.size()+5;
        if(keys.size()<length)continue;
        const auto cut=keys.size()-length;
        if(!predictor.neighborEdit(keys.substr(cut),sound+"deshi"))continue;
        // Recheck the time on its own. The mistyped verb can also change
        // the segmentation of the preceding word (中午 vs 中五).
        if(cut){
            const auto& choices=predictor.lookup(keys.substr(0,cut));
            auto time=std::find_if(choices.begin(),choices.end(),[&](const Word& w){return timed(w.text);});
            if(time==choices.end())continue;
            text=time->text;
        }else if(timed(cue))text.clear();
        else continue;
        text+=prior;
        text+=L"的是";
        return;
    }
}
}
Choice quickReading(const Dictionary& d,const string& raw,const History& h){
    Choice out;
    auto original=Engine::literal(raw,h);
    out.text=original;
    if(raw.empty()||raw.size()>192)return out;
    // Keep this state local. The worker may still be scoring an older job
    // and must never share its mutable hypothesis cache with the UI thread.
    std::unique_ptr<Predictor> fallback;
    size_t budget=64;
    History recent=h;
    if(recent.nearby){
        if(recent.cue.empty())recent.cue=recent.nearby->immediate;
        if(recent.previous.empty())recent.previous=recent.nearby->previous;
    }
    vector<wstring> alternatives;
    auto read=[&](const string& keys,bool whole=false,const History* local=nullptr){
        const auto& context=local?*local:recent;
        if(keys.size()>=4&&keys.size()<=budget){
            budget-=keys.size();
            if(!fallback)fallback=std::make_unique<Predictor>(d);
            auto ranked=fallback->lexical(keys,context.cue,context.nearby.get());
            if(!ranked.empty()){
                auto result=ranked.front().text;
                repeatAction(d,*fallback,context.cue,keys,result);
                // Review must still offer another reading after a rapid Space
                // or punctuation mark. Never offer just part of a mixed run.
                if(whole)for(auto& item:ranked){
                    if(alternatives.size()==5)break;
                    if(!item.alternative&&item.score<ranked.front().score-2.5)continue;
                    if(item.text!=result)alternatives.push_back(std::move(item.text));
                }
                return result;
            }
        }
        return fastHan(d,keys);
    };
    auto finish=[&](wstring result){
        out.text=std::move(result);
        for(const auto& item:alternatives)out.offer(item);
        out.offer(original);
    };
    auto form=[&](const string& key,const string& following=string{}){
        return writtenForm(d,key,recent,following,[&](const string& s,const History& local){
            return read(s,false,&local);
        });
    };
    if(raw.find(' ')==string::npos){
        auto forced=form(raw);
        if(!forced.text.empty())return forced;
    }
    if(raw=="ta"&&recent.nearby&&recent.nearby->referent){
        finish(wstring(1,recent.nearby->referent));
        return out;
    }
    if(auto form=contraction(d,raw,recent.previous);!form.empty()){
        out.corrected=form;
        finish(Engine::literal(form,recent));
        return out;
    }
    if(raw.find(' ')!=string::npos){
        auto words=split(raw);
        string joined;
        if(words.size()>=2&&markedPlace(fold(words.back()))&&
           std::all_of(words.begin(),words.end()-1,[](const string& word){
               return oneOf(word,"wo ni ta ai qu zai dao hui lai zhu xiang yao");
           })){
            string clause;
            for(const auto& token:words)clause+=token;
            auto place=form(clause);
            if(!place.text.empty())return place;
        }
        if(words.size()==2&&reconsiderWord(words.front())){
            // A space can sit inside 现在, 先生, 现金 and similar words.
            // Prefer an exact phrase before interpreting 西安 on its own.
            if(words[0]=="xian"&&words[1]!="shi"&&!d.basic(words[0]+words[1]).empty()){
                auto phrase=read(words[0]+words[1],true);
                if(!phrase.empty()){finish(phrase);return out;}
            }
            auto first=form(words[0],fold(words[1]));
            if(!first.text.empty()&&han(first.text.back())){
                auto left=recent;
                left.consume(d,first.text);
                auto tail=read(words[1],false,&left);
                if(!tail.empty()&&spellingsMatch(d,words[1],tail)){
                    finish(first.text+tail);
                    return out;
                }
            }
        }
        // Pending Pinyin may contain full words as well as syllables.
        // Common English spellings like "he can" must stay separate.
        bool all=words.size()>1,anchored=false;
        for(auto& word:words){
            if(!d.syllables(word).empty()){
                const int rank=d.rank(word);
                if((rank&&rank<=2000)||!d.contractions(word).empty())all=false;
                if(!isWord(d,word)||oneOf(word,"wo ni"))anchored=true;
            }else if(!isWord(d,word)&&strongChinese(d,word))anchored=true;
            else all=false;
            joined+=word;
        }
        if(all&&anchored&&joined.size()>=4){
            auto forced=form(joined);
            if(!forced.text.empty())return forced;
            auto hanText=read(joined,true);
            if(!hanText.empty()){
                finish(std::move(hanText));
                out.defer=words.size()<10;
            }
        }
        return out;
    }
    if(nearEnglish(d,raw)&&d.informal(raw).empty()&&d.basic(raw).empty())return out;
    auto parts=partition(d,raw,true);
    // In the usual fast path all English spans are known words. A
    // sufficiently long damaged run can also recover *around* a typo.
    // Never split an unfamiliar English word into isolated syllables.
    if(!plausibleSwitch(d,parts,h)){
        size_t known=0;int strong=0;
        for(auto& part:parts)if(part.script==Script::Pinyin){
            known+=part.raw.size();
            if(strongChinese(d,part.raw))++strong;
        }
        bool anchored=raw.size()>=15||h.gap;
        for(size_t j=2;!anchored&&j<=5&&j<raw.size();++j){
            const auto first=string_view(raw).substr(0,j),last=string_view(raw).substr(raw.size()-j);
            anchored=distinctive(first)||oneOf(first,"zhe nin hao dou na bu you qing jin ming xia")||
                     oneOf(last,"le ma ne ba ge ni wo xie hao")||(last=="de"&&strong>=2);
        }
        if(anchored&&raw.size()>=8&&raw.size()<=48&&strong&&known*10>=raw.size()*7&&
           std::none_of(parts.begin(),parts.end(),[](const Run& r){
               return r.script==Script::English&&r.raw.size()>=5;
           })){
            fallback=std::make_unique<Predictor>(d);
            auto repair=fallback->quickRepair(raw);
            if(!repair.empty()){
                auto result=read(repair,true);
                if(!result.empty()){
                    out.corrected=std::move(repair);
                    finish(std::move(result));
                    return out;
                }
            }
        }
        if(raw.size()>=15&&known*100>=raw.size()*60&&strong>=2&&parts.size()<=18){
            wstring repaired;
            auto add=[&](wstring word){
                if(word.empty())return;
                if(!repaired.empty()&&han(repaired.back())!=han(word.front()))repaired+=L' ';
                repaired+=word;
            };
            for(size_t i=0;i<parts.size();++i){
                auto& part=parts[i];
                if(part.script==Script::Pinyin){
                    auto v=read(part.raw);
                    add(v.empty()?widen(part.raw):v);
                }else if(part.script==Script::Unknown&&i&&parts[i-1].script==Script::Pinyin&&
                         (i+1==parts.size()||parts[i+1].script==Script::Pinyin)&&part.raw.size()==1){
                    // Common single-key shorthand after a complete clause.
                    if(part.raw=="d")add(L"的");
                    else if(part.raw=="l")add(L"了");
                    else if(part.raw=="m")add(L"吗");
                    else if(i+1==parts.size()||parts[i-1].raw.size()<4||parts[i+1].raw.size()<6||
                            (!adjacent(part.raw.front(),parts[i-1].raw.back())&&
                             !adjacent(part.raw.front(),parts[i+1].raw.front())))
                        add(widen(part.raw));
                }else add(widen(part.raw));
            }
            if(!repaired.empty()){
                out.text=std::move(repaired);out.offer(original);
                return out;
            }
        }
        parts={{Script::Pinyin,raw}};
    }
    wstring text;
    for(auto &part:parts){
        auto &s=part.raw;
        if(part.script==Script::English){
            if(!text.empty())text+=L' ';
            recent.consume(d,widen(s),true);
            text+=widen(s);continue;
        }
        if(parts.size()==1&&(d.rank(fold(s))||s.size()<4)&&!oneOf(s,"wo ni hao shi qu chi yao zai"))return out;
        auto chinese=read(s,parts.size()==1);
        if(chinese.empty()||(!oneOf(s,"wo ni hao shi qu chi yao zai")&&parts.size()==1&&chinese.size()<2))return out;
        if(!text.empty())text+=L' ';
        if(parts.size()>1)recent.consume(d,chinese,true);
        text+=chinese;
    }
    if(!text.empty()){
        if(h.gap&&!h.spaceWritten&&!han(text.front()))text.insert(0,1,L' ');
        finish(std::move(text));
    }
    return out;
}
}

namespace seam {
namespace {
wchar_t particle(const string& key){
    const char* keys[]={"le","ma","ba","ne","de","ya","la","a","wa","o","ha","wo","ni","ta","shi","chi","zai","hen","yao","you","qu","kan","ting","shuo","yong","hui","xiang","mai","gei","hao","ye","kai","xue"};
    constexpr wstring_view words=L"了吗吧呢的呀啦啊哇哦哈我你他是吃在很要有去看听说用会想买给好也开学";
    for(size_t i=0;i<words.size();i++)if(key==keys[i])return words[i];
    return 0;
}
void appendChoice(Choice& dest,const Choice& next,bool space){
    if(next.text.empty())return;
    const wstring sep=space?L" ":L"";
    for(auto &w:dest.options)w+=sep+next.text;
    auto prefix=dest.text+sep;
    dest.text=prefix+next.text;
    for(auto &w:next.options)if(next.text!=w&&w.find_first_of(L"abcdefghijklmnopqrstuvwxyz")==wstring::npos)
        dest.offer(prefix+w);
}
}
Choice Engine::embedded(const string& raw,const History& initial,const string& next){
    auto parts=partition(dict,raw);
    if(!plausibleSwitch(dict,parts,initial))return {};
    size_t latin=0;
    for(auto& p:parts)if(p.script==Script::English)latin+=p.raw.size();
    // Tiny English fragments inside long Chinese runs are also one-key
    // errors. Require strong evidence for the change of language.
    if(latin<=4&&raw.size()>=10){
        for(size_t i=0;i<parts.size();i++)if(parts[i].script==Script::English){
            auto& part=parts[i];
            // A short noun after a locative verb can be the destination.
            // For example, the last letter of "qushop" isn't a slip for u.
            if(i&&part.raw.size()==4&&parts[i-1].script==Script::Pinyin&&
               locative(parts[i-1].raw)&&
               oneOf(dict.proof("t:"+part.raw),"NN NNP NNS")&&!predictor.pronounceable(part.raw))continue;
            if(fold(part.raw)==part.raw&&!special(part.raw)&&
               !oneOf(part.raw,"buy gym park bus job car game menu cup egg tea hi yes dog cat rice love like food milk cake help fine good cool very want play read work book time is it hey how what this meet eat try"))
                return {};
        }
    }
    // Two short English fragments can arise inside an otherwise clear
    // Chinese clause after a transposition. Check for the repair before
    // interpreting the whole clause as a language switch.
    if(raw.size()>=9&&raw.size()<=64&&latin<=7&&fold(raw)==raw&&
       (latin*3<raw.size()||parts.size()>=3)&&!predictor.pronounceable(raw)){
        bool ambiguous=false;
        for(size_t i=0;i<parts.size();++i){
            const auto& part=parts[i];
            if(part.script!=Script::English||part.raw.size()>3)continue;
            // A short technical word after Chinese is credible (有 bug).
            // A leading fragment can instead be a typo in the first
            // syllable, such as a transposition in "dang".
            if(i&&parts[i-1].script==Script::Pinyin&&special(part.raw))continue;
            if(!oneOf(part.raw,"egg tea gym app bus job cat dog try eat buy how my me ok hi ai"))
                ambiguous=true;
        }
        if(ambiguous){
            auto single=chinese(raw,initial,next,false);
            if(!single.corrected.empty()&&single.text.size()>=3&&
               std::all_of(single.text.begin(),single.text.end(),han))return single;
        }
    }
    // Guard against reading one inserted letter as an English greeting
    // inside a continuous Chinese sentence.
    if(parts.size()==2&&parts[0].raw=="hi"&&parts[1].raw.size()>7&&
       parts[1].raw.rfind("ni",0)!=0&&parts[1].raw.rfind("wo",0)!=0)return {};
    // Respect existing mixed-case spellings such as "nihaoMorgan" and
    // "maiyigeiPhone" when the established inline parser can handle them.
    if(parts.size()==2&&parts[0].script==Script::Pinyin&&parts[1].raw!=fold(parts[1].raw)&&
       parts[1].raw.find('\'')==string::npos){
        auto ordinary=inlineText(raw,initial);
        if(ordinary.text!=widen(raw))return ordinary;
    }
    Choice out;
    History ctx=initial;
    for(size_t i=0;i<parts.size();i++){
        if(predictor.stale())return {};
        auto &part=parts[i];
        auto& key=part.raw;
        auto following=i+1==parts.size()?next:fold(parts[i+1].raw);
        Choice chunk;
        if(part.script==Script::English){
            auto corrected=contraction(dict,key,ctx.previous,following);
            chunk.text=widen(corrected.empty()?key:corrected);
        }else if(key=="he"&&i>0&&i+1<parts.size()&&
                 parts[i-1].script==Script::English&&parts[i+1].script==Script::English){
            chunk.text=L"和";chunk.offer(L"喝");
        }else if(key=="jian"&&i>0&&i+1==parts.size()&&
                 (endsAny(ctx.cue,{L"在",L"去",L"到"})||special(ctx.previous))){
            chunk.text=L"见";
        }else if(auto single=particle(key);single){
            chunk.text=wstring(1,single);
        }else{
            chunk=key.size()>64?longPhrase(key,ctx):chinese(key,ctx,following,true);
            if(chunk.text.empty()||chunk.text==widen(key))return {};
            if(predictor.syllable(key)&&chunk.text.size()>1)return {};
            // Before an English noun, 有 marks possession or a scheduled
            // event. Repetition (又) still makes sense before an action.
            if(ends(key,"you")&&ends(chunk.text,L"又")&&
               (oneOf(dict.proof("t:"+following),"NN NNS")||
                oneOf(following,"meeting meetings plans homework class work time appointments exams lunch dinner coffee mail news wifi tickets bug bugs"))){
                auto old=chunk.text;
                chunk.text.back()=L'有';chunk.offer(old);
            }
        }
        appendChoice(out,chunk,i>0);
        ctx=accept(dict,ctx,chunk.text,true);
    }
    if(!out.text.empty())out.offer(widen(raw));
    return out;
}

// Long uninterrupted passages can include several independent mistakes.
// Break at lexical boundaries near a natural clause length. Isolate local
// repairs so an extra letter cannot invalidate an entire paragraph.
Choice Engine::longPhrase(const string& raw,const History& initial){
    Choice original;original.text=widen(raw);
    auto path=partition(dict,raw,true);
    if(path.empty())return original;
    if(raw.size()>64&&path.size()==1&&path.front().script==Script::Pinyin){
        Choice out;
        // Split only at word boundaries on the lowest-cost full path.
        // Each new window sees the accepted Chinese from the previous one.
        vector<double> costs(raw.size()+1,1e9);vector<size_t> back(raw.size()+1);
        costs[0]=0;
        for(size_t i=0;i<raw.size();i++)if(costs[i]<1e9){
            for(size_t j=i+1;j<=raw.size()&&j<=i+32;j++){
                const auto &entries=predictor.lookup(raw.substr(i,j-i));
                if(entries.empty())continue;
                double next=costs[i]+20-entries[0].frequency;
                if(next<costs[j]){costs[j]=next;back[j]=i;}
            }
        }
        if(costs.back()<1e9){
            vector<size_t> cuts;
            for(size_t i=raw.size();i>0;i=back[i])cuts.push_back(i);
            std::reverse(cuts.begin(),cuts.end());
            History context=initial;
            size_t start=0;
            for(auto end:cuts){
                if(predictor.stale())return {};
                if(end!=raw.size()&&(end-start<30||raw.size()-end<16))continue;
                auto part=chinese(raw.substr(start,end-start),context,"",true);
                if(part.text.empty()){out.text=literal(raw,initial);return out;}
                out.text+=part.text;
                context=accept(dict,context,part.text,false);
                start=end;
            }
            out.offer(literal(raw,initial));
            return out;
        }
    }
    size_t known=0;
    for(auto &run:path)if(run.script==Script::Pinyin)known+=run.raw.size();
    if(known<11||known*100<raw.size()*57)return original;
    struct Piece{string spelling;bool convert;};
    vector<Piece> pieces;
    string stretch;
    auto flush=[&](){
        if(stretch.empty())return;
        size_t start=0;
        while(stretch.size()-start>45){
            // Prefer cuts after structural particles and time expressions.
            // Measure both sides to avoid breaking a larger dictionary word.
            size_t cut=start;
            double best=1e9;
            auto rest=stretch.substr(start);
            for(size_t j=18;j<=40&&j+10<=rest.size();j++){
                if(!lower(rest[j-1]))continue;
                auto before=rest.substr(0,j),after=rest.substr(j);
                double cost=std::abs(int(j)-31)*.55;
                int left=0,right=0;
                for(size_t n=2;n<=10;n++){
                    if(pinyinWord(dict,before.substr(j-n)))left=(int)n;
                    if(pinyinWord(dict,after.substr(0,n)))right=(int)n;
                }
                if(!left||!right)continue;
                cost-=.7*std::min(8,left)+.45*std::min(8,right);
                if(ends(before,"shihou")||ends(before,"keshi")||ends(before,"yinwei")||ends(before,"danshi")||
                   ends(before,"suoyi")||ends(before,"yihou")||ends(before,"le")||ends(before,"ma"))cost-=3.;
                if(after.rfind("dang",0)==0||after.rfind("yinwei",0)==0||after.rfind("danshi",0)==0||
                   after.rfind("suoyi",0)==0||after.rfind("huozhe",0)==0)cost-=3.;
                if(!predictor.pronounceable(before))cost+=5.;
                if(!predictor.pronounceable(after.substr(0,right)))cost+=3.;
                if(cost<best){cut=start+j;best=cost;}
            }
            if(cut==start)cut+=31;
            pieces.push_back({stretch.substr(start,cut-start),true});start=cut;
        }
        pieces.push_back({stretch.substr(start),true});stretch.clear();
    };
    for(auto& part:path){
        if(part.script==Script::Pinyin||(part.raw.size()==1&&part.script==Script::Unknown))
            stretch+=part.raw;
        else{
            flush();
            if(!pieces.empty()&&!pieces.back().convert)pieces.back().spelling+=part.raw;
            else pieces.push_back({part.raw,false});
        }
    }
    flush();
    if(pieces.size()<2&&raw.size()<=64)return original;
    if(pieces.size()>16)return original;
    Choice out;History context=initial;
    for(auto& part:pieces){
        if(predictor.stale())return {};
        auto &key=part.spelling;
        Choice result;
        if(part.convert&&key.size()>=4){
            result=chinese(key,context,"",false);
            if(result.text==widen(key)&&key.size()>=9){
                // A local typo can still survive both passes. Keep just the
                // unrecognized part verbatim and resume at the next word.
                auto local=partition(dict,key,true);
                if(local.size()>1){
                    result={};
                    for(auto& piece:local){
                        if(predictor.stale())return {};
                        Choice bit;
                        if(piece.script==Script::Pinyin&&piece.raw.size()>=4)
                            bit=chinese(piece.raw,context,"",false);
                        if(bit.text.empty())bit.text=widen(piece.raw);
                        appendChoice(result,bit,!result.text.empty()&&han(result.text.back())!=han(bit.text.front()));
                    }
                }
            }
        }
        if(result.text.empty())result.text=widen(key);
        bool space=!out.text.empty()&&han(out.text.back())!=han(result.text.front());
        appendChoice(out,result,space);
        context=accept(dict,context,result.text,false);
    }
    return out;
}
}
