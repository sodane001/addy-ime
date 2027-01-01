#pragma once
#include <windows.h>
#include <msctf.h>
#include <string>
#include <vector>
#include "Guids.h"
#include "Settings.h"
#include "EngineClient.h"
#include "CandidateWindow.h"
#include "LangBarButton.h"

extern HINSTANCE g_hInst;
extern LONG g_cDllRef;

enum class EditAction {
    UpdateComposition,
    CommitComposition,
    CommitPartialClauses,
    InsertFullWidthSpace,
    CancelComposition,
    UndoLastCommit
};

struct ClauseSegment {
    std::wstring reading;
    std::vector<CandidateItem> candidates;
    int selected = 0;
    std::wstring shown; // v1.2.10: the first candidate when the list was made (what the user turns down by taking another one)

    void Filled() { selected = 0; shown = candidates.empty() ? std::wstring() : candidates[0].text; }

    std::wstring CurrentText() const {
        if (!candidates.empty() && selected >= 0 && selected < (int)candidates.size()) {
            return candidates[selected].text;
        }
        return reading;
    }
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
    HRESULT DoCommitPartialClauses(TfEditCookie ec, ITfContext* pic);
    HRESULT DoInsertFullWidthSpace(TfEditCookie ec, ITfContext* pic);
    HRESULT DoCancelComposition(TfEditCookie ec, ITfContext* pic);
    HRESULT DoUndoLastCommit(TfEditCookie ec, ITfContext* pic);

private:
    LONG _cRef = 1;
    ITfThreadMgr* _pThreadMgr = nullptr;
    TfClientId _tfClientId = TF_CLIENTID_NULL;
    DWORD _dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;
    ITfComposition* _pComposition = nullptr;
    ITfContext* _pCompContext = nullptr;
    ITfContext* _pLastContext = nullptr;

    bool _isJapaneseMode = true;
    bool _isAutoPreview = false;
    bool _isClauseMode = false;
    bool _isAutoClauseMode = false;
    AddyLangBarButton* _pLangBarBtn = nullptr;

    std::wstring _rawAscii;
    std::wstring _readingKana;
    std::wstring _romajiBuf;
    std::wstring _streamingDisplay;

    // Auto-preview single-list candidates
    std::vector<CandidateItem> _candidates;
    std::wstring _previewReading; // includes a pending final n when it was shown as ん
    int _selectedCand = 0;

    // Clause-by-clause conversion mode (Space key!)
    std::vector<ClauseSegment> _clauses;
    int _focusedClause = 0;

    std::wstring _lastCommittedReading;
    std::wstring _lastCommittedSurface;
    std::wstring _lastCommittedKey;
    struct LearnedTriple { std::wstring reading; std::wstring surface; std::wstring prevCtx; };
    std::vector<LearnedTriple> _lastLearnedEntries;
    std::pair<std::wstring, std::wstring> _turnedDown; // v1.2.10: reading, what was shown for it before F6 gave the Kana back
    ULONGLONG _lastCommitTick = 0;
    ITfContext* _pLastCommitContext = nullptr;
    // v1.2.11: the sentence as far as it has been committed, commit by commit (its reading, its text). The next words are weighed
    // together with it. Another place, a key that moves the caret or deletes, Enter, or three minutes: it is forgotten.
    std::vector<std::pair<std::wstring, std::wstring>> _said;
    void NoteCommit(ITfContext* pic, const std::wstring& reading, const std::wstring& text, const std::wstring& key);
    void Said(std::wstring& text, std::wstring& reading) const;
    const std::wstring& PreviousCommit(ITfContext* pic) const;
    void CheckSaid(TfEditCookie ec, ITfContext* pic, ITfRange* at);
    bool _undoRestored = false;
    int _f9Cycle = 0;
    int _f10Cycle = 0;
    int _nonConvCycle = 0;

    SettingsManager _settingsMgr;
    RomajiConverter _romaji;
    EngineClient _dict;
    CandidateWindow _candWin;

    bool IsComposing() const { return !_rawAscii.empty() || !_readingKana.empty() || !_romajiBuf.empty() || _pComposition != nullptr; }
    bool HasActiveCandidates() const {
        if (_isClauseMode && !_clauses.empty()) return true;
        return _isAutoPreview && !_candidates.empty();
    }
    std::wstring CurrentCompositionText() const;
    std::wstring ShownText() const; // v1.2.10
    void Learn(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext, const std::wstring& shown, bool isAutoCorrected);
    bool IsToggleKey(WPARAM wParam, LPARAM lParam) const;
    bool IsPrintableInputKey(WPARAM wParam, LPARAM lParam, wchar_t& outChar) const;
    void SyncOpenCloseCompartment();

    void SetLastContext(ITfContext* pic);
    void ReleaseCompositionRef();
    void RequestEdit(ITfContext* pic, EditAction action, bool sync = true);
    void ToggleJapaneseMode();
    void ScheduleAutoConvert(ITfContext* pic);
    Addy::Context ConversionContext() const;
    void ApplyConversion(Addy::Mode mode);
    void RunAutoConvertNow();
    void OnAutoConvertTimer();
    void OnCandidateClicked(int index);
    void OnClauseClicked(int clauseIdx);
    void OnCandidateWheeled(int step);
    void OnCandidateContextAction(int index, int action);
    void StartClauseConversion(ITfContext* pic);
    void ResizeFocusedClause(ITfContext* pic, int delta);
    void RebuildClauseCandidates(ClauseSegment& seg, bool allowMsIme = true);
    void UpdateCandidateWindow(ITfContext* pic, TfEditCookie ec);
    void ResetState();
};
