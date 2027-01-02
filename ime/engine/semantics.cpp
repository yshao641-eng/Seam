#include "semantics.hpp"
namespace seam {
uint64_t Meanings::key(wstring_view word){
    if(word.size()<2||word.size()>4)return 0;
    uint64_t k=0;
    for(auto c:word){
        if(!han(c))return 0;
        k=(k<<16)|(uint16_t)c;
    }
    return k;
}
uint32_t Meanings::find(wstring_view word)const{
    const auto k=key(word);
    if(!k)return Missing;
    const auto end=ids+pack::conceptCount;
    auto it=std::lower_bound(ids,end,k);
    return it==end||*it!=k?Missing:(uint32_t)(it-ids);
}
unsigned Meanings::tag(wstring_view word)const{
    auto id=find(word);
    return id==Missing?0:tags[id];
}
static double dot(const int8_t *x,const int8_t *y){
    int total=0;
    for(uint32_t i=0;i<pack::dimensions;i++)total+=(int)x[i]*y[i];
    return total/(320.*320.);
}
double Meanings::similarity(uint32_t a,uint32_t b)const{
    if(a==Missing||b==Missing)return 0;
    if(a==b)return 1;
    return dot(vectors+a*pack::dimensions,vectors+b*pack::dimensions);
}
namespace {
bool separator(wchar_t c){return contains(wstring_view(L"。？！.?!;；\r\n\t"),c);}
bool isLatin(wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z');}
// Keep only a pronoun hint. An explicit prior mention can carry across a
// sentence. Do not guess gender from names, professions or interests.
wchar_t reference(wstring_view s){
    size_t i=s.size();
    unsigned lines=0,clauses=0;
    wchar_t fallback=0;
    while(i&&s.size()-i<96){
        auto c=s[i-1];
        if(c==L'\r'||c==L'\n'){
            if(++lines>2||fallback)break;
            while(i&&(s[i-1]==L'\r'||s[i-1]==L'\n'))i--;
            continue;
        }
        if(separator(c)&&(++clauses>2||fallback))break;
        if(isLatin(c)){
            size_t stop=i;
            while(i&&isLatin(s[i-1]))--i;
            if(stop-i>20)continue;
            auto token=fold(narrow(s.substr(i,stop-i)));
            if(oneOf(token,"she her hers herself sister mother wife daughter"))return L'她';
            if(oneOf(token,"he him his himself brother father husband son"))return L'他';
            if(oneOf(token,"it its itself"))return L'它';
            if(oneOf(token,"hotel phone computer product movie film app device dog cat book restaurant laptop"))fallback=L'它';
            continue;
        }
        if(han(c)){
            auto left=s.substr(0,i);
            if(contains(wstring_view(L"他她它"),c)&&
               (i<2||!contains(wstring_view(L"其吉维无"),s[i-2])))return c;
            if(endsAny(left,{L"姐姐",L"妹妹",L"女儿",L"妈妈",L"母亲",L"妻子",L"奶奶",L"女友",L"女生",L"女士",L"外婆"}))return L'她';
            if(endsAny(left,{L"哥哥",L"弟弟",L"儿子",L"爸爸",L"父亲",L"丈夫",L"爷爷",L"男友",L"男生",L"先生",L"外公"}))return L'他';
            if(endsAny(left,{L"猫",L"狗",L"小鸟",L"宠物",L"电脑",L"手机",L"这本书",L"那本书",L"电影",
                             L"电视剧",L"酒店",L"饭店",L"博物馆",L"软件",L"机器",L"相机",L"餐厅",L"公园",L"餐馆",
                             L"设备",L"产品",L"影片",L"景区",L"景点",L"宾馆",L"公司",L"品牌",L"航空公司",L"游戏"}))fallback=L'它';
        }
        --i;
    }
    return fallback;
}
bool omit(wstring_view word){
    // Frequent function words do not define a document's subject.
    for(auto w:{L"一个",L"一种",L"这个",L"那个",L"我们",L"他们",L"你们",L"这样",L"这些",
        L"可以",L"应该",L"如果",L"什么",L"还是",L"因为",L"所以",L"就是",L"今天",L"明天",
        L"已经",L"关于",L"这里",L"那里",L"不是",L"现在",L"大家",L"很多",L"有些",L"时候",
        L"没有",L"正在",L"觉得",L"其实",L"真的",L"如何",L"那么",L"但是",L"知道",L"其中",
        L"后来",L"以上",L"一个人",L"情况",L"最后",L"一起",L"有个",L"最近",L"还有",L"刚才"})
        if(word==w)return true;
    return false;
}
}
std::shared_ptr<const Nearby> Nearby::collect(const Dictionary& d,wstring_view before,bool fromField){
    if(before.empty())return {};
    if(before.size()>MaxUnits)before.remove_prefix(before.size()-MaxUnits);
    const auto object=before.find_last_of(L"\0\ufffc",wstring_view::npos,2);
    if(object!=wstring_view::npos)before.remove_prefix(object+1);
    // Apply the same bound to the short neural and pronoun cues as to
    // the topic index. A run of CR/LF units counts as one paragraph break.
    if(fromField){
        int lines=0;
        for(size_t i=before.size();i;){
            if(before[i-1]!=L'\r'&&before[i-1]!=L'\n'){--i;continue;}
            if(++lines>MaxParagraphs){before.remove_prefix(i);break;}
            while(i&&(before[i-1]==L'\r'||before[i-1]==L'\n'))--i;
        }
    }
    if(before.empty())return {};
    auto out=std::make_shared<Nearby>();
    auto last=before.find_last_not_of(L" \t");
    if(last!=wstring_view::npos)out->newSentence=contains(wstring_view(L".!?。！？\r\n"),before[last]);
    auto wordEnd=before.find_last_not_of(L" \t,.!?;:，。！？；：、");
    out->afterHan=wordEnd!=wstring_view::npos&&han(before[wordEnd]);
    Meanings meanings(d);
    if(fromField)out->referent=reference(before);
    // Give the neural ranker a second, short view across the latest
    // clause break. Keep Chinese text and punctuation only, without
    // carrying addresses, typed numbers or arbitrary Latin strings.
    const auto boundary=before.find_last_of(L"。？！.?!;；\r\n，,：:、");
    if(fromField&&boundary!=wstring_view::npos&&before.size()-boundary<=18){
        const auto first=boundary>=22?boundary-22:0;
        bool content=false;
        for(size_t i=boundary+1;i>first&&out->priorClause.size()<18;){
            wchar_t c=before[--i];
            if(han(c))content=true;
            else if(c==L'\n'||c==L'\r'){
                if(content)break;
                continue;
            }else if(c==L',')c=L'，';
            else if(c==L'.')c=L'。';
            // Do not splice Chinese fragments across an omitted name,
            // number or address. For instance "我的名字是 Morgan，" must
            // not become the misleading LM prefix "我的名字是，".
            else if(isLatin(c)||(c>=L'0'&&c<=L'9')||c==L'@'||c==L'/')break;
            else if(!contains(wstring_view(L"。？！!?；，：、"),c))continue;
            out->priorClause.push_back(c);
        }
        if(!content)out->priorClause.clear();
        else{
            std::reverse(out->priorClause.begin(),out->priorClause.end());
            if(han(out->priorClause.back()))out->priorClause+=L'。';
        }
    }
    // Parse backwards so that the most recent clause wins when a paragraph
    // changes topic. Treat a run of CR/LF characters as one paragraph break.
    size_t end=before.size();int paragraphs=0,sentences=0;
    bool local=true,previous=true;
    int lastSection=-1;
    auto add=[&](wstring_view word,size_t distance){
        if(omit(word))return;
        auto id=meanings.find(word);
        if(id==Meanings::Missing)return;
        for(const auto &term:out->terms)if(term.id==id)return;
        float decay=1.f/(1.f+.17f*std::min(1,paragraphs)+.68f*std::max(0,paragraphs-1)
                         +.085f*std::min(sentences,9)+.0005f*distance);
        // A paragraph may end in both punctuation and CRLF. Count from
        // the last recognized term so an empty next line does not hide it.
        if(lastSection<0)lastSection=paragraphs+sentences;
        out->terms.push_back({id,decay,lastSection==paragraphs+sentences});
    };
    while(end&&out->terms.size()<160&&paragraphs<=MaxParagraphs){
        const size_t pos=end-1,distance=before.size()-end;
        auto c=before[pos];
        if(c==L'\r'||c==L'\n'){
            while(end&&(before[end-1]==L'\r'||before[end-1]==L'\n'))--end;
            paragraphs++;local=false;previous=false;continue;
        }
        if(separator(c)){
            sentences++;local=false;previous=false;end--;continue;
        }
        if(han(c)){
            if(local&&out->immediate.size()<32)out->immediate.push_back(c);
            previous=false;
            for(int n=2;n<=4&&end>=(size_t)n;n++){
                auto word=before.substr(end-n,n);
                if(!han(word.front()))break;
                add(word,distance);
            }
            --end;continue;
        }
        if(isLatin(c)){
            auto stop=end;
            while(end&&isLatin(before[end-1]))--end;
            if(stop-end>24){previous=false;continue;}
            auto word=fold(narrow(before.substr(end,stop-end)));
            if(previous)out->previous=word;
            previous=false;
            auto phrase=d.topics(word);
            if(phrase.empty())phrase=d.gloss(word);
            auto translated=utf8(phrase);
            if(!translated.empty()){
                add(translated,distance);
                if(local&&out->immediate.size()+translated.size()<=32&&d.topics(word).empty())
                    out->immediate.append(translated.rbegin(),translated.rend());
            }
            continue;
        }
        if(c!=L' '&&c!=L'　')previous=false;
        if(c==L','||c==L'，'||c==L':'||c==L'：')local=false;
        --end;
    }
    // A closing bracket can carry sentence position even with no topic
    // terms. Keep that flag so "(a) apples " doesn't become "(a) Apples ".
    bool afterBracket=last!=wstring_view::npos&&(before[last]==L')'||before[last]==L']');
    if(!afterBracket&&out->terms.empty()&&out->immediate.empty()&&out->previous.empty()&&
       out->priorClause.empty()&&!out->referent)return {};
    std::reverse(out->immediate.begin(),out->immediate.end());
    return out;
}
std::shared_ptr<const Nearby> Nearby::withPhrase(const Dictionary& d,const std::shared_ptr<const Nearby>& earlier,
                                                 wstring_view phrase){
    if(phrase.empty())return earlier;
    auto local=collect(d,phrase);
    if(!local)return earlier;
    if(!earlier)return local;
    // Nothing in the active span can have reached the host's text snapshot
    // yet. Give the newest words priority, then use the remaining vocabulary
    // budget for older subjects. Never append or save raw paragraphs.
    auto merged=std::make_shared<Nearby>(*local);
    if(!merged->referent)merged->referent=earlier->referent;
    if(merged->priorClause.empty()&&phrase.size()<18&&
       phrase.find_first_of(L".!?。！？,，;；:：")==wstring_view::npos){
        auto n=std::min(earlier->priorClause.size(),18-phrase.size());
        merged->priorClause=earlier->priorClause.substr(earlier->priorClause.size()-n);
    }
    for(auto term:earlier->terms){
        if(merged->terms.size()>=160)break;
        term.recent=false;
        term.weight*=.78f;
        merged->terms.push_back(term);
    }
    return merged;
}

static const pack::Sense *senseOf(uint32_t id){
    auto p=std::lower_bound(std::begin(pack::senses),std::end(pack::senses),id,
             [](const pack::Sense& s,uint32_t key){return s.candidate<key;});
    return p!=std::end(pack::senses)&&p->candidate==id?p:nullptr;
}
bool Meanings::defined(wstring_view candidate)const{
    return senseOf(find(candidate))!=nullptr;
}
double Meanings::evidence(wstring_view word,const Nearby& nearby,double *recent)const{
    const auto id=find(word);
    if(id==Missing)return 0;
    const auto p=senseOf(id);
    double top=0,second=0,third=0,fresh=0,next=0;
    for(auto &term:nearby.terms){
        // The word itself can be rare, or have a misleading vector in
        // isolation. Compare the text with the sense centroid as well.
        double strength=std::max(0.,(similarity(id,term.id)-.25)*1.45);
        if(p){
            auto related=dot(prototypes+(p-pack::senses)*pack::dimensions,
                             vectors+term.id*pack::dimensions);
            strength=std::max(strength,(related-.245)*1.7);
            if(std::binary_search(pack::anchors+p->begin,pack::anchors+p->weak,term.id))
                strength=std::max(strength,.93);
            else if(std::binary_search(pack::anchors+p->weak,pack::anchors+p->end,term.id))
                strength=std::max(strength,.59);
        }
        strength*=term.weight;
        if(recent&&term.recent){
            if(strength>fresh){next=fresh;fresh=strength;}
            else if(strength>next)next=strength;
        }
        if(strength>top){third=second;second=top;top=strength;}
        else if(strength>second){third=second;second=strength;}
        else if(strength>third)third=strength;
    }
    if(recent)*recent=(fresh+.60*next)*12.;
    return std::min(20.,(top+.60*second+.35*third)*12.);
}

// Test a noun + verb + object parse against a sequence of unrelated nouns.
// The object can contain a size adjective. This is evaluated on complete
// readings, so an early word boundary cannot determine the whole sentence.
double Meanings::sentence(wstring_view phrase,wstring_view left)const{
    if(phrase.size()<4||phrase.size()>22)return 0;
    wstring full;
    if(!left.empty()){
        full=left.substr(left.size()>4?left.size()-4:0);
        full+=phrase;
    }
    const auto s=full.empty()?phrase:wstring_view(full);
    if(s.size()<6)return 0;
    double best=0;
    size_t stop=s.size();
    while(stop&&contains(wstring_view(L"呀吧呢哦啊啦"),s[stop-1]))--stop;
    for(size_t obj=2;obj<=4&&stop>=obj+4;obj++){
        size_t start=stop-obj;
        auto object=s.substr(start,obj);
        bool modified=obj>2&&contains(wstring_view(L"小大旧新老高低长短"),object.front());
        auto noun=modified?object.substr(1):object;
        if(omit(noun)||!(tag(noun)&1))continue;
        if(start&&s[start-1]==L'了')--start;
        if(start<4||s.size()-start>phrase.size())continue;
        for(size_t width=2;width<=3&&start>=width+2;width++){
            auto verb=s.substr(start-width,width);
            if((tag(verb)&3)!=2)continue;
            for(size_t length=2;length<=4&&start>=width+length;length++){
                auto subject=s.substr(start-width-length,length);
                if(omit(subject)||!(tag(subject)&1))continue;
                auto relation=similarity(find(noun),find(subject));
                double support=2.1+(modified?2.3:0.)+std::clamp((relation-.045)*15.,0.,3.1);
                if(start==width+length)support+=.65;
                best=std::max(best,support);
            }
        }
    }
    return best;
}
}
