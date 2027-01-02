// Local integration probe. This uses the machine's real TSF manager, edit
// sessions, ranges and composition interfaces with a private in-memory store.
// It sends no synthetic input to the system or another application's window.
#include "stubs.hpp"
#include <algorithm>
#include <iostream>
using namespace seam::win;
using std::wstring;
struct TestStore final:mock::StubITextStoreACP,ITfContextOwnerCompositionSink {
    ULONG refs=1;
    Ptr<ITextStoreACPSink> sink;
    HWND owner=nullptr;
    wstring text;
    TS_SELECTION_ACP selection{0,0,{TS_AE_END,FALSE}};
    DWORD lock=0;
    int starts=0,ends=0,writes=0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id==IID_IUnknown||id==IID_ITextStoreACP)*out=static_cast<ITextStoreACP*>(this);
        else if(id==IID_ITfContextOwnerCompositionSink)*out=static_cast<ITfContextOwnerCompositionSink*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    SEAM_REFS
    HRESULT STDMETHODCALLTYPE OnStartComposition(ITfCompositionView*,BOOL *allow)override{
        *allow=TRUE;starts++;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnUpdateComposition(ITfCompositionView*,ITfRange*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnEndComposition(ITfCompositionView*)override{ends++;return S_OK;}
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID id,IUnknown *p,DWORD)override{
        if(id!=IID_ITextStoreACPSink)return E_NOINTERFACE;
        return sink.query(p,id)?S_OK:E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(IUnknown*)override{sink.reset();return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestLock(DWORD flags,HRESULT *hr)override{
        if(!sink)return E_FAIL;
        if(lock){*hr=TS_E_SYNCHRONOUS;return S_OK;}
        lock=flags;
        auto locked=sink;
        *hr=locked->OnLockGranted(flags);lock=0;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetStatus(TS_STATUS *s)override{
        s->dwDynamicFlags=0;s->dwStaticFlags=TS_SS_NOHIDDENTEXT;return S_OK;
    }
    bool valid(LONG a,LONG b)const{return a>=0&&b>=a&&b<=(LONG)text.size();}
    HRESULT STDMETHODCALLTYPE QueryInsert(LONG a,LONG b,ULONG,LONG *p,LONG *q)override{
        if(!valid(a,b))return TS_E_INVALIDPOS;
        *p=a;*q=b;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(ULONG index,ULONG count,TS_SELECTION_ACP *sel,ULONG *n)override{
        *n=0;
        if(count&&(index==0||index==TS_DEFAULT_SELECTION)){*n=1;*sel=selection;}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSelection(ULONG count,const TS_SELECTION_ACP *sel)override{
        if(count!=1||!valid(sel->acpStart,sel->acpEnd))return TS_E_INVALIDPOS;
        selection=*sel;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetText(LONG a,LONG b,WCHAR *dest,ULONG size,ULONG *out,
                 TS_RUNINFO *runs,ULONG maxRuns,ULONG *runCount,LONG *next)override{
        if(b==-1)b=(LONG)text.size();
        if(!valid(a,b))return TS_E_INVALIDPOS;
        ULONG n=b-a;if(dest)n=std::min(n,size);
        if(dest)text.copy(dest,n,a);
        if(out)*out=dest?n:0;
        if(runCount)*runCount=0;
        if(n&&maxRuns&&runs){runs->uCount=n;runs->type=TS_RT_PLAIN;if(runCount)*runCount=1;}
        if(next)*next=a+n;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetText(DWORD,LONG a,LONG b,const WCHAR *data,ULONG n,TS_TEXTCHANGE *change)override{
        if((lock&TS_LF_READWRITE)!=TS_LF_READWRITE)return TS_E_NOLOCK;
        if(!valid(a,b))return TS_E_INVALIDPOS;
        text.replace(a,b-a,data?data:L"",n);
        if(change)*change={a,b,a+(LONG)n};
        selection.acpStart=selection.acpEnd=a+(LONG)n;writes++;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(DWORD flags,const WCHAR* data,ULONG n,
                                   LONG *a,LONG *b,TS_TEXTCHANGE *change)override{
        auto start=selection.acpStart,end=selection.acpEnd;
        if(a)*a=start;
        if(flags&TS_IAS_QUERYONLY){if(b)*b=end;return S_OK;}
        if(b)*b=start+(LONG)n;
        return SetText(0,start,end,data,n,change);
    }
    HRESULT STDMETHODCALLTYPE GetEndACP(LONG *n)override{*n=(LONG)text.size();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetActiveView(TsViewCookie *id)override{*id=1;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetWnd(TsViewCookie,HWND *w)override{*w=owner;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TsViewCookie,LONG,LONG,RECT *r,BOOL *clip)override{
        *r={240,280,242,300};*clip=FALSE;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetScreenExt(TsViewCookie,RECT *r)override{*r={0,0,900,600};return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestSupportedAttrs(DWORD,ULONG,const TS_ATTRID*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestAttrsAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE RetrieveRequestedAttrs(ULONG,TS_ATTRVAL*,ULONG *n)override{*n=0;return S_OK;}
};
static void pump(DWORD ms){
    auto end=GetTickCount64()+ms;
    MSG msg{};
    do{
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        Sleep(3);
    }while(GetTickCount64()<end);
}
#define CHECKED(call) do {const HRESULT result=(call);if(FAILED(result)){std::cerr<<#call<<" returned 0x"<<std::hex<<(unsigned)result<<"\n";return 1;}}while(false)

int check(ProcessorEx *keyboard,HWND window){
    Ptr<ITfThreadMgr> manager;CHECKED(TF_CreateThreadMgr(manager.put()));
    Ptr<ITfThreadMgrEx> ex;
    TfClientId ownerId=0;
    if(ex.query(manager.get(),IID_ITfThreadMgrEx)){
        CHECKED(ex->ActivateEx(&ownerId,TF_TMAE_NOACTIVATETIP|TF_TMAE_NOACTIVATEKEYBOARDLAYOUT));
    }else CHECKED(manager->Activate(&ownerId));
    Ptr<ITfDocumentMgr> doc;CHECKED(manager->CreateDocumentMgr(doc.put()));
    Ptr<TestStore> store;store.attach(new TestStore());store->owner=window;
    Ptr<ITfContext> ctx;TfEditCookie cookie=0;
    CHECKED(doc->CreateContext(ownerId,0,static_cast<ITextStoreACP*>(store.get()),ctx.put(),&cookie));
    CHECKED(doc->Push(ctx.get()));
    CHECKED(manager->SetFocus(doc.get()));
    Ptr<ITfContextComposition> compositions;
    Ptr<ITfInsertAtSelection> insert;
    std::cout<<"Native TSF document opened. Composition interface: "<<compositions.query(ctx.get(),IID_ITfContextComposition)
             <<", insertion interface: "<<insert.query(ctx.get(),IID_ITfInsertAtSelection)<<"\n";
    if(!compositions||!insert){
        std::cerr<<"This host does not expose both required TSF interfaces. Live composition was not tested.\n";
        manager->SetFocus(nullptr);doc->Pop(TF_POPF_ALL);
        ctx.reset();doc.reset();manager->Deactivate();
        return 77;
    }
    Ptr<ITfClientId> ids;TfClientId tip=ownerId;
    if(ids.query(manager.get(),IID_ITfClientId))ids->GetClientId(ServiceId,&tip);
    if(!tip)tip=ownerId;
    CHECKED(keyboard->ActivateEx(manager.get(),tip,0));
    Ptr<ITfKeyEventSink> keys;CHECKED(keyboard->QueryInterface(IID_ITfKeyEventSink,keys.address()));
    CHECKED(keys->OnSetFocus(TRUE));
    bool ok=true;
    for(auto c:wstring(L"wodefajiao")){
        auto key=VkKeyScanW(c)&255;
        auto info=1|(MapVirtualKeyW(key,MAPVK_VK_TO_VSC)<<16);
        BOOL preview=0,used=0;
        CHECKED(keys->OnTestKeyDown(ctx.get(),key,info,&preview));
        if(preview)CHECKED(keys->OnKeyDown(ctx.get(),key,info,&used));
        if(!used){std::cerr<<"Key passed through. Preview: "<<preview<<" Index: "<<store->writes<<"\n";ok=false;break;}
        BOOL up=0;CHECKED(keys->OnKeyUp(ctx.get(),key,info,&up));
        pump(5);
    }
    for(int i=0;i<400&&store->text!=L"我的发胶";i++)pump(5);
    ok=ok&&store->text==L"我的发胶";
    BOOL taken=FALSE;
    CHECKED(keys->OnKeyDown(ctx.get(),VK_TAB,1,&taken));
    ok=ok&&!taken;
    for(int i=0;i<300&&store->starts>store->ends;i++)pump(5);
    std::cout<<"Starts "<<store->starts<<", ends "<<store->ends<<", writes "<<store->writes<<"\n";
    ok=ok&&store->text==L"我的发胶"&&store->starts==1&&store->ends==1;
    CHECKED(keyboard->Deactivate());keys.reset();
    manager->SetFocus(nullptr);doc->Pop(TF_POPF_ALL);
    ctx.reset();doc.reset();CHECKED(manager->Deactivate());
    if(ok)std::cout<<"Live TSF composition passed\n";
    return ok?0:2;
}
int wmain(int argc,WCHAR **argv){
    if(argc!=2)return 64;
    std::cout.setf(std::ios::unitbuf);
    CHECKED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    auto dll=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    if(!dll)return 3;
    using Create=HRESULT(STDAPICALLTYPE*)(REFCLSID,REFIID,void**);
    auto get=reinterpret_cast<Create>(GetProcAddress(dll,"DllGetClassObject"));
    if(!get)return 4;
    Ptr<IClassFactory> factory;CHECKED(get(ServiceId,IID_IClassFactory,factory.address()));
    Ptr<ProcessorEx> keyboard;CHECKED(factory->CreateInstance(nullptr,ProcessorExId,keyboard.address()));
    auto window=CreateWindowExW(0,L"STATIC",L"Seam TSF test",WS_OVERLAPPEDWINDOW,
                                  100,100,720,400,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    ShowWindow(window,SW_SHOW);SetForegroundWindow(window);SetFocus(window);pump(15);
    int status=check(keyboard.get(),window);
    keyboard.reset();factory.reset();
    DestroyWindow(window);CoUninitialize();
    return status;
}
