#pragma once
#include <windows.h>
#include <msctf.h>
#include <string_view>

// A read-only range for CheckSaid. All text here is synthetic. The
// service may clone the selection and look back up to 16 UTF-16 units.
struct Range: ITfRange {
    inline static int live=0;
    ULONG refs=1;
    std::wstring_view content;
    LONG begin, end, limit;
    bool readable;
    explicit Range(std::wstring_view text,LONG bound=16,bool canRead=true)
        : content(text),begin((LONG)text.size()),end(begin),limit(bound),readable(canRead) {++live;}
    virtual ~Range() {--live;}
    STDMETHODIMP QueryInterface(REFIID iid,void** obj) override {
        if (!obj) return E_POINTER;
        *obj=nullptr;
        if (iid!=IID_ITfRange && iid!=IID_IUnknown) return E_NOINTERFACE;
        *obj=static_cast<ITfRange*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override {return ++refs;}
    STDMETHODIMP_(ULONG) Release() override {
        const auto n=--refs;
        if (!n) delete this;
        return n;
    }
    STDMETHODIMP Clone(ITfRange** copy) override {
        auto* r=new Range(content,limit,readable);
        r->begin=begin; r->end=end;
        *copy=r;
        return S_OK;
    }
    STDMETHODIMP Collapse(TfEditCookie,TfAnchor anchor) override {
        if (anchor==TF_ANCHOR_START) end=begin;
        else begin=end;
        return S_OK;
    }
    STDMETHODIMP ShiftStart(TfEditCookie,LONG shift,LONG* moved,const TF_HALTCOND*) override {
        if (shift < -16 || shift>0) return E_INVALIDARG;
        *moved=std::max(shift,-std::min(begin,limit));
        begin+=*moved;
        return S_OK;
    }
    STDMETHODIMP GetText(TfEditCookie,DWORD,WCHAR* buf,ULONG cap,ULONG* got) override {
        if (!readable) return E_ACCESSDENIED;
        *got=std::min(cap,(ULONG)(end-begin));
        content.copy(buf,*got,begin);
        return S_OK;
    }
    STDMETHODIMP CompareStart(TfEditCookie,ITfRange* other,TfAnchor anchor,LONG* result) override {
        auto* r=static_cast<Range*>(other);
        *result=begin-(anchor==TF_ANCHOR_START?r->begin:r->end);
        return S_OK;
    }
    STDMETHODIMP SetText(TfEditCookie,DWORD,const WCHAR*,LONG) override {return E_NOTIMPL;}
    STDMETHODIMP GetFormattedText(TfEditCookie,IDataObject**) override {return E_NOTIMPL;}
    STDMETHODIMP GetEmbedded(TfEditCookie,REFGUID,REFIID,IUnknown**) override {return E_NOTIMPL;}
    STDMETHODIMP InsertEmbedded(TfEditCookie,DWORD,IDataObject*) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftEnd(TfEditCookie,LONG,LONG*,const TF_HALTCOND*) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftStartToRange(TfEditCookie,ITfRange*,TfAnchor) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftEndToRange(TfEditCookie,ITfRange*,TfAnchor) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftStartRegion(TfEditCookie,TfShiftDir,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftEndRegion(TfEditCookie,TfShiftDir,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP IsEmpty(TfEditCookie,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP IsEqualStart(TfEditCookie,ITfRange*,TfAnchor,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP IsEqualEnd(TfEditCookie,ITfRange*,TfAnchor,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP CompareEnd(TfEditCookie,ITfRange*,TfAnchor,LONG*) override {return E_NOTIMPL;}
    STDMETHODIMP AdjustForInsert(TfEditCookie,ULONG,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP GetGravity(TfGravity*,TfGravity*) override {return E_NOTIMPL;}
    STDMETHODIMP SetGravity(TfEditCookie,TfGravity,TfGravity) override {return E_NOTIMPL;}
    STDMETHODIMP GetContext(ITfContext**) override {return E_NOTIMPL;}
};

struct Context: ITfContext {
    virtual ~Context() = default;
    ULONG refs=1;
    bool boundary=false;
    STDMETHODIMP QueryInterface(REFIID iid,void** obj) override {
        if (!obj) return E_POINTER;
        *obj=nullptr;
        if (iid!=IID_ITfContext && iid!=IID_IUnknown) return E_NOINTERFACE;
        *obj=static_cast<ITfContext*>(this); AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++refs; }
    STDMETHODIMP_(ULONG) Release() override { return --refs; }
    STDMETHODIMP RequestEditSession(TfClientId,ITfEditSession* session,DWORD,HRESULT* result) override {
        if (!session || !result) return E_INVALIDARG;
        *result=session->DoEditSession(0);
        return S_OK;
    }
    STDMETHODIMP InWriteSession(TfClientId,BOOL*) override {return E_NOTIMPL;}
    STDMETHODIMP GetSelection(TfEditCookie,ULONG,ULONG,TF_SELECTION*,ULONG* got) override {*got=0;return S_OK;}
    STDMETHODIMP SetSelection(TfEditCookie,ULONG,const TF_SELECTION*) override {return E_NOTIMPL;}
    STDMETHODIMP GetStart(TfEditCookie,ITfRange** start) override {
        if (!boundary) return E_NOTIMPL;
        *start=new Range(L"");
        return S_OK;
    }
    STDMETHODIMP GetEnd(TfEditCookie,ITfRange**) override {return E_NOTIMPL;}
    STDMETHODIMP GetActiveView(ITfContextView**) override {return E_NOTIMPL;}
    STDMETHODIMP EnumViews(IEnumTfContextViews**) override {return E_NOTIMPL;}
    STDMETHODIMP GetStatus(TF_STATUS* s) override {*s={};return S_OK;}
    STDMETHODIMP GetProperty(REFGUID,ITfProperty**) override {return E_NOTIMPL;}
    STDMETHODIMP GetAppProperty(REFGUID,ITfReadOnlyProperty**) override {return E_NOTIMPL;}
    STDMETHODIMP TrackProperties(const GUID**,ULONG,const GUID**,ULONG,ITfReadOnlyProperty**) override {return E_NOTIMPL;}
    STDMETHODIMP EnumProperties(IEnumTfProperties**) override {return E_NOTIMPL;}
    STDMETHODIMP GetDocumentMgr(ITfDocumentMgr**) override {return E_NOTIMPL;}
    STDMETHODIMP CreateRangeBackup(TfEditCookie,ITfRange*,ITfRangeBackup**) override {return E_NOTIMPL;}
};
