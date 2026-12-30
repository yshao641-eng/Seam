#include "predict.hpp"
#include <limits>
namespace duet {
namespace {
constexpr double Inf=std::numeric_limits<double>::infinity();
inline void order(Beam &v){
    std::stable_sort(v.begin(),v.end(),[](const auto& a,const auto& b){return a.score>b.score;});
}
struct Repair {string key;double penalty=0,rank=0;};
inline void prioritize(vector<Repair> &v,size_t cap) {
    std::stable_sort(v.begin(),v.end(),[](const auto& a,const auto& b){return a.rank<b.rank;});
    if(v.size()>cap)v.resize(cap);
}
}
Predictor::Predictor(const Dictionary& t):table(t),lm(t.data),meanings(t) {
    struct Coord {char key;double x,y;};
    vector<Coord> coordinates;
    string rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    double start[]={0,.25,.75};
    for(int y=0;y<3;y++) for(size_t x=0;x<rows[y].size();x++)coordinates.push_back({rows[y][x],x+start[y],(double)y});
    for(auto a:coordinates)for(auto b:coordinates){
        if (a.key!=b.key && std::hypot(a.x-b.x,a.y-b.y)<1.28)neighbors[a.key-'a']+=b.key;
    }
    for(auto pair:{"b p","t d","g k","n l","f h","zh z","sh s","ch c"}){
        auto p=split(pair);
        sounds.emplace(p[0],p[1]);sounds.emplace(p[1],p[0]);
    }
    for(uint32_t i=0;i<table.syllables.count;i++){
        const string syl=table.syllables.at(i);
        syllables.insert(syl);
        for(size_t j=0;j<syl.size();j++){
            if(j) prefixes.emplace(syl.substr(0,j));
            auto &list=missing[syl.substr(0,j)+syl.substr(j+1)];
            if(list.empty()||list.back()!=syl) list.push_back(syl);
        }
    }
}
void Predictor::clear() {
    lm.clear();entries.clear();
}
const vector<Word>& Predictor::lookup(const string &key) {
    static const vector<Word> empty;
    if(key.empty())return empty;
    auto it=entries.find(key);
    if(it!=entries.end())return it->second;
    const auto heads=reinterpret_cast<const uint32_t*>(table.data+pack::heads);
    const auto data=reinterpret_cast<const uint16_t*>(table.data+pack::records);
    const auto pairs=table.data+pack::pairs;
    constexpr uint32_t mask=pack::headsSize/4-1;
    uint32_t h=0;
    for(unsigned char c:key)h=h*31+c;
    uint32_t index=(h^(h>>16))&mask;
    uint32_t p;
    while((p=heads[index])!=0){
        size_t start=0;
        bool equal=true;
        int n=data[p]&15;
        for(int j=1;j<=n;j++){
            const char *sound=(const char*)pairs+10*data[p+j]+2;
            const size_t size=std::strlen(sound);
            if(size>key.size()-start||std::memcmp(key.data()+start,sound,size)){
                equal=false;break;
            }
            start+=size;
        }
        if(equal&&start==key.size())break;
        index=(index+1)&mask;
    }
    auto extra=table.informal(key);
    if(!p&&extra.empty())return empty;
    auto &list=entries[key];
    if(p){
        uint16_t bits;
        do{
            bits=data[p++];
            int code=(bits>>4)&2047, n=bits&15;
            Word w;
            for(int i=0;i<n;i++){
                uint16_t c;
                std::memcpy(&c,pairs+10*data[p++],2);w.text.push_back((wchar_t)c);
            }
            w.priority=code<2000?0:code>=2008?3:2;
            w.frequency=w.priority?9.9:((code&1023)-1)*.02166084939249829;
            w.noun=!w.priority&&(code&1024);
            list.push_back(std::move(w));
        }while(!(bits&32768));
    }
    if(!extra.empty()){
        for(const auto& item:split(extra)) {
            if(item.size()<2)continue;
            int level=item[0]-'0';
            wstring word=utf8(string_view(item).substr(1));
            auto found=std::find_if(list.begin(),list.end(),[&](const Word &w){return w.text==word;});
            if(found!=list.end()){
                found->chat=level;
                // A verbatim conversational spelling must stay in the beam
                // even when it is rare in the general-purpose dictionary.
                if(level==3)found->frequency=std::max(found->frequency,9.1);
            }
            else list.push_back({word,level==3?9.1:level==2?7.3:5.3,0,level,false});
        }
        std::stable_sort(list.begin(),list.end(),[](const Word &a,const Word &b){
            if((a.priority>0)!=(b.priority>0))return a.priority>b.priority;
            return a.frequency>b.frequency;
        });
    }
    return list;
}
vector<Byte> Predictor::reachable(const string& key)const{
    vector<Byte> dp(key.size()+1);dp[0]=1;
    for(size_t i=0;i<key.size();i++)if(dp[i]){
        for(size_t j=i+1;j<=key.size()&&j<=i+6;j++){
            auto s=key.substr(i,j-i);
            if(syllable(s))dp[j]=1;
            if(!prefixes.count(s))break;
        }
    }
    return dp;
}
bool Predictor::pronounceable(const string& key)const{return !key.empty()&&reachable(key).back()!=0;}
bool Predictor::needsObject(const string& key,wstring_view left){
    // A noun followed by a reading that can be a verb or a noun is
    // ambiguous until the object arrives. Wait one boundary so that
    // sentence() can compare the complete parses, even across spaces.
    if(key.size()<4||key.size()>12||left.size()<2)return false;
    bool subject=false;
    for(size_t n=2;n<=4&&n<=left.size();n++)
        if(meanings.tag(left.substr(left.size()-n))&1){subject=true;break;}
    if(!subject)return false;
    bool verb=false,noun=false;
    for(const auto& w:lookup(key)){
        if(w.frequency<4.2||w.text.size()<2)continue;
        auto pos=meanings.tag(w.text);
        verb|=(pos&3)==2;
        noun|=(pos&1)||w.noun;
    }
    return verb&&noun;
}
bool Predictor::neighborEdit(const string& a,const string& b)const {
    if(a.size()!=b.size())return false;
    int distance=0;
    for(size_t i=0;i<a.size();i++)if(a[i]!=b[i]){
        if(++distance>1||!lower(a[i])||!contains(neighbors[a[i]-'a'],b[i]))return false;
    }
    return distance==1;
}
Repairs Predictor::variants(const string& key,bool exact,bool weak,bool fuzzy)const {
    Repairs found;
    auto add=[&](const string& s,double penalty){
        if(s==key||!pronounceable(s))return;
        for(auto &e:found)if(e.first==s){e.second=std::min(e.second,penalty);return;}
        found.emplace_back(s,penalty);
    };
    for(size_t i=0;i<key.size();i++){
        if(lm.stale())return {};
        const auto left=key.substr(0,i),right=key.substr(i+1);
        if(!lower(key[i]))continue;
        for(char c:neighbors[key[i]-'a'])add(left+c+right,5.1);
        const bool repeat=!right.empty()&&right[0]==key[i];
        if(!right.empty()&&!repeat)add(left+right[0]+key[i]+right.substr(1),4.8);
        if(!exact||weak||repeat)add(left+right,repeat?4.9:7.5);
    }
    // Dropping the h in sh/ch/zh can still produce a perfectly legal
    // syllable. Let the language model compare the two endings. Retain the
    // literal reading unless the repaired phrase is substantially stronger.
    if(fuzzy&&exact){
        auto valid=reachable(key);
        for(size_t i=key.size()>8?key.size()-8:0;i+1<key.size();i++)
            if(valid[i]&&contains(string_view("scz"),key[i])&&key[i+1]!='h')
                add(key.substr(0,i+1)+"h"+key.substr(i+1),4.0);
    }
    if(!exact||weak){
        auto valid=reachable(key);
        for(size_t i=0;i<key.size();i++)if(valid[i]){
            const auto left=key.substr(0,i);
            if(fuzzy){
                auto sound=sounds.find(key.substr(i,2));
                if(sound==sounds.end())sound=sounds.find(key.substr(i,1));
                if(sound!=sounds.end())add(left+sound->second+key.substr(i+sound->first.size()),7.6);
            }
            for(size_t j=i+1;j<=key.size()&&j<=i+5;j++){
                auto possible=missing.find(key.substr(i,j-i));
                if(possible==missing.end())continue;
                for(const auto &sy:possible->second)add(left+sy+key.substr(j),5.2);
            }
        }
    }
    return found;
}
Repairs Predictor::repairSyllable(const string &key)const {
    Repairs out;
    for(auto& r:variants(key,false,true))
        if(r.first.size()>=2&&syllable(r.first))out.push_back(std::move(r));
    return out;
}
Repairs Predictor::paired(const string &key) {
    auto half=[&](const string &part){
        vector<Repair> list;
        if(pronounceable(part))return list;
        for(const auto &r:variants(part,false,true)){
            auto h=paths(r.first,1);
            if(!h.empty())list.push_back({r.first,r.second,h[0].cost+r.second*1.4-h[0].text.size()*3});
        }
        prioritize(list,4);
        return list;
    };
    int n=(int)key.size(),center=n/2;
    auto partial=reachable(key);
    int last=n;while(last>0&&!partial[last])last--;
    vector<int> cuts;
    for(int d:{0,1,-1,2,-2,3,-3,4,-4})cuts.push_back(center+d);
    for(int i:{last,last+1,last+2,last+3,2,n-2})cuts.push_back(i);
    vector<Repair> combined;
    std::unordered_set<int> tried;
    for(int i:cuts){
        if (i<2||n-i<2||!tried.insert(i).second)continue;
        auto a=half(key.substr(0,i));
        if(a.empty())continue;
        auto b=half(key.substr(i));
        for(const auto &l:a)for(const auto &r:b)
            combined.push_back({l.key+r.key,l.penalty+r.penalty,l.rank+r.rank});
    }
    prioritize(combined,combined.size());
    Repairs result;
    std::unordered_set<string> seen;
    for(auto &x:combined)if(seen.insert(x.key).second)result.emplace_back(x.key,x.penalty);
    return result;
}

Beam Predictor::paths(const string &key,int limit) {
    int n=(int)key.size();
    vector<Beam> suffix(n+1);suffix[n].emplace_back();
    for(int i=n-1;i>=0;i--){
        if(lm.stale())return {};
        Beam pool;
        double best=Inf;
        const int margin=limit==1?0:11;
        for(int j=i+1;j<=n&&j<=i+32;j++){
            if(suffix[j].empty())continue;
            const auto& rows=lookup(key.substr(i,j-i));
            for(int k=0;k<(int)rows.size()&&k<std::min(9,limit);k++){
                const auto &r=rows[k];
                double cost=20-r.frequency-1.4*r.priority;
                if(cost+suffix[j][0].cost>best+margin)continue;
                for(const auto &tail:suffix[j]){
                    double total=cost+tail.cost;
                    if(total>best+margin)break;
                    best=std::min(best,total);
                    bool casual=r.chat>=2||(r.chat==1&&r.text.size()>=3&&rows.size()==1)||r.priority==2;
                    bool terminal=casual&&(tail.text.find_first_not_of(L"了呀啊吧呢嘛啦哦哈哇呗哎咯")==wstring::npos||
                        tail.text==L"了是吧"||tail.text==L"了对吧"||tail.text==L"是吧");
                    bool full=i==0&&j==n;
                    bool unique=r.chat>=2&&rows.size()==1&&r.text.size()>=3;
                    // Strong chat evidence is limited to an utterance ending.
                    // The same sound in a longer noun (e.g. 太平洋) stays eligible.
                    double chat=terminal&&r.chat==3?(r.text.size()>=3?9.7:6.9):
                        full&&unique?9.7:terminal&&unique?7.3:
                        terminal&&r.chat==1&&!r.priority?5.1:
                        terminal?(r.text.size()>=3?3.6:1.85):0;
                    bool ambiguous=r.chat==1&&!tail.text.empty()&&
                        std::any_of(rows.begin(),rows.end(),[](const auto &x){return !x.chat;});
                    Hypothesis item;
                    item.text=r.text+tail.text;item.cost=total;item.priority=r.priority+tail.priority;
                    item.chat=(chat?std::max(tail.chat,chat):tail.chat)-(ambiguous?1.1:0.);
                    item.nouns=(tail.nouns<<std::min<size_t>(r.text.size(),63))|uint64_t(r.noun);
                    pool.push_back(std::move(item));
                }
            }
        }
        std::stable_sort(pool.begin(),pool.end(),[](const auto& a,const auto& b){return a.cost<b.cost;});
        std::unordered_map<wstring,size_t> distinct;
        for(auto &p:pool) {
            if(p.cost>best+11)break;
            auto existing=distinct.find(p.text);
            if(existing!=distinct.end()){
                // The lowest-cost segmentation can split a phrase across
                // words. Preserve register evidence from the whole phrase.
                auto &first=suffix[i][existing->second];
                first.chat=std::max(first.chat,p.chat);
            }else if((int)suffix[i].size()<limit){
                distinct.emplace(p.text,suffix[i].size());
                suffix[i].push_back(std::move(p));
            }
            if(limit==1)break;
        }
    }
    return std::move(suffix[0]);
}
double Predictor::nounBias(const Hypothesis& h,const wstring& context)const{
    double bonus=0;
    const wstring prefix=context.size()>6?context.substr(context.size()-6):context;
    int i=0;
    for(auto bits=h.nouns;bits;bits>>=1,i++)if(bits&1){
        const auto left=prefix+h.text.substr(0,i);
        const auto n=left.size();
        if(n>=2&&contains(wstring_view(L"0123456789两一二三四五六七八九十几多少半每这那"),left[n-2])&&
           contains(wstring_view(L"杯瓶盒包台本件支只份盘碗首双条滴张块罐袋把根顶辆套束壶斤桶管支"),left[n-1])){
            // A classifier is evidence about the next word even when the
            // measure and object were typed without a separating space.
            bonus+=h.text.size()-i<=3?4.7:1.8;
        } else if(endsAny(left,{L"我的",L"你的",L"他的",L"她的",L"它的",L"们的",L"谁的",L"自己的"}))bonus+=2.05;
        else if(endsAny(left,{L"买",L"买了",L"购买",L"挑选",L"卖",L"找",L"借",L"用",L"拿",L"带",L"一部",L"一盒"}))bonus+=.75;
    }
    if(context.empty()&&h.text.size()>1&&h.text[0]==L'这'&&
       contains(wstring_view(L"不也又是还真可"),h.text[1]))bonus+=1.35;
    if(ends(h.text,L"到")&&h.text.find(L"有被")!=wstring::npos)bonus+=3.2;
    if(ends(h.text,L"的事")&&h.text.find(L"干自己")!=wstring::npos)bonus+=2.4;
    // Informal questions can end in 啥 without an explicit question mark.
    if(endsAny(h.text,{L"说啥",L"有啥",L"是啥",L"吃啥",L"干啥",L"叫啥",L"问啥",L"为啥"}))bonus+=2.8;
    if(h.text.find(L"哪个")!=wstring::npos&&endsAny(h.text,{L"呢",L"好",L"有",L"更好",L"合适",L"比较好"}))bonus+=1.75;
    // Volitional verbs followed by 卷 are common in conversation. 倦
    // is an adjective and remains a valid reading after degree adverbs.
    if(endsAny(h.text,{L"卷",L"卷了",L"卷了吧",L"卷了呀"})){
        auto at=h.text.rfind(L'卷');
        if(endsAny(prefix+h.text.substr(0,at),{L"不想",L"不愿",L"别再",L"不用",L"不要",L"不肯",L"继续",L"还要"}))
            bonus+=2.8;
    }
    if(context.empty()&&h.text.size()>2&&(h.text[0]==L'他'||h.text[0]==L'她')&&
       endsAny(h.text,{L"不可理喻",L"不讲理",L"蛮不讲理",L"无理取闹"}))bonus+=.9;
    // The potential complement 着 is pronounced zhao here, but many
    // writers use its familiar zhe reading instead. Use the preceding verb.
    if(ends(h.text,L"不着")||ends(h.text,L"不这")){
        auto phrase=prefix+h.text;
        if(phrase.size()>=3&&contains(wstring_view(L"睡看听找够摸用买猜等穿碰挨抓逮"),phrase[phrase.size()-3]))
            bonus+=phrase.back()==L'着'?3.5:-2.;
    }
    if(ends(h.text,L"吗")&&(h.text.find(L"可以")!=wstring::npos||h.text.find(L"能")!=wstring::npos||
                             h.text.find(L"愿意")!=wstring::npos||h.text.find(L"你好")!=wstring::npos||
                             h.text.find(L"您好")!=wstring::npos))bonus+=1.85;
    return bonus;
}
void Predictor::score(Beam& pool,const wstring& context) {
    vector<wstring> strings;strings.reserve(pool.size());
    for(const auto &h:pool)strings.push_back(h.text);
    auto values=lm.totals(context,strings);
    for(size_t i=0;i<pool.size();i++){
        auto &h=pool[i];
        h.neural=values[i];
        h.score=h.neural-.115*h.cost+1.55*h.text.size()+.55*h.priority+h.chat+nounBias(h,context)-h.penalty;
        if(h.corrected.empty())h.score+=meanings.sentence(h.text,context);
    }
    order(pool);
}
Beam Predictor::readings(const string& key,const wstring& context) {
    auto pool=paths(key,128);
    if(pool.size()<=24)return pool;
    vector<int> keep,candidates;
    for(int j=0;j<(int)pool.size();j++){
        if(j<14)keep.push_back(j);
        candidates.push_back(j);
    }
    for(int i=1;candidates.size()>12&&i<=(int)key.size();i++){
        if(lm.stale())return {};
        struct Group{vector<int> items;double score=-Inf;size_t length=0;};
        std::unordered_map<wstring,int> map;
        vector<Group> groups;vector<wstring> words;
        int longest=0;
        for(int k:candidates) {
            const auto &h=pool[k];
            const auto s=h.text.substr(0,i);longest=std::max(longest,(int)h.text.size());
            auto it=map.emplace(s,(int)groups.size());
            if(it.second){groups.emplace_back();words.push_back(s);}
            auto &g=groups[it.first->second];g.items.push_back(k);g.length=s.size();
            g.score=std::max(g.score,-.115*h.cost+.55*h.priority+h.chat+nounBias(h,context));
        }
        if(groups.size()<=8&&i<longest)continue;
        auto totals=lm.totals(context,words);
        for(size_t j=0;j<groups.size();j++){
            auto &g=groups[j];
            g.score+=totals[j]+1.55*g.length+2.6*(i-(int)g.length);
        }
        std::stable_sort(groups.begin(),groups.end(),[](const auto& a,const auto& b){return a.score>b.score;});
        candidates.clear();
        for(size_t j=0;j<groups.size()&&j<8;j++)
            candidates.insert(candidates.end(),groups[j].items.begin(),groups[j].items.end());
        if(i>=longest)break;
    }
    for(auto k:candidates)if(k>=14)keep.push_back(k);
    Beam out;
    for(auto k:keep)out.push_back(std::move(pool[k]));
    return out;
}
namespace {
// Locate character boundaries on an *exact* reading. A word elsewhere in a
// sentence may share the last few letters of a Pinyin syllable. Matching the
// individual spellings prevents a topic from changing that boundary.
vector<size_t> alignment(const Dictionary& table,const string& key,const wstring& text){
    const auto first=reinterpret_cast<const uint16_t*>(table.data+pack::spellFirst);
    const auto idx=reinterpret_cast<const uint16_t*>(table.data+pack::spellIndex);
    const auto pairs=table.data+pack::pairs;
    vector<size_t> cuts(text.size()+1);
    vector<uint64_t> rejected(text.size());
    auto trace=[&](auto &again,size_t i,size_t pos)->bool{
        if(i==text.size())return pos==key.size();
        if(pos>=key.size()||!han(text[i])||(rejected[i]&(uint64_t(1)<<pos)))return false;
        auto c=(unsigned)text[i];
        for(size_t a=first[c];a<first[c+1];a++){
            string_view syllable((const char*)pairs+10*idx[a]+2);
            if(key.compare(pos,syllable.size(),syllable))continue;
            cuts[i+1]=pos+syllable.size();
            if(again(again,i+1,cuts[i+1]))return true;
        }
        rejected[i]|=uint64_t(1)<<pos;
        return false;
    };
    if(!trace(trace,0,0))cuts.clear();
    return cuts;
}
bool governedBy(wstring_view lead) {
    if(lead.empty())return false;
    if(lead.size()>=2&&contains(wstring_view(L"123456789两一二三四五六七八九十几多少半每这那"),lead[lead.size()-2])&&
       contains(wstring_view(L"杯瓶盒包份盘碗条罐袋桶壶斤"),lead.back()))return true;
    if(ends(lead,L"有")&&!endsAny(lead,{L"里有",L"上有",L"下有",L"还有",L"中有",L"是否有",L"没有",L"都有"}))return true;
    return endsAny(lead,{L"不",L"更",L"不可",L"吃",L"吃点",L"吃了",L"想喝",L"喝了",L"早点",L"回家"});
}
// Short grammatical dependencies can be more informative than topic.
// Keep them local to the reading itself, including in the middle of a run.
double relation(wstring_view left,wstring_view word,wstring_view right) {
    if(word==L"鲤鱼"&&endsAny(left,{L"条",L"尾",L"钓到",L"钓了",L"红烧",L"清蒸",L"想吃"}))return 17;
    if(word==L"俚语"&&(endsAny(left,{L"网络",L"英文",L"英语",L"日语",L"民间",L"方言",L"本地",L"学点",
       L"用过这个",L"用这个",L"翻译这个",L"学这个",L"学一些",L"流行的",L"口头的",L"听过这个"})||
       right.substr(0,4)==L"怎么翻译"))return 15;
    if(word==L"礼遇"&&endsAny(left,{L"隆重的",L"受到",L"受到的",L"享受",L"规格的",L"特殊的",L"给予"}))return 15;
    if(word==L"利于"&&endsAny(left,{L"更有",L"极有",L"更",L"最有",L"这有",L"不"}))return 15;
    if(word==L"理喻"&&ends(left,L"不可"))return 17;
    if(word==L"发胶"&&right.empty()&&endsAny(left,{L"瓶",L"买",L"买了",L"我的",L"他的",L"她的",L"你的",L"喷了",L"喷点"}))return 15;
    if(word==L"水饺"&&endsAny(left,{L"份",L"盘",L"碗",L"袋",L"吃",L"吃点",L"吃了",L"煮",L"点了"}))return 16;
    if(word==L"睡觉"&&endsAny(left,{L"去",L"早点",L"回家",L"准备",L"想",L"打算",L"早点儿"}))return 13;
    return 0;
}
}
void Predictor::applyTopics(const string& key,Beam& ranked,const wstring& context,const Nearby* nearby){
    if(ranked.empty()||key.size()<4||key.size()>60||!ranked.front().corrected.empty())return;
    auto best=ranked.front().text;
    if(best.size()<2||best.size()>24)return;
    auto cuts=alignment(table,key,best);
    if(cuts.empty())return;
    struct Match {const Word *word;double here,prior,recent;};
    struct Span {size_t start=0,len=0;double score=0;vector<Match> readings;};
    vector<Span> spans;
    // A topic match can straddle a numerical expression. In 我十六岁,
    // for example, the preceding subject is not an invitation to replace
    // 我十 with 我是. Protect the entire number attached to its unit.
    uint32_t measured=0;
    for(size_t i=1;i<best.size();i++){
        if(!contains(wstring_view(L"岁年月日天周点时分秒次名个位本只头公斤米元块杯张件辆颗条层楼万亿"),best[i]))continue;
        auto j=i;
        while(j>0&&contains(wstring_view(L"零〇一二两三四五六七八九十百千万亿"),best[j-1]))--j;
        if(i-j>1)for(;j<i;j++)measured|=1u<<j;
    }
    for(size_t end=best.size();end>=2;--end){
        for(size_t len=2;len<=4&&len<=end;len++){
            auto start=end-len;
            if(measured&(((1u<<len)-1)<<start))continue;
            auto n=cuts[end]-cuts[start];
            if(n<4||n>22)continue;
            const auto &readings=lookup(key.substr(cuts[start],n));
            if(readings.size()<2||readings.front().text.size()!=len)continue;
            // Do not split fixed expressions to match a shorter homophone.
            // A two-character suffix can coincide with an idiom's ending.
            bool fixed=false;
            for(size_t l=start>2?start-2:0;l<start&&!fixed;l++){
                auto word=best.substr(l,end-l);
                for(const auto &v:lookup(key.substr(cuts[l],cuts[end]-cuts[l])))
                    if(v.text==word&&(v.priority||v.frequency>=6.4)){fixed=true;break;}
            }
            auto lead=context+best.substr(0,start);
            auto trailing=best.substr(end,8);
            if(fixed){
                bool existential=ends(lead,L"有")&&trailing.empty()&&
                    (endsAny(lead,{L"里有",L"上有",L"中有",L"还有",L"没有",L"都有"})||lead==L"有");
                if(!existential)continue;
            }
            if(lead.size()>8)lead.erase(0,lead.size()-8);
            if(lead.empty()&&trailing.empty()&&!nearby)continue;
            auto local=Nearby::collect(table,lead+L"，"+trailing,false);
            Span span;
            span.start=start;span.len=len;
            double strongest=0,last=0;
            bool specialized=false;
            for(const auto& w:readings){
                if(span.readings.size()>=12)break;
                if(w.text.size()!=len||w.frequency<4.2)continue;
                bool known=meanings.defined(w.text);
                double recent=0;
                double prior=nearby?meanings.evidence(w.text,*nearby,&recent):0;
                double here=local?meanings.evidence(w.text,*local):0;
                if(known)here=std::max(here,relation(lead,w.text,trailing));
                if(!known&&std::max(here,prior)<5.0)here=prior=0;
                if(known&&std::max(here,prior)>3.5)specialized=true;
                strongest=std::max(strongest,here);
                last=std::max(last,recent);
                span.readings.push_back({&w,here,prior,recent});
            }
            if(span.readings.size()<2)continue;
            // Topic matching outside the curated senses requires real
            // evidence in the preceding document. Similarity between two
            // portions of a single tentative reading is not enough.
            if(!specialized){
                if(!nearby||nearby->terms.empty())continue;
                for(auto &m:span.readings)m.here=0;
                strongest=0;
            }
            // Nearby grammar wins. A preceding topic can still recover a
            // rare word when there is no decisive cue in the current clause.
            bool governed=governedBy(lead)&&!(lead==L"有"&&trailing.empty()&&last>=8.5);
            for(auto &m:span.readings){
                if(last>=6.4)m.prior=std::max(m.recent,.30*m.prior);
                if(strongest>=6.4)m.prior*=.24;
                if(governed)m.prior*=.10;
                if(governed&&m.here<9.)m.here*=.20;
                span.score=std::max({span.score,m.here,m.prior});
            }
            if(span.score<(specialized?4.5:8.5))continue;
            if(end!=best.size()&&!specialized&&span.score<10.5)continue;
            spans.push_back(std::move(span));
        }
    }
    std::stable_sort(spans.begin(),spans.end(),[](const Span& a,const Span& b){return a.score>b.score;});
    uint32_t used=0;
    int remaining=2;
    for(const auto& span:spans){
        auto mask=((1u<<span.len)-1)<<span.start;
        if(mask&used)continue;
        if(lm.stale()||!remaining||!ranked.front().corrected.empty())return;
        best=ranked.front().text;
        if(best.size()+1!=cuts.size()||alignment(table,key,best)!=cuts)return;
        auto prefix=best.substr(0,span.start),suffix=best.substr(span.start+span.len);
        auto top=ranked.front().score;
        Beam extra;
        for(auto &m:span.readings){
            if(std::max(m.here,m.prior)<3.6&&
               (!meanings.defined(m.word->text)||m.word->frequency<6||(!span.start&&suffix.empty())))continue;
            auto text=prefix+m.word->text+suffix;
            if(std::none_of(ranked.begin(),ranked.end(),[&](auto &h){return h.text==text;})){
                Hypothesis h;
                h.text=std::move(text);h.priority=m.word->priority;
                h.cost=(prefix.empty()&&suffix.empty())?20-m.word->frequency:ranked.front().cost;
                if(m.word->noun)h.nouns=uint64_t(1)<<prefix.size();
                extra.push_back(std::move(h));
            }
        }
        score(extra,context);
        for(auto &h:extra)ranked.push_back(std::move(h));
        for(auto& h:ranked){
            if(!h.corrected.empty())continue;
            for(auto& m:span.readings){
                auto gain=std::max(m.here,m.prior);
                if(h.text!=prefix+m.word->text+suffix)continue;
                // A confident semantic winner must not hide the other
                // legitimate senses of the same spelling in the popup.
                if(m.word->frequency>=6&&meanings.defined(m.word->text))h.alternative=true;
                if(gain<1.25)continue;
                // Retain a confident local reading even when an earlier
                // paragraph repeatedly referred to a different topic.
                if(!prefix.empty()&&m.here<6.4&&m.recent<8.5&&top-h.score>8.5)gain*=.25;
                if(gain>=5)h.score=std::max(h.score,top-3.6);
                h.score+=gain;
                break;
            }
        }
        order(ranked);used|=mask;remaining--;
    }
}
void Predictor::applyReference(Beam& ranked,const wstring& context,const Nearby* nearby){
    if(ranked.empty()||!ranked.front().corrected.empty())return;
    const auto& first=ranked.front();
    auto wanted=nearby?nearby->referent:wchar_t{};
    auto text=first.text;
    auto at=text.find_first_of(L"他她它");
    if(at==wstring::npos)return;
    // A pronoun can also occur inside a word (其他, 吉他, 维他命).
    if(at>0&&!endsAny(text.substr(0,at),{L"问",L"和",L"看",L"给",L"让",L"叫",L"找",L"说",L"听说",
        L"帮",L"喜欢",L"知道",L"觉得",L"关于",L"请问",L"告诉",L"想",L"了解",L"见到",L"联系",L"因为",L"所以"}))return;
    auto tail=wstring_view(text).substr(at+1);
    auto has=[&](std::initializer_list<wstring_view> parts){
        for(auto item:parts)if(tail.find(item)!=wstring_view::npos)return true;
        return false;
    };
    if(has({L"上映",L"播出",L"的开放时间",L"的营业时间",L"的门票",L"的电池",L"的时长",
            L"的票价",L"的票房",L"的续航",L"的产地",L"的型号",L"的评分"}))wanted=L'它';
    else if(wanted==L'它'&&has({L"我的朋友",L"我的老师",L"给我打电话",L"我的同学",L"的同事",L"上班",L"下班",
                              L"出差",L"结婚",L"工作",L"踢足球",L"打羽毛球",L"打篮球",L"唱歌",L"告诉我"}))return;
    if(!wanted)return;
    text[at]=wanted;
    // Preserve a repeated subject in short indirect speech.
    auto again=text.find_first_of(L"他她它",at+1);
    if(again!=wstring::npos&&again>at+1&&endsAny(text.substr(0,again),{L"说",L"表示",L"觉得",L"以为"}))
        text[again]=wanted;
    if(first.text==text)return;
    auto hit=std::find_if(ranked.begin(),ranked.end(),[&](auto &h){return h.text==text;});
    const double previous=first.score,local=first.neural;
    if(hit==ranked.end()){
        Hypothesis candidate=first;candidate.text=text;
        Beam extra{std::move(candidate)};
        score(extra,context);
        ranked.push_back(std::move(extra.front()));
        hit=ranked.end()-1;
    }
    // Never change the Pinyin spelling. Keep the earlier model choice
    // visible, especially when the text could refer to several people.
    if(hit->score>=previous-8.0||hit->neural>=local-5.0){
        ranked.front().alternative=true;
        hit->score=std::max(hit->score,previous-3.25)+4.3;
        order(ranked);
    }
}
Beam Predictor::predict(const string& key,const wstring& context,const wstring &right,
                        const Repairs& target,bool edit,const Nearby* nearby) {
    if(key.empty()||key.size()>96||!std::all_of(key.begin(),key.end(),lower))return {};
    if(entries.size()>12000)entries.clear();
    Beam ranked=readings(key,context);
    score(ranked,context);
    if(lm.stale())return {};
    const auto& direct=lookup(key);
    if(!direct.empty()&&(direct[0].text.size()>=3||(direct[0].text.size()==2&&direct.size()==1))){
        for(auto &h:ranked)if(h.text==direct[0].text){h.score+=1.6;break;}
        order(ranked);
    }
    const bool has=!ranked.empty();
    const auto literal=has?ranked[0]:Hypothesis{};
    const double average=has?literal.neural/literal.text.size():-Inf;
    const bool targeted=!target.empty();
    if(targeted||(edit&&key.size()>=5&&key.size()<=64&&average< -3.15)){
        vector<Repair> repairs;
        auto possibilities=targeted?target:variants(key,has,average< -3.95,true);
        auto examine=[&](const auto &r){
            auto h=paths(r.first,1);
            if(h.empty()||h[0].text.size()<2||(!targeted&&has&&h[0].cost>literal.cost+4))return;
            repairs.push_back({r.first,r.second,h[0].cost+r.second*1.4-h[0].text.size()*3});
        };
        for(auto &r:possibilities)examine(r);
        if(!has&&repairs.empty()&&!targeted&&key.size()>=11)for(auto &r:paired(key))examine(r);
        prioritize(repairs,has?10:16);
        Beam edited,more;
        std::unordered_set<wstring> seen;
        for(auto &h:ranked)seen.insert(h.text);
        auto include=[&](const string &fixed,double penalty,int width,Beam &out){
            for(auto &p:paths(fixed,width)){
                if(!seen.insert(p.text).second)continue;
                p.penalty=penalty;p.corrected=fixed;
                out.push_back(std::move(p));
            }
        };
        for(const auto &r:repairs)include(r.key,r.penalty+(has?(targeted?-3.:1.25):0),2,edited);
        score(edited,context);
        if(lm.stale())return {};
        std::unordered_set<string> candidates;
        for(auto &h:edited){
            if(h.score<edited[0].score-4.75||(has&&h.score<literal.score-3))break;
            if(candidates.insert(h.corrected).second)include(h.corrected,h.penalty,16,more);
            if(candidates.size()==4)break;
        }
        score(more,context);
        for(auto &h:edited)ranked.push_back(std::move(h));
        for(auto &h:more)ranked.push_back(std::move(h));
        order(ranked);
    }
    // Distinguish a conversational nasal-final slip from an exact noun.
    // An alternate segmentation can spell the same words without ever
    // traversing the chat entry, so test the actual suffix of each reading.
    if(edit&&has&&key.size()>=8&&key.size()<=48&&target.empty()){
        for(auto suffix:{"leba","leya","lea","lema","laba","le","ya","ba"}){
            const auto n=std::strlen(suffix);
            if(!ends(key,suffix)||key.size()<=n+3||key[key.size()-n-1]!='g'||key[key.size()-n-2]!='n')continue;
            auto spelling=key.substr(0,key.size()-n-1);
            vector<wstring> terms;
            for(size_t i=0;i+5<=spelling.size();i++){
                for(auto &v:lookup(spelling.substr(i)))if(v.chat==3)terms.push_back(v.text);
            }
            if(terms.empty())continue;
            const string revised=spelling+suffix;
            // Apply the same contextual guard to a deletion generated by
            // the general typo pass. Never score the same correction twice.
            ranked.erase(std::remove_if(ranked.begin(),ranked.end(),[&](auto &h){return h.corrected==revised;}),ranked.end());
            Beam trials;
            for(auto &h:paths(revised,32)){
                for(auto &term:terms){
                    auto at=h.text.rfind(term);
                    if(at==wstring::npos||h.text.find_first_not_of(L"了啦吧呀啊吗",at+term.size())!=wstring::npos)continue;
                    auto left=context+h.text.substr(0,at);
                    if(!left.empty()&&!endsAny(left,{L"我",L"你",L"他",L"她",L"大家",L"们",L"也",L"真",L"都",L"实在",L"真的",L"简直"}))continue;
                    h.corrected=revised;h.penalty=6.35;
                    h.chat=std::max(h.chat,6.9);
                    trials.push_back(std::move(h));break;
                }
            }
            score(trials,context);
            for(auto &h:trials)ranked.push_back(std::move(h));
            order(ranked);break;
        }
    }
    if(has)applyTopics(key,ranked,context,nearby);
    if(ranked.size()<=1)return ranked;
    if(!right.empty()||ranked[0].score-ranked[1].score<4.8){
        vector<wstring> strings;
        size_t count=0;
        for(const auto &h:ranked){
            if(h.score<ranked[0].score-5||count>=(right.empty()?6:5))break;
            count++;
            if(!right.empty())strings.push_back(h.text+right.substr(0,3));
            else for(auto c:wstring_view(L"。，！？"))strings.push_back(h.text+c);
        }
        if(count>1){
            auto tails=lm.totals(context,strings);
            vector<double> support;
            for(size_t i=0;i<count;i++){
                if(!right.empty())support.push_back(tails[i]-ranked[i].neural);
                else {
                    double sum=0;
                    for(int j=0;j<4;j++)sum+=std::exp(tails[i*4+j]-ranked[i].neural);
                    support.push_back(std::log(std::max(1e-80,sum)));
                }
            }
            double floor=*std::min_element(support.begin(),support.end());
            for(size_t i=0;i<count;i++)ranked[i].score+=(right.empty()?.55:.7)*(support[i]-floor);
            order(ranked);
        }
    }
    // Re-evaluate close readings with the preceding clause, preserving
    // the current word's own LM score as a backoff. A low-confidence
    // context should not override a decisive local phrase or typo repair.
    if(nearby&&!nearby->priorClause.empty()&&!lm.stale()&&ranked.size()>1&&
       context==nearby->immediate&&context.size()<=12&&ranked[0].text.size()>=2&&
       ranked[0].text.size()<=22&&ranked[0].score-ranked[1].score<5.5){
        vector<wstring> candidates;
        for(const auto& v:ranked){
            if(candidates.size()==8||v.score<ranked.front().score-5.5)break;
            candidates.push_back(v.text);
        }
        const auto scaled=lm.totals(nearby->priorClause+context,candidates);
        const double base=scaled.front()-ranked[0].neural;
        for(size_t i=1;i<candidates.size();i++){
            double delta=(scaled[i]-ranked[i].neural)-base;
            ranked[i].score+=std::clamp(.72*delta,-3.75,3.75);
        }
        order(ranked);
    }
    if(!lm.stale())applyReference(ranked,context,nearby);
    if(has&&!ranked[0].corrected.empty()){
        auto original=std::find_if(ranked.begin(),ranked.end(),[&](const auto& x){return x.text==literal.text;});
        if(original!=ranked.end()&&ranked[0].score-original->score<.25){original->score=ranked[0].score+.001;order(ranked);}
    }
    return ranked;
}
}
