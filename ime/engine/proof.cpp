#include "proof.hpp"
namespace seam {
namespace {
bool letter(wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z');}
bool number(wchar_t c){return c>=L'0'&&c<=L'9';}
bool vowel(char c){return contains(string_view("aeiou"),c);}
bool pronoun(string_view w){return oneOf(w,"i you u he she it we they");}
bool third(string_view w){return oneOf(w,"he she it");}
bool auxiliary(string_view w){
    return oneOf(w,"am is are was were can could would should may might shall will must did do does have has had can't couldn't won't don't didn't doesn't aren't isn't haven't hasn't wouldn't shouldn't");
}
bool questionWord(string_view w){return oneOf(w,"why when where what who how whose which whom");}
bool vocalic(string_view word){
    if(word.empty())return false;
    for(auto stem:{"honest","honor","honour","hour","heir"})
        if(word.find(stem)==0)return true;
    for(auto stem:{"uniqu","univer","unit","unif","union","user","usual","use","euro","one","once","ewe","url"})
        if(word.find(stem)==0)return false;
    return vowel(word[0]);
}
string verbForm(const Dictionary& d,string_view tag,const string& lemma){
    if(tag=="VB")return lemma;
    auto learned=d.proof(string(tag)+":"+lemma);
    if(!learned.empty())return string(learned);
    if(tag=="VBZ"){
        if(lemma=="have")return "has";
        if(lemma=="do"||lemma=="go"||ends(lemma,"ch")||ends(lemma,"sh")||
           ends(lemma,"x")||ends(lemma,"s")||ends(lemma,"z"))return lemma+"es";
        if(lemma.size()>1&&lemma.back()=='y'&&!vowel(lemma[lemma.size()-2]))
            return lemma.substr(0,lemma.size()-1)+"ies";
        return lemma+"s";
    }
    if(tag=="VBG"){
        if(ends(lemma,"ie"))return lemma.substr(0,lemma.size()-2)+"ying";
        if(ends(lemma,"e")&&!ends(lemma,"ee"))return lemma.substr(0,lemma.size()-1)+"ing";
        if(oneOf(lemma,"run swim stop sit get put shop plan win cut"))return lemma+lemma.back()+"ing";
        return lemma+"ing";
    }
    return {};
}
struct Verb {
    string lemma,tag;
    int hits=0,total=0;
    bool regular()const{return hits&&hits*3>=total;}
};
Verb verb(const Dictionary& d,const string& w){
    auto data=split(d.proof("v:"+w));
    if(data.size()==4)return {data[0],data[1],parseInt(data[2]),parseInt(data[3])};
    if(w.size()>3&&w.back()=='s'){
        for(auto k:{1u,2u,3u}){
            string stem=w.substr(0,w.size()-k)+(k==3?"y":"");
            if(verbForm(d,"VBZ",stem)!=w)continue;
            auto base=split(d.proof("v:"+stem));
            if(base.size()==4&&base[0]==stem&&parseInt(base[2])*2>=parseInt(base[3]))
                return {stem,"VBZ",1,1};
        }
    }
    return {};
}
string grammar(const Dictionary& d,const Sentence& s,const string& word,const string& next,bool titleNext){
    const auto& p=s.previous;
    const auto& pp=s.penultimate;
    auto part=d.proof("t:"+word);
    if(oneOf(word,"a an")&&!next.empty()&&!titleNext&&next.size()>=2&&
       !oneOf(next,"and or is are was has to of in on for but should can would may"))return vocalic(next)?"an":"a";
    if(word=="your"&&oneOf(next,"welcome going doing being trying supposed gonna invited right crazy amazing")&&
       (s.clause||oneOf(p,"think know hope sure because if that and when")))return "you're";
    if(word=="its"&&oneOf(next,"raining snowing been getting"))return "it's";
    if(p=="there"&&oneOf(word,"is are")&&
       oneOf(next,"many several two three four five six seven eight nine ten"))return "are";
    if(p=="there"&&word=="are"&&next=="one")return "is";
    // In chat the opening "Does" in "Anyone have a minute?" is optional.
    if(s.english==1&&oneOf(p,"anyone anybody")&&oneOf(word,"have do"))return word;
    // Avoid inflecting the verb of a question or a construction such as
    // "let him go", "can she go", "make it work" or "if I were".
    bool subject=pronoun(p)&&!oneOf(pp,"let make made makes help helped watch saw see hear heard feel and or nor with by from about to for between before of like than");
    bool singular=third(p);
    // For a noun, require evidence that it heads the clause. A noun in a
    // prepositional phrase is a poor agreement cue ("a box of books is").
    auto noun=d.proof("t:"+p);
    bool simpleHead=s.english==1&&p==s.first;
    bool determined=s.english==2&&s.first==pp&&
          oneOf(pp,"the a an these those this that my your his her their our some");
    bool modified=s.english==3&&oneOf(s.first,"the a an my your his her their our")&&
          d.proof("t:"+pp)=="JJ";
    bool nounSubject=(determined||modified||(simpleHead&&noun=="NNS"))&&oneOf(noun,"NN NNS NNP")&&
            !oneOf(p,"family staff team group police government company media committee data couple number majority lot pair few species series means");
    if(nounSubject&&oneOf(word,"is are was were has have do does don't doesn't hasn't haven't isn't aren't eat eats want wants like likes work works need needs go goes look looks live lives run runs")){
        subject=true;singular=noun!="NNS";
    }
    if((simpleHead||oneOf(pp,"think know guess hope believe say said thought"))&&
        oneOf(p,"this that everyone everybody someone somebody anyone anybody nobody these those")&&
        oneOf(word,"is are was were has have do does don't doesn't hasn't haven't isn't aren't")){
        subject=true;singular=!oneOf(p,"these those");
    }
    if(!subject&&oneOf(p,"also often usually always never sometimes really just still already")&&pronoun(pp)){
        subject=true;singular=third(pp);
    }
    bool inverted=pronoun(p)&&oneOf(pp,"do does did didn't don't doesn't can can't could should would will may shall might must won't couldn't wouldn't shouldn't");
    if(subject&&!inverted){
        if(oneOf(word,"is are am"))return singular?"is":p=="i"||(pp=="i"&&!pronoun(p))?"am":"are";
        if(oneOf(word,"isn't aren't")&&p!="i")return singular?"isn't":"aren't";
        if(word=="was"&&!singular&&p!="i"&&pp!="i")return "were";
        if(word=="were"&&(singular||p=="i")&&!oneOf(pp,"if wish though as suppose imagine whether")&&
           !oneOf(s.first,"if wish suppose imagine"))return "was";
        if(oneOf(word,"don't doesn't"))return singular?"doesn't":"don't";
        if(oneOf(word,"hasn't haven't"))return singular?"hasn't":"haven't";
        if(oneOf(word,"has have"))return singular?"has":"have";
        if(oneOf(word,"do does"))return singular?"does":"do";
    }
    if(word=="no"&&oneOf(p,"don't doesn't didn't")&&oneOf(pp,"i he she they we you")&&
       (next.empty()||oneOf(next,"how what why if when where which whether that")))return "know";
    if(oneOf(word,"am is are was were been be being better it you me them us i")
       ||word.find('\'')!=string::npos)return word;
    auto v=verb(d,word);
    if(v.lemma.empty()||v.lemma=="be")return word;
    // These constructions take an uninflected verb after the auxiliary.
    const bool base=inverted||oneOf(p,"did didn't don't doesn't can can't could couldn't should shouldn't would wouldn't will won't must shall might");
    if(base&&oneOf(v.tag,"VBD VBZ VBN")&&v.regular()&&
       (!oneOf(part,"NN NNS JJ")||v.hits*2>v.total))return v.lemma;
    if(oneOf(p,"have has had haven't hasn't hadn't i've you've we've they've")&&v.tag=="VBD"&&v.regular()){
        auto past=verbForm(d,"VBN",v.lemma);
        if(!past.empty())return past;
    }
    if((oneOf(p,"am is are was were")&&pronoun(pp))||oneOf(p,"i'm you're we're they're he's she's")){
        if(word==v.lemma&&oneOf(word,"go do come eat play study look wait try sleep swim learn write drive run cook walk watch read sit work speak live talk drink")){
            if(word=="work"&&next=="to")return word;
            return verbForm(d,"VBG",word);
        }
    }
    if(!subject||inverted||(!v.regular()&&!oneOf(word,"like likes love loves need needs want wants study studies play plays")))return word;
    if(word=="like"&&oneOf(next,"really totally just literally"))return word;
    if(singular&&word==v.lemma&&oneOf(v.tag,"VB VBP")&&
       !oneOf(word,"read put cut let set hit hurt cost shut left"))return verbForm(d,"VBZ",word);
    if(!singular&&v.tag=="VBZ")return v.lemma;
    return word;
}
string nextWord(wstring_view s,size_t from){
    while(from<s.size()&&s[from]==L' ')++from;
    size_t end=from;
    while(end<s.size()&&(letter(s[end])||s[end]==L'\''))++end;
    return narrow(s.substr(from,end-from));
}
string title(string w){
    if(!w.empty()&&lower(w[0]))w[0]-=32;
    return w;
}
bool initialComma(const Dictionary& d,const Sentence& s,const string& word){
    if(s.english==1){
        if(oneOf(s.previous,"hi hello hey")&&(pronoun(word)||questionWord(word)||auxiliary(word)||oneOf(word,"thanks thank please")))return true;
        if(oneOf(s.previous,"yes no yep yeah honestly actually unfortunately however well")&&
           (pronoun(word)||word=="please"||word=="thanks"||word=="thank"||auxiliary(word)||word=="let's"||word=="i'm"||word=="i've"||word=="i'll"))return true;
        if(!d.proof("c:"+s.previous).empty()&&oneOf(s.previous,"however unfortunately finally overall anyway")&&
           (pronoun(word)||oneOf(word,"there this that these the my our his her its it's")))return true;
    }
    return (s.english==2&&s.first=="for"&&s.previous=="example")||
           (s.english==3&&s.first=="by"&&s.penultimate=="the"&&s.previous=="way");
}
void consumeEnglish(const Dictionary& d,Sentence& s,const string& word,const string& next){
    if(s.clause){
        s.first=word;
        s.startsWithGreeting=oneOf(word,"hi hello hey");
        if(oneOf(word,"anyone anybody")&&oneOf(next,"have know want need else free able"))s.question=true;
        if((questionWord(word)&&(auxiliary(next)||oneOf(next,"about if many much long far old often soon time kind day color")||
            (word=="who"&&d.proof("t:"+next)=="VBZ")))||
           (auxiliary(word)&&(pronoun(next)||oneOf(next,"this that these those there someone anyone anybody everybody everything"))))
            s.question=true;
        s.clause=false;
    }
    if(pronoun(word)||oneOf(word,"he's she's it's i'm you're we're they're i've you've we've they've i'll you'll we'll they'll i'd he'd she'd you'd we'd they'd this that there"))s.subject=true;
    auto tag=d.proof("t:"+word);
    if(s.english<=3&&oneOf(tag,"NN NNPS NNP NNS")&&
       (s.english==0||oneOf(s.previous,"my the this that our his her their your")))s.subject=true;
    if(oneOf(tag,"VBZ VBP VBD MD")||auxiliary(word)||
       oneOf(word,"i'm you're we're they're it's he's she's i'll we'll i'd can't don't doesn't didn't won't i've you've we've they've")||
       (s.subject&&(oneOf(tag,"VB VBG VBN")||oneOf(word,"like love need want study work play"))))s.finite=true;
    ++s.english;s.penultimate=s.previous;s.previous=word;s.initial=false;
}
bool chineseQuestion(wstring_view s){
    if(endsAny(s,{L"吗",L"嘛",L"呢",L"么样",L"几点",L"行不行",L"好不好",L"对不对",L"是不是",L"去哪儿",L"去哪",L"在哪",L"在哪里",L"怎么办",L"多少钱",L"叫什么",L"什么意思",L"为什么"}))return true;
    for(auto start:{L"你能不能",L"请问",L"你要不要",L"可不可以",L"你有没有",L"为什么",L"怎么才能",L"如何才能",L"你什么时候",L"你觉得怎么样",L"你喜欢什么",L"你想吃什么",L"你知道吗"})
        if(s.find(start)==0)return true;
    return false;
}
wstring chineseEdits(wstring s){
    // Restrict particles to clear verb + degree and manner constructions.
    for(size_t i=1;i+1<s.size();i++){
        if(s[i]!=L'的'&&s[i]!=L'地'&&s[i]!=L'得')continue;
        auto prior=wstring_view(s).substr(0,i),after=wstring_view(s).substr(i+1);
        if(endsAny(prior,{L"跑",L"走",L"跳",L"笑",L"唱",L"说",L"写",L"打",L"睡",L"玩",L"过",L"考",L"学",L"做"})&&
           (after.find(L"很快")==0||after.find(L"很好")==0||after.find(L"很慢")==0||
            after.find(L"不错")==0||after.find(L"真好")==0||after.find(L"特别好")==0||
            after.find(L"非常快")==0||after.find(L"很开心")==0))s[i]=L'得';
        else if(endsAny(prior,{L"慢慢",L"认真",L"高兴",L"开心",L"轻轻",L"仔细",L"大声",L"悄悄"})&&
            contains(wstring_view(L"说笑走跑唱学看写做问听读跳想回答"),s[i+1]))s[i]=L'地';
    }
    for(auto pair:{std::pair{L"虽然",L"但是"},std::pair{L"因为",L"所以"},std::pair{L"如果",L"那么"}}){
        auto insert=s.find(pair.second,4);
        if(s.find(pair.first)==0&&insert!=s.npos&&insert+2<s.size())s.insert(insert,1,L'，');
    }
    if(s.find(L"你好我叫")==0||s.find(L"你好我是")==0||s.find(L"你好请问")==0)s.insert(2,1,L'，');
    return s;
}
bool mark(wchar_t c){return contains(wstring_view(L".,!?:;。，！？：；"),c);}
bool stop(wchar_t c){return contains(wstring_view(L".!?。！？"),c);}
bool chineseStyle(const Sentence& s,bool last){
    // A single English noun in a Chinese clause (or vice versa) should
    // not switch its punctuation. Use the full clause to break the tie.
    if(!s.chinese&&!s.english)return last;
    if(!s.english)return true;
    if(s.chinese==2*s.english)return last;
    return s.chinese>2*s.english;
}
wchar_t punctuation(wchar_t ch,bool chinese,bool ask){
    if(ch==L'.'&&ask)ch=L'?';
    if(!chinese)return ch;
    switch(ch){
        case L'.':return L'。';case L',':return L'，';case L'!':return L'！';
        case L'?':return L'？';case L':':return L'：';case L';':return L'；';default:return ch;
    }
}
}

Polished polish(const Dictionary& dict,const Sentence& before,wstring_view raw,End action,bool keepSpace){
    Polished result{{},before};
    auto &out=result.text;
    auto &s=result.after;
    bool gap=false;
    bool chineseLast=han(s.edge);
    auto separate=[&](bool zh){
        bool asciiMark=contains(wstring_view(L",.!?:;"),s.edge);
        if(keepSpace&&gap&&s.edge!=L' ')out+=L' ';
        else if((gap||asciiMark)&&!contains(wstring_view(L"。，！？：；"),s.edge)&&
            !(zh&&chineseLast)&&s.edge!=L' '&&!out.empty())out+=L' ';
        else if(out.empty()&&(gap||asciiMark)&&s.edge!=L' '&&!contains(wstring_view(L"。，！？：；"),s.edge))
            out+=L' ';
        gap=false;
    };
    for(size_t i=0;i<raw.size();){
        wchar_t c=raw[i];
        if(c==L' '){gap=true;++i;continue;}
        // Keep model numbers and other identifiers together. The "i" in
        // t2i must never become a first-person subject of the next verb.
        if(number(c)||letter(c)){
            size_t j=i;
            bool alpha=false,digits=false;
            while(j<raw.size()&&(letter(raw[j])||number(raw[j]))){
                alpha|=letter(raw[j]);digits|=number(raw[j]);++j;
            }
            if(alpha&&digits){
                separate(false);out+=raw.substr(i,j-i);s.edge=out.back();
                s.initial=false;s.clause=false;s.previous.clear();s.penultimate.clear();
                i=j;chineseLast=false;continue;
            }
        }
        if(han(c)){
            size_t j=i+1;
            while(j<raw.size()&&han(raw[j]))++j;
            auto text=chineseEdits(wstring(raw.substr(i,j-i)));
            separate(true);
            out+=text;
            s.chinese+=(unsigned)text.size();
            s.initial=false;s.clause=false;s.previous.clear();s.penultimate.clear();
            s.question=chineseQuestion(text);s.edge=out.back();chineseLast=true;
            i=j;continue;
        }
        if(letter(c)){
            size_t j=i+1;
            while(j<raw.size()&&(letter(raw[j])||(raw[j]==L'\''&&j+1<raw.size()&&letter(raw[j+1]))))++j;
            string original=narrow(raw.substr(i,j-i));
            string word=fold(original);
            auto next=nextWord(raw,j);
            bool nextCapital=!next.empty()&&upper(next[0]);
            next=fold(next);
            bool capitalized=upper(original.front());
            bool ordinary=std::none_of(original.begin()+1,original.end(),upper);
            bool independent=s.subject&&s.finite&&s.english>=3&&oneOf(word,"but yet so")&&
                             (pronoun(next)||oneOf(next,"they're i'm it's he's she's we're i'll you'll"))&&
                             !oneOf(s.previous,"anything nothing everyone everything nobody");
            if((independent||initialComma(dict,s,word))&&!mark(s.edge)){
                out+=L',';s.edge=L',';s.clause=true;s.previous.clear();s.penultimate.clear();
            }
            if(ordinary&&(!capitalized||s.initial||word=="i")){
                auto fixed=grammar(dict,s,word,next,nextCapital);
                if(!fixed.empty()&&fixed!=word){
                    word=std::move(fixed);original=capitalized?title(word):word;
                }
            }
            bool pronounI=oneOf(word,"i i'm i'd i've i'll");
            bool proper=oneOf(word,"english chinese mandarin pinyin french german spanish japanese china america canada monday tuesday wednesday thursday friday saturday sunday");
            bool hasContinuation=j<raw.size()||action!=End::Keep||s.edge!=0;
            bool common=dict.rank(word)>0||!dict.proof("w:"+word).empty()||word.find('\'')!=string::npos;
            for(size_t k=2;k<word.size();k++)if(word[k]==word[k-1]&&word[k]==word[k-2])common=false;
            // A single letter before a closing bracket can be a list
            // label, including (a) after a previously committed opener.
            bool label=original.size()==1&&j<raw.size()&&(raw[j]==L')'||raw[j]==L']');
            if(!label&&ordinary&&(pronounI||proper||(s.initial&&hasContinuation&&common&&
               !oneOf(word,"lol lmao btw omg tbh pls plz idk ikr haha hahaha www http https pm"))))original=title(original);
            separate(false);out+=widen(original);
            consumeEnglish(dict,s,word,next);
            chineseLast=false;s.edge=out.back();i=j;continue;
        }
        if(mark(c)){
            bool face=(c==L':'||c==L';')&&(i+1==raw.size()||
                contains(wstring_view(L"-()DPp/"),raw[i+1]));
            if(face&&gap){
                out+=L' ';out+=c;s.edge=c;gap=false;++i;continue;
            }
            bool decimal=i&&i+1<raw.size()&&number(raw[i-1])&&number(raw[i+1])&&
                         (c==L','||c==L'.'||c==L':');
            if(decimal){out+=c;++i;gap=false;s.edge=0;continue;}
            bool mixed=(c==L','||c==L';')&&!nextWord(raw,i+1).empty();
            bool continuing=i+1<raw.size()&&contains(wstring_view(L".?!"),raw[i+1]);
            bool dots=c==L'.'&&((i&&raw[i-1]==L'.')||(i+1<raw.size()&&raw[i+1]==L'.'));
            auto converted=punctuation(c,chineseStyle(s,chineseLast)&&!mixed&&!dots,s.question&&!continuing);
            if((c==L','||c==L';'||c==L':')&&s.edge==converted){gap=false;++i;continue;}
            if((c==L'!'||c==L'?')&&!out.empty()&&!ends(out,L"..")&&(out.back()==L'.'||out.back()==L'。'))out.pop_back();
            out+=converted;gap=false;
            if(stop(converted))s=Sentence{};
            else{
                s.clause=true;s.previous.clear();s.penultimate.clear();s.question=false;
            }
            s.edge=converted;++i;continue;
        }
        // Preserve identifiers, symbols, digits and all Unicode outside the
        // two scripts. No locale-dependent case or punctuation conversion.
        if(gap||!contains(wstring_view(L")]}>'\""),c))separate(false);
        out+=c;s.edge=c;
        if(number(c))s.initial=false;
        if(c!=L'\''&&c!=L'"')chineseLast=false;
        ++i;
    }
    if(action!=End::Keep){
        bool complete=s.question||(s.english>=3&&s.subject&&s.finite)||
                      (s.chinese>=5)||(s.chinese>=3&&out.find_first_of(L"我你他她它")!=out.npos);
        bool incomplete=oneOf(s.previous,"the a an but and or if when how because of to for very my our their your");
        if(complete&&!incomplete&&!mark(s.edge)&&
           (han(s.edge)||letter(s.edge)||number(s.edge))&&!out.empty()){
            const auto mark=punctuation(L'.',chineseStyle(s,chineseLast),s.question);
            out+=mark;s=Sentence{};s.edge=mark;
        }
        if(action==End::DoubleSpace&&!out.empty()&&!contains(wstring_view(L"。？！"),out.back())){
            out+=L' ';s.edge=L' ';
        }
    }else if(gap&&(keepSpace||!contains(wstring_view(L"。，！？：；"),s.edge))){
        out+=L' ';s.edge=L' ';
    }
    return result;
}
}
