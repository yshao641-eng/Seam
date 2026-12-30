#include "candidates.hpp"
#include "elements.hpp"

namespace duet::win {
namespace {
bool down(int key){return (GetKeyState(key)&0x8000)!=0;}
bool compartment(ITfContext *context,const GUID& id){
    Ptr<ITfCompartmentMgr> mgr;
    Ptr<ITfCompartment> value;
    if(!mgr.query(context,IID_ITfCompartmentMgr)||
       FAILED(mgr->GetCompartment(id,value.put()))||!value)return false;
    VARIANT var;VariantInit(&var);
    bool blocked=SUCCEEDED(value->GetValue(&var))&&
        ((var.vt==VT_I4&&var.lVal!=0)||(var.vt==VT_BOOL&&var.boolVal));
    VariantClear(&var);
    return blocked;
}
bool sensitive(InputScope scope) {
    switch(scope){
        case IS_PASSWORD:case IS_NUMERIC_PASSWORD:case IS_NUMERIC_PIN:
        case IS_ALPHANUMERIC_PIN:case IS_ALPHANUMERIC_PIN_SET:case IS_PRIVATE:
        case IS_LOGINNAME:case IS_URL:case IS_FILE_FULLFILEPATH:case IS_FILE_FILENAME:
        case IS_EMAIL_USERNAME:case IS_EMAIL_SMTPEMAILADDRESS:case IS_EMAILNAME_OR_ADDRESS:
        case IS_DIGITS:case IS_NUMBER:case IS_NUMBER_FULLWIDTH:case IS_CURRENCY_AMOUNT:
        case IS_TELEPHONE_FULLTELEPHONENUMBER:case IS_FORMULA:case IS_FORMULA_NUMBER:
            return true;
        default:return false;
    }
}
bool allowedScope(ITfContext *ctx,TfEditCookie cookie,ITfRange *where,bool reading=false) {
    Ptr<ITfReadOnlyProperty> prop;
    auto hr=ctx->GetAppProperty(InputScopeProp,prop.put());
    if(hr==E_ACCESSDENIED)return false;
    if(FAILED(hr)||!prop)return !reading;
    VARIANT v;VariantInit(&v);
    hr=prop->GetValue(cookie,where,&v);
    bool allow=hr!=E_ACCESSDENIED&&(!reading||SUCCEEDED(hr));
    if(SUCCEEDED(hr)&&v.vt==VT_UNKNOWN&&v.punkVal){
        Ptr<ITfInputScope> input;
        if(input.query(v.punkVal,InputScopeId)){
            InputScope *scopes=nullptr;UINT count=0;
            if(FAILED(input->GetInputScopes(&scopes,&count))||(count&&!scopes))allow=false;
            else for(UINT i=0;i<count;i++)if(sensitive(scopes[i]))allow=false;
            CoTaskMemFree(scopes);
        }else if(reading)allow=false;
    }else if(reading&&v.vt!=VT_EMPTY&&v.vt!=VT_NULL){
        allow=false;
    }
    VariantClear(&v);
    return allow;
}
constexpr wchar_t Preferences[]=L"Software\\Duet\\InputMethod";
bool contextPreference(){
    DWORD value=1,length=sizeof(value);
    const auto status=RegGetValueW(HKEY_CURRENT_USER,Preferences,L"UseNearbyText",RRF_RT_REG_DWORD,
                                   nullptr,&value,&length);
    if(status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND)return true;
    return status==ERROR_SUCCESS&&value!=0;
}
std::shared_ptr<const Nearby> beforeCaret(ITfContext *ctx,TfEditCookie cookie,ITfRange *start,
                                          const Dictionary &dictionary){
    // Never read the current selection, the active preedit or text following
    // the caret. Stay in this TSF context and stop at an embedded object.
    Ptr<ITfRange> range;
    if(!start||FAILED(start->Clone(range.put()))||!range||
       FAILED(range->Collapse(cookie,TF_ANCHOR_START)))return {};
    LONG moved=0;
    TF_HALTCOND stop{nullptr,TF_ANCHOR_START,TF_HF_OBJECT};
    if(FAILED(range->ShiftStart(cookie,-Nearby::MaxUnits,&moved,&stop))||
       moved>=0||moved< -Nearby::MaxUnits||!allowedScope(ctx,cookie,range.get(),true))return {};
    // A rich editor may expose several input scopes inside one document.
    // Decline the entire read if any marked sub-range is sensitive.
    Ptr<ITfReadOnlyProperty> prop;
    Ptr<IEnumTfRanges> scopes;
    if(FAILED(ctx->GetAppProperty(InputScopeProp,prop.put()))||!prop)return {};
    const auto ranges=prop->EnumRanges(cookie,scopes.put(),range.get());
    if(FAILED(ranges)&&ranges!=E_NOTIMPL)return {};
    if(scopes){
        for(unsigned i=0;;i++){
            Ptr<ITfRange> part;
            ULONG n=0;
            auto hr=scopes->Next(1,part.put(),&n);
            if(FAILED(hr)||i>=32)return {};
            if(!n)break;
            if(!part||!allowedScope(ctx,cookie,part.get(),true))return {};
        }
    }
    std::array<wchar_t,Nearby::MaxUnits> text{};
    ULONG used=0;
    std::shared_ptr<const Nearby> result;
    if(SUCCEEDED(range->GetText(cookie,0,text.data(),(ULONG)-moved,&used))&&
       used>0&&used<=(ULONG)-moved)result=Nearby::collect(dictionary,wstring_view(text.data(),used));
    SecureZeroMemory(text.data(),sizeof(text));
    return result;
}
bool passwordEdit(HWND w) {
    if(!w)return false;
    wchar_t name[96]{};
    if(!GetClassNameW(w,name,96))return false;
    bool edit=!_wcsicmp(name,L"Edit")||!_wcsnicmp(name,L"RichEdit",8);
    if(!edit)return false;
    if((GetWindowLongPtrW(w,GWL_STYLE)&ES_PASSWORD)!=0)return true;
    DWORD_PTR mask=0;
    return SendMessageTimeoutW(w,EM_GETPASSWORDCHAR,0,0,SMTO_BLOCK|SMTO_ABORTIFHUNG,10,&mask)&&mask;
}
bool available(ITfContext *ctx) {
    if(!ctx)return false;
    TF_STATUS status{};
    if(FAILED(ctx->GetStatus(&status))||(status.dwDynamicFlags&(TF_SD_LOADING|TF_SD_READONLY)))return false;
    if(compartment(ctx,GUID_COMPARTMENT_KEYBOARD_DISABLED)||compartment(ctx,GUID_COMPARTMENT_EMPTYCONTEXT))return false;
    return !passwordEdit(GetFocus());
}
Ptr<ITfRange> currentSelection(ITfContext *ctx,TfEditCookie cookie) {
    TF_SELECTION selected{};ULONG count=0;
    Ptr<ITfRange> range;
    if(SUCCEEDED(ctx->GetSelection(cookie,TF_DEFAULT_SELECTION,1,&selected,&count))&&count)
        range.attach(selected.range);
    return range;
}
void attribute(ITfContext *ctx,TfEditCookie cookie,ITfRange *range,TfGuidAtom atom,bool clear){
    if(!atom)return;
    Ptr<ITfProperty> property;
    if(FAILED(ctx->GetProperty(GUID_PROP_ATTRIBUTE,property.put()))||!property)return;
    if(clear)property->Clear(cookie,range);
    else {
        VARIANT v;VariantInit(&v);v.vt=VT_I4;v.lVal=atom;
        property->SetValue(cookie,range,&v);
    }
}
// A detached composition may have been abandoned because the user moved
// the insertion point. End just that object. Never edit the new selection.
class EndSession final:public ITfEditSession,Tracked {
    Ptr<ITfContext> ctx;
    Ptr<ITfComposition> item;
    TfGuidAtom atom;
public:
    EndSession(ITfContext *c,ITfComposition *o,TfGuidAtom a):ctx(c),item(o),atom(a){}
    DUET_SINGLE(ITfEditSession)
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec)override{
        Ptr<ITfRange> range;
        if(SUCCEEDED(item->GetRange(range.put()))&&range)attribute(ctx.get(),ec,range.get(),atom,true);
        return item->EndComposition(ec);
    }
};

enum class Request{Scope,Write,Place,Refresh};
struct Command {
    Stroke stroke{Key::Finish};
    int cycle=0;
    bool forward=false;
    bool toggle=false;
    DWORD completion=0;
    bool preview=false,panel=false;
};
class Service;
class EditSession final:public ITfEditSession,Tracked {
    Service *service;
    Ptr<ITfContext> ctx;
    Request request;
    Command command;
public:
    EditSession(Service *owner,ITfContext *c,Request action,Command input);
    ~EditSession();
    DUET_SINGLE(ITfEditSession)
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie cookie)override;
};

class Service final:public ProcessorEx,public ITfKeyEventSink,public ITfThreadMgrEventSink,
    public ITfThreadFocusSink,public ITfCompositionSink,public ITfTextEditSink,
    public AttributeProvider,public CandidateHost,public LayoutSink,public ListHost,Tracked {
    Ptr<ITfThreadMgr> manager;
    Ptr<ITfKeystrokeMgr> keys;
    Ptr<ITfSource> events,contextEvents;
    Ptr<ITfContext> active;
    Ptr<ITfComposition> composition;
    Ptr<ITfRange> anchor;
    Ptr<ITfUIElementMgr> ui;
    Ptr<CandidateList> list;
    DWORD uiId=TF_INVALID_COOKIE,layoutCookie=TF_INVALID_COOKIE;
    bool hostDraws=false,requestingLayout=false;
    TfGuidAtom atom=0;
    TfClientId client=0;
    DWORD documentCookie=TF_INVALID_COOKIE,threadCookie=TF_INVALID_COOKIE,editCookie=TF_INVALID_COOKIE;
    bool advised=false,secure=false,noPopup=false,focused=false,writing=false,unavailable=false;
    bool useNearby=true,localPreference=false;
    std::array<bool,256> consumed{};
    Writer keyboard;
    Runner runner;
    Candidates popup;
    Choice answer;
    DWORD job=0,queuedSpace=0;
    bool manual=false;
    int selected=0;
    RECT caret{};
    UINT dpi=96;
    bool positioned=false;
    bool mapKey(WPARAM vk,LPARAM info,Command& c);
    void bind(ITfContext *c);
    void forget(bool detach,bool asynchronous);
    void resetChoice(bool purge);
    void locate(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel);
    void present();
    void closeList();
    void showLocal();
    bool canChoose()const{return popup.visible()||(hostDraws&&list);}
    bool matches(TfEditCookie cookie,ITfRange *where);
    HRESULT apply(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel,Command command);
    HRESULT request(ITfContext *ctx,Request action,Command cmd={});
    void releaseContext();
public:
    DUET_REFS
    ~Service();
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **p)override;
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* m,TfClientId id)override;
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* m,TfClientId id,DWORD flags)override;
    HRESULT STDMETHODCALLTYPE Deactivate()override;
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL activeNow)override;
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*,REFGUID,BOOL *eaten)override{
        if(!eaten)return E_POINTER;
        *eaten=FALSE;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr*,ITfDocumentMgr*)override;
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext* c)override;
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext* c)override;
    HRESULT STDMETHODCALLTYPE OnSetThreadFocus()override{focused=true;return S_OK;}
    HRESULT STDMETHODCALLTYPE OnKillThreadFocus()override{return OnSetFocus(FALSE);}
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie,ITfComposition*)override;
    HRESULT STDMETHODCALLTYPE OnEndEdit(ITfContext*,TfEditCookie,ITfEditRecord*)override;
    HRESULT STDMETHODCALLTYPE OnLayoutChange(ITfContext*,int,ITfContextView*)override;
    HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** out)override{return enumAttribute(out);}
    HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID id,ITfDisplayAttributeInfo** out)override{return getAttribute(id,out);}
    HRESULT edit(TfEditCookie,ITfContext*,Request,Command);
    void prediction(DWORD revision)override;
    void choose(int index)override;
    void idle()override;
    void reposition()override;
    void toggleContext()override;
    void page(int index)override{
        if(index>=0&&index<=(int)answer.options.size()&&focused&&active&&composition&&available(active.get())){
            selected=index;present();
        }
    }
    HRESULT onListAction(ListAction,UINT)override;
};
EditSession::EditSession(Service *s,ITfContext *c,Request action,Command k):service(s),ctx(c),request(action),command(k){s->AddRef();}
EditSession::~EditSession(){service->Release();}
HRESULT EditSession::DoEditSession(TfEditCookie cookie){return service->edit(cookie,ctx.get(),request,command);}
HRESULT Service::QueryInterface(REFIID iid,void **out){
    if(!out)return E_POINTER;
    *out=nullptr;
    if(iid==IID_IUnknown||iid==IID_ITfTextInputProcessor||iid==ProcessorExId)*out=static_cast<ProcessorEx*>(this);
    else if(iid==IID_ITfKeyEventSink)*out=static_cast<ITfKeyEventSink*>(this);
    else if(iid==IID_ITfThreadMgrEventSink)*out=static_cast<ITfThreadMgrEventSink*>(this);
    else if(iid==IID_ITfThreadFocusSink)*out=static_cast<ITfThreadFocusSink*>(this);
    else if(iid==IID_ITfCompositionSink)*out=static_cast<ITfCompositionSink*>(this);
    else if(iid==IID_ITfTextEditSink)*out=static_cast<ITfTextEditSink*>(this);
    else if(iid==LayoutSinkId)*out=static_cast<LayoutSink*>(this);
    else if(iid==ProviderId)*out=static_cast<AttributeProvider*>(this);
    else return E_NOINTERFACE;
    AddRef();return S_OK;
}
Service::~Service(){
    if(list)list->close();
    runner.stop();popup.destroy();
}
HRESULT Service::Activate(ITfThreadMgr *m,TfClientId id) {
    DWORD flags=0;Ptr<ITfThreadMgrEx> ex;
    if(ex.query(m,IID_ITfThreadMgrEx))ex->GetActiveFlags(&flags);
    return ActivateEx(m,id,flags);
}
HRESULT Service::ActivateEx(ITfThreadMgr *m,TfClientId id,DWORD flags) {
    if(!m||!id)return E_INVALIDARG;
    if(manager)Deactivate();
    secure=(flags&(TF_TMF_SECUREMODE|TF_TMF_NOACTIVATETIP))!=0;
    noPopup=(flags&(TF_TMF_IMMERSIVEMODE|TF_TMF_UIELEMENTENABLEDONLY))!=0;
    manager=Ptr<ITfThreadMgr>(m);client=id;focused=true;unavailable=false;
    if(secure)return S_OK;
    ui.query(m,IID_ITfUIElementMgr);
    if(!keys.query(m,IID_ITfKeystrokeMgr)||!events.query(m,IID_ITfSource)){Deactivate();return E_NOINTERFACE;}
    auto hr=events->AdviseSink(IID_ITfThreadMgrEventSink,static_cast<ITfThreadMgrEventSink*>(this),&documentCookie);
    if(FAILED(hr)){Deactivate();return hr;}
    events->AdviseSink(IID_ITfThreadFocusSink,static_cast<ITfThreadFocusSink*>(this),&threadCookie);
    hr=keys->AdviseKeyEventSink(id,static_cast<ITfKeyEventSink*>(this),TRUE);
    if(FAILED(hr)){Deactivate();return hr;}
    advised=true;
    Ptr<ITfCategoryMgr> cat;
    if(SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,cat.address()))&&cat)
        cat->RegisterGUID(AttributeId,&atom);
    return S_OK;
}
void Service::releaseContext(){
    if(contextEvents&&layoutCookie!=TF_INVALID_COOKIE)
        contextEvents->UnadviseSink(std::exchange(layoutCookie,TF_INVALID_COOKIE));
    if(contextEvents&&editCookie!=TF_INVALID_COOKIE)
        contextEvents->UnadviseSink(std::exchange(editCookie,TF_INVALID_COOKIE));
    contextEvents.reset();active.reset();
}
void Service::resetChoice(bool purge){
    job=queuedSpace=0;manual=false;selected=0;answer=Choice{};closeList();
    runner.reset(purge);
}
void Service::forget(bool detach,bool asynchronous) {
    auto old=std::move(composition);
    auto ctx=active;
    anchor.reset();keyboard.clear();resetChoice(true);popup.resetTimer(false);
    positioned=false;consumed.fill(false);
    if(detach)releaseContext();
    if(old&&ctx&&client){
        auto *end=new(std::nothrow) EndSession(ctx.get(),old.get(),atom);
        if(end){
            HRESULT result=E_FAIL;
            ctx->RequestEditSession(client,end,TF_ES_READWRITE|(asynchronous?TF_ES_ASYNC:TF_ES_ASYNCDONTCARE),&result);
            end->Release();
        }
    }
}
void Service::bind(ITfContext *ctx) {
    if(same(active.get(),ctx))return;
    forget(true,false);
    if(!ctx)return;
    active=Ptr<ITfContext>(ctx);
    if(contextEvents.query(ctx,IID_ITfSource)){
        contextEvents->AdviseSink(IID_ITfTextEditSink,static_cast<ITfTextEditSink*>(this),&editCookie);
        if(!noPopup)contextEvents->AdviseSink(LayoutSinkId,static_cast<LayoutSink*>(this),&layoutCookie);
    }
}
HRESULT Service::Deactivate() {
    focused=false;
    forget(true,false);
    if(advised&&keys){advised=false;keys->UnadviseKeyEventSink(client);}
    if(events){
        if(threadCookie!=TF_INVALID_COOKIE)events->UnadviseSink(std::exchange(threadCookie,TF_INVALID_COOKIE));
        if(documentCookie!=TF_INVALID_COOKIE)events->UnadviseSink(std::exchange(documentCookie,TF_INVALID_COOKIE));
    }
    runner.stop();popup.destroy();
    ui.reset();keys.reset();events.reset();manager.reset();client=0;atom=0;requestingLayout=false;
    return S_OK;
}
HRESULT Service::OnSetFocus(BOOL b){
    focused=!!b;if(!focused)forget(true,false);return S_OK;
}
HRESULT Service::OnSetFocus(ITfDocumentMgr *next,ITfDocumentMgr*) {
    Ptr<ITfContext> ctx;
    if(next)next->GetTop(ctx.put());
    if(!same(active.get(),ctx.get()))forget(true,false);
    return S_OK;
}
HRESULT Service::OnPushContext(ITfContext *ctx){
    if(active&&!same(active.get(),ctx))forget(true,false);return S_OK;
}
HRESULT Service::OnPopContext(ITfContext *ctx){
    if(same(active.get(),ctx))forget(true,false);return S_OK;
}
HRESULT Service::OnCompositionTerminated(TfEditCookie ec,ITfComposition *item) {
    if(item&&same(composition.get(),item)){
        Ptr<ITfRange> range;
        if(active&&SUCCEEDED(item->GetRange(range.put()))&&range)attribute(active.get(),ec,range.get(),atom,true);
        composition.reset();forget(false,true);
    }
    return S_OK;
}
bool Service::matches(TfEditCookie cookie,ITfRange *where) {
    if(!where)return false;
    if(!composition&&!anchor)return true;
    Ptr<ITfRange> ref;
    if(composition){if(FAILED(composition->GetRange(ref.put())))return false;}
    else ref=anchor;
    BOOL empty=FALSE,equal=FALSE;
    return ref&&SUCCEEDED(where->IsEmpty(cookie,&empty))&&empty&&
        SUCCEEDED(where->IsEqualEnd(cookie,ref.get(),TF_ANCHOR_END,&equal))&&equal;
}
HRESULT Service::OnEndEdit(ITfContext *ctx,TfEditCookie cookie,ITfEditRecord *record) {
    if(writing||!active||!same(ctx,active.get())||!record)return S_OK;
    BOOL changed=FALSE;
    if(SUCCEEDED(record->GetSelectionStatus(&changed))&&changed){
        auto sel=currentSelection(ctx,cookie);
        if(!matches(cookie,sel.get()))forget(false,true);
        else if(manual&&composition&&sel)locate(cookie,ctx,sel.get());
    }
    return S_OK;
}

bool Service::mapKey(WPARAM vk,LPARAM info,Command& cmd) {
    if(!manager||!advised||!focused||secure||unavailable||writing||vk>255)return false;
    bool shift=down(VK_SHIFT);
    bool current=keyboard.active(),paused=keyboard.paused();
    auto finish=[&](){
        cmd.stroke={Key::Finish};cmd.forward=true;
        return current||paused||bool(anchor);
    };
    // Wait for the actual shortcut key before finishing a composition.
    // Ctrl alone can be the first key in the context toggle.
    if(vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT||
       vk==VK_CONTROL||vk==VK_LCONTROL||vk==VK_RCONTROL)return false;
    if(current&&vk==VK_F12&&shift&&down(VK_CONTROL)&&!down(VK_MENU)&&!down(VK_LWIN)&&!down(VK_RWIN)){
        cmd.toggle=true;return true;
    }
    if(vk==VK_MENU||vk==VK_LWIN||vk==VK_RWIN||
       down(VK_CONTROL)||down(VK_MENU)||down(VK_LWIN)||down(VK_RWIN))return finish();
    if((vk==VK_F2&&!shift&&keyboard.composingWord())||(vk==VK_ESCAPE&&manual)){
        cmd.panel=true;return true;
    }
    if(vk==VK_ESCAPE){cmd.stroke={Key::Cancel};return current;}
    if(vk==VK_BACK){
        if(!current)return finish();
        cmd.stroke={Key::Backspace};return true;
    }
    if(vk==VK_SPACE){
        if(!current&&!paused)return finish();
        cmd.stroke={shift?Key::ForceSpace:Key::Space};return true;
    }
    if(vk==VK_RETURN){
        if(!current&&!paused)return finish();
        cmd.stroke={shift?Key::Literal:manual?Key::Accept:Key::Submit};
        cmd.forward=!shift&&!manual;
        return true;
    }
    if(vk==VK_UP||vk==VK_DOWN||vk==VK_TAB){
        if(current&&canChoose()&&!answer.options.empty()){
            cmd.cycle=vk==VK_UP||(vk==VK_TAB&&shift)?-1:1;
            return true;
        }
        return finish();
    }
    if(vk==VK_LEFT||vk==VK_RIGHT||vk==VK_HOME||vk==VK_END||
       vk==VK_DELETE||vk==VK_PRIOR||vk==VK_NEXT||vk==VK_INSERT||vk==VK_CAPITAL)return finish();
    if(vk>=VK_F1&&vk<=VK_F24)return finish();
    // TSF delivers only keys for the currently selected text service. Translate
    // printable keys without changing a dead-key state in the host layout.
    if(vk==VK_PACKET){
        if(!finish())return false;
        cmd.stroke={Key::External};return true;
    }
    if(vk==VK_PROCESSKEY)return finish();
    BYTE state[256]={};
    if(shift)state[VK_SHIFT]=0x80;
    if(GetKeyState(VK_CAPITAL)&1)state[VK_CAPITAL]=1;
    wchar_t chars[8]{};
    int n=ToUnicodeEx((UINT)vk,(UINT)((info>>16)&255),state,chars,8,4,GetKeyboardLayout(0));
    if(n!=1||chars[0]<33||(chars[0]>126&&!Keyboard::marker(chars[0])))return current?finish():false;
    wchar_t c=chars[0];
    if(paused&&c!=96)return false;
    if((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||
       ((current||keyboard.left().gap)&&c>=L'0'&&c<=L'9')||
       (current&&c==L'\''&&!keyboard.pending())){
        cmd.stroke={Key::Character,c};return true;
    }
    if(current||Keyboard::marker(c)||anchor||paused){
        cmd.stroke={Key::Boundary,c};return true;
    }
    return false;
}
HRESULT Service::request(ITfContext *ctx,Request kind,Command command){
    if(!ctx||!client)return E_UNEXPECTED;
    auto session=new(std::nothrow) EditSession(this,ctx,kind,command);
    if(!session)return E_OUTOFMEMORY;
    HRESULT result=E_FAIL;
    DWORD flags=(command.completion?TF_ES_ASYNCDONTCARE:TF_ES_SYNC)|
                (kind==Request::Write?TF_ES_READWRITE:TF_ES_READ);
    auto hr=ctx->RequestEditSession(client,session,flags,&result);
    session->Release();
    return FAILED(hr)?hr:result;
}
HRESULT Service::OnTestKeyDown(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    *eaten=FALSE;
    Command command;
    if(!mapKey(vk,info,command)||!available(ctx))return S_OK;
    // Test callbacks never mutate a document or enqueue model work.
    if(!active||!same(ctx,active.get())||!keyboard.active()||command.cycle||command.toggle||command.panel)
        if(request(ctx,Request::Scope)!=S_OK)return S_OK;
    *eaten=TRUE;
    return S_OK;
}
HRESULT Service::OnTestKeyUp(ITfContext*,WPARAM vk,LPARAM,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    *eaten=vk<256&&consumed[vk];return S_OK;
}
HRESULT Service::OnKeyUp(ITfContext*,WPARAM vk,LPARAM,BOOL *eaten){
    if(!eaten)return E_POINTER;
    *eaten=vk<256&&std::exchange(consumed[vk],false);return S_OK;
}
HRESULT Service::OnKeyDown(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    *eaten=FALSE;
    Command command;
    if(!mapKey(vk,info,command)||!available(ctx))return S_OK;
    bind(ctx);
    if(queuedSpace&&queuedSpace==job){
        // Preserve key order if another character arrives before the worker
        // or before an asynchronous edit lock is granted by the application.
        if(command.stroke.key==Key::Backspace){
            queuedSpace=0;
            if(request(ctx,Request::Scope)!=S_OK){forget(false,true);return S_OK;}
            if(!answer.text.empty())prediction(job);
            consumed[vk]=true;*eaten=TRUE;return S_OK;
        }
        if(command.toggle||command.panel||command.stroke.key==Key::Cancel||command.stroke.key==Key::Literal)
            queuedSpace=0;
        else{
            if(request(ctx,Request::Write,Command{{Key::Space}})!=S_OK){
                forget(false,true);return S_OK;
            }
            command={};
            if(!mapKey(vk,info,command))return S_OK;
        }
    }
    if(command.panel&&keyboard.composingWord()&&job){
        if(!(info&(LPARAM(1)<<30))){
            manual=!manual;selected=0;
            if(!manual)closeList();
            prediction(job);
        }
        *eaten=TRUE;
    }else if(command.toggle&&keyboard.active()){
        if(!(info&(LPARAM(1)<<30)))toggleContext();
        *eaten=TRUE;
    }else if(command.cycle&&canChoose()&&keyboard.active()){
        int n=(int)answer.options.size()+1;
        selected=(selected+n+command.cycle)%n;present();
        *eaten=TRUE;
    }else{
        auto hr=request(ctx,Request::Write,command);
        *eaten=hr==S_OK&&!command.forward;
        if(FAILED(hr))forget(false,false);
    }
    if(vk<256)consumed[vk]=!!*eaten;
    return S_OK;
}
HRESULT Service::edit(TfEditCookie cookie,ITfContext *ctx,Request kind,Command command){
    if(!manager||!focused||secure||writing)return S_FALSE;
    // A deferred edit must never resolve a newer spelling or another field,
    // even if the same context object regains focus in the meantime.
    if(command.completion&&(command.completion!=job||
       (command.preview?(manual||queuedSpace!=0):queuedSpace!=job)||!active||
       !same(active.get(),ctx)||!composition||!available(ctx)))return S_FALSE;
    auto sel=currentSelection(ctx,cookie);
    if(!sel||!allowedScope(ctx,cookie,sel.get())){
        if(kind!=Request::Scope)forget(false,true);
        return S_FALSE;
    }
    if(kind==Request::Scope)return S_OK;
    if(!active||!same(active.get(),ctx))return S_FALSE;
    if(!matches(cookie,sel.get())){
        forget(false,true);
        if(kind==Request::Place||command.stroke.key!=Key::Character)return S_FALSE;
    }
    if(kind==Request::Place){
        locate(cookie,ctx,sel.get());
        return S_OK;
    }
    if(kind==Request::Refresh){
        if(!composition||!keyboard.active()||!runner.running()||!available(ctx))return S_FALSE;
        Ptr<ITfRange> start;
        if(useNearby&&SUCCEEDED(composition->GetRange(start.put()))&&start)
            keyboard.setNearby(beforeCaret(ctx,cookie,start.get(),runner.dictionary()));
        if(keyboard.composingWord())job=runner.suggest(keyboard);
        return S_OK;
    }
    writing=true;
    HRESULT hr=apply(cookie,ctx,sel.get(),command);
    writing=false;
    return hr;
}
HRESULT Service::apply(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel,Command command){
    if(!runner.running()){
        popup.create(this,noPopup);
        if(!runner.start(popup.handle(),dirOf(module))){unavailable=true;return S_FALSE;}
    }
    if(!command.preview&&keyboard.resolution(command.stroke)&&answer.text.empty()&&job){
        const bool defer=command.stroke.key==Key::Space&&!queuedSpace&&popup.handle();
        if(!runner.get(job,answer,defer?48:queuedSpace?240:300)&&defer){
            // Keep the original composition intact. Only this job can
            // complete the queued Space, via prediction() on the UI thread.
            queuedSpace=job;
            return S_OK;
        }
    }
    auto proposed=keyboard;
    if(!keyboard.active()&&!keyboard.paused()&&command.stroke.key==Key::Character){
        if(!localPreference)useNearby=contextPreference();
        if(useNearby)proposed.setNearby(beforeCaret(ctx,cookie,sel,runner.dictionary()));
    }
    auto edit=command.preview?proposed.preview(runner.dictionary(),answer):
                              proposed.press(runner.dictionary(),command.stroke,answer,selected);
    if(command.preview&&edit.text==keyboard.display()){
        keyboard=std::move(proposed);return S_OK;
    }
    const bool mustWrite=keyboard.active()||!edit.text.empty();
    if(!mustWrite){
        keyboard=std::move(proposed);anchor.reset();resetChoice(true);
        return S_FALSE;
    }
    if(!composition){
        Ptr<ITfInsertAtSelection> insert;
        Ptr<ITfContextComposition> factory;
        Ptr<ITfRange> range;
        if(!insert.query(ctx,IID_ITfInsertAtSelection)||!factory.query(ctx,IID_ITfContextComposition))return S_FALSE;
        HRESULT hr=insert->InsertTextAtSelection(cookie,TF_IAS_QUERYONLY,L"",0,range.put());
        if(FAILED(hr)||!range)return S_FALSE;
        hr=factory->StartComposition(cookie,range.get(),this,composition.put());
        if(FAILED(hr)||!composition)return S_FALSE;
    }
    Ptr<ITfComposition> current=composition;
    Ptr<ITfRange> range;
    auto hr=current->GetRange(range.put());
    if(FAILED(hr)||!range)return E_FAIL;
    hr=range->SetText(cookie,0,edit.text.c_str(),(LONG)edit.text.size());
    if(FAILED(hr))return hr;
    // The host may terminate an IME composition reentrantly during SetText.
    if(!composition||!active||!same(current.get(),composition.get()))return S_OK;
    attribute(ctx,cookie,range.get(),atom,edit.finish);
    Ptr<ITfRange> cursor;
    if(FAILED(range->Clone(cursor.put()))||!cursor||FAILED(cursor->Collapse(cookie,TF_ANCHOR_END))){
        forget(false,true);return S_OK;
    }
    TF_SELECTION selection{cursor.get(),{TF_AE_NONE,FALSE}};
    if(FAILED(ctx->SetSelection(cookie,1,&selection))||!composition){forget(false,true);return S_OK;}
    keyboard=std::move(proposed);
    if(command.preview)return S_OK;
    anchor.reset();manual=false;selected=0;answer=Choice{};job=queuedSpace=0;
    closeList();
    if(edit.finish){
        composition.reset();
        current->EndComposition(cookie);
        if(active&&same(ctx,active.get())&&command.stroke.key==Key::Space&&!keyboard.paused()){
            cursor->Clone(anchor.put());
            if(anchor)anchor->SetGravity(cookie,TF_GRAVITY_BACKWARD,TF_GRAVITY_BACKWARD);
        }
        runner.reset(command.stroke.key!=Key::Space);
        popup.resetTimer(bool(anchor)||keyboard.paused());
    }else{
        popup.resetTimer(true);
        if(keyboard.composingWord())job=runner.suggest(keyboard);
        else runner.reset(false);
    }
    return edit.consume?S_OK:S_FALSE;
}
void Service::locate(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel){
    if(noPopup||!popup.handle())return;
    positioned=false;
    Ptr<ITfContextView> view;
    HWND owner=nullptr;RECT rect{};BOOL clipped=FALSE;
    if(SUCCEEDED(ctx->GetActiveView(view.put()))&&view) {
        view->GetWnd(&owner);
        if(FAILED(view->GetTextExt(cookie,sel,&rect,&clipped)))rect={};
        else if(clipped){popup.hide();return;}
    }
    if(rect.bottom<=rect.top){
        GUITHREADINFO gui{sizeof(gui)};
        if(GetGUIThreadInfo(GetCurrentThreadId(),&gui)&&gui.hwndCaret){
            rect=gui.rcCaret;
            MapWindowPoints(gui.hwndCaret,nullptr,(POINT*)&rect,2);
            if(!owner)owner=gui.hwndCaret;
        }
    }
    if(rect.bottom>rect.top){
        caret=rect;positioned=true;
        dpi=owner?GetDpiForWindow(owner):GetDpiForSystem();
    }
}
void Service::prediction(DWORD revision) {
    if(!job||job!=revision||!focused||!active||!keyboard.active()||!composition||writing)return;
    if(!runner.get(revision,answer))return;
    if(queuedSpace==revision){
        auto ctx=active;
        Command accept{{Key::Space}};
        accept.completion=revision;
        request(ctx.get(),Request::Write,accept);
        return;
    }
    if(!manual){
        auto ctx=active;
        Command display;
        display.preview=true;display.completion=revision;
        request(ctx.get(),Request::Write,display);
        return;
    }
    if(request(active.get(),Request::Place)==S_OK)present();
}
void Service::present(){
    if(!manual||!focused||!composition||!keyboard.composingWord()||answer.text.empty())return;
    if(ui&&!list){
        Ptr<CandidateList> element;
        element.attach(new(std::nothrow) CandidateList(this,active.get(),answer,selected));
        if(element){
            list=element;
            BOOL show=TRUE;DWORD id=TF_INVALID_COOKIE;
            auto managerCopy=ui;
            auto hr=managerCopy->BeginUIElement(element.get(),&show,&id);
            if(list.get()!=element.get()){
                if(SUCCEEDED(hr))managerCopy->EndUIElement(id);
                return;
            }
            if(SUCCEEDED(hr)){
                uiId=id;hostDraws=!show;
                managerCopy->UpdateUIElement(id);
            }else{element->close();list.reset();}
        }
    }else if(ui&&list&&uiId!=TF_INVALID_COOKIE){
        list->select((UINT)selected);
        auto managerCopy=ui;
        managerCopy->UpdateUIElement(uiId);
    }
    showLocal();
}
void Service::showLocal(){
    if(!manual||hostDraws||noPopup||!positioned||!focused||!composition||!keyboard.active()||answer.text.empty())
        popup.hide();
    else popup.show(caret,dpi,keyboard.input(),answer,selected,useNearby);
    if(list)list->shown(popup.visible());
}
void Service::closeList(){
    popup.hide();hostDraws=false;
    auto old=std::move(list);
    const auto id=std::exchange(uiId,TF_INVALID_COOKIE);
    if(old)old->close();
    if(ui&&id!=TF_INVALID_COOKIE){
        auto managerCopy=ui;
        managerCopy->EndUIElement(id);
    }
}
HRESULT Service::onListAction(ListAction what,UINT index){
    if(!list||!active||!focused||!composition||!job||index>answer.options.size())return E_UNEXPECTED;
    if(what==ListAction::Visibility){
        hostDraws=!index;showLocal();return S_OK;
    }
    if(writing||!available(active.get()))return S_FALSE;
    if(what==ListAction::Select){
        if((UINT)selected!=index){selected=(int)index;present();}
        return S_OK;
    }
    if(what==ListAction::Cancel){
        manual=false;selected=0;closeList();prediction(job);return S_OK;
    }
    selected=(int)index;
    return request(active.get(),Request::Write,Command{{Key::Accept}});
}
HRESULT Service::OnLayoutChange(ITfContext *ctx,int type,ITfContextView*){
    if(!manual||!active||!same(active.get(),ctx)||noPopup||!composition)return S_OK;
    if(type==2){positioned=false;popup.hide();return S_OK;}
    if(!requestingLayout&&popup.handle())
        requestingLayout=!!PostMessageW(popup.handle(),layoutChanged,0,0);
    return S_OK;
}
void Service::reposition(){
    if(requestingLayout&&active&&focused&&composition&&!writing&&!answer.text.empty()&&
       request(active.get(),Request::Place)==S_OK)showLocal();
    requestingLayout=false;
}
void Service::choose(int index){
    if(!focused||!active||!composition||!job||answer.text.empty()||
        index<0||index>(int)answer.options.size()||!available(active.get()))return;
    selected=index;
    Command cmd{{Key::Accept}};
    request(active.get(),Request::Write,cmd);
}
void Service::toggleContext(){
    if(!active||!focused||!composition||!keyboard.active()||writing||!available(active.get()))return;
    useNearby=!useNearby;
    const DWORD value=useNearby?1:0;
    // Only a boolean preference is written. If a sandboxed app cannot
    // save the switch, still respect the choice in this text service.
    localPreference=RegSetKeyValueW(HKEY_CURRENT_USER,Preferences,L"UseNearbyText",
                                    REG_DWORD,&value,sizeof(value))!=ERROR_SUCCESS;
    keyboard.setNearby({});
    bool reopen=manual;
    resetChoice(true);
    manual=reopen;
    request(active.get(),Request::Refresh);
}
void Service::idle(){
    if(!keyboard.active())forget(true,false);
}
}
HRESULT createService(REFIID iid,void **out){
    auto s=new(std::nothrow) Service();
    if(!s)return E_OUTOFMEMORY;
    auto hr=s->QueryInterface(iid,out);s->Release();return hr;
}
}
