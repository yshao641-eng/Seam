#include "writer.hpp"
#include "util.hpp"
#include <random>

using namespace seam;
#define CHECK(x) do{if(!(x)){std::cerr<<"Failed at "<<__LINE__<<" "<<#x<<"\n";return 2;}}while(false)
int main(int argc,char** argv) {
    if(argc!=2)return 64;
    auto buf=loadBytes(argv[1]);
    Dictionary dict(buf.data());
    Engine engine(dict);
    auto collect=[&](const wstring& s){return Nearby::collect(dict,s);};
    CHECK(!collect({}));
    CHECK(!collect(L"旧文本\ufffc"));
    CHECK(!collect(wstring(L"俚语\0",3)));
    CHECK(!collect(L"旧文本"+wstring(Nearby::MaxUnits,L' ')));
    auto cue=collect(L"方言词汇。语言学。\r\n之前讨论了英语口语。");
    CHECK(cue&&cue->terms.size()>=3&&!cue->priorClause.empty());
    auto after=collect(L"英语口语。\ufffc面团");
    CHECK(after&&after->immediate==L"面团"&&after->priorClause.empty());
    auto gap=collect(L"网络俚语。\r\n一\r\n二\r\n三\r\n四\r\n");
    CHECK(!gap||gap->terms.empty());
    gap=collect(L"她说过这是俚语。\n1\n2\n3\n4\n");
    CHECK(!gap||(!gap->referent&&gap->terms.empty()&&gap->priorClause.empty()));
    auto number=collect(L"13456781236 abcdefg4238. ");
    CHECK(!number||number->priorClause.empty());
    auto longText=collect(wstring(2500,L'大')+L"海浪和小船");
    CHECK(longText&&longText->immediate.size()<=32&&longText->terms.size()<=160);
    auto recent=Nearby::withPhrase(dict,cue,L"我们改聊池塘钓鱼，");
    CHECK(recent&&recent->terms.size()<=160&&recent->afterHan);
    CHECK(recent->priorClause.size()<=18&&cue->priorClause!=recent->priorClause);
    History h;h.nearby=cue;
    CHECK(engine.suggest("liyu",h).text==L"俚语");
    CHECK(engine.suggest("liyu",History{}).text==L"鲤鱼");
    CHECK(engine.suggest("dont",h).text==L"don't");
    CHECK(engine.suggest(string(250,'a'),h).text==wstring(250,L'a'));
    std::atomic<uint32_t> seq{1};
    engine.watch(seq,1);seq=2;
    CHECK(engine.suggest("nihao",h).text.empty());
    engine.watch(seq,2);
    CHECK(engine.suggest("nihao",{}).text==L"你好");
    Keyboard keyboard;
    keyboard.setNearby(cue);
    for(char c:string("liyu"))keyboard.press(dict,{Key::Character,(wchar_t)c});
    auto prediction=engine.suggest(keyboard.input(),keyboard.left());
    CHECK(keyboard.press(dict,{Key::Accept},prediction).text==L"俚语");
    CHECK(!keyboard.left().nearby&&!keyboard.active());
    keyboard.setNearby(cue);
    keyboard.press(dict,{Key::Character,L'i'});
    CHECK(keyboard.press(dict,{Key::Cancel}).finish&&!keyboard.left().nearby);
    // Arbitrary sequences of editing keys must not escape the composition
    // limit, leak an old spelling, or index a missing alternate.
    std::mt19937 rng(5305);
    for(int i=0;i<20000;i++){
        auto sample=rng()%24;
        auto c=(wchar_t)(L'a'+rng()%26);
        Stroke k{Key::Character,c};
        if(sample<4)k={Key::Backspace};
        if(sample==5)k={Key::Boundary,L'.'};
        if(sample==6)k={Key::Boundary,L'@'};
        if(sample==7)k={Key::Space};
        if(sample==8)k={Key::Literal};
        if(sample==9)k={Key::Cancel};
        Choice v;v.text=L"好";v.defer=rng()%2;
        keyboard.press(dict,k,v,(int)(rng()%5)-1);
        CHECK(keyboard.input().size()<=193);
        CHECK(!keyboard.active()||!keyboard.display().empty());
        if(!keyboard.active())keyboard.clear();
    }
    Writer writer;
    writer.setNearby(cue);
    for(auto c:string("liyu"))writer.press(dict,{Key::Character,(wchar_t)c});
    auto response=engine.suggest(writer.input(),writer.left());
    CHECK(writer.preview(dict,response).text==L"俚语");
    CHECK(writer.input()=="liyu"&&writer.composingWord());
    CHECK(writer.press(dict,{Key::Cancel}).text==L"liyu");
    CHECK(!writer.active()&&!writer.left().nearby);
    for(int i=0;i<25000;i++){
        auto n=rng()%32;
        Stroke key{Key::Character,wchar_t(L'a'+rng()%26)};
        if(n<3)key={Key::Backspace};
        if(n>=3&&n<7)key={Key::Boundary,L",.@!-:"[rng()%6]};
        if(n>=7&&n<12)key={Key::Space};
        if(n==12)key={Key::Cancel};
        if(n==13)key={Key::Submit};
        if(n==14)key={Key::Literal};
        if(n==15)key={Key::ForceSpace};
        Choice answer;answer.text=rng()%2?L"好":L"apple";answer.defer=rng()%4==0;
        if(writer.composingWord()&&i%5==0){
            auto raw=writer.input();
            writer.preview(dict,answer);
            CHECK(raw==writer.input());
        }
        auto edit=writer.press(dict,key,answer);
        CHECK(writer.input().size()<=193&&edit.text.size()<640);
        if(!edit.finish)CHECK(writer.active()&&writer.display()==edit.text);
        if(i%137==0){writer.clear();CHECK(!writer.active()&&!writer.left().nearby);}
    }
    std::cout<<"Context bounds, cancellation, focus isolation and editing checks passed\n";
}
