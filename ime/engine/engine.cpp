#include "engine.hpp"
#include "runs.hpp"
#include "forms.hpp"
namespace seam {
namespace {
constexpr string_view singles="wo ni hao shi xiexie nihao zai xiang chi yao qu hui";
constexpr string_view familiar="mai mang bang ting zhe yi bei ye jin tian zuo ming mei guo dian he fan gan shui ren ying wen zhong kai xin xue xi wo ni ta ma ba ne de le zai hai bu hao shi xiang chi yao qu you shei hen hui neng jian ai xie ge wan kan shen me jia shang xia da na zhen zen bie guan ba lai dou jiao liu nian sui dian zhi lei gao jin qun ya shuo";
constexpr string_view ambiguous="its lets ill id well were wed hell shell shed hed";
constexpr string_view englishEdges="you he she can me an men fan a o e ai la ha hi ban";
bool allLower(const string &s){return !s.empty()&&std::all_of(s.begin(),s.end(),lower);}
wstring recent(const wstring& s,size_t n){return s.size()<=n?s:s.substr(s.size()-n);}
bool allDigits(const string& s){return !s.empty()&&std::all_of(s.begin(),s.end(),digit);}
bool asciiWord(const string& s){return !s.empty()&&std::all_of(s.begin(),s.end(),[](char c){return lower(c)||upper(c)||c=='\'';});}
}
void History::consume(const Dictionary& table,wstring_view token,bool separated) {
    if(token.empty())return;
    const auto ascii=narrow(token);
    previous=asciiWord(ascii)?fold(ascii):string{};
    if(!previous.empty()){
        englishRun=std::min(englishRun+1,4);
        // Provide the Han ranker with a category for an English app name
        // in either spaced or continuous input. Preserve the visible name.
        if(oneOf(previous,browserNames)&&(previous=="firefox"||upper(ascii.front())||
            endsAny(cue,{L"用",L"在",L"打开",L"切到"})))cue+=L"浏览器";
        else if(oneOf(previous,"google yahoo baidu"))cue+=L"搜索引擎";
        else if(previous!="of"||cue.empty()||!contains(wstring_view(L"瓶杯份盘碗盒包袋"),cue.back()))cue+=table.cue(token);
    }else{
        englishRun=0;
        if(token.size()==1&&contains(wstring_view(L".!?\n。！？;；"),token[0]))cue.clear();
        else if(!ascii.empty()&&allDigits(ascii))cue+=token;
        else if(ascii.empty())for(auto c:token)if(han(c))cue+=c;
    }
    cue=recent(cue,32);gap=separated&&han(token.back());spaceWritten=false;
}
void Choice::offer(const wstring& word){
    if(word.empty()||word==text||options.size()>=7||std::find(options.begin(),options.end(),word)!=options.end())return;
    options.push_back(word);
}
void Choice::choose(wstring word){
    if(word==text)return;
    auto old=std::move(text);text=std::move(word);
    options.erase(std::remove(options.begin(),options.end(),text),options.end());
    if(!old.empty())options.insert(options.begin(),std::move(old));
}
Basic Engine::decode(const string &key) {
    if(key.empty()||key.size()>96)return {};
    vector<Basic> dp(key.size()+1);
    dp[0].cost=0;
    for(size_t end=1;end<=key.size();end++){
        for(size_t i=end>30?end-30:0;i<end;i++)if(dp[i].cost<100000){
            auto entries=dict.basic(string_view(key).substr(i,end-i));
            if(entries.empty())continue;
            auto first=entries.substr(0,entries.find(' '));
            int cost=dp[i].cost+108-parseInt(first);
            if(cost<dp[end].cost){
                dp[end].cost=cost;
                dp[end].value=dp[i].value+utf8(first.substr(first.find(':')+1));
            }
        }
    }
    auto best=std::move(dp.back());
    best.automatic=!best.value.empty()&&(oneOf(key,singles)||
        (best.value.size()>=2&&(!dict.rank(key)||(best.cost==14&&!oneOf(key,"nine chile women pisa")))&&
         best.cost<=int(best.value.size())*40));
    return best;
}
bool Engine::mergeable(const string& key)const {
    if(!allLower(key))return false;
    int rank=dict.rank(key);
    if(rank&&rank<=900&&!oneOf(key,englishEdges)&&!oneOf(key,familiar)&&key!="women")return false;
    return predictor.syllable(key)||oneOf(key,singles)||(!rank&&key.size()>=4&&predictor.pronounceable(key));
}
Choice Engine::chinese(const string &key,const History &h,const string &next,bool force,const Repairs& target,bool grouped) {
    Choice result;result.text=widen(key);
    if(!allLower(key)||key.size()>96)return result;
    const int eng=dict.rank(key);
    auto basic=decode(key);
    bool automatic=force||basic.automatic;
    const bool single=predictor.syllable(key);
    const bool full=automatic||predictor.pronounceable(key)||!dict.informal(key).empty();
    const bool typo=!full&&!eng;
    if(!automatic&&(eng||key.size()<4)&&full&&!single)return result;
    if(!automatic&&!full&&(eng||key.size()<5))return result;
    if(automatic&&!basic.value.empty())result.text=basic.value;
    if(single&&!automatic&&!force){
        // A valid English word may also be one Pinyin syllable. Keep the
        // original first and make the common Chinese readings selectable.
        if(key=="ta"&&h.nearby&&h.nearby->referent)result.text=wstring(1,h.nearby->referent);
        if(!eng||oneOf(key,familiar))
            for(auto &entry:split(dict.basic(key)))result.offer(utf8(entry.substr(entry.find(':')+1)));
        return result;
    }
    if(!force&&eng&&!basic.automatic)return result;
    auto right=oneOf(next,"book books exam question game movie price song report product")?utf8(dict.gloss(next)):wstring{};
    auto ranked=predictor.predict(key,h.cue,right,target,true,h.nearby.get());
    if(ranked.empty())return result;
    const auto &top=ranked.front();
    const auto &best=top.text;
    const auto fixed=!top.corrected.empty();
    auto plain=std::find_if(ranked.begin(),ranked.end(),[](const auto& v){return v.corrected.empty();});
    const double quality=top.neural/best.size();
    bool casual=!fixed&&best.size()>=3&&contains(wstring_view(L"了啦啊呀哇哎嘛呗吧呢哦"),best.back());
    const auto &direct=predictor.lookup(key);
    bool exact=!fixed&&!direct.empty()&&key.size()>=6&&direct[0].text==best;
    bool plausible=quality> -6.35||(best.size()>=5&&quality> -7.8)||top.chat>=3||((casual||exact)&&quality> -9.5);
    if(typo&&!(top.chat>=6&&!fixed)){
        if(!fixed||!plausible)return result;
        if(top.penalty>=9.6&&(best.size()<4||quality< -4.85))return result;
        if(best.size()<3&&key.size()<7){
            const auto &common=predictor.lookup(top.corrected);
            if(common.empty()||common[0].text!=best||common[0].frequency<9)return result;
        }
    }
    if(!automatic&&!typo&&(best.size()<2||!plausible))return result;
    result.text=best;
    // 要打…这个字 and 打…这个名字 refer to typing. Keep the
    // name itself ambiguous, even if it was rare in training.
    if(!fixed&&endsAny(result.text,{L"这个字",L"这几个字",L"这两个字",L"这个名字",L"这个词"})){
        size_t at=result.text.rfind(L'大');
        if(at!=wstring::npos&&at+1<result.text.size()&&endsAny(wstring_view(result.text).substr(0,at),
           {L"想要",L"我想",L"我要",L"应该",L"如何",L"怎么"}))result.text[at]=L'打';
    }
    // A weak, isolated two-character reading assembled from unrelated
    // syllables is often a name. Still offer the reading for selection.
    if(!force&&h.cue.empty()&&best.size()==2&&quality< -6.15&&!top.chat&&!top.priority&&
       key.size()<=5&&(basic.value.empty()||contains(wstring_view(L"了的着吗呀"),best.front()))&&
       std::none_of(direct.begin(),direct.end(),[&](const Word& w){return w.text==best;}))
        result.text=widen(key);
    if(h.cue.empty()&&!grouped&&basic.automatic&&basic.cost<=14){
        for(const auto& option:ranked)if(option.text==basic.value&&option.score>=top.score-2.8){result.text=basic.value;break;}
    }
    if(!right.empty()&&fixed&&plain!=ranked.end())result.text=plain->text;
    if(fixed&&plain!=ranked.end()&&top.score-plain->score<3.5&&
       !plain->text.empty()&&contains(wstring_view(L"呢嘛吧啊呀"),plain->text.back())&&
       !best.empty()&&best.back()!=plain->text.back())result.text=plain->text;
    // A repeated meal comparison often contains the neighbouring u/i key
    // slip. Preserve the literal variant in the list for 出题 and 出书.
    if(right.empty()&&endsAny(h.cue,{L"中午",L"早上",L"晚上",L"早餐",L"早饭",L"午饭",L"晚饭"})){
        for(const auto &v:ranked)if(ends(v.corrected,"chideshi")&&v.score>=top.score-2.3){
            result.text=v.text;result.corrected=v.corrected;break;
        }
    }
    if(!force&&(!basic.automatic||(h.cue.empty()&&basic.cost>25))&&h.englishRun>=2&&key.size()<=8&&quality< -4.6&&!top.chat&&!top.priority){
        const auto &words=predictor.lookup(fixed?top.corrected:key);
        if(std::none_of(words.begin(),words.end(),[&](const Word &w){return w.text==best&&w.frequency>=9;}))result.text=widen(key);
    }
    // An unfamiliar name or an English word with a stray letter can have
    // a legal Pinyin segmentation. In continuous English, require more
    // evidence than two unrelated syllables or a weak spelling repair.
    // Keep the Chinese candidate available if the writer did switch.
    if(!force&&h.englishRun>=2&&!top.chat&&!top.priority&&quality< -4.7){
        bool known=std::any_of(direct.begin(),direct.end(),[&](const Word& w){return w.text==best;});
        if(!known&&!fixed&&best.size()==2)result.text=widen(key);
        if(fixed&&key.size()>=6&&key.size()<=24){
            bool nearEnglish=false;
            for(size_t i=0;i<key.size();i++){
                const int rank=dict.rank(key.substr(0,i)+key.substr(i+1));
                if(rank&&rank<=30000){nearEnglish=true;break;}
            }
            if(nearEnglish||quality< -6.35)result.text=widen(key);
        }
    }
    if(fixed&&result.text==best)result.corrected=top.corrected;
    if(plain!=ranked.end())result.offer(plain->text);
    result.offer(best);
    if(!fixed&&key.size()>=4&&direct.size()>1&&direct.front().text.size()>=2){
        int supplied=0;
        for(const auto& w:direct){
            if(supplied>=4)break;
            if(w.text.size()>=2&&w.frequency>=6.5){result.offer(w.text);supplied++;}
        }
    }
    if(!fixed)for(auto& v:ranked)if(v.alternative&&v.corrected.empty()){
        if(result.options.size()>=3)break;
        result.offer(v.text);
    }
    for(auto &v:ranked) {
        if(result.options.size()>=3&&direct.size()>=4&&key.size()<=6)break;
        if(result.options.size()>=4||v.score<top.score-(key.size()<=6?5.:3.2))break;
        if(v.corrected.empty()||v.corrected==top.corrected)result.offer(v.text);
    }
    if(basic.cost<=14)result.offer(basic.value);
    result.weakReading=!force&&!top.chat&&!top.priority&&direct.empty()&&
                       (quality< -4.25||fixed||best.find(L"呃")!=wstring::npos||best.find(L"嗯")!=wstring::npos);
    if(!h.previous.empty()&&oneOf(key,"dazi lidazi limiandazi shangdazi")&&
       (oneOf(h.previous,typingContext)||oneOf(h.previous,browserNames)||key!="dazi")&&
       endsAny(result.text,{L"大字",L"搭子",L"打子",L"立打字"})){
        auto word=result.text;
        word.replace(word.size()-2,2,L"打字");
        if(ends(word,L"立打字"))word[word.size()-3]=L'里';
        result.choose(std::move(word));
    }
    return result;
}

Choice Engine::inlineText(const string &token,const History &h){
    Choice out;out.text=widen(token);
    auto marker=token.find_first_not_of("abcdefghijklmnopqrstuvwxyz");
    if(marker==string::npos||!marker)return out;
    auto prefix=token.substr(0,marker);
    const bool number=digit(token[marker]);
    if(!number&&!upper(token[marker]))return out;
    auto stop=number?token.find_first_not_of("0123456789",marker):token.size();
    if(stop==string::npos)stop=token.size();
    auto name=token.substr(marker,stop-marker),tail=token.substr(stop);
    auto first=decode(prefix);
    if(!number&&prefix.back()=='i'&&(!first.automatic||dict.rank("i"+fold(name)))){
        auto shorter=decode(prefix.substr(0,prefix.size()-1));
        if(shorter.automatic){prefix.pop_back();first=shorter;name="i"+name;}
    }
    if(!first.automatic||(!number&&first.value.size()<2)||(dict.rank(prefix)&&prefix.size()>2))return out;
    auto left=chinese(prefix,h,"",true);
    auto text=left.text+widen(name);
    if(!tail.empty()){
        if(!allLower(tail)||(dict.rank(tail)&&dict.rank(tail)<=2000))return out;
        auto ctx=h;
        ctx.consume(dict,left.text);ctx.consume(dict,widen(name));
        auto end=chinese(tail,ctx,"",true);
        if(end.text==widen(tail))return out;
        text+=end.text;
    }
    out.text=text;return out;
}
Choice Engine::word(const string &raw,const History& h,const string &next,const string &after) {
    Choice result;result.text=widen(raw);
    if(raw.empty()||raw.size()>192)return result;
    if(raw.size()>=5){
        auto mixed=embedded(raw,h,next);
        if(!mixed.text.empty())return mixed;
    }
    if(raw.size()>64&&allLower(raw))return longPhrase(raw,h);
    if(auto form=contraction(dict,raw,h.previous,next,after);!form.empty()){
        result.text=widen(form);result.corrected=form;
        return result;
    }
    if(raw.find('\'')!=string::npos){
        // A written contraction stays intact. Accept explicit syllable
        // delimiters in Pinyin, including xi'an, without consuming letters.
        if(auto parts=split(raw,'\'');parts.size()>=2&&raw.front()!='\''&&raw.back()!='\''&&
            std::all_of(parts.begin(),parts.end(),[&](auto &s){return predictor.syllable(s);})){
            string joined;for(auto &p:parts)joined+=p;
            if(!dict.rank(joined))return chinese(joined,h,next,true);
        }
        return result;
    }
    if(!allLower(raw))return inlineText(raw,h);
    // Lowercase English number words and place names can be complete
    // Pinyin expressions. Require an actual Chinese clause or destination
    // cue before overriding a known English spelling.
    if(raw=="nine"&&h.englishRun==0&&h.previous.empty()&&next.empty()&&
       (h.gap||(h.nearby&&h.nearby->afterHan))){
        result.choose(L"你呢");return result;
    }
    if(raw.size()>=6&&dict.rank(raw)>5000&&h.englishRun==0&&!dict.basic(raw).empty()&&
       endsAny(h.cue,{L"去",L"到",L"来自",L"飞往",L"回到",L"住在",L"前往",L"去了",L"到了"}))
        return chinese(raw,h,next,true);
    auto shortcuts=dict.shortcuts(raw);
    if(!shortcuts.empty()&&!dict.rank(raw)){
        auto values=split(shortcuts);
        result.text=utf8(values.front());
        for(const auto &v:values)result.offer(utf8(v));
        return result;
    }
    // Preserve a long, unknown Latin island between two distinct Pinyin
    // phrases. The language model otherwise tries to turn e.g. "xxxx"
    // into several unrelated characters, or leaves the whole line raw.
    if(raw.size()>=15&&raw.size()<=64&&!dict.rank(raw)&&!predictor.pronounceable(raw)){
        auto parts=partition(dict,raw,true);
        for(size_t i=1;i+1<parts.size();++i){
            if(parts[i].script==Script::Unknown&&
               (parts[i].raw.size()>=6||(parts[i].raw.size()>=3&&
                parts[i].raw.find_first_not_of(parts[i].raw[0])==string::npos))&&
               parts[i-1].script==Script::Pinyin&&parts[i-1].raw.size()>=5&&
               parts[i+1].script==Script::Pinyin&&parts[i+1].raw.size()>=5){
                auto recovered=longPhrase(raw,h);
                if(recovered.text!=result.text)return recovered;
                break;
            }
        }
    }
    auto reading=chinese(raw,h,next,false);
    if(reading.text==widen(raw)&&raw.size()>18&&!predictor.stale()&&!dict.rank(raw)){
        auto recovered=longPhrase(raw,h);
        if(recovered.text!=reading.text)return recovered;
    }
    return reading;
}
wstring Engine::literal(const string &raw,const History& h) {
    return (h.gap&&!h.spaceWritten?L" ":L"")+widen(raw);
}
History Engine::accept(const Dictionary& table,const History &h,const wstring &value,bool space){
    History next=h;
    size_t start=0;
    while(start<value.size()){
        if(value[start]==L' '){start++;continue;}
        size_t end=start+1;
        while(end<value.size()&&value[end]!=L' '&&han(value[end])==han(value[start]))end++;
        next.consume(table,wstring_view(value).substr(start,end-start),space);
        start=end;
    }
    return next;
}
Choice Engine::suggest(const string &raw,const History& initial){
    Choice out;
    if(raw.empty()||raw.size()>192){out.text=literal(raw,initial);return out;}
    auto words=split(raw);
    if(words.empty()){out.text=widen(raw);return out;}
    // Auto-capitalization is common at the beginning of a message. Preserve
    // names, acronyms and mixed-case products. Fold a sentence-initial capital
    // only for strong conversation cues or a following Pinyin syllable.
    auto &first=words.front();
    bool titleLead=false;
    if(first.size()>=2&&upper(first[0])&&allLower(first.substr(1))&&initial.englishRun==0){
        auto lowerFirst=fold(first);
        titleLead=oneOf(lowerFirst,"wo ni");
        bool following=words.size()>1&&(mergeable(words[1])||words[1]=="ai");
        if((titleLead&&following)||(!dict.rank(lowerFirst)&&
           (oneOf(lowerFirst,"nihao nin hao xiexie zaijian zaoshanghao wanshanghao duibuqi meiguanxi")||
           (lowerFirst.size()>=8&&(lowerFirst.rfind("wo",0)==0||lowerFirst.rfind("ni",0)==0)&&
            predictor.pronounceable(lowerFirst)))))first=lowerFirst;
    }
    auto context=initial;
    if(initial.nearby){
        if(context.cue.empty())context.cue=initial.nearby->immediate;
        if(context.previous.empty())context.previous=initial.nearby->previous;
    }
    bool defer=false;
    size_t pos=0;
    const auto count=words.size();
    const auto at=[&](size_t i)->string{return i<count?fold(words[i]):string();};
    while(pos<count){
        if(predictor.stale())return {};
        const string &a=words[pos];
        auto end=pos;
        const auto key=fold(a);
        bool valid=allLower(a)&&!oneOf(key,ambiguous)&&dict.contractions(key).empty()&&dict.shortcuts(key).empty();
        bool unit=!context.cue.empty()&&context.cue.back()>=L'0'&&context.cue.back()<=L'9'&&
                  oneOf(a,"dian sui nian yue ri tian ge bei fen ci kuai wan zhang ben jian zhi ping yuan liang shuang tao miao");
        bool continuation=valid&&predictor.syllable(a)&&
                  (unit||(context.gap&&((!oneOf(a,englishEdges)&&(oneOf(a,familiar)||!dict.rank(a)||dict.rank(a)>15000))||
                   (a=="fan"&&endsAny(context.cue,{L"吃",L"煮",L"做",L"干",L"早",L"午",L"晚"})))));
        bool strong=continuation||(valid&&(decode(a).automatic||(!dict.rank(a)&&a.size()>=4&&predictor.pronounceable(a))));
        string combined=a;
        bool syllables=valid&&predictor.syllable(a);
        int headRank=dict.rank(a);
        bool possibleInitial=syllables&&a.size()>1&&(!headRank||headRank>5000||
                                 (oneOf(a,familiar)&&!oneOf(a,englishEdges)));
        size_t gap=count;
        Repairs patch;
        if(valid&&(strong||syllables||a=="women")){
            for(size_t j=pos+1;j<count;j++){
                auto &b=words[j];
                if(!allLower(b)||combined.size()+b.size()>90||oneOf(b,ambiguous)||
                    !dict.contractions(b).empty()||!dict.shortcuts(b).empty())break;
                if(combined=="xian"&&b=="shi")break;
                const int rank=dict.rank(b);
                // English pronouns followed by a common English word
                // ("you name", "you can") can also be a dictionary phrase.
                if(j==pos+1&&!strong&&context.cue.empty()&&oneOf(a,englishEdges)&&
                   a!="ai"&&rank>0&&rank<=1500)break;
                bool direct=!predictor.lookup(combined+b).empty();
                bool part=mergeable(b);
                // A space can split a Chinese word immediately before its
                // final syllable and a question particle. Only cross a rare
                // lowercase English spelling if a dictionary word spans it.
                if(!part&&!direct&&strong&&combined.size()>=5&&rank>15000&&b.size()>=4&&b.size()<=8&&
                   oneOf(b.substr(b.size()-2),"ma ba ne ya le")&&predictor.syllable(b.substr(0,b.size()-2))){
                    auto syllable=b.substr(0,b.size()-2);
                    for(size_t k=2;k<=6&&k<combined.size();k++){
                        auto previous=combined.substr(combined.size()-k);
                        if(predictor.syllable(previous)&&!predictor.lookup(previous+syllable).empty()){
                            part=true;break;
                        }
                    }
                }
                bool weak=oneOf(b,englishEdges)&&rank>0;
                if(weak&&!direct&&j+1<count&&dict.rank(at(j+1))>0&&dict.rank(at(j+1))<500)break;
                if(weak&&!direct&&j+1==count&&!syllables&&!(unit&&b=="ban"))break;
                if(weak&&!direct&&j+1<count&&!mergeable(words[j+1]))break;
                if(!part&&!direct){
                    if(gap<count||!strong||rank||b.size()<3||b.size()>6)break;
                    auto repair=predictor.repairSyllable(b);
                    if(repair.empty())break;
                    patch=std::move(repair);gap=j;
                }
                if(!strong&&!direct&&rank&&headRank&&count<=2)break;
                combined+=b;end=j;
                syllables=syllables&&(predictor.syllable(b)||gap==j);
                strong=strong||decode(b).automatic||(!rank&&part&&b.size()>=4)||
                       (direct&&(!rank||possibleInitial||oneOf(a,familiar)||(a=="women"&&rank>1500)));
            }
        }
        bool merge=end>pos&&strong;
        if(!merge){end=pos;combined=a;patch.clear();}
        if(merge&&gap<count){
            string left,right;
            for(size_t i=pos;i<gap;i++)left+=words[i];
            for(size_t i=gap+1;i<=end;i++)right+=words[i];
            for(auto &r:patch)r.first=left+r.first+right;
        }
        auto next=at(end+1),after=at(end+2);
        auto result=writtenForm(dict,combined,context,next,[&](const string& s,const History& local){
            if(!predictor.pronounceable(s))return wstring{};
            return chinese(s,local,"",true).text;
        });
        if(result.text.empty())
            result=(merge||continuation)?chinese(combined,context,next,true,patch,merge):word(a,context,next,after);
        if(result.text.empty())result.text=widen(combined);
        if(merge&&result.text==widen(combined)){
            // Never discard typed spaces when a tentative merge fails.
            result=word(a,context,at(pos+1),at(pos+2));end=pos;
        }
        if(pos==0){
            bool ambiguousStart=oneOf(key,ambiguous)&&!std::all_of(a.begin(),a.end(),upper);
            defer=(count==1&&result.defer)||(count==1&&context.englishRun==0&&(possibleInitial||titleLead||oneOf(a,"he women")))||
                  (ambiguousStart&&(count<2||(count<3&&oneOf(key,"its well ill shell lets hell"))))||
                  (end==count-1&&syllables&&count<10&&(strong||(!dict.rank(a)&&a.size()>1)||
                   ((key=="ai"||key=="you")&&context.englishRun==0)))||
                  (end==count-1&&count<3&&(ends(combined,"chudeshi")||ends(combined,"xianghe")||endsAny(result.text,{L"中午",L"早上",L"晚上"})));
            if(count==2&&((a=="ai"&&words[1]=="you")||ends(a,"xianghe")||endsAny(initial.cue,{L"中午",L"早上",L"晚上"})))defer=true;
            if(count==1&&strong&&han(result.text.front())&&
               (predictor.needsObject(combined,context.cue)||ends(combined,"buke")||
                endsAny(result.text,{L"自己想",L"你所",L"我所",L"他所",L"她所",L"们所"})))defer=true;
        }
        bool separate=pos>0?!(han(out.text.back())&&han(result.text.front())):initial.gap&&!initial.spaceWritten&&!han(result.text.front());
        const auto prefix=out.text+(separate?L" ":L"");
        for(auto &old:out.options)old+=(separate?L" ":L"")+result.text;
        out.text=prefix+result.text;
        for(auto &opt:result.options)out.offer(prefix+opt);
        if(!result.corrected.empty())out.corrected=result.corrected;
        out.weakReading=result.weakReading;
        context=accept(dict,context,result.text,true);
        pos=end+1;
    }
    if(count>=2&&count<5&&oneOf(words.front(),"zhongwu zaoshang wanshang")&&predictor.syllable(words.back()))defer=true;
    // Rare English nouns can be absent from the rank table. If the next
    // word actually decoded as Latin, restore the indefinite article too.
    // A Chinese continuation, e.g. 啊 你好, keeps the interjection.
    if(count>=2&&words.front()=="a"&&out.text.size()>2&&out.text.compare(0,2,L"啊 ")==0&&
       ((out.text[2]>=L'a'&&out.text[2]<=L'z')||(out.text[2]>=L'A'&&out.text[2]<=L'Z'))){
        auto article=out.text;article[0]=L'a';out.choose(std::move(article));
    }
    out.defer=defer&&raw.size()<76;
    if(out.text!=literal(raw,initial)) {
        if(out.options.size()>4)out.options.resize(4);
        out.offer(literal(raw,initial));
    }
    return out;
}
}
