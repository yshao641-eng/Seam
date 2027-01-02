#pragma once
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <msctf.h>
#include <inputscope.h>
#include <string>
#include <new>
#include <utility>

namespace seam::win {
inline constexpr GUID ServiceId{0xc42dc7aa,0x883f,0x4e4a,{0x96,0x05,0x61,0x83,0xb4,0x87,0x58,0x3e}};
inline constexpr GUID ProfileId{0xcdec8368,0x65b8,0x4b5d,{0xac,0xac,0x9b,0xe0,0x4e,0x45,0x79,0xb6}};
inline constexpr GUID AttributeId{0x1eda91a3,0x3dc1,0x409e,{0x89,0xb6,0x71,0x95,0x29,0x01,0x05,0x07}};
inline constexpr LANGID Language=0x0804;
inline constexpr wchar_t Name[]=L"Seam · English + 拼音";
inline constexpr wchar_t Layout[]=L"0x0804:{C42DC7AA-883F-4E4A-9605-6183B487583E}{CDEC8368-65B8-4B5D-ACAC-9BE04E4579B6}";
// Windows SDK interfaces not yet declared by every MinGW release.
inline constexpr GUID ProcessorExId{0x6e4e2102,0xf9cd,0x433d,{0xb4,0x96,0x30,0x3c,0xe0,0x3a,0x65,0x07}};
struct ProcessorEx: ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr*,TfClientId,DWORD)=0;
};
inline constexpr GUID ProviderId{0xfee47777,0x163c,0x4769,{0x99,0x6a,0x6e,0x9c,0x50,0xad,0x8f,0x54}};
struct AttributeProvider: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID,ITfDisplayAttributeInfo**)=0;
};
inline constexpr GUID InputScopeProp{0x1713dd5a,0x68e7,0x4a5b,{0x9a,0xf6,0x59,0x2a,0x59,0x5c,0x77,0x8d}};
inline constexpr GUID InputScopeId{0xfde1eaee,0x6924,0x4cdf,{0x91,0xe7,0xda,0x38,0xcf,0xf5,0x55,0x9d}};

template<class T> class Ptr {
    T *value=nullptr;
public:
    Ptr()=default;
    explicit Ptr(T *p):value(p){if(value)value->AddRef();}
    Ptr(const Ptr &p):Ptr(p.value){}
    Ptr(Ptr &&p)noexcept:value(std::exchange(p.value,nullptr)){}
    ~Ptr(){reset();}
    Ptr& operator=(Ptr other)noexcept{std::swap(value,other.value);return *this;}
    T* operator->()const{return value;}
    explicit operator bool()const{return value!=nullptr;}
    T* get()const{return value;}
    T* detach(){return std::exchange(value,nullptr);}
    void reset(){auto old=detach();if(old)old->Release();}
    void attach(T* obj){reset();value=obj;}
    T** put(){reset();return &value;}
    void** address(){return reinterpret_cast<void**>(put());}
    template<class U>bool query(U *from,REFIID iid){
        reset();
        return from&&SUCCEEDED(from->QueryInterface(iid,address()))&&value;
    }
};
inline bool same(IUnknown *a,IUnknown *b){
    if(a==b)return true;
    Ptr<IUnknown> ca,cb;
    return ca.query(a,IID_IUnknown)&&cb.query(b,IID_IUnknown)&&ca.get()==cb.get();
}
inline std::wstring pathOf(HMODULE instance) {
    std::wstring path(32768,L'\0');
    DWORD n=GetModuleFileNameW(instance,path.data(),(DWORD)path.size());
    if(!n||n>=path.size())return {};
    path.resize(n);return path;
}
inline std::wstring dirOf(HMODULE instance) {
    auto path=pathOf(instance);
    auto pos=path.rfind(L'\\');
    return pos==std::wstring::npos?L"":path.substr(0,pos+1);
}
extern HINSTANCE module;
extern volatile LONG objects;
struct Tracked {
    volatile LONG refs=1;
    Tracked(){InterlockedIncrement(&objects);}
    Tracked(const Tracked&)=delete;
    ~Tracked(){InterlockedDecrement(&objects);}
};
#define SEAM_REFS \
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);} \
    ULONG STDMETHODCALLTYPE Release() override {ULONG n=InterlockedDecrement(&refs);if(!n)delete this;return n;}
#define SEAM_SINGLE(T) \
    SEAM_REFS \
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **p)override{ \
        if(!p)return E_POINTER;*p=nullptr; \
        if(iid!=IID_IUnknown&&iid!=IID_##T)return E_NOINTERFACE; \
        *p=static_cast<T*>(this);AddRef();return S_OK; \
    }

HRESULT createService(REFIID iid,void **out);
HRESULT enumAttribute(IEnumTfDisplayAttributeInfo**);
HRESULT getAttribute(REFGUID,ITfDisplayAttributeInfo**);
HRESULT registerService(bool install);
}
