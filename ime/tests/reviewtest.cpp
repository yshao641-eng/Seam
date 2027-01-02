#include "writer.hpp"
#include "runs.hpp"
#include "util.hpp"
using namespace seam;
static int tests=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"Review check failed at line "<<__LINE__<<" ("<<#x<<")\n";std::exit(2);}++tests;}while(false)
int main(int argc,char **argv){
    if(argc!=2)return 64;
    const auto data=loadBytes(argv[1]);
    Dictionary d(data.data());
    auto predictor=std::make_unique<Engine>(d);
    Review r;
    Names names;
    auto find=[&](wchar_t c)->int{
        for(int i=0;i<r.count();i++)if(r.value(i)==wstring(1,c))return i;
        return -1;
    };
    CHECK(spellingsMatch(d,"chongqing",L"重庆"));
    CHECK(spellingsMatch(d,"yinhang",L"银行"));
    CHECK(!spellingsMatch(d,"zhongwen",L"音乐"));
    CHECK(!spellingsMatch(d,string(201,'a'),L"啊"));
    CHECK(characters(d,"yi").size()>80);
    CHECK(contains(characters(d,"ying"),L'瀛'));
    CHECK(!selectedReading(d,L"two\nlines"));
    CHECK(!selectedReading(d,L"raw@email.com"));
    CHECK(!selectedReading(d,wstring(97,L'东')));
    CHECK(!selectedReading(d,L"   "));
    CHECK(!selectedReading(d,L"。？！"));
    CHECK(!selectedReading(d,L"nihao.com"));
    auto word=[&](wstring_view target)->int{
        for(int i=0;i<r.count();i++)if(r.value(i)==target)return i;
        return -1;
    };
    for(auto pair:vector<std::pair<string,wstring>>{{"shade",L"啥的"},{"can",L"餐"},{"fan",L"饭"}}){
        auto prediction=predictor->suggest(pair.first);
        CHECK(prediction.text==widen(pair.first));
        r.open(d,liveReading(prediction.text,pair.first,prediction),{});
        CHECK(word(pair.second)>0&&r.value(0)==widen(pair.first)&&!r.hasPendingEdit());
        r.open(d,selectedReading(d,widen(pair.first)),{},true);
        CHECK(word(pair.second)>0);
    }
    r.open(d,selectedReading(d,L"  Shade。"),{},true);
    CHECK(r.value(0)==L"Shade"&&r.value(1)==L"啥的");
    CHECK(r.span.replace(r.value(1))==L"  啥的。");
    r.open(d,liveReading(L"Shade","shade",Choice{L"shade",{},{}}),{});
    CHECK(r.value(0)==L"Shade"&&r.value(1)==L"啥的"&&word(L"shade")>1);
    // Each part has a plausible first reading, but the complete sentence
    // need never have occurred in a dictionary or a prediction beam.
    for(bool existing:{false,true}){
        auto entry=existing?selectedReading(d,L"  水母老是发育。 "):
            liveReading(L"  水母老是发育。 ","shuimulaoshifayu",Choice{L"水母老是发育",{},{}});
        CHECK(entry&&entry.keys=="shuimulaoshifayu");
        r.open(d,entry,{},existing);
        CHECK(r.hasWordRow()&&r.parts.size()==3&&!r.part(3));
        CHECK(r.movePart(1)&&r.focus==0&&r.sound=="shuimu");
        // Merely browsing an option must never apply it on a Ctrl tap.
        CHECK(!r.hasPendingEdit());
        CHECK(!r.pick(d,-1)&&!r.pick(d,r.count()));
        CHECK(r.pick(d,word(L"水木"))&&r.focus==2&&r.draft==L"水木老是发育");
        CHECK(r.hasPendingEdit());
        CHECK(r.name(d).text==r.draft&&!r.remember);
        CHECK(r.pick(d,word(L"老师"))&&r.focus==4&&r.draft==L"水木老师发育");
        CHECK(r.pick(d,word(L"法语"))&&r.draft==L"水木老师法语");
        CHECK(r.span.values.text==L"水母老是发育");
        CHECK(r.span.replace(r.draft)==L"  水木老师法语。 ");
        CHECK(r.name(d).text==r.draft&&r.name(d).spelling=="shuimulaoshifayu");
        CHECK(!r.remember&&!r.saved);
        auto saved=r.name(d);
        Choice proposed{L"水母老是发育",{},{}};
        preferNames(d,{saved},saved.spelling,proposed);
        CHECK(proposed.text==L"水木老师法语"&&proposed.options.front()==L"水母老是发育");
        proposed.text=L"水母";
        preferNames(d,{saved},"shuimu",proposed);
        CHECK(proposed.text==L"水母");
        Names overlaps{{"shuimu",L"水母"},{"fayu",L"发育"},saved};
        proposed.text=L"看水母老是发育和水木";
        preferNames(d,overlaps,"kanshuimulaoshifayuheshuimu",proposed);
        CHECK(proposed.text==L"看水木老师法语和水母");
        proposed.text=L"看水木老师法语和水木";
        preferNames(d,overlaps,"kanshuimulaoshifayuheshuimu",proposed);
        CHECK(proposed.text==L"看水木老师法语和水母");
        CHECK(r.movePart(-1)&&r.focus==2&&r.pick(d,word(L"老是")));
        CHECK(r.name(d).text==L"水木老是法语");
        r.words();
        CHECK(r.menu.text==L"水木老是法语"&&r.value(1)==L"水母老是发育");
        CHECK(r.point(d,1)&&r.pick(d,find(L'母'))&&r.draft==L"水母老是法语");
        r.open(d,selectedReading(d,L"水木老师法语"),{saved},true);
        CHECK(r.remember&&r.saved);
        CHECK(!r.hasPendingEdit());
        r.remember=false;
        CHECK(r.hasPendingEdit());
        r.remember=true;
        CHECK(r.point(d,5)&&r.movePart(1)&&r.menu.text==L"法语");
        CHECK(r.pick(d,word(L"发育")));
        r.updateName(d,{saved});
        CHECK(!r.remember&&!r.saved&&r.name(d).text==L"水木老师发育");
        CHECK(r.hasPendingEdit());
        r.editKeys();
        CHECK(!r.hasPendingEdit());
        r.words();
        CHECK(r.movePart(-1)&&r.pick(d,word(L"法语")));
        CHECK(!r.hasPendingEdit());
    }
    r.open(d,selectedReading(d,L"水母。"),{},true);
    CHECK(!r.hasWordRow()&&word(L"水木")>0&&r.span.replace(L"水木")==L"水木。");
    r.open(d,selectedReading(d,L"英语 meeting 鲤鱼"),{},true);
    CHECK(r.hasWordRow()&&r.movePart(-1)&&r.menu.text==L"鲤鱼");
    CHECK(word(L"利于")>0&&word(L"礼遇")>0&&word(L"俚语")>0);
    CHECK(r.pick(d,word(L"俚语"))&&r.draft==L"英语 meeting 俚语");
    CHECK(r.name(d).text==L"俚语");
    r.open(d,selectedReading(d,L"资 料"),{},true);
    CHECK(!r.hasWordRow()&&!r.movePart(1));
    // Keep an editable word available even when a dictionary entry
    // containing a following particle has no other readings.
    r.open(d,selectedReading(d,L"班级教室里。"),{},true);
    CHECK(r.movePart(-1)&&r.menu.text==L"教室"&&word(L"教师")>0);
    CHECK(r.pick(d,word(L"教师"))&&r.span.replace(r.draft)==L"班级教师里。");
    r.open(d,selectedReading(d,L"我想打水母老是发育"),{},true);
    CHECK(r.movePart(-1)&&r.menu.text==L"发育");
    CHECK(r.movePart(-1)&&r.menu.text==L"老是");
    CHECK(r.movePart(-1)&&r.menu.text==L"水母");
    CHECK(r.pick(d,word(L"水木"))&&r.pick(d,word(L"老师"))&&r.pick(d,word(L"法语")));
    CHECK(r.draft==L"我想打水木老师法语"&&r.name(d).text==L"水木老师法语");
    auto selected=selectedReading(d,L" 清风 ");
    CHECK(selected&&selected.keys=="qingfeng"&&selected.replace(L"青峰")==L" 青峰 ");
    r.open(d,selected,names,true);
    CHECK(!r.saved&&!r.remember&&r.hasCharacters()&&r.point(d,0));
    CHECK(r.pick(d,find(L'青'))&&r.focus==1&&r.draft==L"青风");
    CHECK(r.pick(d,find(L'峰'))&&r.draft==L"青峰");
    CHECK(!r.point(d,5)&&!r.pick(d,500));
    CHECK(r.move(d,1)&&r.focus==0);
    CHECK(r.move(d,-1)&&r.focus==1);
    CHECK(r.changed&&r.span.replace(r.draft)==L" 青峰 ");
    CHECK(validName(d,r.name(d)));
    CHECK(!validName(d,{"key",L"清风"}));
    CHECK(!validName(d,{"qing",L"青"}));
    CHECK(!validName(d,{"qingfeng",L"你好"}));
    names.push_back(r.name(d));
    r.open(d,selectedReading(d,L"听到清风来了"),{},true);
    CHECK(r.point(d,2)&&r.pick(d,find(L'青')));
    CHECK(r.name(d).text.empty());
    CHECK(r.pick(d,find(L'峰'))&&r.name(d).text==L"青峰"&&r.name(d).spelling=="qingfeng");
    CHECK(r.span.replace(r.draft)==L"听到青峰来了");
    CHECK(r.point(d,0)&&r.pick(d,find(L'厅')));
    CHECK(r.name(d).text.empty());
    auto answer=predictor->suggest("qingfeng");
    preferNames(d,names,"qingfeng",answer);
    CHECK(answer.text==L"青峰");
    answer.text=L"我们看见清风了";
    preferNames(d,names,"womenkanjianqingfengle",answer);
    CHECK(answer.text==L"我们看见青峰了");
    r.open(d,selectedReading(d,L"青峰"),names,true);
    CHECK(r.saved&&r.remember);
    r.editKeys();
    r.moveKey(-100);r.erase(true);r.insert('q');
    CHECK(r.buffer=="qingfeng"&&r.cursor==1);
    r.moveKey(77);r.erase(false);r.insert('g');
    CHECK(r.buffer=="qingfeng"&&r.cursor==8);
    r.editKeys(true);r.insert('K');r.insert('i');r.insert('m');
    CHECK(r.buffer=="Kim"&&r.cursor==3);
    for(int i=0;i<222;i++)r.insert('x');
    CHECK(r.buffer.size()==192&&r.cursor==192);
    r.editKeys(true);r.erase(false);CHECK(r.buffer.empty());
    auto entry=liveReading(L"She doesn't ","dont",Choice{L"don't",{}, {}});
    CHECK(entry.keys=="dont"&&entry.values.text==L"doesn't"&&entry.replace(L"won't")==L"She won't ");
    entry=liveReading(L"今天的清风。","qingfeng",Choice{L"清风",{}, {}});
    CHECK(entry.before==L"今天的"&&entry.after==L"。"&&entry.replace(L"青峰")==L"今天的青峰。");
    Writer writer;
    auto type=[&](string keys){
        for(char c:keys)writer.press(d,{Key::Character,wchar_t(c)});
        return predictor->suggest(writer.input(),writer.left());
    };
    auto choice=type("wodefajiao");
    writer.preview(d,choice);
    CHECK(writer.canReview()&&writer.spelling()=="wodefajiao");
    CHECK(writer.inspect(d,choice).values.text==L"我的发胶");
    writer.press(d,{Key::Space},choice);
    CHECK(writer.canReview()&&writer.spelling()=="wodefajiao");
    CHECK(writer.inspect(d,{}).values.text==L"我的发胶");
    CHECK(writer.press(d,{Key::Cancel}).text==L"wodefajiao ");
    CHECK(!writer.canReview()&&writer.spelling().empty());
    choice=type("dont");
    writer.press(d,{Key::Boundary,L','},choice);
    CHECK(writer.inspect(d,{}).replace(L"dont")==L"dont,");
    writer.clear();
    CHECK(!writer.canReview()&&writer.spelling().empty());
    CHECK(quickReading(d,"nihao",{}).text==L"你好");
    CHECK(quickReading(d,"nihaohello",{}).text==L"你好 hello");
    // Force the late-worker path regardless of processor speed.
    CHECK(quickReading(d,"dahaixianfanxiaochitang",{}).text==L"大海掀翻小池塘");
    CHECK(quickReading(d,"fenglangxianfanlexiaochuan",{}).text==L"风浪掀翻了小船");
    CHECK(quickReading(d,"jingchazhuazhulexianfan",{}).text==L"警察抓住了嫌犯");
    CHECK(quickReading(d,"wozhongwuchidehaixianfan",{}).text==L"我中午吃的海鲜饭");
    CHECK(quickReading(d,"wodefajiao",{}).text==L"我的发胶");
    // A boundary key can arrive before the worker. The next review choice
    // still needs to be the other Chinese word, with punctuation intact.
    for(auto boundary:{Stroke{Key::Space},Stroke{Key::Boundary,L'.'}}){
        writer.clear();
        for(char c:string("wodefajiao"))writer.press(d,{Key::Character,wchar_t(c)});
        auto fallback=quickReading(d,writer.input(),writer.left());
        auto last=boundary.key==Key::Space?L" ":L"。";
        CHECK(writer.press(d,boundary,fallback).text==wstring(L"我的发胶")+last);
        auto prior=writer.inspect(d,{});
        CHECK(prior.keys=="wodefajiao"&&!prior.values.options.empty());
        CHECK(prior.values.options.front()==L"我的发酵");
        CHECK(prior.replace(prior.values.options.front())==wstring(L"我的发酵")+last);
        CHECK(prior.values.options.back()==L"wodefajiao");
    }
    writer.clear();
    auto swapped=quickReading(d,"woxaingdayumaoqiule",{});
    CHECK(swapped.text==L"我想打羽毛球了"&&swapped.corrected=="woxiangdayumaoqiule");
    CHECK(!swapped.options.empty()&&swapped.options.back()==L"woxaingdayumaoqiule");
    CHECK(quickReading(d,"woxiangqubeijng",{}).text==L"我想去北京");
    CHECK(quickReading(d,"woxiangqubeijimg",{}).text==L"我想去北京");
    CHECK(quickReading(d,"nijiintianzenmeyang",{}).text==L"你今天怎么样");
    CHECK(quickReading(d,"nihaozhngguo",{}).text==L"你好中国");
    CHECK(quickReading(d,"womeiyoushijain",{}).text==L"我没有时间");
    for(auto s:{"ammazing","american","ameircan","langugage","satellite","satelite","leanring",
                "programming","progrmaming","literally","completely","alexandrine","Hardcover"}){
        auto english=quickReading(d,s,{});
        CHECK(english.text==widen(s)&&english.corrected.empty());
    }
    CHECK(quickReading(d,"jinnianwoshiliusuile",{}).text==L"今年我十六岁了");
    CHECK(quickReading(d,"aiyouwoqu",{}).text==L"哎呦我去");
    CHECK(quickReading(d,"woxiangdayumaoqiule",{}).text==L"我想打羽毛球了");
    CHECK(quickReading(d,"nihaoma",{}).text==L"你好吗");
    CHECK(quickReading(d,"ninhaoma",{}).text==L"您好吗");
    CHECK(quickReading(d,"nizuijinhaoma",{}).text==L"你最近好吗");
    CHECK(quickReading(d,"nizaiganma",{}).text==L"你在干嘛");
    CHECK(quickReading(d,"shoujihaoma",{}).text==L"手机号码");
    CHECK(quickReading(d,"dianhuahaoma",{}).text==L"电话号码");
    CHECK(quickReading(d,"shiwocaide",{}).text==L"是我猜的");
    CHECK(quickReading(d,"tacaidejieguo",{}).text==L"他猜的结果");
    CHECK(quickReading(d,"nicaidemingzibudui",{}).text==L"你猜的名字不对");
    CHECK(quickReading(d,"nicaidedui",{}).text==L"你猜得对");
    CHECK(quickReading(d,"nicaiyixia",{}).text==L"你猜一下");
    CHECK(quickReading(d,"nicaihuizheyang",{}).text==L"你才会这样");
    CHECK(quickReading(d,"zheshigangcaidedaan",{}).text==L"这是刚才的答案");
    CHECK(quickReading(d,"wojide",{}).text==L"我记得");
    CHECK(quickReading(d,"wodongde",{}).text==L"我懂得");
    CHECK(quickReading(d,"zaoshangchideshieggzhongwuchudeshi",{}).text==L"早上吃的是 egg 中午吃的是");
    CHECK(quickReading(d,"zaoshanghedeshicoffeezhongwugedeshi",{}).text==L"早上喝的是 coffee 中午喝的是");
    CHECK(quickReading(d,"zaoshanghedeshicoffeezhongwuchideshi",{}).text==L"早上喝的是 coffee 中午吃的是");
    auto firstMeal=Engine::accept(d,{},L"我早饭吃的是 egg",true);
    CHECK(quickReading(d,"zhongwuchudeshi",firstMeal).text==L"中午吃的是");
    CHECK(quickReading(d,"zhongwuchudeti",firstMeal).text==L"中午出的题");
    CHECK(quickReading(d,"zhongwuchudeshu",firstMeal).text==L"中午出的书");
    History earlier;
    earlier.nearby=Nearby::collect(d,L"老师叫水木，教的是法语。\r\n");
    auto recalled=quickReading(d,"shuimulaoshifayu",earlier);
    CHECK(recalled.text==L"水木老师法语");
    CHECK(recalled.options.back()==L"shuimulaoshifayu");
    CHECK(quickReading(d,"shuimulaoshifayu",{}).text==L"水母老是发育");
    earlier.nearby=Nearby::collect(d,L"水木老师的课。\r\n后来改为研究水母的发育。\r\n");
    CHECK(quickReading(d,"shuimulaoshifayu",earlier).text==L"水母老是发育");
    earlier.nearby=Nearby::collect(d,L"他提过小雨老师。\r\n");
    CHECK(quickReading(d,"xiaoyulaoshi",earlier).text==L"小雨老师");
    earlier.nearby=Nearby::collect(d,L"他提过小鱼老师。\r\n");
    CHECK(quickReading(d,"xiaoyulaoshi",earlier).text==L"小鱼老师");
    earlier.nearby=Nearby::collect(d,L"我们研究英语口语和地方方言。\r\n");
    CHECK(quickReading(d,"liyu",earlier).text==L"俚语");
    // Immediate Space must still use a previous paragraph for a word
    // inside a longer run, and should keep other readings available.
    auto question=quickReading(d,"liyuyaozenmefanyi",earlier);
    CHECK(question.text==L"俚语要怎么翻译");
    CHECK(std::find(question.options.begin(),question.options.end(),L"利于要怎么翻译")!=question.options.end());
    CHECK(question.options.back()==L"liyuyaozenmefanyi");
    earlier.nearby=Nearby::collect(d,L"今天早上去鱼塘钓鱼。\r\n");
    CHECK(quickReading(d,"liyu",earlier).text==L"鲤鱼");
    CHECK(quickReading(d,"wangluoliyu",earlier).text==L"网络俚语");
    earlier.nearby=Nearby::collect(d,L"我们在鱼塘边钓鱼。\r\n现在的政策更有");
    CHECK(quickReading(d,"liyu",earlier).text==L"利于");
    earlier.nearby=Nearby::collect(d,L"刚学了英语方言。\r\n代表团受到了隆重的");
    CHECK(quickReading(d,"liyu",earlier).text==L"礼遇");
    earlier.nearby=Nearby::collect(d,L"今天困得不得了，睡眠质量不好。\r\n");
    CHECK(quickReading(d,"wanfanchishuijiao",earlier).text==L"晚饭吃水饺");
    earlier.nearby=Nearby::collect(d,L"她昨天打电话给我。\r\n");
    CHECK(quickReading(d,"tashuotahenmang",earlier).text==L"她说她很忙");
    CHECK(quickReading(d,"ta",earlier).text==L"她");
    CHECK(quickReading(d,"dont",earlier).text==L"don't");
    CHECK(quickReading(d,"Dont",{}).text==L"Don't");
    CHECK(quickReading(d,"DONT",{}).text==L"DON'T");
    CHECK(quickReading(d,"dont@example.com",{}).text==L"dont@example.com");
    CHECK(quickReading(d,"he can",{}).text==L"he can");
    CHECK(quickReading(d,"nihao hello",{}).text==L"nihao hello");
    auto spaced=quickReading(d,"wo ai ni",{});
    CHECK(spaced.text==L"我爱你"&&spaced.defer);
    retainSpaces(d,"wo ai ni",spaced);
    CHECK(spaced.text==L"我 爱 你");
    CHECK(quickReading(d,"dahai xianfan xiao chi tang",{}).text==L"大海掀翻小池塘");
    CHECK(quickReading(d,"wo xiang da yu mao qiu le",{}).text==L"我想打羽毛球了");
    CHECK(quickReading(d,"generally",{}).text==L"generally");
    CHECK(quickReading(d,"unclearspelling",{}).text==L"unclearspelling");
    CHECK(quickReading(d,"wozaibeijingqwertywozaitianjin",{}).text==L"我在北京 qwerty 我在天津");
    CHECK(quickReading(d,"woxiangyihuiquchifan",{}).text!=L"woxiangyihuiquchifan");
    CHECK(adjacent('i','u')&&adjacent('h','y')&&!adjacent('a','p'));
    writer.clear();type("nihao");
    CHECK(!writer.rollover({Key::Character,'w'}));
    writer.clear();
    for(int i=0;i<28;i++)for(auto c:string("nihao"))writer.press(d,{Key::Character,(wchar_t)c});
    CHECK(writer.rollover({Key::Character,'w'}));
    CHECK(!writer.rollover({Key::Backspace}));
    writer.clear();
    for(auto c:string(192,'x'))writer.press(d,{Key::Character,(wchar_t)c});
    CHECK(writer.rollover({Key::Character,'n'}));
    writer.press(d,{Key::Accept});
    auto again=type("nihao");
    CHECK(writer.preview(d,again).text==L"你好");
    writer.clear();writer.press(d,{Key::Boundary,96});CHECK(writer.paused());
    writer.press(d,{Key::Space});CHECK(!writer.paused());
    // An address field must support searches without proofreading the
    // query. Once a URL marker appears, even a converted preview is literal.
    writer.clear();writer.setSearch(true);
    choice=type("nihao");
    CHECK(writer.preview(d,choice).text==L"你好");
    CHECK(!writer.resolution({Key::Boundary,L'.'}));
    auto domain=writer.press(d,{Key::Boundary,L'.'},choice);
    CHECK(domain.finish&&domain.consume&&domain.text==L"nihao."&&writer.paused());
    CHECK(!writer.press(d,{Key::Space}).consume&&!writer.paused());
    choice=type("nihao");
    CHECK(writer.resolution({Key::Boundary,L'?'}));
    CHECK(writer.press(d,{Key::Boundary,L'?'},choice).text==L"你好?");
    choice=type("dont");
    CHECK(writer.preview(d,choice).text==L"dont");
    auto english=writer.press(d,{Key::Submit},choice);
    CHECK(english.finish&&!english.consume&&english.text==L"dont");
    choice=type("nihao");
    CHECK(writer.press(d,{Key::Space},choice).text==L"你好 ");
    choice=type("wojintianhenkaixin");
    auto search=writer.press(d,{Key::Submit},choice);
    CHECK(search.text==L"我今天很开心"&&!search.consume&&!writer.active());
    choice=type("woaini");
    CHECK(writer.press(d,{Key::Cancel},choice).text==L"woaini");
    CHECK(writer.searching()&&!writer.canReview());
    writer.clear();
    CHECK(!writer.searching());
    // The visible word row used to skip 年, 龄 and 是 when stepping
    // from 零零 to 零分. Each can be picked without changing modes.
    auto middle=selectedReading(d,L"  二零零零年龄是零分。");
    r.open(d,middle,{},true);
    CHECK(r.range(d,6,5)&&r.value(r.selection)==L"零时");
    CHECK(r.move(d,1)&&r.focus==7);
    CHECK(r.range(d,5,6)&&r.move(d,-1)&&r.focus==4);
    r.words();
    CHECK(r.wordRow()&&r.step(d,1)&&r.focus==0);
    CHECK(r.step(d,1)&&r.focus==2);
    CHECK(r.step(d,1)&&r.focus==4&&r.menu.text==L"年"&&r.wordRow());
    CHECK(r.step(d,1)&&r.focus==5&&r.menu.text==L"龄"&&find(L'零')>=0);
    CHECK(r.value(r.selection)==L"零");
    CHECK(r.pick(d,find(L'零'))&&r.focus==6&&r.menu.text==L"是");
    CHECK(r.value(r.selection)==L"时");
    CHECK(r.pick(d,find(L'时'))&&r.focus==7&&r.wordRow());
    CHECK(r.span.replace(r.draft)==L"  二零零零年零时零分。");
    CHECK(r.step(d,-1)&&r.focus==6&&r.menu.text==L"时");
    r.editKeys(true);
    CHECK(!r.editedKeys()&&r.buffer=="shi"&&!r.hasPendingEdit());
    r.moveKey(-1);CHECK(r.cursor==0&&!r.selectAll);
    r.editKeys(true);r.moveKey(1);CHECK(r.cursor==3&&!r.selectAll);
    r.editKeys(true);
    r.erase(false);CHECK(!r.editedKeys());
    r.insert('s');r.insert('h');r.insert('i');CHECK(!r.editedKeys());
    r.erase(false);r.insert('u');CHECK(r.editedKeys());
    CHECK(r.editSpan().replace(L"书")==L"  二零零零年零书零分。");
    r.backFromEdit();
    CHECK(r.focus==6&&r.wordRow()&&r.hasPendingEdit());
    CHECK(r.draft==L"二零零零年零时零分");
    r.open(d,selectedReading(d,L"请看水母老是发育。"),{},true);
    CHECK(r.range(d,3,2)&&r.sound=="shuimu"&&r.extent==2);
    CHECK(r.pick(d,word(L"水木"))&&r.span.replace(r.draft)==L"请看水木老是发育。");
    CHECK(!r.range(d,2,100));
    CHECK(r.range(d,4,7));
    r.editKeys(true);
    CHECK(r.buffer=="laoshifayu");
    CHECK(r.editSpan().replace(L"老师法语")==L"请看水木老师法语。");
    r.backFromEdit();
    CHECK(r.value(r.selection)==L"老师法语"&&r.pick(d,r.selection));
    CHECK(r.span.replace(r.draft)==L"请看水木老师法语。");
    r.open(d,selectedReading(d,L"水母老是发育。"),{},true);
    CHECK(r.range(d,5,0)&&r.value(r.selection)==L"水木老师法语");
    CHECK(r.pick(d,r.selection)&&r.name(d).text==L"水木老师法语");
    CHECK(r.span.replace(r.draft)==L"水木老师法语。");
    r.open(d,selectedReading(d,L"请看这个曲子框。"),{},true);
    CHECK(r.range(d,2,6)&&r.value(r.selection)==L"这个取字框");
    CHECK(r.pick(d,r.selection)&&r.span.replace(r.draft)==L"请看这个取字框。");
    r.open(d,selectedReading(d,L"你好朋友"),{},true);
    CHECK(r.range(d,0,3)&&word(L"你号彭友")<0);
    r.open(d,middle,{},true);
    CHECK(r.range(d,4,6)&&r.value(r.selection)==L"年零时");
    CHECK(r.pick(d,r.selection)&&r.span.replace(r.draft)==L"  二零零零年零时零分。");
    r.open(d,selectedReading(d,L"我用 meeting 发言"),{},true);
    CHECK(!r.range(d,1,11));
    r.open(d,selectedReading(d,L"线是我的故乡"),{},true);
    CHECK(r.point(d,0)&&word(L"西安")>0);
    CHECK(r.pick(d,word(L"西安"))&&r.draft==L"西安是我的故乡");
    CHECK(r.focus==2&&r.menu.text==L"是");
    CHECK(r.point(d,5)&&r.focus==5);
    for(auto& pair:vector<std::pair<string,wstring>>{
        {"xian zai",L"现在"},{"xian sheng",L"先生"},{"xian shi",L"西安是"},
        {"ai xi'an",L"爱西安"},{"wo ai xi'an",L"我爱西安"},{"qu zi kuang",L"取字框"},
        {"quzikuangyoubug",L"取字框有 bug"},{"a logician",L"a logician"},
        {"zhegequzikuangyoubug",L"这个取字框有 bug"},
        {"a nihao",L"啊你好"},{"shade",L"shade"}}){
        CHECK(quickReading(d,pair.first,{}).text==pair.second);
        CHECK(predictor->suggest(pair.first).text==pair.second);
    }
    for(auto& pair:vector<std::pair<string,wstring>>{
        {"a",L"啊"},{"le",L"了"},{"quzikuang",L"取字框"},{"zhegequzikuang",L"这个取字框"},
        {"xi'an",L"西安"},{"Xi'an",L"西安"},{"xi'anshiwodeguxiang",L"西安是我的故乡"},
        {"xianshiwodeguxiang",L"西安是我的故乡"},{"xianshiwodejiaxiang",L"西安是我的家乡"},
        {"erlinglinglingnianlingshilingfen",L"二零零零年零时零分"}}){
        CHECK(quickReading(d,pair.first,{}).text==pair.second);
        CHECK(predictor->suggest(pair.first).text==pair.second);
    }
    std::cout<<tests<<" correction and fallback checks passed\n";
}
