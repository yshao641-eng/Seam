#include "candidates.hpp"
#include "elements.hpp"
#include "settings.hpp"
#include "runs.hpp"

namespace seam::win {
namespace {
bool down(int key){return (GetKeyState(key)&0x8000)!=0;}
bool controlKey(WPARAM key){return key==VK_CONTROL||key==VK_LCONTROL||key==VK_RCONTROL;}
bool shiftKey(WPARAM key){return key==VK_SHIFT||key==VK_LSHIFT||key==VK_RSHIFT;}
int physicalModifier(WPARAM key,LPARAM info){
    if(key==VK_CONTROL)return (info&(LPARAM(1)<<24))?VK_RCONTROL:VK_LCONTROL;
    // Shift has distinct scan codes, unlike the extended right Ctrl.
    if(key==VK_SHIFT)return ((info>>16)&255)==0x36?VK_RSHIFT:VK_LSHIFT;
    return int(key);
}
bool modifierAlone(int side){
    // Only the host thread's current key state. Reject chords that began
    // before this modifier, its other side, AltGr and held mouse buttons.
    BYTE state[256]{};
    if(!GetKeyboardState(state))return false;
    int generic=shiftKey(side)?VK_SHIFT:VK_CONTROL;
    for(int k=1;k<256;++k)
        if((state[k]&0x80)&&k!=generic&&k!=side)return false;
    return true;
}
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
        case IS_LOGINNAME:case IS_FILE_FULLFILEPATH:case IS_FILE_FILENAME:
        case IS_EMAIL_USERNAME:case IS_EMAIL_SMTPEMAILADDRESS:case IS_EMAILNAME_OR_ADDRESS:
        case IS_DIGITS:case IS_NUMBER:case IS_NUMBER_FULLWIDTH:case IS_CURRENCY_AMOUNT:
        case IS_TELEPHONE_FULLTELEPHONENUMBER:case IS_FORMULA:case IS_FORMULA_NUMBER:
            return true;
        default:return false;
    }
}
bool allowedScope(ITfContext *ctx,TfEditCookie cookie,ITfRange *where,bool reading=false,bool *query=nullptr) {
    if(query)*query=false;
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
            else for(UINT i=0;i<count;i++){
                // Browser address bars double as search boxes. Limit these
                // scopes to new input, including when an old URL is selected.
                // A private scope in the same list always takes precedence.
                auto scope=scopes[i];
                if(sensitive(scope))allow=false;
                if(scope==IS_URL||scope==IS_SEARCH||scope==IS_SEARCH_INCREMENTAL){
                    if(reading)allow=false;
                    if(query)*query=true;
                }
            }
            CoTaskMemFree(scopes);
        }else if(reading)allow=false;
    }else if(reading&&v.vt!=VT_EMPTY&&v.vt!=VT_NULL){
        allow=false;
    }
    VariantClear(&v);
    return allow;
}
bool readSelection(ITfContext* ctx,TfEditCookie cookie,ITfRange* selection,wstring& out){
    BOOL empty=TRUE;
    if(!selection||FAILED(selection->IsEmpty(cookie,&empty))||empty||
       !allowedScope(ctx,cookie,selection,true))return false;
    Ptr<ITfReadOnlyProperty> property;
    Ptr<IEnumTfRanges> ranges;
    if(FAILED(ctx->GetAppProperty(InputScopeProp,property.put()))||!property)return false;
    auto hr=property->EnumRanges(cookie,ranges.put(),selection);
    if(FAILED(hr)&&hr!=E_NOTIMPL)return false;
    if(ranges){
        for(unsigned i=0;;i++){
            Ptr<ITfRange> part;ULONG n=0;
            if(i==32||FAILED(ranges->Next(1,part.put(),&n)))return false;
            if(!n)break;
            if(!part||!allowedScope(ctx,cookie,part.get(),true))return false;
        }
    }
    // Read only a short, explicitly selected span, never adjacent text.
    // A sentinel code unit and a range comparison reject truncated reads.
    Ptr<ITfRange> copy;
    if(FAILED(selection->Clone(copy.put()))||!copy)return false;
    std::array<wchar_t,97> buffer{};
    ULONG n=0;
    hr=copy->GetText(cookie,TF_TF_MOVESTART,buffer.data(),(ULONG)buffer.size(),&n);
    empty=FALSE;
    bool ok=SUCCEEDED(hr)&&n&&n<buffer.size()&&SUCCEEDED(copy->IsEmpty(cookie,&empty))&&empty;
    if(ok)out.assign(buffer.data(),n);
    SecureZeroMemory(buffer.data(),sizeof(buffer));
    return ok;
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
    SEAM_SINGLE(ITfEditSession)
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec)override{
        Ptr<ITfRange> range;
        if(SUCCEEDED(item->GetRange(range.put()))&&range)attribute(ctx.get(),ec,range.get(),atom,true);
        return item->EndComposition(ec);
    }
};

enum class Request{Scope,Write,Place,Inspect,Probe};
struct Command {
    Stroke stroke{Key::Finish};
    int cycle=0;
    bool forward=false;
    DWORD completion=0;
    bool preview=false,closePanel=false,hintSwitch=false,spaceSwitch=false,reviewKey=false,replace=false;
    wstring replacement;
};
class Service;
class EditSession final:public ITfEditSession,Tracked {
    Service *service;
    Ptr<ITfContext> ctx;
    Request request;
    Command command;
    std::atomic<DWORD>* pending;
    void retire(){
        // A host can release an unexecuted request, or retain it even
        // after DoEditSession. Never retire the slot of a newer spelling.
        if(!pending)return;
        auto revision=command.completion;
        pending->compare_exchange_strong(revision,0);
        pending=nullptr;
    }
public:
    EditSession(Service *owner,ITfContext *c,Request action,Command input,std::atomic<DWORD>* slot);
    ~EditSession();
    SEAM_SINGLE(ITfEditSession)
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
    Ptr<ITfRange> anchor,reviewRange;
    wstring reviewOriginal;
    Ptr<ITfUIElementMgr> ui;
    Ptr<CandidateList> list;
    DWORD uiId=TF_INVALID_COOKIE,layoutCookie=TF_INVALID_COOKIE;
    bool hostDraws=false,requestingLayout=false,refreshHint=false;
    TfGuidAtom atom=0;
    TfClientId client=0;
    DWORD documentCookie=TF_INVALID_COOKIE,threadCookie=TF_INVALID_COOKIE,editCookie=TF_INVALID_COOKIE;
    bool advised=false,secure=false,noPopup=false,focused=false,writing=false,unavailable=false;
    std::array<bool,256> consumed{};
    struct ModifierTap {
        Ptr<ITfContext> context;
        Ptr<ITfRange> selection;
        HWND window=nullptr;
        ULONGLONG started=0;
        int side=0;
        bool reviewing=false;
    } tap;
    Writer keyboard;
    Runner runner;
    Candidates popup;
    Choice answer;
    DWORD job=0,queuedSpace=0;
    std::atomic<DWORD> pendingPreview{0},pendingSpace{0};
    bool manual=false,showKeys=true,localKeys=false,keepSpaces=true,localSpaces=false;
    Review review;
    DWORD reviewJob=0;
    int selected=0;
    RECT caret{};
    UINT dpi=96;
    bool positioned=false;
    bool mapKey(WPARAM vk,LPARAM info,Command& c);
    void startTap(ITfContext*,WPARAM,LPARAM);
    bool matchesTap(ITfContext*,WPARAM,LPARAM)const;
    void releaseTap(ITfContext*);
    void bind(ITfContext *c);
    void forget(bool detach,bool asynchronous);
    void resetChoice(bool purge);
    void locate(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel);
    void present();
    void closeList(bool keepPanel=false);
    void showLocal();
    bool canChoose()const{return manual&&(popup.expanded()||(hostDraws&&list));}
    bool start();
    void switchSpaces();
    void cancelReview(bool resume);
    bool openReview();
    void confirm(const wstring& word);
    void showHint(TfEditCookie,ITfContext*,ITfRange*,bool renew=true);
    void reviewInput(WPARAM,LPARAM);
    void rebuildList();
    void control(int id)override;
    bool matches(TfEditCookie cookie,ITfRange *where);
    HRESULT apply(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel,Command command);
    HRESULT request(ITfContext *ctx,Request action,Command cmd={});
    void releaseContext();
public:
    SEAM_REFS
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
    void selectSpan(size_t first,size_t last)override;
    void page(int index)override;
    HRESULT onListAction(ListAction,UINT)override;
};
EditSession::EditSession(Service *s,ITfContext *c,Request action,Command k,std::atomic<DWORD>* slot)
    :service(s),ctx(c),request(action),command(std::move(k)),pending(slot){
    s->AddRef();
    if(pending)*pending=command.completion;
}
EditSession::~EditSession(){retire();service->Release();}
HRESULT EditSession::DoEditSession(TfEditCookie cookie){
    retire();
    return service->edit(cookie,ctx.get(),request,command);
}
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
    job=queuedSpace=reviewJob=0;manual=false;selected=0;answer=Choice{};
    review={};reviewRange.reset();reviewOriginal.clear();closeList();
    runner.reset(purge);
}
void Service::forget(bool detach,bool asynchronous) {
    tap={};
    auto old=std::move(composition);
    auto ctx=active;
    anchor.reset();keyboard.clear();resetChoice(true);popup.resetTimer(false);
    positioned=false;refreshHint=false;consumed.fill(false);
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
    tap={};
    Ptr<ITfContext> ctx;
    if(next)next->GetTop(ctx.put());
    if(!same(active.get(),ctx.get()))forget(true,false);
    return S_OK;
}
HRESULT Service::OnPushContext(ITfContext *ctx){
    tap={};
    if(active&&!same(active.get(),ctx))forget(true,false);return S_OK;
}
HRESULT Service::OnPopContext(ITfContext *ctx){
    tap={};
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
    if(reviewRange){
        BOOL a=FALSE,b=FALSE;
        return SUCCEEDED(where->IsEqualStart(cookie,reviewRange.get(),TF_ANCHOR_START,&a))&&a&&
               SUCCEEDED(where->IsEqualEnd(cookie,reviewRange.get(),TF_ANCHOR_END,&b))&&b;
    }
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
    if((SUCCEEDED(record->GetSelectionStatus(&changed))&&changed)||manual||popup.visible()){
        auto sel=currentSelection(ctx,cookie);
        if(!sel||!matches(cookie,sel.get())||!available(ctx)||!allowedScope(ctx,cookie,sel.get()))
            forget(false,true);
        else if(manual&&(composition||reviewRange)&&sel)locate(cookie,ctx,sel.get());
    }
    return S_OK;
}

bool Service::mapKey(WPARAM vk,LPARAM info,Command& cmd) {
    if(!manager||!advised||!focused||secure||unavailable||writing||vk>255)return false;
    bool shift=down(VK_SHIFT);
    bool current=keyboard.active(),paused=keyboard.paused();
    auto finish=[&](){
        cmd.stroke={Key::Finish};cmd.forward=true;
        return current||paused||bool(anchor)||manual;
    };
    // Wait for the actual shortcut key before finishing a composition.
    if(shiftKey(vk)||controlKey(vk))return false;
    if(current&&!keyboard.searching()&&vk==VK_F10&&shift&&down(VK_CONTROL)&&!down(VK_MENU)&&!down(VK_LWIN)&&!down(VK_RWIN)){
        cmd.spaceSwitch=true;return true;
    }
    if(current&&vk==VK_F11&&shift&&down(VK_CONTROL)&&!down(VK_MENU)&&!down(VK_LWIN)&&!down(VK_RWIN)){
        cmd.hintSwitch=true;return true;
    }
    if(vk==VK_MENU||vk==VK_LWIN||vk==VK_RWIN||down(VK_MENU)||down(VK_LWIN)||down(VK_RWIN))return finish();
    if(manual&&down(VK_CONTROL)&&(vk==VK_RETURN||(vk=='A'&&review.mode==Review::Mode::Edit))){
        cmd.reviewKey=true;return true;
    }
    if(down(VK_CONTROL))return finish();
    if(vk==VK_ESCAPE&&manual){
        cmd.closePanel=true;return true;
    }
    if(manual){
        if(vk==VK_RETURN||vk==VK_SPACE||vk==VK_UP||vk==VK_DOWN||vk==VK_TAB||
           vk==VK_LEFT||vk==VK_RIGHT||vk==VK_HOME||vk==VK_END||vk==VK_PRIOR||vk==VK_NEXT||
           vk==VK_F3||(vk==VK_F4&&review.mode!=Review::Mode::Edit)||vk==VK_BACK||vk==VK_DELETE||
           ((vk>='0'&&vk<='9')||(vk>='A'&&vk<='Z')||(vk>=VK_OEM_1&&vk<=VK_OEM_3)||
            (vk>=VK_OEM_4&&vk<=VK_OEM_8))){
            cmd.reviewKey=true;return true;
        }
        return finish();
    }
    if(vk==VK_ESCAPE){cmd.stroke={Key::Cancel};return current||paused;}
    if(vk==VK_BACK){
        // The browser owns edits inside a URL. Keep its path protected
        // after Backspace, until the next delimiter or focus change.
        if(paused&&keyboard.searching())return false;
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
    // A preview, a refinement and closing review can all report the same
    // revision before the host supplies a write lock. The pending edit
    // already reads the latest answer. A Space is a separate operation.
    auto slot=command.completion?(command.preview?&pendingPreview:&pendingSpace):nullptr;
    if(slot&&slot->load()==command.completion)return TF_S_ASYNC;
    auto session=new(std::nothrow) EditSession(this,ctx,kind,command,slot);
    if(!session)return E_OUTOFMEMORY;
    HRESULT result=E_FAIL;
    DWORD flags=(command.completion?TF_ES_ASYNCDONTCARE:TF_ES_SYNC)|
                (kind==Request::Write?TF_ES_READWRITE:TF_ES_READ);
    auto hr=ctx->RequestEditSession(client,session,flags,&result);
    session->Release();
    return FAILED(hr)?hr:result;
}
void Service::startTap(ITfContext *ctx,WPARAM vk,LPARAM info){
    tap={};
    if(!manager||!advised||!focused||writing||secure||unavailable||!ctx||
       (info&(LPARAM(1)<<30))||keyboard.paused())return;
    const bool shift=shiftKey(vk);
    // Shift can confirm an existing composition. It must never inspect
    // an unrelated selection, open review or turn on another language.
    if(shift&&(!active||!same(active.get(),ctx)||(!manual&&(!composition||!keyboard.active()))||
               (manual&&review.mode==Review::Mode::Edit)))return;
    int side=physicalModifier(vk,info);
    if(!modifierAlone(side)||!available(ctx))return;
    tap.context=Ptr<ITfContext>(ctx);
    tap.window=GetFocus();
    tap.started=GetTickCount64();
    tap.side=side;
    tap.reviewing=manual;
    // Remember only the range, never its text, while a modifier is held.
    // A new selection made with Ctrl+click must not open review on release.
    if(!shift&&!manual&&!keyboard.canReview()&&request(ctx,Request::Probe)!=S_OK)tap={};
}
bool Service::matchesTap(ITfContext *ctx,WPARAM vk,LPARAM info)const{
    return tap.context&&(controlKey(vk)||shiftKey(vk))&&physicalModifier(vk,info)==tap.side&&
        GetTickCount64()-tap.started<=450&&GetFocus()==tap.window&&focused&&advised&&
        !writing&&!secure&&!unavailable&&!keyboard.paused()&&manual==tap.reviewing&&
        same(ctx,tap.context.get())&&modifierAlone(tap.side);
}
void Service::releaseTap(ITfContext *ctx){
    // Recheck the selection and scope before accessing any text. Release
    // the tap state before dispatching a potentially reentrant editor action.
    const bool selection=bool(tap.selection);
    const bool shift=shiftKey(tap.side);
    const bool allowed=available(ctx)&&request(ctx,selection?Request::Probe:Request::Scope)==S_OK;
    const bool valid=allowed&&tap.context&&same(ctx,tap.context.get())&&focused&&
        tap.window==GetFocus()&&tap.reviewing==manual;
    tap={};
    if(!valid||(!selection&&!same(active.get(),ctx)))return;
    if(shift){
        if(manual&&review.active()){
            // After a local change the next suggested word is already
            // highlighted. Confirm only the changes actually picked.
            if(review.hasPendingEdit())confirm(review.draft);
            else if(review.mode==Review::Mode::Words&&selected>0)confirm(review.value(selected));
            else if(review.fromSelection)cancelReview(false);
            else confirm(review.draft);
            return;
        }
        if(!composition||!keyboard.active())return;
        // Preserve a Space already pressed, even if its prediction or
        // edit session is still pending. Accept never sends Enter, adds
        // punctuation or inserts a new space.
        if(queuedSpace&&queuedSpace==job&&request(ctx,Request::Write,Command{{Key::Space}})!=S_OK){
            forget(false,true);return;
        }
        if(active&&same(ctx,active.get())&&composition&&keyboard.active()&&
           request(ctx,Request::Write,Command{{Key::Accept}})!=S_OK)forget(false,true);
        return;
    }
    if(manual){
        if(review.mode==Review::Mode::Edit)control(review.editedKeys()?ConvertHit:BackHit);
        else if(review.hasPendingEdit())confirm(review.draft);
        else cancelReview(true);
        return;
    }
    bind(ctx);
    if(queuedSpace&&queuedSpace==job&&request(ctx,Request::Write,Command{{Key::Space}})!=S_OK){
        forget(false,true);return;
    }
    if(selection||keyboard.canReview())openReview();
}
HRESULT Service::OnTestKeyDown(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    *eaten=FALSE;
    // Observe the modifier without taking its key-down away from the application.
    // Even keys that Seam passes through cancel the tap.
    if(controlKey(vk)||shiftKey(vk)){startTap(ctx,vk,info);return S_OK;}
    tap={};
    Command command;
    if(!mapKey(vk,info,command))return S_OK;
    if(!available(ctx)){
        if(active&&same(ctx,active.get())&&(keyboard.active()||manual))forget(false,true);
        return S_OK;
    }
    // Test callbacks never mutate a document or enqueue model work.
    if(!active||!same(ctx,active.get())||!keyboard.active()||command.closePanel||command.reviewKey||command.hintSwitch||command.spaceSwitch){
        if(request(ctx,Request::Scope)!=S_OK){
            if(active&&same(ctx,active.get())&&(keyboard.active()||manual))forget(false,true);
            return S_OK;
        }
    }
    *eaten=TRUE;
    return S_OK;
}
HRESULT Service::OnTestKeyUp(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    if(matchesTap(ctx,vk,info)){*eaten=TRUE;return S_OK;}
    tap={};
    *eaten=vk<256&&consumed[vk];return S_OK;
}
HRESULT Service::OnKeyUp(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten){
    if(!eaten)return E_POINTER;
    if(controlKey(vk)||shiftKey(vk)){
        // Request the callback in TestKeyUp but forward the actual release
        // so the editor sees a balanced modifier down/up pair.
        *eaten=FALSE;
        if(matchesTap(ctx,vk,info))releaseTap(ctx);
        else tap={};
        return S_OK;
    }
    tap={};
    *eaten=vk<256&&std::exchange(consumed[vk],false);return S_OK;
}
HRESULT Service::OnKeyDown(ITfContext *ctx,WPARAM vk,LPARAM info,BOOL *eaten) {
    if(!eaten)return E_POINTER;
    *eaten=FALSE;
    if(controlKey(vk)||shiftKey(vk)){
        if(!tap.context||(info&(LPARAM(1)<<30)))startTap(ctx,vk,info);
        return S_OK;
    }
    tap={};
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
        if(command.stroke.key==Key::Cancel||command.stroke.key==Key::Literal)
            queuedSpace=0;
        else{
            if(request(ctx,Request::Write,Command{{Key::Space}})!=S_OK){
                forget(false,true);return S_OK;
            }
            command={};
            if(!mapKey(vk,info,command))return S_OK;
        }
    }
    if(command.closePanel){
        if(!(info&(LPARAM(1)<<30)))cancelReview(true);
        *eaten=TRUE;
    }else if(command.spaceSwitch){
        if(!(info&(LPARAM(1)<<30)))switchSpaces();
        *eaten=TRUE;
    }else if(command.hintSwitch){
        if(!(info&(LPARAM(1)<<30))){
            showKeys=!showKeys;
            localKeys=!storePreference(L"ShowSpelling",showKeys);
            if(!manual){
                if(!showKeys)popup.hide();
                else if(request(ctx,Request::Place)==S_OK&&positioned&&keyboard.canReview()&&!noPopup)
                    popup.hint(caret,dpi,keyboard.spelling());
            }
        }
        *eaten=TRUE;
    }else if(command.reviewKey){
        reviewInput(vk,info);*eaten=TRUE;
    }else{
        if(manual)cancelReview(false);
        if(command.stroke.key==Key::Cancel&&keyboard.paused()){
            forget(false,true);consumed[vk]=true;*eaten=TRUE;return S_OK;
        }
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
    bool search=false;
    if(!sel||!allowedScope(ctx,cookie,sel.get(),false,&search)){
        if(kind!=Request::Scope&&kind!=Request::Probe)forget(false,true);
        return S_FALSE;
    }
    if(kind==Request::Probe){
        BOOL empty=TRUE;
        if(!tap.context||!same(tap.context.get(),ctx)||FAILED(sel->IsEmpty(cookie,&empty))||
           empty||!allowedScope(ctx,cookie,sel.get(),true))return S_FALSE;
        if(!tap.selection){tap.selection=sel;return S_OK;}
        BOOL a=FALSE,b=FALSE;
        return SUCCEEDED(sel->IsEqualStart(cookie,tap.selection.get(),TF_ANCHOR_START,&a))&&a&&
               SUCCEEDED(sel->IsEqualEnd(cookie,tap.selection.get(),TF_ANCHOR_END,&b))&&b?S_OK:S_FALSE;
    }
    if(kind==Request::Scope)return S_OK;
    if(!active||!same(active.get(),ctx))return S_FALSE;
    if(!matches(cookie,sel.get())||
       ((keyboard.active()||keyboard.paused()||reviewRange)&&search!=keyboard.searching())){
        forget(false,true);
        if(kind!=Request::Write||command.stroke.key!=Key::Character)return S_FALSE;
    }
    if(search!=keyboard.searching()){
        keyboard.clear();
        keyboard.setSearch(search);
    }
    if(kind==Request::Inspect){
        Reading current;
        bool picked=false;
        if(composition&&keyboard.canReview()){
            current=keyboard.inspect(runner.dictionary(),answer);
        }else if(!composition){
            wstring selection;
            if(!readSelection(ctx,cookie,sel.get(),selection))return S_FALSE;
            current=selectedReading(runner.dictionary(),selection);
            if(!current||FAILED(sel->Clone(reviewRange.put()))||!reviewRange)return S_FALSE;
            reviewOriginal=std::move(selection);picked=true;
        }
        if(!current)return S_FALSE;
        review.open(runner.dictionary(),std::move(current),loadNames(runner.dictionary()),picked);
        locate(cookie,ctx,sel.get());return S_OK;
    }
    if(command.replace){
        if(!review.active()||!manual||command.replacement.empty()||(!composition&&!reviewRange))return S_FALSE;
        if(reviewRange){
            wstring now;
            if(!readSelection(ctx,cookie,sel.get(),now)||now!=reviewOriginal){
                forget(false,true);return S_FALSE;
            }
        }
    }
    if(kind==Request::Place){
        locate(cookie,ctx,sel.get());
        return S_OK;
    }
    writing=true;
    HRESULT hr=apply(cookie,ctx,sel.get(),command);
    writing=false;
    return hr;
}
bool Service::start(){
    if(runner.running())return true;
    popup.create(this,noPopup);
    if(!runner.start(popup.handle(),dirOf(module))){unavailable=true;return false;}
    if(!localKeys)showKeys=preference(L"ShowSpelling");
    if(!localSpaces)keepSpaces=preference(L"KeepSpaces");
    return true;
}
void Service::showHint(TfEditCookie cookie,ITfContext* ctx,ITfRange* where,bool renew){
    if(manual)return;
    if(!showKeys||noPopup||!popup.handle()||!focused||!composition||!keyboard.canReview()||
       keyboard.paused()||!available(ctx)){popup.hide();return;}
    const auto raw=keyboard.spelling();
    if(raw.empty()){popup.hide();return;}
    if(!keyboard.hasPreview()){
        auto entry=keyboard.inspect(runner.dictionary(),answer);
        if(!entry||widen(raw)==entry.values.text){popup.hide();return;}
    }
    locate(cookie,ctx,where);
    if(positioned)popup.hint(caret,dpi,raw,renew);
    else popup.hide();
}
HRESULT Service::apply(TfEditCookie cookie,ITfContext *ctx,ITfRange *sel,Command command){
    if(!start())return S_FALSE;
    if(!command.preview&&!command.replace&&keyboard.rollover(command.stroke)){
        // Both changes are under this one TSF write lock. Confirm the new
        // insertion point in case ending the composition moved the caret.
        auto hr=apply(cookie,ctx,sel,Command{{Key::Accept}});
        if(hr!=S_OK||!active||!same(active.get(),ctx)||composition||keyboard.active())return S_FALSE;
        auto next=currentSelection(ctx,cookie);
        BOOL empty=FALSE;
        if(!next||FAILED(next->IsEmpty(cookie,&empty))||!empty||
           !allowedScope(ctx,cookie,next.get()))return S_FALSE;
        return apply(cookie,ctx,next.get(),std::move(command));
    }
    if(!command.preview&&!command.replace&&keyboard.resolution(command.stroke)&&answer.text.empty()&&job){
        const bool defer=command.stroke.key==Key::Space&&!queuedSpace&&popup.handle();
        if(!runner.get(job,answer,defer?38:queuedSpace?230:290)){
            if(defer){
                // Keep the original composition intact. Only this job can
                // complete the queued Space, via prediction() on the UI thread.
                queuedSpace=job;
                return S_OK;
            }
            // A late result must not make a long stretch of valid Pinyin
            // stick in Latin. Recover recognizable spans synchronously.
            auto backup=quickReading(runner.dictionary(),keyboard.input(),keyboard.left());
            // The full result may have arrived during the short lexical
            // pass. Use it if it belongs to this job, without waiting again.
            if(!runner.get(job,answer)){
                answer=std::move(backup);
                preferNames(runner.dictionary(),loadNames(runner.dictionary()),keyboard.input(),answer);
            }
        }
    }
    auto proposed=keyboard;
    if(!keyboard.active()&&!keyboard.paused()&&command.stroke.key==Key::Character){
        if(!localKeys)showKeys=preference(L"ShowSpelling");
        if(!localSpaces)keepSpaces=preference(L"KeepSpaces");
        proposed.setKeepSpace(keepSpaces);
        if(!proposed.searching())proposed.setNearby(beforeCaret(ctx,cookie,sel,runner.dictionary()));
    }
    Edit edit;
    if(command.replace){
        proposed.clear();edit={std::move(command.replacement),true,true};
    }else edit=command.preview?proposed.preview(runner.dictionary(),answer):
                                 proposed.press(runner.dictionary(),command.stroke,answer,0);
    if(command.preview&&edit.text==keyboard.display()){
        keyboard=std::move(proposed);showHint(cookie,ctx,sel);return S_OK;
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
        HRESULT hr=command.replace&&reviewRange?reviewRange->Clone(range.put()):
            insert->InsertTextAtSelection(cookie,TF_IAS_QUERYONLY,L"",0,range.put());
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
    if(command.preview){showHint(cookie,ctx,cursor.get());return S_OK;}
    bool carryHint=popup.visible()&&!manual&&!edit.finish&&showKeys&&keyboard.hasPreview();
    anchor.reset();manual=false;selected=0;answer=Choice{};job=queuedSpace=reviewJob=0;
    review={};reviewRange.reset();reviewOriginal.clear();
    if(!carryHint)closeList();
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
        if(keyboard.composingWord()){
            job=runner.suggest(keyboard);
            if(carryHint){
                // Defer the expensive caret lookup and window resize until
                // the host has laid out the new text. A burst of letters
                // needs one redraw, using the most recent spelling only.
                refreshHint=true;
                if(!requestingLayout&&popup.handle())
                    requestingLayout=!!PostMessageW(popup.handle(),layoutChanged,1,0);
            }
        }else{
            runner.reset(false);
            showHint(cookie,ctx,cursor.get());
        }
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
void Service::cancelReview(bool resume){
    manual=false;selected=0;
    bool editing=reviewJob!=0||(!job&&keyboard.composingWord());
    reviewJob=0;review={};reviewRange.reset();reviewOriginal.clear();closeList();
    if(editing&&keyboard.composingWord())job=runner.suggest(keyboard);
    if(resume&&keyboard.composingWord()&&job)prediction(job);
}
bool Service::openReview(){
    if(!active||!focused||writing||!available(active.get())||!start())return false;
    if(!manual){closeList(true);manual=true;selected=0;}
    if(keyboard.composingWord()&&answer.text.empty()&&job&&!runner.get(job,answer,24)){
        // Wait for the existing request. Never block the editor on a
        // duplicate inference or put an unfinished word into a list.
        if(popup.handle())return true;
        answer=quickReading(runner.dictionary(),keyboard.input(),keyboard.left());
        preferNames(runner.dictionary(),loadNames(runner.dictionary()),keyboard.input(),answer);
    }
    auto ctx=active;
    if(request(ctx.get(),Request::Inspect)!=S_OK||!review.active()){
        cancelReview(false);return false;
    }
    present();
    if(!canChoose()){cancelReview(false);return false;}
    return true;
}
void Service::confirm(const wstring& value){
    if(value.empty()||!active||!manual||!review.active()||!focused||writing||!available(active.get()))return;
    auto context=active;
    auto proposal=review.name(runner.dictionary());
    bool save=value==review.draft&&review.remember!=review.saved&&!proposal.text.empty();
    bool remember=review.remember;
    Command replace;
    replace.replace=true;
    replace.replacement=review.span.replace(value);
    auto hr=request(context.get(),Request::Write,std::move(replace));
    if(hr==S_OK&&save&&runner.running()){
        // The choice is persisted only after a deliberate Remember change
        // and a successful host edit, never as a side effect of typing.
        if(!storeName(runner.dictionary(),proposal,remember)&&!noPopup&&focused&&active&&same(active.get(),context.get()))
            popup.saveError(caret,dpi);
    }
    if(FAILED(hr))forget(false,false);
}
void Service::rebuildList(){
    selected=review.selection;
    // Retire the old TSF choices, but keep the local draft visible until
    // its replacement is ready. Remapping the window on every pick can
    // briefly expose an unpainted surface under load.
    closeList(true);present();
}
void Service::page(int index){
    if(!manual||!review.active()||!active||!focused||writing||!available(active.get())||
       index<0||index>=review.count())return;
    selected=review.selection=index;present();
}
void Service::choose(int index){
    if(!manual||!focused||!active||!review.active()||index<0||index>=review.count()||
       !available(active.get()))return;
    if(review.mode==Review::Mode::Characters||review.mode==Review::Mode::Parts||review.mode==Review::Mode::Range){
        auto& d=runner.dictionary();
        const bool wasRemembered=review.remember;
        auto prior=review.name(d);
        if(review.pick(d,index)){
            review.updateName(d,loadNames(d));
            // A Remember click is consent for the exact displayed entry.
            // Replacing a different word must not silently save that too.
            auto proposal=review.name(d);
            if(!proposal.text.empty()&&proposal.text==prior.text&&proposal.spelling==prior.spelling)
                review.remember=wasRemembered;
            rebuildList();
        }
    }else if(review.mode==Review::Mode::Words)confirm(review.value(index));
}
void Service::selectSpan(size_t first,size_t last){
    tap={};
    if(!manual||!active||!focused||writing||!available(active.get())||
       !review.active()||review.mode==Review::Mode::Edit)return;
    if(review.range(runner.dictionary(),first,last))rebuildList();
}
void Service::control(int action){
    tap={};
    if(!active||!focused||writing||!available(active.get()))return;
    if(action==OpenHit){if(!manual&&keyboard.canReview())openReview();return;}
    if(!manual||!review.active())return;
    const auto& d=runner.dictionary();
    if(action<=CursorBase){
        if(review.mode==Review::Mode::Edit){
            review.selectAll=false;
            review.cursor=std::min((size_t)(CursorBase-action),review.buffer.size());
            showLocal();
        }
        return;
    }
    if(action<=PartBase){
        if(review.part((size_t)(PartBase-action)))rebuildList();
        return;
    }
    if(action<=SingleBase){
        if(review.point(d,(size_t)(SingleBase-action),true))rebuildList();
        return;
    }
    if(action<=GlyphBase){
        if(review.point(d,(size_t)(GlyphBase-action)))rebuildList();
        return;
    }
    switch(action){
        case CloseHit:cancelReview(true);return;
        case SpaceHit:switchSpaces();return;
        case EditHit:case RetryHit:
            if(hostDraws||noPopup||review.mode==Review::Mode::Edit)return;
            review.editKeys(true);closeList(true);showLocal();
            if(action==RetryHit){
                reviewJob=runner.suggest(review.buffer,keyboard.left(),true);
                job=0;
            }
            return;
        case BackHit:
            if(review.mode!=Review::Mode::Edit)return;
            if(reviewJob){runner.reset(false);reviewJob=0;job=0;}
            review.backFromEdit();rebuildList();return;
        case LiteralHit:
            if(review.mode==Review::Mode::Edit){
                if(review.buffer.empty())return;
                auto literal=widen(review.buffer);
                if(review.returnMode!=Review::Mode::Words){
                    auto draft=review.draft;
                    draft.replace(review.focus,review.extent,literal);
                    literal=std::move(draft);
                }
                confirm(literal);
            }else confirm(widen(review.span.keys));
            return;
        case EarlierHit:case MoreHit:{
            bool forward=action==MoreHit;
            page(popup.expanded()?popup.pageIndex(forward):
                 std::clamp(selected+(forward?1:-1),0,review.count()-1));return;
        }
        case PriorGlyph:case NextGlyph:
            if(review.move(d,action==PriorGlyph?-1:1))rebuildList();return;
        case PriorPart:case NextPart:
            if(review.mode==Review::Mode::Characters&&!review.grouped){
                if(review.movePart(action==PriorPart?-1:1))rebuildList();
            }else if(review.step(d,action==PriorPart?-1:1))rebuildList();
            return;
        case ApplyHit:
            if(review.mode==Review::Mode::Edit)control(review.editedKeys()?ConvertHit:BackHit);
            else if(review.mode==Review::Mode::Words)confirm(review.value(selected));
            else confirm(review.draft);
            return;
        case RememberHit:
            if(!review.name(d).text.empty()){
                review.remember=!review.remember;
                if(review.mode==Review::Mode::Words)selected=review.selection=0;
                present();
            }
            return;
        case WordsHit:
            if(reviewJob){runner.reset(false);reviewJob=0;job=0;}
            review.words();rebuildList();return;
        case ConvertHit:
            if(review.mode!=Review::Mode::Edit||reviewJob||!review.editedKeys())return;
            if(review.buffer.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 '")!=string::npos){
                control(LiteralHit);return;
            }
            {
                auto left=keyboard.left();
                if(review.returnMode!=Review::Mode::Words&&review.focus)
                    left.consume(d,wstring_view(review.draft).substr(0,review.focus));
                reviewJob=runner.suggest(review.buffer,left,true);
                job=0;return;
            }
        default:return;
    }
}

void Service::reviewInput(WPARAM vk,LPARAM info){
    if(!manual||!active||writing)return;
    if(!review.active()){
        // Respond to a second keystroke even when the original prediction
        // is still pending. The user is now controlling the draft.
        if(keyboard.composingWord()&&answer.text.empty()&&job&&!runner.get(job,answer,36)){
            answer=quickReading(runner.dictionary(),keyboard.input(),keyboard.left());
            preferNames(runner.dictionary(),loadNames(runner.dictionary()),keyboard.input(),answer);
        }
        if(request(active.get(),Request::Inspect)!=S_OK){cancelReview(true);return;}
        present();
    }
    bool edit=review.mode==Review::Mode::Edit;
    if(down(VK_CONTROL)&&vk==VK_RETURN){control(ApplyHit);return;}
    if(vk==VK_F3){control(EditHit);return;}
    if(down(VK_SHIFT)&&vk==VK_RETURN){control(LiteralHit);return;}
    if(edit&&vk==VK_RETURN){control(review.editedKeys()?ConvertHit:BackHit);return;}
    if(!edit){
        if(vk==VK_F4){control(down(VK_SHIFT)?PriorPart:NextPart);return;}
        if(vk==VK_SPACE||vk==VK_RETURN){
            // A held Space must not walk through every word in a draft.
            if(info&(LPARAM(1)<<30))return;
            auto pointed=vk==VK_SPACE&&popup.expanded()?popup.pointed():NoHit;
            if(pointed>=0)choose(pointed);
            else if(pointed<=GlyphBase&&pointed>CursorBase)control(pointed);
            else choose(selected);
            return;
        }
        if(vk==VK_PRIOR||vk==VK_NEXT){control(vk==VK_PRIOR?EarlierHit:MoreHit);return;}
        if(vk==VK_LEFT||vk==VK_RIGHT){
            // Follow the row on screen. Start at the first or last word,
            // and keep character navigation when the user changes views.
            if(review.wordRow())
                control(vk==VK_LEFT?PriorPart:NextPart);
            else if(review.hasCharacters())control(vk==VK_LEFT?PriorGlyph:NextGlyph);
            else page((selected+review.count()+(vk==VK_LEFT?-1:1))%review.count());
            return;
        }
        if(vk==VK_UP||vk==VK_DOWN||vk==VK_TAB){
            bool reverse=vk==VK_UP||(vk==VK_TAB&&down(VK_SHIFT));
            page((selected+review.count()+(reverse?-1:1))%review.count());
            return;
        }
        if(vk==VK_HOME||vk==VK_END){page(vk==VK_HOME?0:review.count()-1);return;}
        if(noPopup||hostDraws)return;
        control(EditHit);edit=true;
    }
    if(edit){
        if(reviewJob){runner.reset(false);reviewJob=0;job=0;}
        if(vk==VK_LEFT||vk==VK_RIGHT)review.moveKey(vk==VK_LEFT?-1:1);
        else if(vk==VK_HOME||vk==VK_END)review.moveKey(vk==VK_HOME?-193:193);
        else if(vk==VK_DELETE||vk==VK_BACK)review.erase(vk==VK_DELETE);
        else if(down(VK_CONTROL)&&vk=='A')review.selectAll=true;
        else if(vk==VK_SPACE)review.insert(' ');
        else if(vk==VK_TAB){control(BackHit);return;}
        else{
            BYTE state[256]={};
            if(down(VK_SHIFT))state[VK_SHIFT]=0x80;
            state[VK_CAPITAL]=GetKeyState(VK_CAPITAL)&1;
            wchar_t chars[8]{};
            int n=ToUnicodeEx((UINT)vk,(UINT)((info>>16)&255),state,chars,8,4,GetKeyboardLayout(0));
            if(n==1&&chars[0]>=32&&chars[0]<=126)review.insert((char)chars[0]);
        }
        showLocal();
    }
}
void Service::prediction(DWORD revision) {
    if(!active||!focused||writing||!available(active.get()))return;
    if(manual&&reviewJob&&revision==reviewJob){
        Choice value;
        if(!review.active()||!runner.get(revision,value)||value.text.empty())return;
        reviewJob=0;
        if(request(active.get(),Request::Place)!=S_OK||!manual)return;
        auto& d=runner.dictionary();
        Reading entry=review.editSpan();
        entry.values=std::move(value);entry.keys=review.buffer;
        entry.values.offer(widen(entry.keys));
        auto strip=[](wstring& s){while(!s.empty()&&s.front()==L' ')s.erase(s.begin());};
        strip(entry.values.text);
        for(auto &s:entry.values.options)strip(s);
        if(entry.values.text.empty())return;
        auto picked=review.fromSelection;
        review.open(d,std::move(entry),loadNames(d),picked);
        review.converted=true;
        rebuildList();return;
    }
    if(!job||job!=revision||!keyboard.active()||!composition)return;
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
    if(!review.active())openReview();
}
void Service::present(){
    if(!manual||!focused||(!composition&&!reviewRange)||!review.active())return;
    if(review.mode==Review::Mode::Edit){showLocal();return;}
    if(ui&&!list){
        Ptr<CandidateList> element;
        element.attach(new(std::nothrow) CandidateList(this,active.get(),review.menu,selected));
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
    if(!manual||hostDraws||noPopup||!positioned||!focused||(!composition&&!reviewRange)||!review.active())
        popup.hide();
    else popup.show(caret,dpi,review,review.name(runner.dictionary()).text,
                    keepSpaces,keyboard.searching());
    if(list)list->shown(popup.visible());
}
void Service::closeList(bool keepPanel){
    if(!keepPanel)popup.hide();
    hostDraws=false;
    auto old=std::move(list);
    const auto id=std::exchange(uiId,TF_INVALID_COOKIE);
    if(old)old->close();
    if(ui&&id!=TF_INVALID_COOKIE){
        auto managerCopy=ui;
        managerCopy->EndUIElement(id);
    }
}
HRESULT Service::onListAction(ListAction what,UINT index){
    if(!list||!active||!focused||(!composition&&!reviewRange)||!manual||
       !review.active()||index>=(UINT)review.count())return E_UNEXPECTED;
    if(what==ListAction::Visibility){
        hostDraws=!index;showLocal();return S_OK;
    }
    if(writing||!available(active.get()))return S_FALSE;
    if(what==ListAction::Select){
        if((UINT)selected!=index)page((int)index);
        return S_OK;
    }
    if(what==ListAction::Cancel){
        cancelReview(true);return S_OK;
    }
    choose((int)index);return S_OK;
}
HRESULT Service::OnLayoutChange(ITfContext *ctx,int type,ITfContextView*){
    if(!active||!same(active.get(),ctx)||noPopup||(!composition&&!reviewRange)||
       (!manual&&!popup.visible()))return S_OK;
    if(type==2){positioned=false;popup.hide();return S_OK;}
    if(!requestingLayout&&popup.handle())
        requestingLayout=!!PostMessageW(popup.handle(),layoutChanged,0,0);
    return S_OK;
}
void Service::reposition(){
    const bool renew=std::exchange(refreshHint,false);
    if(requestingLayout&&active&&focused&&(composition||reviewRange)&&!writing&&
       (manual||popup.visible())&&request(active.get(),Request::Place)==S_OK){
        if(manual)showLocal();
        else if(positioned&&showKeys&&keyboard.canReview())popup.hint(caret,dpi,keyboard.spelling(),renew);
        else popup.hide();
    }
    requestingLayout=false;
}
void Service::switchSpaces(){
    if(!active||!focused||!composition||!keyboard.active()||keyboard.searching()||writing||!available(active.get()))return;
    keepSpaces=!keepSpaces;
    localSpaces=!storePreference(L"KeepSpaces",keepSpaces);
    keyboard.setKeepSpace(keepSpaces);
    if(manual)showLocal();
}
void Service::idle(){
    if(!keyboard.active()&&!manual)forget(true,false);
}
}
HRESULT createService(REFIID iid,void **out){
    auto s=new(std::nothrow) Service();
    if(!s)return E_OUTOFMEMORY;
    auto hr=s->QueryInterface(iid,out);s->Release();return hr;
}
}
