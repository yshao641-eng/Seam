#include "tsf.hpp"
#include "runner.hpp"
#include "elements.hpp"
namespace seam::win {
namespace {
constexpr wchar_t classKey[]=L"SOFTWARE\\Classes\\CLSID\\{C42DC7AA-883F-4E4A-9605-6183B487583E}";
constexpr wchar_t serverKey[]=L"SOFTWARE\\Classes\\CLSID\\{C42DC7AA-883F-4E4A-9605-6183B487583E}\\InprocServer32";
constexpr REGSAM nativeView=sizeof(void*)==8?KEY_WOW64_64KEY:KEY_WOW64_32KEY;

HRESULT writeValue(const wchar_t *path,const wchar_t *key,const std::wstring &value,REGSAM view){
    HKEY node=nullptr;
    auto ec=RegCreateKeyExW(HKEY_LOCAL_MACHINE,path,0,nullptr,0,KEY_SET_VALUE|view,nullptr,&node,nullptr);
    if(ec==ERROR_SUCCESS) {
        ec=RegSetValueExW(node,key,0,REG_SZ,(const BYTE*)value.c_str(),(DWORD)((value.size()+1)*sizeof(wchar_t)));
        RegCloseKey(node);
    }
    return HRESULT_FROM_WIN32(ec);
}
HRESULT writeClass(const std::wstring &dll,REGSAM view){
    HRESULT hr=writeValue(classKey,nullptr,Name,view);
    if(SUCCEEDED(hr))hr=writeValue(serverKey,nullptr,dll,view);
    if(SUCCEEDED(hr))hr=writeValue(serverKey,L"ThreadingModel",L"Apartment",view);
    return hr;
}
HRESULT eraseClass(REGSAM view) {
    for(auto key:{serverKey,classKey}){
        auto result=RegDeleteKeyExW(HKEY_LOCAL_MACHINE,key,view,0);
        if(result!=ERROR_SUCCESS&&result!=ERROR_FILE_NOT_FOUND&&result!=ERROR_PATH_NOT_FOUND)
            return HRESULT_FROM_WIN32(result);
    }
    return S_OK;
}
void userProfile(bool enabled) {
    // Ask Windows to list this keyboard for the current user. Do not set
    // the default keyboard or switch any running application's profile.
    HMODULE input=LoadLibraryExW(L"input.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(input){
        using Install=BOOL(WINAPI*)(LPCWSTR,DWORD);
        const auto install=reinterpret_cast<Install>(GetProcAddress(input,"InstallLayoutOrTip"));
        if(install)install(Layout,enabled?0:1); // ILOT_UNINSTALL
        FreeLibrary(input);
    }
}
HRESULT profiles(bool install,const std::wstring& dll) {
    Ptr<ITfInputProcessorProfiles> p;
    Ptr<ITfCategoryMgr> c;
    auto hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfiles,p.address());
    if(FAILED(hr))return hr;
    hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,c.address());
    if(FAILED(hr))return hr;
    const GUID types[]={GUID_TFCAT_TIP_KEYBOARD,GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                        UiElementCategory,ImmersiveCategory};
    if(!install){
        userProfile(false);
        p->EnableLanguageProfile(ServiceId,Language,ProfileId,FALSE);
        for(auto& type:types)c->UnregisterCategory(ServiceId,type,ServiceId);
        Ptr<ITfInputProcessorProfileMgr> manager;
        if(manager.query(p.get(),IID_ITfInputProcessorProfileMgr))
            manager->UnregisterProfile(ServiceId,Language,ProfileId,0);
        p->RemoveLanguageProfile(ServiceId,Language,ProfileId);
        hr=p->Unregister(ServiceId);
        return (hr==E_INVALIDARG||hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))?S_OK:hr;
    }
    Ptr<ITfInputProcessorProfileMgr> manager;
    hr=E_NOINTERFACE;
    if(manager.query(p.get(),IID_ITfInputProcessorProfileMgr)){
        hr=manager->RegisterProfile(ServiceId,Language,ProfileId,Name,(ULONG)wcslen(Name),
            dll.c_str(),(ULONG)dll.size(),0,nullptr,0,TRUE,0);
    }
    // Older text-service implementations expose only the original interface.
    if(FAILED(hr)){
        hr=p->Register(ServiceId);
        if(FAILED(hr)&&hr!=TF_E_ALREADY_EXISTS)return hr;
        hr=p->AddLanguageProfile(ServiceId,Language,ProfileId,Name,(ULONG)wcslen(Name),
            dll.c_str(),(ULONG)dll.size(),0);
        if(FAILED(hr)&&hr!=TF_E_ALREADY_EXISTS)return hr;
    }
    for(auto& type:types){
        hr=c->RegisterCategory(ServiceId,type,ServiceId);
        if(FAILED(hr)&&hr!=TF_E_ALREADY_EXISTS)return hr;
    }
    p->EnableLanguageProfileByDefault(ServiceId,Language,ProfileId,TRUE);
    p->EnableLanguageProfile(ServiceId,Language,ProfileId,TRUE);
    userProfile(true);
    return S_OK;
}
}
HRESULT registerService(bool install) {
    const auto path=pathOf(module),folder=dirOf(module);
    if(path.empty()||folder.empty())return E_INVALIDARG;
    const auto secondary=folder+L"Seam32.dll";
    if(install){
        ModelFile data;
        if(!data.open(folder))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if(sizeof(void*)==8&&GetFileAttributesW(secondary.c_str())==INVALID_FILE_ATTRIBUTES)
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    const auto init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return init;
    HRESULT hr=S_OK;
    if(install){
        hr=writeClass(path,nativeView);
        if(SUCCEEDED(hr)&&sizeof(void*)==8)hr=writeClass(secondary,KEY_WOW64_32KEY);
        if(SUCCEEDED(hr))hr=profiles(true,path);
    }
    if(!install||FAILED(hr)){
        auto cleanup=profiles(false,path);
        auto reg=eraseClass(nativeView);
        if(sizeof(void*)==8){
            auto other=eraseClass(KEY_WOW64_32KEY);
            if(SUCCEEDED(reg))reg=other;
        }
        if(!install)hr=FAILED(cleanup)?cleanup:reg;
    }
    if(SUCCEEDED(init))CoUninitialize();
    return hr;
}
}
