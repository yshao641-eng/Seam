// Drive the actual exported DLL through TSF interfaces. The mock store owns
// exactly one isolated text buffer and never sends input to real applications.
#include <array>
#include "stubs.hpp"
#include "elements.hpp"
#include "util.hpp"
using namespace seam::win;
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
    HWND continuous=nullptr;
    int updates=0;
    HRESULT STDMETHODCALLTYPE BeginUIElement(ITfUIElement *element,BOOL *show,DWORD *id)override{
        CHECK(!list&&list.query(element,ListBehaviorId));*show=!custom;*id=103;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateUIElement(DWORD id)override{
        CHECK(id==103&&list);updates++;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE EndUIElement(DWORD id)override{
        if(continuous)CHECK(IsWindowVisible(continuous));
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
    SEAM_SINGLE(ITfRange)
    HRESULT STDMETHODCALLTYPE Clone(ITfRange **p)override{*p=new Range(doc,a,b);return S_OK;}
    HRESULT STDMETHODCALLTYPE SetText(TfEditCookie ec,DWORD,const WCHAR *s,LONG n)override;
    HRESULT STDMETHODCALLTYPE ShiftStart(TfEditCookie,LONG,LONG*,const TF_HALTCOND*)override;
    HRESULT STDMETHODCALLTYPE GetText(TfEditCookie,DWORD,WCHAR*,ULONG,ULONG*)override;
    HRESULT STDMETHODCALLTYPE SetGravity(TfEditCookie,TfGravity,TfGravity)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE IsEmpty(TfEditCookie,BOOL *empty)override{*empty=a==b;return S_OK;}
    HRESULT STDMETHODCALLTYPE Collapse(TfEditCookie,TfAnchor edge)override{
        if(edge==TF_ANCHOR_END)a=b;else b=a;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsEqualStart(TfEditCookie,ITfRange *other,TfAnchor edge,BOOL *same)override{
        auto r=static_cast<Range*>(other);
        *same=r->doc==doc&&a==(edge==TF_ANCHOR_END?r->b:r->a);return S_OK;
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
    size_t start=0,end=0,cursor=0,highlight=wstring::npos;
    bool readonly=false,blocked=false,refuse=false,failWrite=false;
    InputScope scope=IS_DEFAULT;
    bool alsoPrivate=false;
    bool markPreviousPrivate=false,checkingPrevious=false,denyRead=false;
    int reads=0;
    ULONG longest=0;
    Ptr<ITfCompositionSink> composition;
    Ptr<ITfTextEditSink> observer;
    Ptr<LayoutSink> layout;
    int left=260,top=310,lineHeight=25;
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
        *n=alsoPrivate?2:1;
        *p=(InputScope*)CoTaskMemAlloc(*n*sizeof(InputScope));
        **p=markPreviousPrivate&&checkingPrevious?IS_PRIVATE:scope;
        if(alsoPrivate)(*p)[1]=IS_PRIVATE;
        return S_OK;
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
        *n=1;sel[0]={new Range(this,std::min(highlight,cursor),cursor),{TF_AE_NONE,FALSE}};return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSelection(TfEditCookie cookie,ULONG n,const TF_SELECTION *s)override {
        CHECK(n==1&&cookie==94);auto r=static_cast<Range*>(s[0].range);
        CHECK(r->a==r->b);cursor=r->b;highlight=wstring::npos;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetActiveView(ITfContextView **out) override {*out=this;AddRef();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TfEditCookie,ITfRange*,RECT *r,BOOL *clipped)override {
        *r={left,top,left+1,top+lineHeight};*clipped=this->clipped;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetWnd(HWND* w)override{*w=window;return S_OK;}
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(TfEditCookie ec,DWORD flags,const WCHAR*,LONG n,ITfRange **out)override {
        CHECK(ec==94&&flags==TF_IAS_QUERYONLY&&!n);*out=new Range(this,std::min(highlight,cursor),cursor);return S_OK;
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
    void select(size_t first,size_t last){
        CHECK(first<last&&last<=text.size());
        highlight=first;cursor=last;
        if(observer){Record e;observer->OnEndEdit(this,92,&e);}
    }
    void move(size_t to){
        highlight=wstring::npos;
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
    if(flags==TF_TF_MOVESTART){
        CHECK(a==doc->highlight&&b==doc->cursor&&limit==97&&doc->scope==IS_DEFAULT);
        if(doc->denyRead)return E_ACCESSDENIED;
        *n=(ULONG)doc->text.copy(s,std::min((size_t)limit,b-a),a);
        a+=*n;doc->reads++;return S_OK;
    }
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
// Test and dispatch the two halves separately, like a TSF host. The
// application must receive both actual modifier messages, even on a tap.
static void pressControl(Manager& m,Store& d,DWORD vk=VK_CONTROL,bool repeat=false,bool right=false){
    BYTE state[256]{};GetKeyboardState(state);
    state[VK_CONTROL]=state[(right||vk==VK_RCONTROL)?VK_RCONTROL:VK_LCONTROL]=128;
    SetKeyboardState(state);
    LPARAM info=1|(29<<16)|(right?1<<24:0)|(repeat?1<<30:0);
    BOOL taken=TRUE;
    YES(m.sink->OnTestKeyDown(&d,vk,info,&taken));CHECK(!taken);
}
static bool releaseControl(Manager& m,Store& d,DWORD vk=VK_CONTROL,bool right=false){
    BYTE state[256]{};GetKeyboardState(state);
    state[VK_CONTROL]=state[VK_LCONTROL]=state[VK_RCONTROL]=0;
    SetKeyboardState(state);
    LPARAM info=LPARAM(0xc01d0001u)|(right?1<<24:0);
    BOOL requested=FALSE;
    YES(m.sink->OnTestKeyUp(&d,vk,info,&requested));
    if(requested){
        BOOL taken=TRUE;
        YES(m.sink->OnKeyUp(&d,vk,info,&taken));CHECK(!taken);
    }
    return !!requested;
}
static bool reviewShortcut(Manager& m,Store& d,DWORD vk=VK_CONTROL) {
    pressControl(m,d,vk);return releaseControl(m,d,vk);
}
static void pressShift(Manager& m,Store& d,DWORD vk=VK_SHIFT,bool repeat=false,bool right=false){
    BYTE state[256]{};GetKeyboardState(state);
    right=right||vk==VK_RSHIFT;
    state[VK_SHIFT]=state[right?VK_RSHIFT:VK_LSHIFT]=128;
    SetKeyboardState(state);
    LPARAM info=1|((right?0x36:0x2a)<<16)|(repeat?1<<30:0);
    BOOL taken=TRUE;
    YES(m.sink->OnTestKeyDown(&d,vk,info,&taken));CHECK(!taken);
}
static bool releaseShift(Manager& m,Store& d,DWORD vk=VK_SHIFT,bool right=false){
    BYTE state[256]{};GetKeyboardState(state);
    state[VK_SHIFT]=state[VK_LSHIFT]=state[VK_RSHIFT]=0;
    SetKeyboardState(state);
    LPARAM info=LPARAM(0xc0000001u)|(((right||vk==VK_RSHIFT)?0x36:0x2a)<<16);
    BOOL requested=FALSE;
    YES(m.sink->OnTestKeyUp(&d,vk,info,&requested));
    if(requested){
        BOOL taken=TRUE;YES(m.sink->OnKeyUp(&d,vk,info,&taken));CHECK(!taken);
    }
    return !!requested;
}
static bool tapShift(Manager& m,Store& d,DWORD vk=VK_SHIFT){
    pressShift(m,d,vk);return releaseShift(m,d,vk);
}
static int virtualKey(wchar_t ch){
    auto vk=VkKeyScanW(ch);
    if(vk!=-1)return vk;
    // Some host layouts omit parentheses from the inverse mapping even
    // though Shift+9 and Shift+0 translate correctly. Verify the actual
    // layout without changing a dead-key state or sending system input.
    auto layout=GetKeyboardLayout(0);
    for(int shift=0;shift<=1;++shift){
        BYTE state[256]{};state[VK_SHIFT]=shift?128:0;
        for(UINT key=VK_SPACE;key<=VK_OEM_8;++key){
            wchar_t result[8]{};
            auto scan=MapVirtualKeyExW(key,MAPVK_VK_TO_VSC,layout);
            if(scan&&ToUnicodeEx(key,scan,state,result,8,4,layout)==1&&result[0]==ch)
                return int(key)|(shift<<8);
        }
    }
    std::cerr<<"No key mapping for test character "<<int(ch)<<"\n";return -1;
}
static void type(Manager& m,Store& d,const string& chars) {
    for(char c:chars){
        const auto vk=virtualKey((WCHAR)c);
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
static HWND popup(){return FindWindowW(L"Seam.Keyboard.Candidates.c42dc7aa",nullptr);}
static bool hintVisible(){
    auto win=popup();RECT r{};
    return win&&IsWindowVisible(win)&&GetClientRect(win,&r)&&r.bottom<48;
}
static void shown(){
    for(int i=0;i<250&&(!popup()||!IsWindowVisible(popup())||hintVisible());i++)pump(8);
    CHECK(popup()&&IsWindowVisible(popup())&&!hintVisible());
}
#include "demo.hpp"
void test(ProcessorEx *processor,HWND owner,bool screenshot) {
    Manager m;Store d(owner),other(owner);
    YES(processor->ActivateEx(&m,21,TF_TMF_SECUREMODE));
    CHECK(!m.sink);YES(processor->Deactivate());
    YES(processor->ActivateEx(&m,21,0));CHECK(m.sink&&m.doc&&m.focus);
    for(auto scope:{IS_PASSWORD,IS_PRIVATE,IS_LOGINNAME,IS_NUMERIC_PASSWORD,IS_ALPHANUMERIC_PIN,
                    IS_NUMERIC_PIN,IS_FILE_FULLFILEPATH,IS_EMAIL_SMTPEMAILADDRESS,IS_NUMBER}){
        d.scope=scope;CHECK(!key(m,d,'A'));
    }
    d.scope=IS_DEFAULT;
    d.readonly=true;CHECK(!key(m,d,'A'));d.readonly=false;
    d.blocked=true;CHECK(!key(m,d,'B'));d.blocked=false;
    d.refuse=true;CHECK(!key(m,d,'C'));d.refuse=false;
    CHECK(!d.writes&&!d.composition);
    std::cout<<"Private, password, PIN, email, read-only, disabled and unavailable fields passed\n";
    auto clear=[&](){
        m.focus->OnKillThreadFocus();CHECK(!d.composition);
        m.focus->OnSetThreadFocus();d.text.clear();d.cursor=0;d.highlight=wstring::npos;
    };
    auto expect=[&](const wchar_t *text){
        if(d.text!=text){std::cerr<<"Expected ["<<bytes(text)<<"] got ["<<bytes(d.text)<<"]\n";std::exit(1);}
    };
    type(m,d,"wodefajiao");expect(L"wodefajiao");CHECK(d.composition);
    auto settled=[&](const wstring& target){
        for(int i=0;i<330&&d.text!=target;i++)pump(6);
        expect(target.c_str());
        CHECK(!m.list&&(!IsWindowVisible(popup())||hintVisible())&&GetFocus()==owner);
    };
    settled(L"我的发胶");
    CHECK(hintVisible());
    if(screenshot){std::cout<<"HINT\n"<<std::flush;pump(700);}
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(51,17));
    shown();CHECK(GetFocus()==owner);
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
    type(m,d,"wodefajiao");CHECK(reviewShortcut(m,d));shown();
    RECT pane{};GetClientRect(popup(),&pane);
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(32,pane.bottom-84));
    expect(L"我的发胶");CHECK(!d.composition);
    clear();
    auto preset=[&](wstring text){clear();d.text=std::move(text);d.cursor=d.text.size();d.reads=0;};
    // The location bar is a search box as well as a URL input. Existing
    // contents must never be used as context, including Ctrl+L selection.
    for(auto scope:{IS_URL,IS_SEARCH,IS_SEARCH_INCREMENTAL}){
        d.scope=scope;
        preset(L"https://search.example/existing");d.select(0,d.text.size());
        CHECK(!reviewShortcut(m,d)&&!d.reads);
        type(m,d,"nihao");settled(L"你好");CHECK(!d.reads);
        CHECK(!key(m,d,VK_RETURN));expect(L"你好");CHECK(!d.composition);
        clear();type(m,d,"wojintianhenkaixin");CHECK(!key(m,d,VK_RETURN));
        expect(L"我今天很开心");CHECK(!d.reads);
        clear();type(m,d,"wojintianyoumeeting ");expect(L"我今天有 meeting ");
        type(m,d,"nihao");settled(L"我今天有 meeting 你好");
        clear();type(m,d,"i dont like it");CHECK(!key(m,d,VK_RETURN));expect(L"i dont like it");
        clear();type(m,d,"nihao");settled(L"你好");type(m,d,".com/path?q=woaini");
        expect(L"nihao.com/path?q=woaini");CHECK(!IsWindowVisible(popup()));
        CHECK(!key(m,d,VK_RETURN));CHECK(!d.reads);
        clear();type(m,d,"https://nihao.test/woaini");expect(L"https://nihao.test/woaini");
        clear();type(m,d,"nihao-woaini.net");expect(L"nihao-woaini.net");
        clear();type(m,d,"nihao@example.com");expect(L"nihao@example.com");
        clear();type(m,d,"about:config");expect(L"about:config");
        clear();type(m,d,"nihao.com nihao ");expect(L"nihao.com 你好 ");
        clear();type(m,d,"nihao?");expect(L"你好?");
        clear();type(m,d,"\"nihao\"");expect(L"\"你好\"");
        clear();type(m,d,"site:example.org nihao!");expect(L"site:example.org 你好!");
        clear();type(m,d,"https://example.org/x");CHECK(!key(m,d,VK_BACK));
        d.text.pop_back();--d.cursor;type(m,d,"nihao?search=woaini");
        expect(L"https://example.org/nihao?search=woaini");
        CHECK(!d.reads);clear();d.alsoPrivate=true;CHECK(!key(m,d,'W'));d.alsoPrivate=false;
    }
    clear();d.scope=IS_DEFAULT;
    std::cout<<"URL and search scopes, literal addresses and Enter forwarding passed\n";
    // These are real spaces in the host buffer. The second word can
    // arrive before the worker finishes the first.
    clear();type(m,d,"nihao ");expect(L"你好 ");CHECK(d.cursor==3);
    CHECK(key(m,d,VK_BACK));expect(L"你好");
    clear();type(m,d,"nihao  ");expect(L"你好  ");
    clear();type(m,d,"nihao woaini ");expect(L"你好 我爱你 ");
    clear();type(m,d,"nihaowoaini");settled(L"你好我爱你");
    clear();type(m,d,"nihao");CHECK(key(m,d,VK_SPACE));type(m,d,"woaini ");
    expect(L"你好 我爱你 ");
    clear();type(m,d,"nihao ");type(m,d,"hello ");expect(L"你好 hello ");
    clear();type(m,d,"nihao.");type(m,d," ");expect(L"你好。 ");
    clear();type(m,d,"wo ai ni");settled(L"我 爱 你");
    clear();type(m,d,"nihao");CHECK(key(m,d,VK_F10,true,true));type(m,d," woaini ");expect(L"你好我爱你");
    clear();type(m,d,"nihao ");expect(L"你好");CHECK(key(m,d,VK_F10,true,true));
    clear();type(m,d,"nihao ");expect(L"你好 ");
    for(const auto& pair:std::vector<std::pair<string,wstring>>{
            {"a",L"啊"},{"le",L"了"},{"LE",L"了"},{"a good idea",L"A good idea"},
            {"a logician",L"A logician"},{"(a) apples",L"(a) apples"},
            {"I need a book",L"I need a book"},{"quzikuang",L"取字框"},
            {"zhegequzikuangyoubug",L"这个取字框有 bug"},
            {"quzikuanglidedangezi",L"取字框里的单个字"},
            {"xi'an",L"西安"},{"Xi'an",L"西安"},{"xianshiwodeguxiang",L"西安是我的故乡"},
            {"xi'anshiwodeguxiang",L"西安是我的故乡"},{"I live in Xi'an",L"I live in Xi'an"},
            {"erlinglinglingnianlingshilingfen",L"二零零零年零时零分"}}){
        clear();type(m,d,pair.first);settled(pair.second);
        clear();type(m,d,pair.first+" ");expect((pair.second+L" ").c_str());
    }
    std::cout<<"Isolated particles, English articles, input controls, city spellings and clock time passed\n";
    // The actual panel button and the keyboard shortcut share the same
    // setting. Confirm it takes effect in the following composition.
    clear();type(m,d,"nihao");CHECK(reviewShortcut(m,d));shown();
    GetClientRect(popup(),&pane);
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(pane.right-100,20));
    CHECK(key(m,d,VK_ESCAPE));type(m,d," ");expect(L"你好");
    clear();type(m,d,"nihao");CHECK(reviewShortcut(m,d));shown();
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(pane.right-100,20));
    CHECK(key(m,d,VK_ESCAPE));type(m,d," ");expect(L"你好 ");
    std::cout<<"Physical spaces, deletion, rapid typing and optional joining passed\n";
    BSTR nameOfChoice=nullptr;
    const wstring lang=L"我们研究英语口语和地方方言。\r\n先说一个常见的";
    preset(lang);type(m,d,"liyu");CHECK(reviewShortcut(m,d));shown();CHECK(d.reads==1);
    if(screenshot){std::cout<<"SCREENSHOT\n"<<std::flush;pump(1700);}
    YES(m.list->GetString(0,&nameOfChoice));
    CHECK(wstring(nameOfChoice)==L"俚语");SysFreeString(nameOfChoice);
    CHECK(key(m,d,VK_RETURN));expect((lang+L"俚语").c_str());
    for(const auto& item:std::vector<std::pair<wstring,wstring>>{
        {L"今天早上去鱼塘钓鱼。\r\n",L"鲤鱼"},
        {L"本次国事访问安排了隆重的接待和国宴。\r\n",L"礼遇"},
        {L"专家分析了这项政策的好处和益处。\r\n",L"利于"},
        {L"先前聊过鲤鱼养殖。\r\n后来改为研究英语口语和地方方言。\r\n",L"俚语"}}){
        preset(item.first);type(m,d,"liyu");settled(item.first+item.second);CHECK(reviewShortcut(m,d));shown();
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
    // Even an old disabled preference must not turn off the context model.
    // Its previous shortcut belongs to the host now.
    preset(lang);type(m,d,"liyu");settled(lang+L"俚语");CHECK(d.reads==1);
    pressControl(m,d);
    CHECK(!key(m,d,VK_SHIFT,true,true));CHECK(d.composition);
    CHECK(!key(m,d,VK_F12,true,true));CHECK(!releaseControl(m,d));CHECK(!m.list);
    preset(lang);type(m,d,"liyu");CHECK(reviewShortcut(m,d));shown();CHECK(d.reads==1);
    CHECK(key(m,d,VK_SPACE));expect((lang+L"俚语").c_str());
    preset(wstring(4096,L' ')+L"湖边钓鱼。\r\n");
    type(m,d,"liyu ");CHECK(d.longest==Nearby::MaxUnits&&d.reads==1&&ends(d.text,L"鲤鱼 "));
    preset(lang);d.markPreviousPrivate=true;
    type(m,d,"nihao ");CHECK(!d.reads);d.markPreviousPrivate=false;
    preset(lang);d.denyRead=true;
    type(m,d,"nihao ");CHECK(!d.reads);d.denyRead=false;
    preset(L"昨天一起研究了英语口语和方言。\r\n");
    type(m,d,"liyuyaozenmefanyi ");expect(L"昨天一起研究了英语口语和方言。\r\n俚语要怎么翻译 ");
    preset(L"餐厅菜单");d.cursor=0;
    type(m,d,"nihao ");CHECK(!d.reads);expect(L"你好 餐厅菜单");
    std::cout<<"Always-on bounded context, legacy preference and no-read fallback passed\n";
    // A release must belong to one short, isolated press in this field.
    clear();CHECK(!reviewShortcut(m,d));
    type(m,d,"nihao");settled(L"你好");
    pressControl(m,d);CHECK(!m.list&&d.composition);
    CHECK(releaseControl(m,d));shown();
    CHECK(!releaseControl(m,d));CHECK(m.list);
    CHECK(reviewShortcut(m,d,VK_RCONTROL));CHECK(!m.list);settled(L"你好");
    pressControl(m,d);pressControl(m,d,VK_CONTROL,true);
    CHECK(!releaseControl(m,d));CHECK(!m.list);
    pressControl(m,d);pump(520);CHECK(!releaseControl(m,d));settled(L"你好");
    pressControl(m,d,VK_CONTROL,false,true);CHECK(releaseControl(m,d,VK_CONTROL,true));shown();
    CHECK(reviewShortcut(m,d,VK_LCONTROL));CHECK(!m.list);
    type(m,d,".");expect(L"你好。");
    CHECK(!key(m,d,VK_F2));CHECK(!m.list);
    // Include Ctrl+C during a live composition, then go back to typing.
    clear();type(m,d,"nihao");settled(L"你好");
    pressControl(m,d);CHECK(!key(m,d,'C',false,true));
    CHECK(!releaseControl(m,d));CHECK(!m.list);expect(L"你好");
    clear();type(m,d,"nihao");
    CHECK(key(m,d,VK_SPACE));CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_ESCAPE));expect(L"你好 ");
    preset(L"清风");d.select(0,2);
    CHECK(!key(m,d,VK_F2));
    for(DWORD code:std::array<DWORD,9>{'C','V','A','X','Z','Y',VK_LEFT,VK_RIGHT,VK_OEM_PERIOD}){
        pressControl(m,d);CHECK(!key(m,d,code,false,true));
        CHECK(!releaseControl(m,d));CHECK(!m.list&&!d.reads);
    }
    pressControl(m,d);CHECK(!key(m,d,VK_SHIFT,true,true));CHECK(!releaseControl(m,d));
    pressControl(m,d);CHECK(!key(m,d,VK_MENU,false,true));CHECK(!releaseControl(m,d));
    pressControl(m,d);CHECK(!releaseControl(m,d,VK_RCONTROL));
    for(int other:{VK_LBUTTON,VK_SHIFT,VK_MENU,VK_LWIN,int('A')}){
        BYTE held[256]{};GetKeyboardState(held);held[other]=128;SetKeyboardState(held);
        pressControl(m,d);held[other]=0;SetKeyboardState(held);
        CHECK(!releaseControl(m,d));CHECK(!m.list&&!d.reads);
    }
    pressControl(m,d);m.focus->OnKillThreadFocus();m.focus->OnSetThreadFocus();
    CHECK(!releaseControl(m,d));CHECK(!m.list&&!d.reads);
    pressControl(m,d);d.select(1,2);releaseControl(m,d);CHECK(!m.list&&!d.reads);
    d.select(0,2);pressControl(m,d);d.scope=IS_PASSWORD;
    releaseControl(m,d);CHECK(!m.list&&!d.reads);d.scope=IS_DEFAULT;
    CHECK(reviewShortcut(m,d));shown();CHECK(reviewShortcut(m,d));CHECK(!m.list);
    expect(L"清风");
    std::cout<<"Ctrl tap, hold, shortcuts, repeat, focus, scope and balanced release passed\n";
    // Shift accepts the live result. It must never open a panel, read an
    // inactive selection, toggle the language, submit a form or insert a gap.
    preset(L"清风");d.select(0,2);CHECK(!tapShift(m,d)&&!d.reads&&!m.list);
    clear();type(m,d,"nihao");settled(L"你好");CHECK(hintVisible());
    CHECK(tapShift(m,d));expect(L"你好");CHECK(!d.composition&&!IsWindowVisible(popup()));
    type(m,d,"woaini");CHECK(tapShift(m,d,VK_RSHIFT));expect(L"你好我爱你");
    pump(210);CHECK(!d.composition&&!m.list&&!IsWindowVisible(popup())&&GetFocus()==owner);
    clear();type(m,d,"a ");CHECK(tapShift(m,d,VK_LSHIFT));expect(L"啊 ");CHECK(!d.composition);
    clear();type(m,d,"xi'anshiwodeguxiang");CHECK(key(m,d,VK_SPACE));
    pressShift(m,d,VK_SHIFT,false,true);CHECK(releaseShift(m,d,VK_SHIFT,true));
    expect(L"西安是我的故乡 ");CHECK(!d.composition&&!IsWindowVisible(popup()));
    clear();type(m,d,"nihao");pressShift(m,d);pressShift(m,d,VK_SHIFT,true);
    CHECK(!releaseShift(m,d)&&d.composition);
    pressShift(m,d);pump(500);CHECK(!releaseShift(m,d)&&d.composition);
    pressShift(m,d);CHECK(!releaseShift(m,d,VK_RSHIFT)&&d.composition);
    pressShift(m,d);CHECK(key(m,d,VK_SPACE,true));CHECK(!releaseShift(m,d));
    expect(L"你好 ");CHECK(!d.composition);
    clear();type(m,d,"i");pressShift(m,d);CHECK(key(m,d,'P',true));
    CHECK(!releaseShift(m,d)&&d.composition);type(m,d,"hone");
    CHECK(tapShift(m,d));expect(L"iPhone");CHECK(!d.composition);
    clear();type(m,d,"nihao");pressShift(m,d);m.focus->OnKillThreadFocus();
    m.focus->OnSetThreadFocus();CHECK(!releaseShift(m,d)&&!d.composition&&!m.list);
    clear();type(m,d,"nihao");pressShift(m,d);d.scope=IS_PASSWORD;
    int writes=d.writes;releaseShift(m,d);CHECK(writes==d.writes&&!m.list);d.scope=IS_DEFAULT;
    clear();type(m,d,"nihao");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_F3));CHECK(!tapShift(m,d)&&IsWindowVisible(popup()));
    CHECK(key(m,d,VK_ESCAPE));CHECK(tapShift(m,d));expect(L"你好");
    std::cout<<"Shift tap, immediate commit, pending space, uppercase, repeat and focus passed\n";
    // A valid English spelling should still offer the corresponding Chinese
    // reading, both live and when revisiting text in the document.
    clear();type(m,d,"shade");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_DOWN));
    if(screenshot){std::cout<<"SHADE\n"<<std::flush;pump(940);}
    CHECK(key(m,d,VK_SPACE));expect(L"啥的");CHECK(!d.composition&&!m.list);
    clear();type(m,d,"shade ");expect(L"Shade ");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_DOWN));CHECK(tapShift(m,d));expect(L"啥的 ");
    preset(L"我说的是Shade。");d.select(4,9);CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_DOWN));CHECK(key(m,d,VK_SPACE));expect(L"我说的是啥的。");
    clear();type(m,d,"I like the shade");CHECK(tapShift(m,d));expect(L"I like the shade");
    std::cout<<"English defaults and Chinese alternatives for overlapping spellings passed\n";
    // Reopen a converted word after a boundary. Keep the terminal mark,
    // surrounding text and focus in the host.
    clear();CHECK(!reviewShortcut(m,d));
    type(m,d,"wodefajiao ");expect(L"我的发胶 ");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_DOWN));CHECK(key(m,d,VK_RETURN));expect(L"我的发酵 ");
    CHECK(!d.composition&&GetFocus()==owner);
    clear();type(m,d,"wodefajiao.");expect(L"我的发胶。");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_DOWN));CHECK(key(m,d,VK_RETURN));expect(L"我的发酵。");
    clear();type(m,d,"dont");settled(L"don't");CHECK(hintVisible());
    CHECK(key(m,d,VK_F11,true,true));CHECK(!IsWindowVisible(popup()));
    clear();type(m,d,"nihao");settled(L"你好");CHECK(!IsWindowVisible(popup()));
    CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_ESCAPE));settled(L"你好");
    CHECK(key(m,d,VK_F11,true,true));CHECK(hintVisible());
    clear();type(m,d,"generally");pump(250);expect(L"generally");CHECK(!IsWindowVisible(popup()));
    // A deferred spelling hint may follow a burst of keys, but can never
    // reappear after the user leaves a field or turns off the hint.
    clear();type(m,d,"nihao");settled(L"你好");CHECK(hintVisible());
    RECT tiny{};CHECK(GetClientRect(popup(),&tiny));
    type(m,d,"woxiangyaoqushanghaigongzuojintianwomenzaiyijiaxiaodianlichizaofan");
    pump(55);RECT hintBox{};
    CHECK(hintVisible()&&GetClientRect(popup(),&hintBox)&&hintBox.right==tiny.right&&hintBox.bottom==tiny.bottom);
    if(screenshot){std::cout<<"LONG\n"<<std::flush;pump(900);}
    type(m,d,"ranhou");clear();pump(55);CHECK(!IsWindowVisible(popup()));
    // Idle dismissal should leave the active word editable, and a late
    // layout change must not bring the hint back without a new keystroke.
    type(m,d,"nihao");settled(L"你好");CHECK(hintVisible());
    pump(2800);CHECK(d.composition&&!IsWindowVisible(popup()));
    if(d.layout)d.layout->OnLayoutChange(&d,1,&d);
    pump(90);CHECK(!IsWindowVisible(popup()));
    type(m,d,"ma");settled(L"你好吗");CHECK(hintVisible());
    CHECK(tapShift(m,d));expect(L"你好吗");CHECK(!IsWindowVisible(popup()));
    clear();
    type(m,d,"nihao");settled(L"你好");type(m,d,"ni");
    CHECK(key(m,d,VK_F11,true,true));pump(55);CHECK(!IsWindowVisible(popup()));
    CHECK(key(m,d,VK_F11,true,true));

    // An uncommon name can be built from character readings whether or
    // not the complete name exists in a word list.
    auto selectName=[&](){
        preset(L"刚才说的清风到了");
        auto pos=d.text.find(L"清风");CHECK(pos!=wstring::npos);
        d.select(pos,pos+2);
    };
    auto pickText=[&](const wstring& wanted){
        CHECK(m.list);
        UINT total=0;YES(m.list->GetCount(&total));CHECK(total>1);
        for(UINT i=0;i<total;i++){
            BSTR v=nullptr;YES(m.list->GetString(i,&v));
            auto match=wstring(v)==wanted;SysFreeString(v);
            if(match){
                CHECK(key(m,d,VK_HOME));
                for(UINT j=0;j<i;j++)CHECK(key(m,d,VK_DOWN));
                CHECK(key(m,d,VK_RETURN));return;
            }
        }
        std::cerr<<"Missing choice "<<bytes(wanted)<<"\n";std::exit(1);
    };
    auto pick=[&](wchar_t c){pickText(wstring(1,c));};
    auto clickFooter=[&](int x){
        CHECK(GetClientRect(popup(),&pane));
        SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(x<0?pane.right+x:x,pane.bottom-27));
    };
    selectName();CHECK(reviewShortcut(m,d));shown();CHECK(GetFocus()==owner&&!d.composition);
    CHECK(key(m,d,VK_RIGHT));pick(L'青');shown();
    if(screenshot){std::cout<<"CHARS\n"<<std::flush;pump(1100);}
    pick(L'峰');expect(L"刚才说的清风到了");
    CHECK(key(m,d,VK_RETURN,false,true));expect(L"刚才说的青峰到了");
    CHECK(!m.list&&!d.composition&&GetFocus()==owner);
    clear();type(m,d,"qingfeng");settled(L"清风");
    CHECK(reviewShortcut(m,d));shown();
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(30,56));pick(L'青');pick(L'峰');
    clickFooter(247);clickFooter(-48);expect(L"青峰");CHECK(!d.composition);
    clear();type(m,d,"qingfeng");settled(L"青峰");CHECK(reviewShortcut(m,d));shown();
    if(screenshot){std::cout<<"SAVED\n"<<std::flush;pump(950);}
    clickFooter(247);clickFooter(-48);expect(L"青峰");
    clear();type(m,d,"qingfeng ");expect(L"清风 ");

    // A correction may require several different alternatives. The draft
    // must stay in the panel until Apply, and Esc must abandon all of it.
    auto selectPhrase=[&](){
        preset(L"之前，水母老是发育。 之后");d.select(3,11);
        CHECK(reviewShortcut(m,d));shown();CHECK(GetFocus()==owner&&!d.composition);
    };
    selectPhrase();
    CHECK(key(m,d,VK_RIGHT));pickText(L"水木");
    CHECK(key(m,d,VK_RIGHT));pickText(L"法语");
    CHECK(key(m,d,VK_LEFT));pickText(L"老师");
    expect(L"之前，水母老是发育。 之后");CHECK(key(m,d,VK_ESCAPE));CHECK(!m.list);
    expect(L"之前，水母老是发育。 之后");
    selectPhrase();
    CHECK(key(m,d,VK_LEFT));pickText(L"法语");
    CHECK(key(m,d,VK_ESCAPE));expect(L"之前，水母老是发育。 之后");
    // Complete a real correction with one key at a time.
    selectPhrase();CHECK(key(m,d,VK_RIGHT));
    for(int i=0;i<3;i++)CHECK(key(m,d,VK_SPACE));
    expect(L"之前，水母老是发育。 之后");
    CHECK(reviewShortcut(m,d));expect(L"之前，水木老师法语。 之后");CHECK(!m.list);
    selectPhrase();CHECK(key(m,d,VK_RIGHT));CHECK(key(m,d,VK_SPACE));
    CHECK(tapShift(m,d));expect(L"之前，水木老是发育。 之后");CHECK(!m.list);
    // Drag across two whole words in the middle of an existing sentence.
    // The correction needs no new spelling and must not affect 水木.
    preset(L"之前，水木老是发育。 之后");d.select(3,11);
    CHECK(reviewShortcut(m,d));shown();
    SendMessageW(popup(),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(96,58));
    SendMessageW(popup(),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(214,58));
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(214,58));
    if(screenshot){std::cout<<"MULTI\n"<<std::flush;pump(950);}
    CHECK(key(m,d,VK_SPACE));CHECK(tapShift(m,d));
    expect(L"之前，水木老师法语。 之后");CHECK(!m.list);
    selectPhrase();
    m.continuous=popup();
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(44,58));shown();
    pickText(L"水木");pickText(L"老师");
    if(screenshot){std::cout<<"PARTS\n"<<std::flush;pump(1050);}
    // Changing the draft again clears an earlier Remember request.
    clickFooter(245);
    pickText(L"法语");
    m.continuous=nullptr;
    expect(L"之前，水母老是发育。 之后");CHECK(key(m,d,VK_RETURN,false,true));
    expect(L"之前，水木老师法语。 之后");CHECK(!m.list&&!d.composition);
    // Open a live reading after Space, choose three words and explicitly
    // remember the six-character phrase as a single local preference.
    clear();type(m,d,"shuimulaoshifayu ");expect(L"水母老是发育 ");
    CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_RIGHT));
    pickText(L"水木");pickText(L"老师");pickText(L"法语");
    clickFooter(245);CHECK(reviewShortcut(m,d));expect(L"水木老师法语 ");
    clear();type(m,d,"shuimu ");expect(L"水母 ");
    clear();type(m,d,"shuimulaoshifayu ");expect(L"水木老师法语 ");
    clear();type(m,d,"shuimulaoshifayu");settled(L"水木老师法语");
    CHECK(reviewShortcut(m,d));shown();clickFooter(245);clickFooter(-48);
    clear();type(m,d,"shuimulaoshifayu ");expect(L"水母老是发育 ");
    std::cout<<"Individual word edits, cancellation, punctuation, remembering and forgetting passed\n";

    // A real pointer click and left/right navigation must both reach the
    // three single characters shown between the two word tiles.
    auto click=[&](int x,int y){
        auto w=popup();CHECK(IsWindowVisible(w));
        SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(x,y));
        CHECK(GetFocus()==owner&&GetCapture()!=w);
    };
    auto currentWord=[&](const wchar_t* expected){
        CHECK(m.list);BSTR b=nullptr;YES(m.list->GetString(0,&b));
        if(wstring(b)!=expected)std::cerr<<"Active target ["<<bytes(b)<<"] expected ["<<bytes(expected)<<"]\n";
        CHECK(wstring(b)==expected);SysFreeString(b);
    };
    auto clock=[&](){
        preset(L"序，二零零零年龄是零分。终");d.select(2,11);
        CHECK(reviewShortcut(m,d));shown();
    };
    clock();click(176,58);currentWord(L"年");
    CHECK(key(m,d,VK_RIGHT));currentWord(L"龄");
    if(screenshot){std::cout<<"MIDDLE\n"<<std::flush;pump(1000);}
    pick(L'零');currentWord(L"是");pick(L'时');currentWord(L"零分");
    CHECK(reviewShortcut(m,d));expect(L"序，二零零零年零时零分。终");
    clock();click(215,58);currentWord(L"龄");
    CHECK(key(m,d,VK_LEFT));currentWord(L"年");
    click(254,58);currentWord(L"是");
    CHECK(key(m,d,VK_SPACE));currentWord(L"零分");
    CHECK(key(m,d,VK_ESCAPE));expect(L"序，二零零零年龄是零分。终");
    // Drag from the last character back to the first. Neither the editor
    // selection nor any neighbouring text may be changed until acceptance.
    auto dragClock=[&](int start,int end){
        clock();
        SendMessageW(popup(),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(start,58));
        SendMessageW(popup(),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(end,58));
        SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(end,58));
        currentWord(L"龄是");CHECK(GetCapture()!=popup());
    };
    dragClock(215,254);
    if(screenshot){std::cout<<"RANGE\n"<<std::flush;pump(1000);}
    CHECK(key(m,d,VK_SPACE));expect(L"序，二零零零年龄是零分。终");
    CHECK(reviewShortcut(m,d));expect(L"序，二零零零年零时零分。终");
    dragClock(254,215);clickFooter(40);type(m,d,"abc");
    CHECK(key(m,d,VK_RETURN,true));expect(L"序，二零零零年abc零分。终");
    dragClock(254,215);
    clickFooter(40);
    if(screenshot){std::cout<<"UNCHANGED\n"<<std::flush;pump(950);}
    CHECK(!m.list&&IsWindowVisible(popup()));
    CHECK(key(m,d,VK_RETURN));currentWord(L"龄是");
    clickFooter(40);type(m,d,"lingdian");CHECK(key(m,d,VK_RETURN));
    for(int i=0;i<300&&!m.list;i++)pump(8);
    CHECK(m.list);CHECK(key(m,d,VK_SPACE));
    expect(L"序，二零零零年零点零分。终");
    // A pointer over a reading and Space works without clicking.
    selectPhrase();CHECK(key(m,d,VK_RIGHT));currentWord(L"水母");
    CHECK(key(m,d,VK_HOME));
    SendMessageW(popup(),WM_MOUSEMOVE,0,MAKELPARAM(115,135));
    CHECK(key(m,d,VK_SPACE));currentWord(L"老是");
    CHECK(reviewShortcut(m,d));expect(L"之前，水木老是发育。 之后");
    // A second click on a word targets the exact character under the pointer.
    selectPhrase();click(40,58);currentWord(L"水母");click(59,58);currentWord(L"母");
    CHECK(key(m,d,VK_ESCAPE));
    preset(L"线是我的故乡。");d.select(0,6);CHECK(reviewShortcut(m,d));shown();
    click(30,58);currentWord(L"线");pickText(L"西安");
    CHECK(reviewShortcut(m,d));expect(L"西安是我的故乡。");
    std::cout<<"Middle letters, drag spans, spelling boundaries, pointer and Space passed\n";

    // Re-conversion and literal editing, independent of keyboard language.
    clear();type(m,d,"niha");CHECK(reviewShortcut(m,d));shown();
    CHECK(key(m,d,VK_F3));type(m,d,"nihao");CHECK(!m.list&&IsWindowVisible(popup()));
    if(screenshot){std::cout<<"EDIT\n"<<std::flush;pump(950);}
    CHECK(key(m,d,VK_RETURN));for(int i=0;i<300&&!m.list;i++)pump(8);
    CHECK(m.list);CHECK(key(m,d,VK_RETURN));expect(L"你好");
    selectName();CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_F3));
    type(m,d,"generlly");CHECK(key(m,d,VK_HOME));
    for(int i=0;i<5;i++)CHECK(key(m,d,VK_RIGHT));
    type(m,d,"a");CHECK(key(m,d,VK_RETURN,true));expect(L"刚才说的generally到了");
    selectName();CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_F3));
    type(m,d,"new");CHECK(key(m,d,VK_ESCAPE));expect(L"刚才说的清风到了");
    CHECK(!IsWindowVisible(popup())&&!m.list);

    // A previously unconverted Latin run can be retried without retyping.
    preset(L"原文nihao测试");d.select(2,7);CHECK(reviewShortcut(m,d));shown();
    clickFooter(148);
    for(int i=0;i<300&&!m.list;i++)pump(8);
    CHECK(m.list);CHECK(key(m,d,VK_RETURN));expect(L"原文你好测试");
    clear();type(m,d,"wodefajiao");CHECK(reviewShortcut(m,d));CHECK(key(m,d,VK_F3));shown();
    SendMessageW(popup(),WM_LBUTTONUP,0,MAKELPARAM(17,61));
    type(m,d,"a");CHECK(key(m,d,VK_RETURN,true));expect(L"awodefajiao");
    selectName();CHECK(reviewShortcut(m,d));shown();
    d.scope=IS_PRIVATE;CHECK(!key(m,d,VK_DOWN));CHECK(!m.list&&!IsWindowVisible(popup()));d.scope=IS_DEFAULT;
    clear();type(m,d,"nihao");settled(L"你好");d.blocked=true;
    CHECK(!key(m,d,'X')&&!IsWindowVisible(popup()));d.blocked=false;
    // Never replace a stale selection or expose a protected range.
    selectName();CHECK(reviewShortcut(m,d));shown();d.move(0);CHECK(!m.list&&!IsWindowVisible(popup()));
    selectName();CHECK(reviewShortcut(m,d));shown();d.text.replace(d.highlight,2,L"别的");
    CHECK(key(m,d,VK_RETURN));expect(L"刚才说的别的到了");CHECK(!m.list);
    selectName();CHECK(reviewShortcut(m,d));shown();m.focus->OnKillThreadFocus();
    CHECK(!m.list&&!IsWindowVisible(popup()));m.focus->OnSetThreadFocus();
    selectName();d.denyRead=true;reviewShortcut(m,d);CHECK(!m.list&&!d.reads);d.denyRead=false;
    selectName();d.scope=IS_PASSWORD;CHECK(!reviewShortcut(m,d));CHECK(!d.reads);d.scope=IS_DEFAULT;
    preset(wstring(97,L'字'));d.select(0,97);reviewShortcut(m,d);CHECK(!m.list);
    std::cout<<"Original spelling, re-conversion, selection, name recall and stale edit checks passed\n";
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
    // Repeat the legacy decoder and grammar fixtures with joining on.
    clear();type(m,d,"dahaixianfanxiaochitang");CHECK(key(m,d,VK_F10,true,true));
    type(m,d," ");expect(L"大海掀翻小池塘");
    // Deliver the next character without first pumping any messages.
    clear();type(m,d,"dahaixianfanxiaochitang");CHECK(key(m,d,VK_SPACE));
    type(m,d,"egg ");expect(L"大海掀翻小池塘 egg ");
    // A blocked editor may still dispatch both a provisional result and
    // its refinement. Closing review also requests the current reading again.
    // They must share the original held edit and use the latest answer.
    clear();type(m,d,"nihao");d.holdCompletion=true;
    for(int i=0;i<350&&d.composition&&!d.held;i++)pump(5);
    CHECK(d.held);int heldCount=d.lateEdits;
    CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_ESCAPE));
    CHECK(d.lateEdits==heldCount&&d.held&&!m.list);expect(L"nihao");
    d.holdCompletion=false;CHECK(d.held->DoEditSession(94)==S_OK);
    d.held.reset();expect(L"你好");
    // If the host drops a request, a later retry is allowed.
    clear();type(m,d,"nihao");d.holdCompletion=true;
    for(int i=0;i<350&&d.composition&&!d.held;i++)pump(5);
    CHECK(d.held);d.holdCompletion=false;d.held.reset();
    CHECK(reviewShortcut(m,d));shown();CHECK(key(m,d,VK_ESCAPE));settled(L"你好");
    // A host may withhold an async edit lock until after focus has moved.
    clear();type(m,d,"liyuyaozenmefanyi");
    d.holdCompletion=true;
    for(int i=0;i<350&&d.composition&&!d.held;i++)pump(5);
    CHECK(d.held);d.holdCompletion=false;
    clear();type(m,d,"dont");
    if(d.held){CHECK(d.held->DoEditSession(94)==S_FALSE);d.held.reset();}
    pump(30);expect(L"dont");CHECK(d.composition);
    // A protected token, an undecodable stretch or an automatic cut
    // must not make the next input start with a missing letter.
    clear();type(m,d,"`abc nihao ");expect(L"`abc 你好");
    clear();type(m,d,"`dont`nihao ");expect(L"`dont`你好");
    clear();type(m,d,"`x");CHECK(key(m,d,VK_ESCAPE));type(m,d,"nihao ");expect(L"`x你好");
    clear();type(m,d,"wozaibeijingqwertywozaitianjin ");expect(L"我在北京 qwerty 我在天津");
    clear();type(m,d,"zzzzzzzzzzzzzzzzz");CHECK(key(m,d,VK_SPACE));type(m,d,"nihao ");
    CHECK(ends(d.text,L"你好"));
    clear();type(m,d,string(192,'x')+"nihao ");
    expect((wstring(192,L'x')+L"你好").c_str());
    clear();type(m,d,"wojintianyoumeeting");CHECK(key(m,d,VK_SPACE));type(m,d,"nihao ");
    expect(L"我今天有 meeting 你好");
    std::cout<<"Space handling and focus isolation passed, background edits "<<d.lateEdits<<"\n";
    clear();type(m,d,"dahai xianfan xiaochitang ");expect(L"大海掀翻小池塘");
    clear();type(m,d,"nihao");CHECK(key(m,d,VK_RETURN,true));expect(L"nihao");
    clear();type(m,d,"dont");CHECK(key(m,d,VK_ESCAPE));expect(L"dont");
    clear();type(m,d,"wodefajiae");CHECK(key(m,d,VK_BACK));type(m,d,"o ");expect(L"我的发胶");
    clear();type(m,d,"woxiangdayumaoqiule ");expect(L"我想打羽毛球了");
    clear();type(m,d,"aiyouwoqu ");expect(L"哎呦我去");
    clear();type(m,d,"jinnianwoshiliusuile ");expect(L"今年我十六岁了");
    clear();type(m,d,"wodemingzishi morgan, jinnianwoshiliusuile");settled(L"我的名字是 morgan，今年我十六岁了");
    clear();type(m,d,"wojintianyoumeeting");settled(L"我今天有 meeting");
    clear();type(m,d,"nihaohello");settled(L"你好 hello");
    clear();type(m,d,"i lovezhongguo");settled(L"I love 中国");
    clear();type(m,d,"wozaiMicrosoftWordlidazi");settled(L"我在 Microsoft Word 里打字");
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
    clear();type(m,d,"woxiangchi");CHECK(key(m,d,VK_F10,true,true));m.focus->OnKillThreadFocus();
    CHECK(!d.composition);CHECK(!IsWindowVisible(popup()));
    pump(130);CHECK(!IsWindowVisible(popup()));
    m.focus->OnSetThreadFocus();
    type(m,other,"shuijiao ");CHECK(other.text==L"睡觉 ");
    clear();type(m,d,"ni");d.scope=IS_PASSWORD;CHECK(!key(m,d,'Z'));
    CHECK(d.text==L"ni");d.scope=IS_DEFAULT;
    clear();d.failWrite=true;CHECK(!key(m,d,'X'));CHECK(!d.composition&&d.text.empty());d.failWrite=false;
    clear();
    std::cout<<"Composition, candidate UI, acceptance, literal entry, focus and editing checks passed\n";
    YES(processor->Deactivate());CHECK(!m.sink&&!m.doc&&!m.focus);
    CHECK(d.nrefs==1&&other.nrefs==1&&m.nrefs==1);
    m.custom=true;
    YES(processor->ActivateEx(&m,21,TF_TMF_UIELEMENTENABLEDONLY));
    type(m,d,"wodefajiao");settled(L"我的发胶");CHECK(reviewShortcut(m,d));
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
    // A host which renders its own candidates can edit individual words
    // without needing the local panel. Each new list retires the old one.
    preset(L"水母老是发育");d.select(0,6);CHECK(reviewShortcut(m,d));CHECK(m.list);
    CHECK(key(m,d,VK_F4));auto wordList=m.list;
    pickText(L"水木");YES(wordList->GetCount(&n));CHECK(!n&&FAILED(wordList->Finalize()));
    pickText(L"老师");pickText(L"法语");
    CHECK(key(m,d,VK_RETURN,false,true));expect(L"水木老师法语");CHECK(!m.list);
    clear();type(m,d,"nihao");CHECK(reviewShortcut(m,d));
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
    auto owner=CreateWindowExW(0,L"EDIT",L"Seam TSF unit test",WS_OVERLAPPEDWINDOW|ES_MULTILINE,
        120,120,920,550,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(owner);ShowWindow(owner,SW_SHOW);SetForegroundWindow(owner);SetFocus(owner);pump(20);
    // Redirect preferences and saved words to a fresh volatile key.
    const auto path=L"Software\\SeamKeyboardTest-"+std::to_wstring(GetCurrentProcessId());
    HKEY sandbox=nullptr;DWORD disposition=0;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_VOLATILE,
                          KEY_ALL_ACCESS,nullptr,&sandbox,&disposition)==ERROR_SUCCESS);
    CHECK(disposition==REG_CREATED_NEW_KEY);
    HKEY temporary=nullptr;
    CHECK(RegCreateKeyExW(sandbox,L"Software\\Seam\\InputMethod",0,nullptr,REG_OPTION_VOLATILE,
                          KEY_ALL_ACCESS,nullptr,&temporary,nullptr)==ERROR_SUCCESS);
    const DWORD legacy=0;
    CHECK(RegSetValueExW(temporary,L"UseNearbyText",0,REG_DWORD,
        reinterpret_cast<const BYTE*>(&legacy),sizeof(legacy))==ERROR_SUCCESS);
    RegCloseKey(temporary);
    CHECK(RegCreateKeyExW(sandbox,L"Software\\Seam\\InputMethod\\Names",0,nullptr,REG_OPTION_VOLATILE,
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
    if(!showDemo)CHECK(RegGetValueW(sandbox,L"Software\\Seam\\InputMethod",L"UseNearbyText",RRF_RT_REG_DWORD,
                       nullptr,&enabled,&cb)==ERROR_SUCCESS&&enabled==legacy);
    RegCloseKey(sandbox);
    CHECK(RegDeleteTreeW(HKEY_CURRENT_USER,path.c_str())==ERROR_SUCCESS);
    DestroyWindow(owner);
    service.reset();factory.reset();YES(unload());
    FreeLibrary(dll);CoUninitialize();
    std::cout<<"COM identity, display attributes and DLL lifetime passed\n";
}
