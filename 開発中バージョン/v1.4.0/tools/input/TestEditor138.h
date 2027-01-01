#pragma once
#include "TestContext138.h"

// Minimal, synchronous host for text service edits. A selection is a UTF-16
// interval in the buffer. No TSF activation or application input is needed.
struct TestBuffer {
    std::wstring text;
    LONG from=0, to=0;
    size_t writes=0, started=0, ended=0, active=0, direct=0, queries=0;
    bool valid=true;
};

struct BufferRange final: Range {
    TestBuffer& doc;
    BufferRange(TestBuffer& d, LONG a, LONG b): Range(L""), doc(d) { begin=a; end=b; }

    STDMETHODIMP Clone(ITfRange** copy) override {
        *copy=new BufferRange(doc,begin,end);
        return S_OK;
    }
    STDMETHODIMP ShiftStart(TfEditCookie, LONG shift, LONG* moved, const TF_HALTCOND*) override {
        if (shift>0) return E_INVALIDARG;
        *moved=std::max(shift,-begin);
        begin+=*moved;
        return S_OK;
    }
    STDMETHODIMP GetText(TfEditCookie, DWORD, WCHAR* buf, ULONG cap, ULONG* got) override {
        if (begin<0 || end<begin || size_t(end)>doc.text.size()) return E_FAIL;
        *got=(ULONG)doc.text.copy(buf,std::min(cap,(ULONG)(end-begin)),begin);
        return S_OK;
    }
    STDMETHODIMP SetText(TfEditCookie, DWORD, const WCHAR* buf, LONG count) override {
        if (begin<0 || end<begin || size_t(end)>doc.text.size() || count<0 || !buf) {
            doc.valid=false;
            return E_INVALIDARG;
        }
        doc.text.replace(begin,end-begin,buf,count);
        end=begin+count;
        doc.from=doc.to=end;
        ++doc.writes;
        return S_OK;
    }
};

struct Composition final: ITfComposition {
    ULONG refs=1;
    BufferRange* span;
    bool ended=false;
    explicit Composition(BufferRange* r): span(r) {
        span->AddRef();
        ++span->doc.started;
        if (++span->doc.active!=1) span->doc.valid=false;
    }
    ~Composition() {
        if (!ended) span->doc.valid=false;
        span->Release();
    }
    STDMETHODIMP QueryInterface(REFIID iid, void** p) override {
        if (!p) return E_POINTER;
        *p=nullptr;
        if (iid!=IID_IUnknown && iid!=IID_ITfComposition) return E_NOINTERFACE;
        *p=static_cast<ITfComposition*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override {return ++refs;}
    STDMETHODIMP_(ULONG) Release() override {
        const auto n=--refs;
        if (!n) delete this;
        return n;
    }
    STDMETHODIMP GetRange(ITfRange** r) override {
        if (ended) return E_FAIL;
        *r=span;
        span->AddRef();
        return S_OK;
    }
    STDMETHODIMP EndComposition(TfEditCookie) override {
        if (ended) return E_FAIL;
        ended=true;
        --span->doc.active;
        ++span->doc.ended;
        return S_OK;
    }
    STDMETHODIMP ShiftStart(TfEditCookie,ITfRange*) override {return E_NOTIMPL;}
    STDMETHODIMP ShiftEnd(TfEditCookie,ITfRange*) override {return E_NOTIMPL;}
};

struct Editor final: Context, ITfInsertAtSelection, ITfContextComposition {
    TestBuffer doc;
    bool refuseQuery=false, refuseComposition=false;
    STDMETHODIMP_(ULONG) AddRef() override {return Context::AddRef();}
    STDMETHODIMP_(ULONG) Release() override {return Context::Release();}
    STDMETHODIMP QueryInterface(REFIID iid, void** p) override {
        if (!p) return E_POINTER;
        if (iid==IID_ITfInsertAtSelection) *p=static_cast<ITfInsertAtSelection*>(this);
        else if (iid==IID_ITfContextComposition) *p=static_cast<ITfContextComposition*>(this);
        else return Context::QueryInterface(iid,p);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP GetSelection(TfEditCookie, ULONG, ULONG n, TF_SELECTION* s, ULONG* got) override {
        if (!n || !s || !got) return E_INVALIDARG;
        s->range=new BufferRange(doc,doc.from,doc.to);
        s->style={TF_AE_END,FALSE};
        *got=1;
        return S_OK;
    }
    STDMETHODIMP SetSelection(TfEditCookie, ULONG n, const TF_SELECTION* s) override {
        if (!s || n!=1 || !s->range) return E_INVALIDARG;
        auto* r=static_cast<BufferRange*>(s->range);
        if (&r->doc!=&doc || r->begin!=r->end || s->style.ase!=TF_AE_END || s->style.fInterimChar)
            doc.valid=false;
        doc.from=r->begin;
        doc.to=r->end;
        return S_OK;
    }
    STDMETHODIMP GetStart(TfEditCookie, ITfRange** p) override {
        *p=new BufferRange(doc,0,0);
        return S_OK;
    }
    STDMETHODIMP InsertTextAtSelection(TfEditCookie ec, DWORD flags, const WCHAR* text,
                                         LONG n, ITfRange** p) override {
        if (!p) return E_POINTER;
        *p=nullptr;
        if (flags==TF_IAS_QUERYONLY) {
            ++doc.queries;
            if (refuseQuery) return E_FAIL;
        } else if (flags) return E_INVALIDARG;
        auto* r=new BufferRange(doc,doc.from,doc.to);
        if (!flags) {
            ++doc.direct;
            if (FAILED(r->SetText(ec,0,text,n))) {r->Release(); return E_FAIL;}
        }
        *p=r;
        return S_OK;
    }
    STDMETHODIMP StartComposition(TfEditCookie, ITfRange* r, ITfCompositionSink*, ITfComposition** p) override {
        *p=nullptr;
        if (refuseComposition) return E_FAIL;
        *p=new Composition(static_cast<BufferRange*>(r));
        return S_OK;
    }
    STDMETHODIMP InsertEmbeddedAtSelection(TfEditCookie,DWORD,IDataObject*,ITfRange**) override {return E_NOTIMPL;}
    STDMETHODIMP EnumCompositions(IEnumITfCompositionView**) override {return E_NOTIMPL;}
    STDMETHODIMP FindComposition(TfEditCookie,ITfRange*,IEnumITfCompositionView**) override {return E_NOTIMPL;}
    STDMETHODIMP TakeOwnership(TfEditCookie,ITfCompositionView*,ITfCompositionSink*,ITfComposition**) override {return E_NOTIMPL;}
};
