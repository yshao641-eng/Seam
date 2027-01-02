#include "tsf.hpp"
namespace seam::win {
namespace {
class Underline final: public ITfDisplayAttributeInfo,Tracked {
    TF_DISPLAYATTRIBUTE attr{};
public:
    Underline(){Reset();}
    SEAM_SINGLE(ITfDisplayAttributeInfo)
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* guid)override{
        if(!guid)return E_POINTER;*guid=AttributeId;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* p)override{
        if(!p)return E_POINTER;
        *p=SysAllocString(L"Seam composition");return *p?S_OK:E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE GetAttributeInfo(TF_DISPLAYATTRIBUTE* out)override{
        if(!out)return E_POINTER;*out=attr;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetAttributeInfo(const TF_DISPLAYATTRIBUTE* value)override{
        if(!value)return E_POINTER;attr=*value;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Reset()override{
        attr={};attr.crText.type=attr.crBk.type=attr.crLine.type=TF_CT_NONE;
        attr.lsStyle=TF_LS_NONE;attr.bAttr=TF_ATTR_INPUT;return S_OK;
    }
};
class Enumerator final:public IEnumTfDisplayAttributeInfo,Tracked {
    bool used=false;
public:
    explicit Enumerator(bool end=false):used(end){}
    SEAM_SINGLE(IEnumTfDisplayAttributeInfo)
    HRESULT STDMETHODCALLTYPE Clone(IEnumTfDisplayAttributeInfo** dest)override{
        if(!dest)return E_POINTER;
        *dest=new(std::nothrow) Enumerator(used);
        return *dest?S_OK:E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE Next(ULONG count,ITfDisplayAttributeInfo **dest,ULONG *n)override{
        if(!dest||(!n&&count!=1))return E_POINTER;
        if(n)*n=0;
        if(!count)return S_OK;
        if(used)return S_FALSE;
        auto hr=getAttribute(AttributeId,dest);
        if(FAILED(hr))return hr;
        used=true;if(n)*n=1;
        return count==1?S_OK:S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Reset()override{used=false;return S_OK;}
    HRESULT STDMETHODCALLTYPE Skip(ULONG count)override{
        if(!count)return S_OK;
        bool more=!used;used=true;
        return count==1&&more?S_OK:S_FALSE;
    }
};
}
HRESULT enumAttribute(IEnumTfDisplayAttributeInfo** p){
    if(!p)return E_POINTER;*p=new(std::nothrow) Enumerator;
    return *p?S_OK:E_OUTOFMEMORY;
}
HRESULT getAttribute(REFGUID id,ITfDisplayAttributeInfo **p){
    if(!p)return E_POINTER;
    *p=nullptr;
    if(id!=AttributeId)return E_INVALIDARG;
    *p=new(std::nothrow) Underline;
    return *p?S_OK:E_OUTOFMEMORY;
}
}
