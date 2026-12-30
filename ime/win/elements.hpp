#pragma once
#include "tsf.hpp"
#include "engine.hpp"

namespace duet::win {
// These vtables follow msctf.h from the Windows SDK. Several MinGW versions
// declare the base UIElement interfaces but omit these three derived types.
inline constexpr GUID LayoutSinkId{0x2af2d06a,0xdd5b,0x4927,{0xa0,0xb4,0x54,0xf1,0x9c,0x91,0xfa,0xde}};
inline constexpr GUID ListId{0xea1ea138,0x19df,0x11d7,{0xa6,0xd2,0x00,0x06,0x5b,0x84,0x43,0x5c}};
inline constexpr GUID ListBehaviorId{0x85fad185,0x58ce,0x497a,{0x94,0x60,0x35,0x53,0x66,0xb6,0x4b,0x9a}};
inline constexpr GUID ListGuid{0x326891ff,0x18d7,0x448f,{0xbc,0xe1,0xa4,0x77,0x78,0xbb,0x35,0x45}};
inline constexpr GUID UiElementCategory{0x49d2f9cf,0x1f5e,0x11d7,{0xa6,0xd3,0x00,0x06,0x5b,0x84,0x43,0x5c}};
inline constexpr GUID ImmersiveCategory{0x13a016df,0x560b,0x46cd,{0x94,0x7a,0x4c,0x3a,0xf1,0xe0,0xe3,0x5d}};
struct LayoutSink: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE OnLayoutChange(ITfContext*,int,ITfContextView*)=0;
};
struct ListBehavior: ITfUIElement {
    virtual HRESULT STDMETHODCALLTYPE GetUpdatedFlags(DWORD*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetCount(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetSelection(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetString(UINT,BSTR*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetPageIndex(UINT*,UINT,UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE SetPageIndex(UINT*,UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPage(UINT*)=0;
    virtual HRESULT STDMETHODCALLTYPE SetSelection(UINT)=0;
    virtual HRESULT STDMETHODCALLTYPE Finalize()=0;
    virtual HRESULT STDMETHODCALLTYPE Abort()=0;
};
enum class ListAction {Visibility,Select,Commit,Cancel};
struct ListHost {
    virtual HRESULT onListAction(ListAction,UINT)=0;
};
// Apps can render their own candidate list through ITfUIElementMgr. No
// pointer to the text service or a document survives EndUIElement.
class CandidateList final: public ListBehavior,Tracked {
    ListHost *host;
    Ptr<ITfDocumentMgr> doc;
    vector<wstring> values;
    vector<UINT> pages{0};
    UINT current;
    DWORD updated=0x3f;
    bool visible=false;
public:
    CandidateList(ListHost *h,ITfContext *ctx,const Choice& choice,UINT index);
    DUET_REFS
    void close();
    void select(UINT index){current=index;updated=0x24;}
    void shown(bool b){visible=b;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**)override;
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR*)override;
    HRESULT STDMETHODCALLTYPE GetGUID(GUID*)override;
    HRESULT STDMETHODCALLTYPE Show(BOOL)override;
    HRESULT STDMETHODCALLTYPE IsShown(BOOL*)override;
    HRESULT STDMETHODCALLTYPE GetUpdatedFlags(DWORD*)override;
    HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr**)override;
    HRESULT STDMETHODCALLTYPE GetCount(UINT*)override;
    HRESULT STDMETHODCALLTYPE GetSelection(UINT*)override;
    HRESULT STDMETHODCALLTYPE GetString(UINT,BSTR*)override;
    HRESULT STDMETHODCALLTYPE GetPageIndex(UINT*,UINT,UINT*)override;
    HRESULT STDMETHODCALLTYPE SetPageIndex(UINT*,UINT)override;
    HRESULT STDMETHODCALLTYPE GetCurrentPage(UINT*)override;
    HRESULT STDMETHODCALLTYPE SetSelection(UINT)override;
    HRESULT STDMETHODCALLTYPE Finalize()override;
    HRESULT STDMETHODCALLTYPE Abort()override;
};
}
