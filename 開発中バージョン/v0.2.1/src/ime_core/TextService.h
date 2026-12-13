#pragma once
#include <windows.h>
#include <msctf.h>
#include <string>
#include <vector>
#include "Guids.h"
#include "Settings.h"
#include "Dictionary.h"
#include "CandidateWindow.h"

extern HINSTANCE g_hInst;
extern LONG g_cDllRef;

enum class EditAction {
    UpdateComposition,
    CommitComposition,
    CancelComposition
};

class AddyTextService :
    public IAddyTfTextInputProcessorEx,
    public ITfThreadMgrEventSink,
    public ITfKeyEventSink,
    public ITfCompositionSink {
public:
    AddyTextService();
    ~AddyTextService();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfTextInputProcessor
    STDMETHODIMP Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    STDMETHODIMP Deactivate() override;

    // IAddyTfTextInputProcessorEx
    STDMETHODIMP ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) override;

    // ITfThreadMgrEventSink
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr* pdim) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr* pdim) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) override;
    STDMETHODIMP OnPushContext(ITfContext* pic) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext* pic) override { return S_OK; }

    // ITfKeyEventSink
    STDMETHODIMP OnSetFocus(BOOL fForeground) override { return S_OK; }
    STDMETHODIMP OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    STDMETHODIMP OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) override;

    // ITfCompositionSink
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override;

    HRESULT DoUpdateComposition(TfEditCookie ec, ITfContext* pic);
    HRESULT DoCommitComposition(TfEditCookie ec, ITfContext* pic);
    HRESULT DoCancelComposition(TfEditCookie ec, ITfContext* pic);

private:
    LONG _cRef = 1;
    ITfThreadMgr* _pThreadMgr = nullptr;
    TfClientId _tfClientId = TF_CLIENTID_NULL;
    DWORD _dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;
    ITfComposition* _pComposition = nullptr;

    bool _isJapaneseMode = true;
    bool _isAutoPreview = false;
    bool _isManualSelecting = false;

    std::wstring _rawAscii;
    std::wstring _readingKana;
    std::wstring _romajiBuf;

    std::vector<CandidateItem> _candidates;
    int _selectedCand = 0;

    std::wstring _lastCommittedReading;
    std::wstring _lastCommittedSurface;

    SettingsManager _settingsMgr;
    RomajiConverter _romaji;
    DictionaryEngine _dict;
    CandidateWindow _candWin;

    bool IsComposing() const { return !_rawAscii.empty() || !_readingKana.empty() || !_romajiBuf.empty() || _pComposition != nullptr; }
    bool HasActiveCandidates() const { return (_isAutoPreview || _isManualSelecting) && !_candidates.empty(); }
    std::wstring CurrentCompositionText() const;
    bool IsToggleKey(WPARAM wParam) const;
    bool IsPrintableInputKey(WPARAM wParam, wchar_t& outChar) const;

    void RequestEdit(ITfContext* pic, EditAction action);
    void UpdateAutoConvert();
    void StartManualConversion(ITfContext* pic);
    void UpdateCandidateWindow(ITfContext* pic, TfEditCookie ec);
    void ResetState();
};
