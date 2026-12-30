// Common English words provide *internal* evidence at a language boundary.
// None of these glosses are inserted into the document. Unknown words stay intact.
const contextWords=new Map();
for(const item of `
i'm,i've,i'll,i'd=我 you're,you'll=你 we're,we'll=我们 he's,he'll=他 she's,she'll=她 they're,they'll=他们 let's=我们一起
don't,doesn't=不 didn't,haven't,hasn't=没 can't,couldn't=不能 won't=不会 isn't,aren't=不是
i,me=我 we,us=我们 he=他 she=她 you=你 they,them=他们 it=它 my=我的 his=他的 her=她的 your=你的 our=我们的 their=他们的
want,wanna,wants=想 need,needs=需要 gonna,will=要 would=想 could,can=可以 please=请 to= a,an= the= for=给 of=的 or=还是 and=和 is,are,am=是
just=刚才 already=已经 in=在 on=在 at=在 with=和 not=不 now=现在 today=今天 tomorrow=明天 yesterday=昨天 last=上 next=下 morning=早上 tonight=今晚
night=晚上 afternoon=下午 noon=中午 late=晚 early=早 ready=准备 bed=床 tired=累了 sleepy=困了 sleep=睡觉 rest=休息 wake=醒 time=时间
lunch=午饭 breakfast=早饭 dinner=晚饭 hungry=饿了 restaurant=餐厅 food=食物 order,ordering=点一份 ordered=点了一份 eat,eating=吃 ate=吃了 cook,cooking=做饭
drank=喝了 drink,drinking=喝 milk=牛奶 egg,eggs=鸡蛋 rice=米饭 coffee=咖啡 tea=茶 noodles=面条 pizza=披萨 chicken=鸡肉 bread=面包 dough=面团
buy,buying=买 bought=买了 find=找 selling,sell=卖 use,using=用 used=用了 bring=带 get=拿 take=拿 new=新 make=做 store=商店
hair=头发 shampoo=洗发水 spray=喷 style=造型 brush=刷 bottle=一瓶 glue=胶水 plants,plant=植物 flower,flowers=花 garden=花园 water=水
play,playing=打 played=打了 sports,sport=运动 game,games=游戏 match=比赛 win=赢 team=队友 football,soccer=足球 tennis=网球 basketball=篮球 badminton=羽毛球
wanting=想 go,going=去 went=去了 come=来 walk=走 drive=开车 car=车 train=火车 bus=公交车 flight=航班 school=学校 home=家 class=课
work=工作 job=工作 company=公司 office=办公室 meeting=会议 message=消息 email=邮件 call=打电话 phone=手机 laptop=笔记本电脑 computer=电脑
talk,say=说 chat=聊天 tell=告诉 write=写 read=读 send=发 listen=听 sing=唱 watch,see=看 book,books=书 exam=考试 homework=作业 question=问题
movie=电影 price=价格 song=歌 music=音乐 report=报告 product=产品 photo=照片 code=代码 program=程序 help=帮忙 study,learn=学
love=爱 like=喜欢 feel=觉得 really=真的 very=很 so=太 nice=不错 good=好 happy=开心 crazy=疯狂 cool=酷 funny=搞笑 awesome=厉害
`.trim().split(/\s+/)){
  const [forms,meaning]=item.split('=');
  for(const w of forms.split(','))contextWords.set(w,meaning);
}
function hint(word){
  const cue=contextWords.get(word.toLowerCase().replaceAll('’',"'"));
  if(cue!==undefined)return cue;
  // This is a Chinese character model. Feeding an unrecognized English
  // word as a series of unrelated tokens can reverse a close homophone
  // decision. Retain the text in the document but leave it out of scoring.
  return /[a-z]/i.test(word)?'':word;
}
