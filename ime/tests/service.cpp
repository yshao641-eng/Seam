// Drive the actual exported DLL through TSF interfaces. The mock store owns
// exactly one isolated text buffer and never sends input to real applications.
#include "stubs.hpp"
#include "elements.hpp"
#include "util.hpp"
using namespace duet::win;
using namespace mock;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed at line "<<__LINE__<<": "<<#x<<"\n";std::exit(2);}}while(false)
#define YES(x) CHECK((x)==S_OK)
#define STATIC_REF ULONG STDMETHODCALLTYPE AddRef()override{return ++nrefs;} \
    ULONG STDMETHODCALLTYPE Release()override{return --nrefs;} ULONG nrefs=1;
#define AS(T) if(id==IID_##T){*out=static_cast<T*>(this);AddRef();return S_OK;}

struct Manager final:StubITfThreadMgr,StubITfKeystrokeMgr,ITfSource,ITfUIElementMgr {
    STATIC_REF
    Ptr<ITfKeyEventSink> sink;
    Ptr<ITfThreadMgrEventSink> doc;
    Ptr<ITfThreadFocusSink> focus;
    Ptr<ListBehavior> list;
    bool custom=false;
    int updates=0;
    HRESULT STDMETHODCALLTYPE BeginUIElement(ITfUIElement *element,BOOL *show,DWORD *id)override{
        CHECK(!list&&list.query(element,ListBehaviorId));*show=!custom;*id=103;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateUIElement(DWORD id)override{
        CHECK(id==103&&list);updates++;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE EndUIElement(DWORD id)override{
        CHECK(id==103&&list);list.reset();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetUIElement(DWORD,ITfUIElement**)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumUIElements(IEnumTfUIElements**)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out)override{
        if(id==IID_IUnknown){*out=static_cast<ITfThreadMgr*>(this);AddRef();return S_OK;}
        AS(ITfThreadMgr) AS(ITfKeystrokeMgr) AS(ITfSource) AS(ITfUIElementMgr)
        *out=nullptr;return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE AdviseKeyEventSink(TfClientId tid,ITfKeyEventSink *s,BOOL foreground)override{
        CHECK(tid==21&&foreground);sink=Ptr<ITfKeyEventSink>(s);
        return s->OnSetFocus(TRUE);
    }
    HRESULT STDMETHODCALLTYPE UnadviseKeyEventSink(TfClientId)override{sink.reset();return S_OK;}
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID id,IUnknown *s,DWORD *cookie)override {
        if(id==IID_ITfThreadMgrEventSink&&doc.query(s,id)){*cookie=1;return S_OK;}
        if(id==IID_ITfThreadFocusSink&&focus.query(s,id)){*cookie=2;return S_OK;}
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(DWORD cookie)override{
        if(cookie==1)doc.reset();else if(cookie==2)focus.reset();else return E_INVALIDARG;
        return S_OK;
    }
};
struct Store;
struct Range final:StubITfRange {
    ULONG refs=1;
    Store *doc;size_t a,b;
    Range(Store *d,size_t x,size_t y):doc(d),a(x),b(y){}
    DUET_SINGLE(ITfRange)
    HRESULT STDMETHODCALLTYPE Clone(ITfRange **p)override{*p=new Range(doc,a,b);return S_OK;}
    HRESULT STDMETHODCALLTYPE SetText(TfEditCookie ec,DWORD,const WCHAR *s,LONG n)override;
    HRESULT STDMETHODCALLTYPE ShiftStart(TfEditCookie,LONG,LONG*,const TF_HALTCOND*)override;
    HRESULT STDMETHODCALLTYPE GetText(TfEditCookie,DWORD,WCHAR*,ULONG,ULONG*)override;
    HRESULT STDMETHODCALLTYPE SetGravity(TfEditCookie,TfGravity,TfGravity)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE IsEmpty(TfEditCookie,BOOL *empty)override{*empty=a==b;return S_OK;}
    HRESULT STDMETHODCALLTYPE Collapse(TfEditCookie,TfAnchor edge)override{
        if(edge==TF_ANCHOR_END)a=b;else b=a;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsEqualEnd(TfEditCookie,ITfRange *other,TfAnchor edge,BOOL *same)override{
        auto r=static_cast<Range*>(other);
        *same=r->doc==doc&&b==(edge==TF_ANCHOR_END?r->b:r->a);return S_OK;
    }
};
struct Record final:StubITfEditRecord{
    STATIC_REF
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out)override{AS(ITfEditRecord) *out=nullptr;return E_NOINTERFACE;}
    HRESULT STDMETHODCALLTYPE GetSelectionStatus(BOOL *moved)override{*moved=TRUE;return S_OK;}
};
struct Store final:StubITfContext,StubITfContextView,StubITfInsertAtSelection,StubITfContextComposition,
    StubITfComposition,StubITfInputScope,StubITfReadOnlyProperty,StubITfCompartmentMgr,StubITfCompartment,ITfSource{
    STATIC_REF
    wstring text;
    size_t start=0,end=0,cursor=0;
    bool readonly=false,blocked=false,refuse=false,failWrite=false;
    InputScope scope=IS_DEFAULT;
    bool markPreviousPrivate=false,checkingPrevious=false,denyRead=false;
    int reads=0;
    ULONG longest=0;
    Ptr<ITfCompositionSink> composition;
    Ptr<ITfTextEditSink> observer;
    Ptr<LayoutSink> layout;
    int top=310;
    bool clipped=false;
    HWND window=nullptr;
    int writes=0;
    int lateEdits=0;
    bool holdCompletion=false;
    Ptr<ITfEditSession> held;
    explicit Store(HWND w):window(w){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out)override{
        if(id==IID_IUnknown){*out=static_cast<ITfContext*>(this);AddRef();return S_OK;}
        AS(ITfContext) AS(ITfContextView) AS(ITfInsertAtSelection) AS(ITfContextComposition)
        AS(ITfComposition) AS(ITfReadOnlyProperty) AS(ITfSource) AS(ITfCompartmentMgr) AS(ITfCompartment)
        if(id==InputScopeId){*out=static_cast<ITfInputScope*>(this);AddRef();return S_OK;}
        *out=nullptr;return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID id,IUnknown* s,DWORD *cookie)override{
        if(id==LayoutSinkId&&layout.query(s,id)){*cookie=6;return S_OK;}
        if(id!=IID_ITfTextEditSink||!observer.query(s,id))return E_NOINTERFACE;
        *cookie=5;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(DWORD cookie)override{
        if(cookie==6){layout.reset();return S_OK;}
        CHECK(cookie==5);observer.reset();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCompartment(REFGUID,ITfCompartment **value)override{*value=this;AddRef();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetValue(VARIANT *v)override{v->vt=VT_I4;v->lVal=blocked;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetStatus(TF_STATUS *s)override{*s={};s->dwDynamicFlags=readonly?TF_SD_READONLY:0;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetAppProperty(REFGUID what,ITfReadOnlyProperty **property)override{
        CHECK(what==InputScopeProp);*property=this;AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetValue(TfEditCookie,ITfRange *where,VARIANT *v)override {
        auto r=static_cast<Range*>(where);
        checkingPrevious=r->b>r->a;
        v->vt=VT_UNKNOWN;v->punkVal=static_cast<ITfInputScope*>(this);AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetInputScopes(InputScope** p,UINT* n) override {
        *p=(InputScope*)CoTaskMemAlloc(sizeof(InputScope));
        **p=markPreviousPrivate&&checkingPrevious?IS_PRIVATE:scope;*n=1;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE RequestEditSession(TfClientId tid,ITfEditSession *session,DWORD flags,HRESULT *result)override{
        CHECK(tid==21);
        if(refuse){*result=TF_E_SYNCHRONOUS;return E_FAIL;}
        if(flags==(TF_ES_ASYNCDONTCARE|TF_ES_READWRITE)&&composition){
            ++lateEdits;
            if(holdCompletion){
                CHECK(!held);
                held=Ptr<ITfEditSession>(session);*result=TF_S_ASYNC;
                return S_OK;
            }
        }
        *result=session->DoEditSession((flags&TF_ES_READWRITE)==TF_ES_READWRITE?94:92);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(TfEditCookie,ULONG,ULONG,TF_SELECTION *sel,ULONG *n)override {
        *n=1;sel[0]={new Range(this,cursor,cursor),{TF_AE_NONE,FALSE}};return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSelection(TfEditCookie cookie,ULONG n,const TF_SELECTION *s)override {
        CHECK(n==1&&cookie==94);auto r=static_cast<Range*>(s[0].range);
        CHECK(r->a==r->b);cursor=r->b;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetActiveView(ITfContextView **out) override {*out=this;AddRef();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TfEditCookie,ITfRange*,RECT *r,BOOL *clipped)override {
        *r={260,top,261,top+25};*clipped=this->clipped;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetWnd(HWND* w)override{*w=window;return S_OK;}
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(TfEditCookie ec,DWORD flags,const WCHAR*,LONG n,ITfRange **out)override {
        CHECK(ec==94&&flags==TF_IAS_QUERYONLY&&!n);*out=new Range(this,cursor,cursor);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE StartComposition(TfEditCookie ec,ITfRange* range,ITfCompositionSink* sink,ITfComposition** out)override{
        CHECK(ec==94&&!composition);
        start=static_cast<Range*>(range)->a;end=static_cast<Range*>(range)->b;
        composition=Ptr<ITfCompositionSink>(sink);*out=this;AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRange(ITfRange **out)override{
        if(!composition)return TF_E_DISCONNECTED;
        *out=new Range(this,start,end);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE EndComposition(TfEditCookie ec)override{
        CHECK(ec==94);auto sink=std::move(composition);
        if(sink)sink->OnCompositionTerminated(ec,this);
        return S_OK;
    }
    void move(size_t to){
        CHECK(to<=text.size());cursor=to;
        if(observer){Record e;observer->OnEndEdit(this,92,&e);}
    }
};
HRESULT Range::ShiftStart(TfEditCookie,LONG request,LONG *moved,const TF_HALTCOND *stop){
    CHECK(a==b&&request==-Nearby::MaxUnits&&stop&&stop->dwFlags==TF_HF_OBJECT);
    if(doc->denyRead)return E_ACCESSDENIED;
    *moved=-(LONG)std::min<size_t>(a,(size_t)-request);a-=(size_t)-*moved;return S_OK;
}
HRESULT Range::GetText(TfEditCookie,DWORD flags,WCHAR *s,ULONG limit,ULONG *n) {
    CHECK(!doc->denyRead&&!doc->markPreviousPrivate&&doc->scope==IS_DEFAULT);
    CHECK(b<=doc->cursor&&(!doc->composition||b<=doc->start));
    CHECK(flags==0&&a<=b&&limit<=Nearby::MaxUnits&&limit==b-a);
    *n=(ULONG)doc->text.copy(s,limit,a);doc->reads++;doc->longest=std::max(doc->longest,*n);
    return S_OK;
}
HRESULT Range::SetText(TfEditCookie ec,DWORD,const WCHAR *s,LONG n) {
    CHECK(ec==94&&n>=0&&doc->composition&&a==doc->start&&b==doc->end&&a<=b&&b<=doc->text.size());
    if(doc->failWrite)return E_FAIL;
    doc->text.replace(a,b-a,s,n);doc->writes++;
    b=doc->end=a+n;return S_OK;
}
static void pump(DWORD ms) {
    ULONGLONG stop=GetTickCount64()+ms;
    MSG message;
    do{
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
        Sleep(3);
    }while(GetTickCount64()<stop);
}
static bool key(Manager& m,Store& d,DWORD vk,bool shift=false,bool ctrl=false) {
    BYTE state[256]={};GetKeyboardState(state);state[VK_CAPITAL]=0;
    state[VK_SHIFT]=shift?128:0;state[VK_CONTROL]=ctrl?128:0;SetKeyboardState(state);
    BOOL used=FALSE,test=FALSE,up=FALSE;
    LPARAM scan=1|(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)<<16);
    YES(m.sink->OnTestKeyDown(&d,vk,scan,&test));
    if(test)YES(m.sink->OnKeyDown(&d,vk,scan,&used));
    YES(m.sink->OnTestKeyUp(&d,vk,scan,&up));
    if(up){BOOL got=FALSE;YES(m.sink->OnKeyUp(&d,vk,scan,&got));CHECK(got);}
    state[VK_SHIFT]=state[VK_CONTROL]=0;SetKeyboardState(state);
    return !!used;
}
static void type(Manager& m,Store& d,const string& chars) {
    for(char c:chars){
        const auto vk=VkKeyScanW((WCHAR)c);
        CHECK(vk!=-1);
        const int before=d.writes;
        if(!key(m,d,vk&255,(vk&0x100)!=0)){
            // What a native host does when TSF lets a printable key through.
            d.text.insert(d.cursor,1,(wchar_t)c);d.cursor++;
        }else if(c==' '&&d.writes==before){
            // A real host dispatches the worker's completion notification.
            for(int i=0;i<300&&d.composition&&d.writes==before;i++)pump(5);
            CHECK(d.writes>before);
        }
    }
}
static HWND popup(){return FindWindowW(L"Duet.Keyboard.Candidates.2fd9b666",nullptr);}
static void shown(){
    for(int i=0;i<250&&(!popup()||!IsWindowVisible(popup()));i++)pump(8);
    CHECK(popup()&&IsWindowVisible(popup()));
}
#include "demo.hpp"
void test(ProcessorEx *processor,HWND owner,bool screenshot) {
    Manager m;Store d(owner),other(owner);
    YES(processor->ActivateEx(&m,21,TF_TMF_SECUREMODE));
    CHECK(!m.sink);YES(processor->Deactivate());
    YES(processor->ActivateEx(&m,21,0));CHECK(m.sink&&m.doc&&m.focus);
    for(auto scope:{IS_PASSWORD,IS_PRIVATE,IS_LOGINNAME,IS_NUMERIC_PASSWORD,IS_ALPHANUMERIC_PIN,
                    IS_NUMERIC_PIN,IS_FILE_FULLFILEPATH,IS_EMAIL_SMTPEMAILADDRESS,IS_URL,IS_NUMBER}){
        d.scope=scope;CHECK(!key(m,d,'A'));
    }
    d.scope=IS_DEFAULT;
    d.readonly=true;CHECK(!key(m,d,'A'));d.readonly=false;
    d.blocked=true;CHECK(!key(m,d,'B'));d.blocked=false;
    d.refuse=true;CHECK(!key(m,d,'C'));d.refuse=false;
    CHECK(!d.writes&&!d.composition);
    std::cout<<"Private, password, PIN, URL, read-only, disabled and unavailable fields passed\n";
    auto clear=[&](){
        m.focus->OnKillThreadFocus();CHECK(!d.composition);
        m.focus->OnSetThreadFocus();d.text.clear();d.cursor=0;
    };
    auto expect=[&](const wchar_t *text){
        if(d.text!=text){std::cerr<<"Expected ["<<bytes(text)<<"] got ["<<bytes(d.text)<<"]\n";std::exit(1);}
    };
    type(m,d,"wodefajiao");expect(L"wodefajiao");CHECK(d.composition);
    auto settled=[&](const wstring& target){
        for(int i=0;i<330&&d.text!=target;i++)pump(6);
        expect(target.c_str());
        CHECK(!m.list&&!IsWindowVisible(popup())&&GetFocus()==owner);
    };
    settled(L"我的发胶");
    CHECK(key(m,d,VK_F2));shown();CHECK(GetFocus()==owner);
    if(screenshot){std::cout<<"FIRST\n"<<std::flush;pump(900);}
    CHECK(d.layout&&m.list&&m.updates);
    RECT before{},after{};
    GetWindowRect(popup(),&before);d.top+=75;
    YES(d.layout->OnLayoutChange(&d,1,&d));pump(30);
    GetWindowRect(popup(),&after);CHECK(after.top==before.top+75);
    d.clipped=true;YES(d.layout->OnLayoutChange(&d,1,&d));pump(20);CHECK(!IsWindowVisible(popup()));
    d.clipped=false;YES(d.layout->OnLayoutChange(&d,1,&d));shown();
    CHECK(key(m,d,VK_DOWN));
    CHECK(key(m,d,VK_RETURN));expect(L"我的发酵");CHECK(!d.composition&&!IsWindowVisible(popup()));
    clear();
    type(m,d,"wodefajiao");CHECK(key(m,d,VK_F2));shown();
    RECT pane{};GetClientRect(popup(),&pane);
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(32,pane.bottom*2/3));
    expect(L"我的发胶");CHECK(!d.composition);
    clear();
    auto preset=[&](wstring text){clear();d.text=std::move(text);d.cursor=d.text.size();d.reads=0;};
    BSTR nameOfChoice=nullptr;
    const wstring lang=L"我们研究英语口语和地方方言。\r\n先说一个常见的";
    preset(lang);type(m,d,"liyu");CHECK(key(m,d,VK_F2));shown();CHECK(d.reads==1);
    if(screenshot){std::cout<<"SCREENSHOT\n"<<std::flush;pump(1700);}
    YES(m.list->GetString(0,&nameOfChoice));
    CHECK(wstring(nameOfChoice)==L"俚语");SysFreeString(nameOfChoice);
    CHECK(key(m,d,VK_RETURN));expect((lang+L"俚语").c_str());
    for(const auto& item:std::vector<std::pair<wstring,wstring>>{
        {L"今天早上去鱼塘钓鱼。\r\n",L"鲤鱼"},
        {L"本次国事访问安排了隆重的接待和国宴。\r\n",L"礼遇"},
        {L"专家分析了这项政策的好处和益处。\r\n",L"利于"},
        {L"先前聊过鲤鱼养殖。\r\n后来改为研究英语口语和地方方言。\r\n",L"俚语"}}){
        preset(item.first);type(m,d,"liyu");settled(item.first+item.second);CHECK(key(m,d,VK_F2));shown();
        CHECK(m.list&&d.reads==1);
        UINT total=0;YES(m.list->GetCount(&total));CHECK(total>=5);
        std::vector<wstring> options;
        for(UINT i=0;i<total;i++){
            BSTR v=nullptr;YES(m.list->GetString(i,&v));
            options.emplace_back(v);SysFreeString(v);
        }
        for(const auto* w:{L"鲤鱼",L"礼遇",L"利于",L"俚语",L"liyu"})
            CHECK(std::find(options.begin(),options.end(),w)!=options.end());
        CHECK(options.front()==item.second);
        CHECK(key(m,d,VK_RETURN));expect((item.first+item.second).c_str());
    }
    // Exercise both controls and restore the original setting.
    preset(L"我们聊天时用了许多英语口语和方言。\r\n");
    type(m,d,"liyu");CHECK(key(m,d,VK_F2));shown();
    GetClientRect(popup(),&pane);
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(pane.right-45,18));
    shown();CHECK(d.reads==1);
    YES(m.list->GetString(0,&nameOfChoice));
    CHECK(wstring(nameOfChoice)==L"鲤鱼");SysFreeString(nameOfChoice);
    CHECK(key(m,d,VK_RETURN));
    preset(lang);type(m,d,"liyu");CHECK(key(m,d,VK_F2));shown();CHECK(!d.reads);
    CHECK(!key(m,d,VK_CONTROL,false,true));
    CHECK(!key(m,d,VK_SHIFT,true,true));CHECK(d.composition&&!d.reads);
    CHECK(key(m,d,VK_F12,true,true));shown();CHECK(d.reads==1);
    CHECK(key(m,d,VK_RETURN));expect((lang+L"俚语").c_str());
    preset(wstring(4096,L' ')+L"湖边钓鱼。\r\n");
    type(m,d,"liyu ");CHECK(d.longest==Nearby::MaxUnits&&d.reads==1&&ends(d.text,L"鲤鱼"));
    preset(lang);d.markPreviousPrivate=true;
    type(m,d,"nihao ");CHECK(!d.reads);d.markPreviousPrivate=false;
    preset(lang);d.denyRead=true;
    type(m,d,"nihao ");CHECK(!d.reads);d.denyRead=false;
    preset(L"昨天一起研究了英语口语和方言。\r\n");
    type(m,d,"liyuyaozenmefanyi ");expect(L"昨天一起研究了英语口语和方言。\r\n俚语要怎么翻译");
    preset(L"餐厅菜单");d.cursor=0;
    type(m,d,"nihao ");CHECK(!d.reads);expect(L"你好餐厅菜单");
    std::cout<<"Bounded paragraph context, preference switch and no-read fallback passed\n";
    clear();type(m,d,"dahaixianfanxiaochitang");settled(L"大海掀翻小池塘");
    CHECK(!key(m,d,VK_TAB));expect(L"大海掀翻小池塘");CHECK(!d.composition);
    clear();type(m,d,"nihao");settled(L"你好");CHECK(!key(m,d,VK_DOWN));expect(L"你好");
    clear();type(m,d,"dont");settled(L"don't");CHECK(key(m,d,VK_ESCAPE));expect(L"dont");
    clear();type(m,d,"wo");settled(L"我");type(m,d,"xiangdayumaoqiule");settled(L"我想打羽毛球了");
    clear();type(m,d,"she dont like it");settled(L"She doesn't like it");
    CHECK(!key(m,d,VK_RETURN));expect(L"She doesn't like it.");CHECK(!d.composition);
    clear();type(m,d,"he go to school.");expect(L"He goes to school.");
    clear();type(m,d,"i thnk tihs is awsome");settled(L"I think this is awesome");
    clear();type(m,d,"hello,how are you");CHECK(!key(m,d,VK_RETURN));expect(L"Hello, how are you?");
    clear();type(m,d,"nihao,wojintianhenkaixin.");expect(L"你好，我今天很开心。");
    clear();type(m,d,"nihaoma");CHECK(!key(m,d,VK_RETURN));expect(L"你好吗？");
    clear();type(m,d,"i have a apple");settled(L"I have an apple");
    clear();type(m,d,"i dont know  ");expect(L"I don't know. ");
    clear();type(m,d,"dont.com ");expect(L"dont.com ");
    std::cout<<"Silent inline text, natural navigation, Enter, grammar and punctuation passed\n";
    clear();type(m,d,"dahaixianfanxiaochitang ");expect(L"大海掀翻小池塘");
    // Deliver the next character without first pumping any messages.
    clear();type(m,d,"dahaixianfanxiaochitang");CHECK(key(m,d,VK_SPACE));
    type(m,d,"egg ");expect(L"大海掀翻小池塘 egg ");
    // A host may withhold an async edit lock until after focus has moved.
    clear();type(m,d,"liyuyaozenmefanyi");
    d.holdCompletion=true;
    for(int i=0;i<350&&d.composition&&!d.held;i++)pump(5);
    CHECK(d.held);d.holdCompletion=false;
    clear();type(m,d,"dont");
    if(d.held){CHECK(d.held->DoEditSession(94)==S_FALSE);d.held.reset();}
    pump(30);expect(L"dont");CHECK(d.composition);
    std::cout<<"Space handling and focus isolation passed, background edits "<<d.lateEdits<<"\n";
    clear();type(m,d,"dahai xianfan xiaochitang ");expect(L"大海掀翻小池塘");
    clear();type(m,d,"nihao");CHECK(key(m,d,VK_RETURN,true));expect(L"nihao");
    clear();type(m,d,"dont");CHECK(key(m,d,VK_ESCAPE));expect(L"dont");
    clear();type(m,d,"wodefajiae");CHECK(key(m,d,VK_BACK));type(m,d,"o ");expect(L"我的发胶");
    clear();type(m,d,"woxiangdayumaoqiule ");expect(L"我想打羽毛球了");
    clear();type(m,d,"aiyouwoqu ");expect(L"哎呦我去");
    clear();type(m,d,"jinnianwoshiliusuile ");expect(L"今年我十六岁了");
    clear();type(m,d,"wodemingzishi hardy, jinnianwoshiliusuile");settled(L"我的名字是 hardy，今年我十六岁了");
    clear();type(m,d,"wozaixueyingyukouyu,liyu");settled(L"我在学英语口语，俚语");
    clear();type(m,d,"we discussed diplomacy,liyu");settled(L"We discussed diplomacy, 礼遇");
    clear();type(m,d,"I dont want to eat shuijiao ");expect(L"I don't want to eat 水饺");
    clear();type(m,d,"wo xiang da yu mao qiu le ");expect(L"我想打羽毛球了");
    clear();type(m,d,"jinnianwozaofanchideshi egg zhongwuchudeshi ");
    expect(L"今年我早饭吃的是 egg 中午吃的是");
    clear();type(m,d,"nihao, how are you?");expect(L"你好, how are you?");
    clear();type(m,d,"you name it ");expect(L"You name it ");
    clear();type(m,d,"I think shanna should go ");expect(L"I think shanna should go ");
    clear();type(m,d,"We are developiong the app ");expect(L"We are developing the app ");
    clear();type(m,d,"I want to buy fajiao ");expect(L"I want to buy 发胶");
    clear();type(m,d,"I dont want to eat shuijiao ");expect(L"I don't want to eat 水饺");
    clear();type(m,d,"nihao ");CHECK(!key(m,d,VK_PACKET));expect(L"你好 ");
    clear();type(m,d,"nihao ");type(m,d,"woaini ");expect(L"你好我爱你");
    clear();type(m,d,"hi dont@example.com ");expect(L"Hi dont@example.com ");
    clear();type(m,d,"nihao");CHECK(!key(m,d,'C',false,true));expect(L"你好");
    clear();type(m,d,"abc");d.move(0);
    CHECK(!d.composition);type(m,d,"nihao ");expect(L"你好abc");
    clear();type(m,d,"woxiangchi");m.focus->OnKillThreadFocus();
    CHECK(!d.composition);CHECK(!IsWindowVisible(popup()));
    pump(130);CHECK(!IsWindowVisible(popup()));
    m.focus->OnSetThreadFocus();
    type(m,other,"shuijiao ");CHECK(other.text==L"睡觉");
    clear();type(m,d,"ni");d.scope=IS_PASSWORD;CHECK(!key(m,d,'Z'));
    CHECK(d.text==L"ni");d.scope=IS_DEFAULT;
    clear();d.failWrite=true;CHECK(!key(m,d,'X'));CHECK(!d.composition&&d.text.empty());d.failWrite=false;
    clear();
    std::cout<<"Composition, candidate UI, acceptance, literal entry, focus and editing checks passed\n";
    YES(processor->Deactivate());CHECK(!m.sink&&!m.doc&&!m.focus);
    CHECK(d.nrefs==1&&other.nrefs==1&&m.nrefs==1);
    m.custom=true;
    YES(processor->ActivateEx(&m,21,TF_TMF_UIELEMENTENABLEDONLY));
    type(m,d,"wodefajiao");settled(L"我的发胶");CHECK(key(m,d,VK_F2));
    for(int i=0;i<300&&!m.list;i++)pump(10);
    CHECK(m.list&&(!popup()||!IsWindowVisible(popup())));
    Ptr<ListBehavior> stale=m.list;
    UINT n=0,index=0;
    YES(stale->GetCount(&n));CHECK(n>=3);
    BSTR first=nullptr;YES(stale->GetString(0,&first));CHECK(wstring(first)==L"我的发胶");
    SysFreeString(first);
    UINT pages[]={0,1};YES(stale->SetPageIndex(pages,2));
    YES(stale->SetSelection(1));YES(stale->GetSelection(&index));CHECK(index==1);
    YES(stale->GetCurrentPage(&index));CHECK(index==1);
    YES(stale->SetSelection(0));YES(stale->Finalize());expect(L"我的发胶");CHECK(!m.list);
    YES(stale->GetCount(&n));CHECK(!n&&FAILED(stale->Finalize()));
    clear();type(m,d,"nihao");CHECK(key(m,d,VK_F2));
    for(int i=0;i<300&&!m.list;i++)pump(10);
    CHECK(m.list);auto request=m.list;
    YES(request->Abort());CHECK(!m.list);settled(L"你好");
    std::cout<<"Host-rendered candidates, live layout, selection and stale-list checks passed\n";
    YES(processor->Deactivate());
}
int wmain(int argc,WCHAR **argv) {
    if(argc<2)return 64;
    YES(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    std::cout.setf(std::ios::unitbuf);
    auto dll=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    if(!dll)std::cerr<<"LoadLibrary "<<GetLastError()<<"\n";
    CHECK(dll);
    using Create=HRESULT(STDAPICALLTYPE*)(REFCLSID,REFIID,void**);
    using Query=HRESULT(STDAPICALLTYPE*)();
    auto get=reinterpret_cast<Create>(GetProcAddress(dll,"DllGetClassObject"));
    auto unload=reinterpret_cast<Query>(GetProcAddress(dll,"DllCanUnloadNow"));
    CHECK(get&&unload);YES(unload());
    Ptr<IClassFactory> factory;YES(get(ServiceId,IID_IClassFactory,factory.address()));
    Ptr<ProcessorEx> service;
    YES(factory->CreateInstance(nullptr,ProcessorExId,service.address()));
    CHECK(unload()==S_FALSE);
    {
        Ptr<AttributeProvider> attributes;CHECK(attributes.query(service.get(),ProviderId));
        Ptr<IEnumTfDisplayAttributeInfo> seq;YES(attributes->EnumDisplayAttributeInfo(seq.put()));
        Ptr<ITfDisplayAttributeInfo> item;YES(seq->Next(1,item.put(),nullptr));
        TF_DISPLAYATTRIBUTE style{};YES(item->GetAttributeInfo(&style));CHECK(style.lsStyle==TF_LS_NONE);
    }
    auto owner=CreateWindowExW(0,L"EDIT",L"Duet TSF unit test",WS_OVERLAPPEDWINDOW|ES_MULTILINE,
        120,120,920,550,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(owner);ShowWindow(owner,SW_SHOW);SetForegroundWindow(owner);SetFocus(owner);pump(20);
    // Redirect this process's HKCU to a fresh volatile test key. Clicking
    // Context in the integration test must never change the user's setting.
    const auto path=L"Software\\DuetKeyboardTest-"+std::to_wstring(GetCurrentProcessId());
    HKEY sandbox=nullptr;DWORD disposition=0;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_VOLATILE,
                          KEY_ALL_ACCESS,nullptr,&sandbox,&disposition)==ERROR_SUCCESS);
    CHECK(disposition==REG_CREATED_NEW_KEY);
    HKEY temporary=nullptr;
    CHECK(RegCreateKeyExW(sandbox,L"Software\\Duet\\InputMethod",0,nullptr,REG_OPTION_VOLATILE,
                          KEY_ALL_ACCESS,nullptr,&temporary,nullptr)==ERROR_SUCCESS);
    RegCloseKey(temporary);
    if(argc>2&&!_wcsicmp(argv[2],L"dark")){
        CHECK(RegCreateKeyExW(sandbox,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0,nullptr,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,nullptr,&temporary,nullptr)==ERROR_SUCCESS);
        const DWORD useLight=0;
        CHECK(RegSetValueExW(temporary,L"AppsUseLightTheme",0,REG_DWORD,
            reinterpret_cast<const BYTE*>(&useLight),sizeof(useLight))==ERROR_SUCCESS);
        RegCloseKey(temporary);
    }
    CHECK(RegOverridePredefKey(HKEY_CURRENT_USER,sandbox)==ERROR_SUCCESS);
    bool showDemo=argc>2&&!_wcsicmp(argv[2],L"demo");
    if(showDemo)demo::run(service.get(),dll);
    else test(service.get(),owner,argc>2);
    CHECK(RegOverridePredefKey(HKEY_CURRENT_USER,nullptr)==ERROR_SUCCESS);
    DWORD enabled=0,cb=sizeof(enabled);
    if(!showDemo)CHECK(RegGetValueW(sandbox,L"Software\\Duet\\InputMethod",L"UseNearbyText",RRF_RT_REG_DWORD,
                       nullptr,&enabled,&cb)==ERROR_SUCCESS&&enabled==1);
    RegCloseKey(sandbox);
    CHECK(RegDeleteTreeW(HKEY_CURRENT_USER,path.c_str())==ERROR_SUCCESS);
    DestroyWindow(owner);
    service.reset();factory.reset();YES(unload());
    FreeLibrary(dll);CoUninitialize();
    std::cout<<"COM identity, display attributes and DLL lifetime passed\n";
}
