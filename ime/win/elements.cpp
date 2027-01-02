#include "elements.hpp"
namespace seam::win {
CandidateList::CandidateList(ListHost *h,ITfContext *ctx,const Choice& choice,UINT index)
    :host(h),values{choice.text},current(index) {
    if(ctx)ctx->GetDocumentMgr(doc.put());
    values.insert(values.end(),choice.options.begin(),choice.options.end());
    for(auto& value:values)if(!value.empty()&&value[0]==L' ')value.erase(0,1);
}
void CandidateList::close(){
    host=nullptr;visible=false;current=0;values.clear();pages.clear();doc.reset();
}
HRESULT CandidateList::QueryInterface(REFIID id,void **out){
    if(!out)return E_POINTER;
    *out=nullptr;
    if(id!=IID_IUnknown&&id!=IID_ITfUIElement&&id!=ListId&&id!=ListBehaviorId)return E_NOINTERFACE;
    *out=static_cast<ListBehavior*>(this);AddRef();return S_OK;
}
HRESULT CandidateList::GetDescription(BSTR *out){
    if(!out)return E_POINTER;
    *out=SysAllocString(Name);return *out?S_OK:E_OUTOFMEMORY;
}
HRESULT CandidateList::GetGUID(GUID *out){
    if(!out)return E_POINTER;
    *out=ListGuid;return S_OK;
}
HRESULT CandidateList::Show(BOOL on){
    return host?host->onListAction(ListAction::Visibility,!!on):E_UNEXPECTED;
}
HRESULT CandidateList::IsShown(BOOL *out){
    if(!out)return E_POINTER;
    *out=visible;return S_OK;
}
HRESULT CandidateList::GetUpdatedFlags(DWORD *out){
    if(!out)return E_POINTER;
    *out=updated;return S_OK;
}
HRESULT CandidateList::GetDocumentMgr(ITfDocumentMgr **out){
    if(!out)return E_POINTER;
    *out=doc.get();
    if(!*out)return E_FAIL;
    (*out)->AddRef();return S_OK;
}
HRESULT CandidateList::GetCount(UINT *out){
    if(!out)return E_POINTER;
    *out=(UINT)values.size();return S_OK;
}
HRESULT CandidateList::GetSelection(UINT *out){
    if(!out)return E_POINTER;
    *out=current;return host?S_OK:E_UNEXPECTED;
}
HRESULT CandidateList::GetString(UINT index,BSTR *out){
    if(!out)return E_POINTER;
    *out=nullptr;
    if(index>=values.size())return E_INVALIDARG;
    *out=SysAllocString(values[index].c_str());
    return *out?S_OK:E_OUTOFMEMORY;
}
HRESULT CandidateList::GetPageIndex(UINT *indices,UINT size,UINT *out){
    if(!out)return E_POINTER;
    *out=(UINT)pages.size();
    if(!indices)return size?E_POINTER:S_OK;
    auto n=std::min(size,*out);
    std::copy_n(pages.begin(),n,indices);
    return n<*out?S_FALSE:S_OK;
}
HRESULT CandidateList::SetPageIndex(UINT *indices,UINT count){
    if(!indices)return E_POINTER;
    if(!count||count>values.size()||indices[0])return E_INVALIDARG;
    for(UINT i=1;i<count;i++)if(indices[i]<=indices[i-1]||indices[i]>=values.size())return E_INVALIDARG;
    pages.assign(indices,indices+count);updated=0x30;
    return S_OK;
}
HRESULT CandidateList::GetCurrentPage(UINT *out){
    if(!out)return E_POINTER;
    *out=0;
    if(pages.empty())return E_UNEXPECTED;
    for(UINT i=1;i<pages.size()&&pages[i]<=current;i++)*out=i;
    return S_OK;
}
HRESULT CandidateList::SetSelection(UINT index){
    if(index>=values.size())return E_INVALIDARG;
    return host?host->onListAction(ListAction::Select,index):E_UNEXPECTED;
}
HRESULT CandidateList::Finalize(){
    return host?host->onListAction(ListAction::Commit,current):E_UNEXPECTED;
}
HRESULT CandidateList::Abort(){
    return host?host->onListAction(ListAction::Cancel,current):E_UNEXPECTED;
}
}
