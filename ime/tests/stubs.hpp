#pragma once
// Minimal mock interface implementations for the TSF host tests.
// Signatures follow the MinGW-w64 headers. Only explicitly used methods succeed.
#include "tsf.hpp"
namespace mock {
struct StubITfThreadMgr:public ITfThreadMgr {
    HRESULT STDMETHODCALLTYPE Activate(TfClientId *ptid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Deactivate()override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CreateDocumentMgr(ITfDocumentMgr **ppdim)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumDocumentMgrs(IEnumTfDocumentMgrs **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFocus(ITfDocumentMgr **ppdimFocus)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetFocus(ITfDocumentMgr *pdimFocus)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE AssociateFocus(HWND hwnd, ITfDocumentMgr *pdimNew, ITfDocumentMgr **ppdimPrev)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsThreadFocus(WINBOOL *pfThreadFocus)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFunctionProvider(REFCLSID clsid, ITfFunctionProvider **ppFuncProv)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumFunctionProviders(IEnumTfFunctionProviders **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetGlobalCompartment(ITfCompartmentMgr **ppCompMgr)override{return E_NOTIMPL;}
};
struct StubITfKeystrokeMgr:public ITfKeystrokeMgr {
    HRESULT STDMETHODCALLTYPE AdviseKeyEventSink(TfClientId tid, ITfKeyEventSink *pSink, WINBOOL fForeground)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE UnadviseKeyEventSink(TfClientId tid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetForeground(CLSID *pclsid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TestKeyDown(WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TestKeyUp(WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE KeyDown(WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE KeyUp(WPARAM wParam, LPARAM lParam, WINBOOL *pfEaten)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPreservedKey(ITfContext *pic, const TF_PRESERVEDKEY *pprekey, GUID *pguid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsPreservedKey(REFGUID rguid, const TF_PRESERVEDKEY *pprekey, WINBOOL *pfRegistered)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE PreserveKey(TfClientId tid, REFGUID rguid, const TF_PRESERVEDKEY *prekey, const WCHAR *pchDesc, ULONG cchDesc)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE UnpreserveKey(REFGUID rguid, const TF_PRESERVEDKEY *pprekey)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetPreservedKeyDescription(REFGUID rguid, const WCHAR *pchDesc, ULONG cchDesc)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPreservedKeyDescription(REFGUID rguid, BSTR *pbstrDesc)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SimulatePreservedKey(ITfContext *pic, REFGUID rguid, WINBOOL *pfEaten)override{return E_NOTIMPL;}
};
struct StubITfContext:public ITfContext {
    HRESULT STDMETHODCALLTYPE RequestEditSession(TfClientId tid, ITfEditSession *pes, DWORD dwFlags, HRESULT *phrSession)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InWriteSession(TfClientId tid, WINBOOL *pfWriteSession)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetSelection(TfEditCookie ec, ULONG ulIndex, ULONG ulCount, TF_SELECTION *pSelection, ULONG *pcFetched)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetSelection(TfEditCookie ec, ULONG ulCount, const TF_SELECTION *pSelection)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetStart(TfEditCookie ec, ITfRange **ppStart)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetEnd(TfEditCookie ec, ITfRange **ppEnd)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetActiveView(ITfContextView **ppView)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumViews(IEnumTfContextViews **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetStatus(TF_STATUS *pdcs)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID guidProp, ITfProperty **ppProp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetAppProperty(REFGUID guidProp, ITfReadOnlyProperty **ppProp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TrackProperties(const GUID **prgProp, ULONG cProp, const GUID **prgAppProp, ULONG cAppProp, ITfReadOnlyProperty **ppProperty)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumProperties(IEnumTfProperties **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr **ppDm)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CreateRangeBackup(TfEditCookie ec, ITfRange *pRange, ITfRangeBackup **ppBackup)override{return E_NOTIMPL;}
};
struct StubITfContextView:public ITfContextView {
    HRESULT STDMETHODCALLTYPE GetRangeFromPoint(TfEditCookie cookie, const POINT *pt, DWORD flags, ITfRange **range)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TfEditCookie cookie, ITfRange *range, RECT *rect, WINBOOL *clipped)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetScreenExt(RECT *rect)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetWnd(HWND *hwnd)override{return E_NOTIMPL;}
};
struct StubITfContextComposition:public ITfContextComposition {
    HRESULT STDMETHODCALLTYPE StartComposition(TfEditCookie ecWrite, ITfRange *pCompositionRange, ITfCompositionSink *pSink, ITfComposition **ppComposition)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumCompositions(IEnumITfCompositionView **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE FindComposition(TfEditCookie ecRead, ITfRange *pTestRange, IEnumITfCompositionView **ppEnum)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TakeOwnership(TfEditCookie ecWrite, ITfCompositionView *pComposition, ITfCompositionSink *pSink, ITfComposition **ppComposition)override{return E_NOTIMPL;}
};
struct StubITfInsertAtSelection:public ITfInsertAtSelection {
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(TfEditCookie ec, DWORD dwFlags, const WCHAR *pchText, LONG cch, ITfRange **ppRange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertEmbeddedAtSelection(TfEditCookie ec, DWORD dwFlags, IDataObject *pDataObject, ITfRange **ppRange)override{return E_NOTIMPL;}
};
struct StubITfComposition:public ITfComposition {
    HRESULT STDMETHODCALLTYPE GetRange(ITfRange **ppRange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftStart(TfEditCookie ecWrite, ITfRange *pNewStart)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftEnd(TfEditCookie ecWrite, ITfRange *pNewEnd)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EndComposition(TfEditCookie ecWrite)override{return E_NOTIMPL;}
};
struct StubITfRange:public ITfRange {
    HRESULT STDMETHODCALLTYPE GetText(TfEditCookie ec, DWORD dwFlags, WCHAR *pchText, ULONG cchMax, ULONG *pcch)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetText(TfEditCookie ec, DWORD dwFlags, const WCHAR *pchText, LONG cch)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFormattedText(TfEditCookie ec, IDataObject **ppDataObject)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetEmbedded(TfEditCookie ec, REFGUID rguidService, REFIID riid, IUnknown **ppunk)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertEmbedded(TfEditCookie ec, DWORD dwFlags, IDataObject *pDataObject)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftStart(TfEditCookie ec, LONG cchReq, LONG *pcch, const TF_HALTCOND *pHalt)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftEnd(TfEditCookie ec, LONG cchReq, LONG *pcch, const TF_HALTCOND *pHalt)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftStartToRange(TfEditCookie ec, ITfRange *pRange, TfAnchor aPos)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftEndToRange(TfEditCookie ec, ITfRange *pRange, TfAnchor aPos)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftStartRegion(TfEditCookie ec, TfShiftDir dir, WINBOOL *pfNoRegion)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ShiftEndRegion(TfEditCookie ec, TfShiftDir dir, WINBOOL *pfNoRegion)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsEmpty(TfEditCookie ec, WINBOOL *pfEmpty)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Collapse(TfEditCookie ec, TfAnchor aPos)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsEqualStart(TfEditCookie ec, ITfRange *pWith, TfAnchor aPos, WINBOOL *pfEqual)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsEqualEnd(TfEditCookie ec, ITfRange *pWith, TfAnchor aPos, WINBOOL *pfEqual)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CompareStart(TfEditCookie ec, ITfRange *pWith, TfAnchor aPos, LONG *plResult)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CompareEnd(TfEditCookie ec, ITfRange *pWith, TfAnchor aPos, LONG *plResult)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE AdjustForInsert(TfEditCookie ec, ULONG cchInsert, WINBOOL *pfInsertOk)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetGravity(TfGravity *pgStart, TfGravity *pgEnd)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetGravity(TfEditCookie ec, TfGravity gStart, TfGravity gEnd)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Clone(ITfRange **ppClone)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetContext(ITfContext **ppContext)override{return E_NOTIMPL;}
};
struct StubITfReadOnlyProperty:public ITfReadOnlyProperty {
    HRESULT STDMETHODCALLTYPE GetType(GUID *pguid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumRanges(TfEditCookie ec, IEnumTfRanges **ppEnum, ITfRange *pTargetRange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetValue(TfEditCookie ec, ITfRange *pRange, VARIANT *pvarValue)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetContext(ITfContext **ppContext)override{return E_NOTIMPL;}
};
struct StubITfInputScope:public ITfInputScope {
    HRESULT STDMETHODCALLTYPE GetInputScopes(InputScope **pprgInputScopes, UINT *pcCount)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPhrase(BSTR **ppbstrPhrases, UINT *pcCount)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetRegularExpression(BSTR *pbstrRegExp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetSRGS(BSTR *pbstrSRGS)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetXML(BSTR *pbstrXML)override{return E_NOTIMPL;}
};
struct StubITfEditRecord:public ITfEditRecord {
    HRESULT STDMETHODCALLTYPE GetSelectionStatus(WINBOOL *changed)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetTextAndPropertyUpdates(DWORD flags, const GUID **props, ULONG count, IEnumTfRanges **ret)override{return E_NOTIMPL;}
};
struct StubITfCompartmentMgr:public ITfCompartmentMgr {
    HRESULT STDMETHODCALLTYPE GetCompartment(REFGUID rguid, ITfCompartment **ppcomp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE ClearCompartment(TfClientId tid, REFGUID rguid)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumCompartments(IEnumGUID **ppEnum)override{return E_NOTIMPL;}
};
struct StubITfCompartment:public ITfCompartment {
    HRESULT STDMETHODCALLTYPE SetValue(TfClientId tid, const VARIANT *pvarValue)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetValue(VARIANT *pvarValue)override{return E_NOTIMPL;}
};
struct StubITextStoreACP:public ITextStoreACP {
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID riid, IUnknown *punk, DWORD dwMask)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE UnadviseSink(IUnknown *punk)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RequestLock(DWORD dwLockFlags, HRESULT *phrSession)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetStatus(TS_STATUS *pdcs)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE QueryInsert(LONG acpTestStart, LONG acpTestEnd, ULONG cch, LONG *pacpResultStart, LONG *pacpResultEnd)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetSelection(ULONG ulIndex, ULONG ulCount, TS_SELECTION_ACP *pSelection, ULONG *pcFetched)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetSelection(ULONG ulCount, const TS_SELECTION_ACP *pSelection)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetText(LONG acpStart, LONG acpEnd, WCHAR *pchPlain, ULONG cchPlainReq, ULONG *pcchPlainRet, TS_RUNINFO *prgRunInfo, ULONG cRunInfoReq, ULONG *pcRunInfoRet, LONG *pacpNext)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetText(DWORD dwFlags, LONG acpStart, LONG acpEnd, const WCHAR *pchText, ULONG cch, TS_TEXTCHANGE *pChange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFormattedText(LONG acpStart, LONG acpEnd, IDataObject **ppDataObject)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetEmbedded(LONG acpPos, REFGUID rguidService, REFIID riid, IUnknown **ppunk)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE QueryInsertEmbedded(const GUID *pguidService, const FORMATETC *pFormatEtc, WINBOOL *pfInsertable)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertEmbedded(DWORD dwFlags, LONG acpStart, LONG acpEnd, IDataObject *pDataObject, TS_TEXTCHANGE *pChange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(DWORD dwFlags, const WCHAR *pchText, ULONG cch, LONG *pacpStart, LONG *pacpEnd, TS_TEXTCHANGE *pChange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertEmbeddedAtSelection(DWORD dwFlags, IDataObject *pDataObject, LONG *pacpStart, LONG *pacpEnd, TS_TEXTCHANGE *pChange)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RequestSupportedAttrs(DWORD dwFlags, ULONG cFilterAttrs, const TS_ATTRID *paFilterAttrs)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RequestAttrsAtPosition(LONG acpPos, ULONG cFilterAttrs, const TS_ATTRID *paFilterAttrs, DWORD dwFlags)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RequestAttrsTransitioningAtPosition(LONG acpPos, ULONG cFilterAttrs, const TS_ATTRID *paFilterAttrs, DWORD dwFlags)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE FindNextAttrTransition(LONG acpStart, LONG acpHalt, ULONG cFilterAttrs, const TS_ATTRID *paFilterAttrs, DWORD dwFlags, LONG *pacpNext, WINBOOL *pfFound, LONG *plFoundOffset)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RetrieveRequestedAttrs(ULONG ulCount, TS_ATTRVAL *paAttrVals, ULONG *pcFetched)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetEndACP(LONG *pacp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetActiveView(TsViewCookie *pvcView)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetACPFromPoint(TsViewCookie vcView, const POINT *ptScreen, DWORD dwFlags, LONG *pacp)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TsViewCookie vcView, LONG acpStart, LONG acpEnd, RECT *prc, WINBOOL *pfClipped)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetScreenExt(TsViewCookie vcView, RECT *prc)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetWnd(TsViewCookie vcView, HWND *phwnd)override{return E_NOTIMPL;}
};
}
