#include "forms.hpp"
#include "review.hpp"

namespace seam {
namespace {
// Only treat 时 as a clock unit when there is a valid minute field.
// Unadorned 五十五分, 年龄是…, 零食 and 零件 remain ordinary prose.
constexpr string_view digits[]={"ling","yi","er","san","si","wu","liu","qi","ba","jiu"};
constexpr wchar_t numbers[]=L"零一二三四五六七八九";
int takeDigit(string_view& s){
    for(int i=0;i<=9;i++)if(s.substr(0,digits[i].size())==digits[i]){
        s.remove_prefix(digits[i].size());return i;
    }
    return -1;
}
wstring number(string_view s,int max){
    if(s=="liang")return L"两";
    int a=takeDigit(s);
    if(s.empty())return a<0?L"":wstring(1,numbers[a]);
    if(a==0){
        int b=takeDigit(s);
        return b>=0&&s.empty()?L"零"+wstring(1,numbers[b]):L"";
    }
    if(s.substr(0,3)!="shi"||a==1)return {};
    s.remove_prefix(3);
    int b=takeDigit(s);
    if(!s.empty()||b==0||10*std::max(1,a)+std::max(0,b)>max)return {};
    return (a<0?wstring{}:wstring(1,numbers[a]))+L"十"+(b<0?wstring{}:wstring(1,numbers[b]));
}
}
wstring clockReading(string_view s){
    if(!ends(s,"fen")&&!ends(s,"miao"))return {};
    auto minute=s.rfind("fen");
    if(minute==s.npos)return {};
    wstring seconds;
    if(minute+3<s.size()){
        if(!ends(s,"miao")||minute+7>=s.size())return {};
        seconds=number(s.substr(minute+3,s.size()-minute-7),59);
        if(seconds.empty())return {};
        seconds+=L'秒';
    }
    s=s.substr(0,minute);
    wstring lead;
    if(auto year=s.find("nian");year!=s.npos){
        auto head=s.substr(0,year);
        for(int i=0;i<4;i++){
            int n=takeDigit(head);
            if(n<0||(!i&&n==0))return {};
            lead+=numbers[n];
        }
        if(!head.empty())return {};
        lead+=L'年';s.remove_prefix(year+4);
    }
    for(auto period: {std::pair<string_view,wstring_view>{"lingchen",L"凌晨"},
            {"shangwu",L"上午"},{"xiawu",L"下午"},{"wanshang",L"晚上"},{"zaoshang",L"早上"}}){
        if(s.substr(0,period.first.size())!=period.first)continue;
        lead+=period.second;s.remove_prefix(period.first.size());break;
    }
    // In 二十三时五十九分 the first and last shi are tens, not units.
    for(auto unit:{string_view("dian"),string_view("shi")}){
        for(size_t i=1;(i=s.find(unit,i))!=s.npos;++i){
            auto h=number(s.substr(0,i),23),m=number(s.substr(i+unit.size()),59);
            if(h.empty()||m.empty())continue;
            if(unit=="shi"&&lead.empty()&&seconds.empty()&&h.size()==1&&
               h!=L"零"&&h!=L"十"&&m.size()==1&&m!=L"零")continue;
            return lead+h+(unit=="shi"?L'时':L'点')+m+L"分"+seconds;
        }
    }
    return {};
}
namespace {
constexpr std::pair<string_view,wstring_view> places[]={
    {"xi'an",L"西安"},{"tian'anmen",L"天安门"},{"chang'an",L"长安"},
    {"yan'an",L"延安"},{"ji'an",L"吉安"},{"huai'an",L"淮安"},{"lu'an",L"六安"}
};
bool placeCue(string_view tail){
    if(tail.empty())return false;
    if(tail.substr(0,3)=="shi"){
        tail.remove_prefix(3);
        if(tail.substr(0,5)=="yizuo"||tail.substr(0,12)=="yigechengshi"||
           oneOf(tail,"gehaodifang yigehaodifang"))return true;
        for(string_view owner:{"wo","ni","ta","women","nimen","tamen","ziji"}){
            if(tail.substr(0,owner.size())!=owner)continue;
            tail.remove_prefix(owner.size());
            if(tail.substr(0,2)=="de")tail.remove_prefix(2);
            if(tail=="jia"||tail=="jiaxiang")return true;
            break;
        }
    }
    if(tail.substr(0,2)=="de")tail.remove_prefix(2);
    for(string_view cue:{"guxiang","laojia","jiaxiang","shenghui","shaanxi","tianqi",
                         "meishi","lvyou","zhonglou","beizhan","huochezhan","jichang",
                         "dayanta","bingmayong","ditie","huanyingni","chengqiang","xiaochi"})
        if(tail.substr(0,cue.size())==cue)return true;
    return false;
}
bool afterEnglish(const History& h){
    return !h.gap&&(h.englishRun||!h.previous.empty()||
        (h.nearby&&!h.nearby->afterHan&&!h.nearby->newSentence&&!h.nearby->previous.empty()));
}
}
bool markedPlace(string_view spelling){
    for(const auto& name:places)if(name.first==spelling)return true;
    return false;
}
bool reconsiderWord(const string& raw){
    // A second syllable can still change the segmentation. Limit the
    // look-ahead rather than keeping every completed word in the buffer.
    return raw=="a"||oneOf(raw,"le Le LE qu gu")||raw=="qu zi"||
           oneOf(fold(raw),"xian xi'an");
}
Choice writtenForm(const Dictionary& d,const string& raw,const History& h,const string& next,const ReadSide& read){
    Choice out;
    if(raw.empty()||raw.size()>96)return out;
    auto key=fold(raw);
    bool english=afterEnglish(h);
    if(raw=="ai"&&!english&&markedPlace(next)){
        out.text=L"爱";out.offer(L"ai");return out;
    }
    if(raw=="a"||oneOf(raw,"le Le LE")){
        const bool article=raw=="a";
        bool switchBack=!article&&raw=="le"&&
            (ends(h.previous,"ed")||ends(h.previous,"ing")||
            oneOf(h.previous,"done ready late early over finished good bad hungry tired busy back okay ok fine better"));
        bool latin=(!next.empty()&&d.rank(next)>0&&!oneOf(next,"wo ni hao shi ma ne ba zai"))||
                   (english&&!switchBack);
        out.text=latin?widen(raw):article?L"啊":L"了";
        out.defer=!latin&&next.empty();
        for(auto& item:split(d.basic(key)))out.offer(utf8(item.substr(item.find(':')+1)));
        out.offer(widen(raw));
        return out;
    }
    // A separate shi after a place name often introduces a predicate.
    // Joining it to the name still allows the administrative suffix 市.
    if(raw=="shi"&&h.gap&&endsAny(h.cue,{L"西安",L"延安",L"长安",L"吉安",L"淮安",L"六安"})){
        out.text=L"是";out.offer(L"市");out.offer(L"时");out.offer(L"事");out.offer(L"shi");
        return out;
    }
    if(auto time=clockReading(key);!time.empty()&&raw==key){
        out.text=std::move(time);out.offer(widen(raw));return out;
    }
    // A separator explicitly rules out readings which cross the supplied
    // syllable boundary. A place can occupy just one span of a longer run.
    // Let the usual ranker decode both sides, including their local context.
    size_t at=string::npos,width=0;
    wstring place=L"西安";
    if(key.find('\'')!=string::npos){
        for(const auto& name:places){
            auto pos=key.find(name.first);
            if(pos<at){at=pos;width=name.first.size();place=name.second;}
        }
    }
    if(at==string::npos){
        if(key=="xian"){
            if(oneOf(next,"qu lai chi zuo kan shuo")){
                out.text=L"先";out.offer(L"西安");out.offer(L"线");out.offer(widen(raw));return out;
            }
            if(english&&next.empty()&&raw!="xian")out.text=widen(raw);
            else if(endsAny(h.cue,{L"一条",L"这条",L"那条",L"这根",L"一根",L"直",L"电",L"网",L"划条",L"画条"}))out.text=L"线";
            else if(endsAny(h.cue,{L"你",L"我",L"咱们",L"我们",L"请",L"可以",L"应该",L"还是",L"让他"}))out.text=L"先";
            else out.text=L"西安";
            for(auto s:{L"西安",L"先",L"线",L"县",L"现"})out.offer(s);
            out.defer=next.empty();out.offer(widen(raw));return out;
        }
        // Keep 先去, 显示, 现在, 海鲜 and unmarked English names intact.
        if(key.substr(0,4)=="xian"&&placeCue(string_view(key).substr(4)))at=0;
        else if(ends(key,"xian")){
            auto left=string_view(key).substr(0,key.size()-4);
            bool destination=false;
            for(string_view word:{"guxiangshi","jiaxiangshi","laojiashi","jiazai","zhuzai",
                                  "woyaoqu","laizi","qule","quguo","daole","feiwang","shaanxi"})
                if(ends(left,word))destination=true;
            if(!destination)return {};
            at=left.size();
        }else return {};
        width=4;
    }
    if(raw.size()==width&&(english||(!next.empty()&&oneOf(next,"is was has looks city in and")))){
        out.text=widen(raw);out.offer(place);return out;
    }
    auto before=key.substr(0,at),after=key.substr(at+width);
    auto ctx=h;
    auto side=[&](const string& s)->wstring{
        if(s.empty())return {};
        auto decoded=read(s,ctx);
        return spellingsMatch(d,s,decoded)?decoded:wstring{};
    };
    auto prefix=side(before);
    if(!before.empty()&&prefix.empty())return {};
    ctx.consume(d,prefix+place);
    auto suffix=after=="meishi"?wstring(L"美食"):side(after);
    if(!after.empty()&&suffix.empty())return {};
    out.text=prefix+place+suffix;
    out.defer=raw.size()==width&&next.empty()&&reconsiderWord(raw);
    out.offer(widen(raw));
    return out;
}
}
