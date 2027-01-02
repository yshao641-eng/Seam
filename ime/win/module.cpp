#include "tsf.hpp"
namespace seam::win {
HINSTANCE module=nullptr;
volatile LONG objects=0;
class Factory final: public IClassFactory, Tracked {
public:
    SEAM_SINGLE(IClassFactory)
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer,REFIID iid,void **out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(outer)return CLASS_E_NOAGGREGATION;
        return createService(iid,out);
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock)override {
        if(lock)InterlockedIncrement(&objects);else InterlockedDecrement(&objects);
        return S_OK;
    }
};
}

extern "C" BOOL WINAPI DllMain(HINSTANCE instance,DWORD why,LPVOID){
    if(why==DLL_PROCESS_ATTACH)seam::win::module=instance;
    return TRUE;
}
STDAPI DllCanUnloadNow(){
    return InterlockedCompareExchange(&seam::win::objects,0,0)==0?S_OK:S_FALSE;
}
STDAPI DllGetClassObject(REFCLSID clsid,REFIID iid,void **out){
    using namespace seam::win;
    if(!out)return E_POINTER;
    *out=nullptr;
    if(clsid!=ServiceId)return CLASS_E_CLASSNOTAVAILABLE;
    auto f=new(std::nothrow) Factory;
    if(!f)return E_OUTOFMEMORY;
    HRESULT hr=f->QueryInterface(iid,out);f->Release();
    return hr;
}
STDAPI DllRegisterServer(){return seam::win::registerService(true);}
STDAPI DllUnregisterServer(){return seam::win::registerService(false);}
