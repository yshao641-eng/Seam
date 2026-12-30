#include "proof.hpp"
namespace duet {
namespace {
struct Misspelling {string_view word,fixed;};
// Some high-frequency mistakes have their own word-frequency entries, so
// the otherwise strict "preserve dictionary words" rule needs exceptions.
constexpr Misspelling common[]={
    {"teh","the"},{"hte","the"},{"thier","their"},{"thsi","this"},{"adn","and"},
    {"tihs","this"},{"recieve","receive"},{"recieved","received"},{"recieving","receiving"},
    {"beleive","believe"},{"beleived","believed"},{"seperate","separate"},{"alot","a lot"},
    {"definately","definitely"},{"definatly","definitely"},{"tommorow","tomorrow"},
    {"tomorow","tomorrow"},{"tommorrow","tomorrow"},{"yesturday","yesterday"},
    {"tounge","tongue"},{"wierd","weird"},{"untill","until"},{"writting","writing"},
    {"agian","again"},{"freind","friend"},{"freinds","friends"},{"somthing","something"},
    {"thats","that's"},{"becuase","because"},{"becasue","because"},{"becouse","because"},
    {"accross","across"},{"langauge","language"},{"langauges","languages"},
    {"immediatly","immediately"},{"ture","true"},{"grammer","grammar"},
    {"everytime","every time"},{"infomation","information"},{"happend","happened"},
    {"sucess","success"},{"seperately","separately"},{"realizeing","realizing"},
    {"adress","address"},{"awsome","awesome"},{"exmaple","example"},
    {"restraunt","restaurant"},{"restraunts","restaurants"},
    {"knwo","know"},{"waht","what"},{"taht","that"},{"woudl","would"},
    {"hwo","how"},{"yuor","your"},{"yoir","your"},{"uou","you"}
};
bool adjacent(char a,char b){
    constexpr string_view rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
    int x=0,y=0,u=0,v=0;
    for(int j=0;j<3;j++){
        const int offset=j==0?0:j==1?1:3;
        if(auto i=rows[j].find(a);i!=string_view::npos){x=(int)i*4+offset;y=j;}
        if(auto i=rows[j].find(b);i!=string_view::npos){u=(int)i*4+offset;v=j;}
    }
    return std::abs(x-u)<=4&&std::abs(y-v)<=1;
}
string corrected(const Dictionary& dict,const string& word,const string& previous){
    if(word.size()<3||word.size()>23||
       !std::all_of(word.begin(),word.end(),lower))return {};
    for(auto &entry:common)if(entry.word==word)return string(entry.fixed);
    if(word.size()<4||dict.rank(word)||!dict.proof("w:"+word).empty()||
       !dict.syllables(word).empty()||!dict.shortcuts(word).empty()||
       oneOf(word,"hehe hahaha haha lmao rofl bruh yall coolio finna gonna kinda wanna nah btw thru pls plz rn tho omg tbh thx idk smh wyd ikr lmk asap wechat bilibili tiktok douyin xiaohongshu openai chatgpt github vscode weibo baidu"))return {};
    // The small word list does not contain every plural and verb form.
    // An adjacent final S/D key is poor evidence for switching tense.
    if(word.size()>=6){
        const auto stem=word.substr(0,word.size()-1);
        if((word.back()=='s'||ends(word,"ed"))&&dict.rank(stem))return {};
        if((ends(word,"ed")||ends(word,"es"))&&dict.rank(word.substr(0,word.size()-2)))return {};
        if(ends(word,"ing")){
            auto root=word.substr(0,word.size()-3);
            if(dict.rank(root)||dict.rank(root+"e"))return {};
        }
    }
    // Preserve expressive lengthening, e.g. "soooo", "noooo".
    for(size_t i=2;i<word.size();i++)
        if(word[i]==word[i-1]&&word[i]==word[i-2]&&
           (i+1==word.size()||(i+1<word.size()&&word[i+1]==word[i])))return {};
    string best;
    double high=-100,runnerUp=-100;
    const bool context=!previous.empty();
    const auto prevRank=dict.rank(previous);
    const bool english=context&&((prevRank&&prevRank<=20000)||previous.find('\'')!=string::npos);
    auto consider=[&](const string& candidate,double benefit){
        if(candidate==word)return;
        int rank=dict.rank(candidate);
        if(!rank||rank>26000)return;
        auto count=parseInt(dict.proof("w:"+candidate));
        const bool swap=benefit>=2.7;
        bool longWord=word.size()>=7&&candidate.size()>=7;
        if(!count&&rank>3500&&!(swap&&word.size()>=6&&rank<18000)&&
           !(english&&longWord&&rank<22000))return;
        int pair=context?parseInt(dict.proof("p:"+previous+" "+candidate)):0;
        if(word.size()==4&&!pair&&benefit<2.3&&(!english||rank>1000))return;
        if(dict.proof("t:"+candidate)=="NNP"&&!pair&&!(swap&&rank<1700&&word.size()>=5))return;
        double score=benefit+std::min(4.2,std::log(26000./rank)*.56)+
            std::min(1.25,.24*std::log(1.+count))+std::min(3.5,.95*std::log(1.+pair));
        if(swap&&word.size()>=5)score+=.9;
        else if(english&&longWord)score+=.75;
        if(candidate==best){high=std::max(high,score);return;}
        if(score>high){runnerUp=high;high=score;best=candidate;}
        else runnerUp=std::max(runnerUp,score);
    };
    for(size_t i=0;i<word.size();i++){
        string changed=word;
        if(i+1<word.size()&&word[i]!=word[i+1]){
            std::swap(changed[i],changed[i+1]);
            consider(changed,2.7);
            changed=word;
        }
        bool doubled=(i&&word[i-1]==word[i])||(i+1<word.size()&&word[i]==word[i+1]);
        if(word.size()>=5&&(doubled||(i>0&&i+1<word.size())))
            consider(word.substr(0,i)+word.substr(i+1),doubled?2.5:1.1);
        for(char c='a';c<='z';++c){
            if(c!=word[i]&&adjacent(c,word[i])){
                changed[i]=c;consider(changed,i>0&&i+1<word.size()?1.65:1.1);
            }
            // An omitted first or last letter is frequently an incomplete
            // word, so only try internal insertions.
            if(i)consider(word.substr(0,i)+c+word.substr(i),c==word[i-1]||c==word[i]?2.1:1.6);
        }
    }
    double threshold=word.size()==4?4.6:word.size()==5?3.35:word.size()<8?2.75:2.25;
    if(!english)threshold+=1.05;
    if(high<threshold||high-runnerUp<(word.size()<=5?1.7:1.1))return {};
    return best;
}
}
void correctSpelling(const Dictionary& dict,const History& h,const string& raw,Choice& answer){
    if(answer.text.empty()||raw.empty()||raw.size()>60)return;
    // Preserve established Pinyin phrases and case-sensitive names. Only
    // compete with a weak Chinese guess during an English passage.
    auto pos=raw.find_last_of(' ');
    auto word=raw.substr(pos==string::npos?0:pos+1);
    if(word.size()<3||!std::all_of(word.begin()+1,word.end(),lower)||
       (!lower(word[0])&&!upper(word[0])))return;
    auto visible=widen(word);
    bool literal=ends(answer.text,visible)&&
        (answer.text.size()==visible.size()||answer.text[answer.text.size()-visible.size()-1]==L' ');
    if(!literal&&(!answer.weakReading||pos!=string::npos||!h.englishRun||h.gap||
                  !dict.basic(word).empty()||!dict.informal(word).empty()))return;
    string previous=h.previous;
    if(pos!=string::npos){
        auto start=raw.rfind(' ',pos?pos-1:0);
        previous=fold(raw.substr(start==string::npos?0:start+1,pos-(start==string::npos?0:start+1)));
    }else if(previous.empty()&&h.nearby)previous=h.nearby->previous;
    const bool name=oneOf(previous,"called named mr mrs miss ms dr dear hey hi name");
    if(name||(upper(word.front())&&!previous.empty()))return;
    auto replacement=corrected(dict,fold(word),previous);
    if(replacement.empty())return;
    if(upper(word[0])&&lower(replacement[0]))replacement[0]-=32;
    answer.choose((literal?answer.text.substr(0,answer.text.size()-word.size()):wstring{})+widen(replacement));
    answer.corrected=replacement;
}
}
