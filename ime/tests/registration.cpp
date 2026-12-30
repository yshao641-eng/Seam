// Read-only check of the installed COM class and TSF profile for this process
// architecture. Does not install, enable or switch any input methods.
#include "tsf.hpp"
#include <iostream>
using namespace duet::win;

static int probe(){
    Ptr<ProcessorEx> processor;
    auto hr=CoCreateInstance(ServiceId,nullptr,CLSCTX_INPROC_SERVER,ProcessorExId,processor.address());
    if(FAILED(hr)||!processor){std::cerr<<"COM activation failed "<<std::hex<<(unsigned)hr<<"\n";return 1;}
    Ptr<ITfKeyEventSink> sink;
    if(!sink.query(processor.get(),IID_ITfKeyEventSink))return 2;
    Ptr<ITfInputProcessorProfiles> p;
    if(FAILED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,
                              IID_ITfInputProcessorProfiles,p.address())))return 3;
    Ptr<IEnumTfLanguageProfiles> profiles;
    bool found=false;
    if(SUCCEEDED(p->EnumLanguageProfiles(Language,profiles.put()))&&profiles){
        TF_LANGUAGEPROFILE item{};
        ULONG count=0;
        while(profiles->Next(1,&item,&count)==S_OK&&count){
            if(item.clsid==ServiceId&&item.guidProfile==ProfileId){found=true;break;}
        }
    }
    BSTR name=nullptr;
    hr=p->GetLanguageProfileDescription(ServiceId,Language,ProfileId,&name);
    if(SUCCEEDED(hr)&&name){
        if(std::wstring(name)!=Name){SysFreeString(name);return 4;}
        found=true;
    }
    SysFreeString(name);
    if(!found){
        std::cerr<<"No language profile reported by TSF. Description result "<<std::hex<<(unsigned)hr<<"\n";
        return 5;
    }
    BOOL enabled=FALSE;
    hr=p->IsEnabledLanguageProfile(ServiceId,Language,ProfileId,&enabled);
    std::cout<<8*sizeof(void*)<<"-bit COM activation and language profile passed. Enabled for user: "
             <<(FAILED(hr)?"unknown":enabled?"yes":"no")<<"\n";
    return 0;
}
int wmain(){
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr))return 10;
    int result=probe();
    CoUninitialize();
    return result;
}
