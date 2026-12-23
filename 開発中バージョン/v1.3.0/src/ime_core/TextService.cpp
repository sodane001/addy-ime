#include "TextService.h"
#include <algorithm>

class AddyEditSession : public ITfEditSession {
public:
    AddyEditSession(AddyTextService* pService, ITfContext* pContext, EditAction action)
        : _cRef(1), _pService(pService), _pContext(pContext), _action(action) {
        _pService->AddRef();
        _pContext->AddRef();
    }

    ~AddyEditSession() {
        _pService->Release();
        _pContext->Release();
    }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppvObj = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&_cRef); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG c = InterlockedDecrement(&_cRef);
        if (c == 0) delete this;
        return c;
    }

    STDMETHODIMP DoEditSession(TfEditCookie ec) override {
        switch (_action) {
        case EditAction::UpdateComposition: return _pService->DoUpdateComposition(ec, _pContext);
        case EditAction::CommitComposition: return _pService->DoCommitComposition(ec, _pContext);
        case EditAction::CommitPartialClauses: return _pService->DoCommitPartialClauses(ec, _pContext);
        case EditAction::InsertFullWidthSpace: return _pService->DoInsertFullWidthSpace(ec, _pContext);
        case EditAction::CancelComposition: return _pService->DoCancelComposition(ec, _pContext);
        case EditAction::UndoLastCommit: return _pService->DoUndoLastCommit(ec, _pContext);
        default: return S_OK;
        }
    }

private:
    LONG _cRef;
    AddyTextService* _pService;
    ITfContext* _pContext;
    EditAction _action;
};

AddyTextService::AddyTextService() {
    InterlockedIncrement(&g_cDllRef);
}

AddyTextService::~AddyTextService() {
    SetLastContext(nullptr);
    _candWin.Destroy();
    ReleaseCompositionRef();
    InterlockedDecrement(&g_cDllRef);
}

void AddyTextService::ReleaseCompositionRef() {
    if (_pComposition) { _pComposition->Release(); _pComposition = nullptr; }
    if (_pCompContext) { _pCompContext->Release(); _pCompContext = nullptr; }
}

void AddyTextService::SetLastContext(ITfContext* pic) {
    if (_pLastContext == pic) return;
    if (_pLastContext) _pLastContext->Release();
    _pLastContext = pic;
    if (_pLastContext) _pLastContext->AddRef();
}

STDMETHODIMP AddyTextService::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;

    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor)) {
        *ppvObj = static_cast<ITfTextInputProcessor*>(this);
    } else if (IsEqualIID(riid, ADDY_IID_ITfTextInputProcessorEx)) {
        *ppvObj = static_cast<IAddyTfTextInputProcessorEx*>(this);
    } else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) {
        *ppvObj = static_cast<ITfThreadMgrEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
        *ppvObj = static_cast<ITfKeyEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfCompositionSink)) {
        *ppvObj = static_cast<ITfCompositionSink*>(this);
    }

    if (*ppvObj) { AddRef(); return S_OK; }
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) AddyTextService::AddRef() { return InterlockedIncrement(&_cRef); }
STDMETHODIMP_(ULONG) AddyTextService::Release() {
    LONG c = InterlockedDecrement(&_cRef);
    if (c == 0) delete this;
    return c;
}

STDMETHODIMP AddyTextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    return ActivateEx(ptim, tid, 0);
}

STDMETHODIMP AddyTextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD) {
    _pThreadMgr = ptim;
    if (_pThreadMgr) _pThreadMgr->AddRef();
    _tfClientId = tid;

    ITfSource* pSource = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfSource, (void**)&pSource)) && pSource) {
        pSource->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &_dwThreadMgrEventSinkCookie);
        pSource->Release();
    }

    ITfKeystrokeMgr* pKeystrokeMgr = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void**)&pKeystrokeMgr)) && pKeystrokeMgr) {
        pKeystrokeMgr->AdviseKeyEventSink(_tfClientId, static_cast<ITfKeyEventSink*>(this), TRUE);
        pKeystrokeMgr->Release();
    }

    _candWin.Create(g_hInst);
    _candWin.SetTimerCallback([this]() { this->OnAutoConvertTimer(); });
    _candWin.SetClickCallback([this](int idx) { this->OnCandidateClicked(idx); });
    _candWin.SetClauseClickCallback([this](int idx) { this->OnClauseClicked(idx); });
    _candWin.SetWheelCallback([this](int step) { this->OnCandidateWheeled(step); });
    _candWin.SetContextActionCallback([this](int idx, int act) { this->OnCandidateContextAction(idx, act); });
    _settingsMgr.ReloadIfChanged();
    _dict.EnsureLoaded(g_hInst);

    // Register Windows 10/11 Taskbar IME Tray Icon (GUID_LBI_INPUTMODE)
    ITfLangBarItemMgr* pLangBarMgr = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfLangBarItemMgr, (void**)&pLangBarMgr)) && pLangBarMgr) {
        _pLangBarBtn = new AddyLangBarButton(
            [this]() { this->ToggleJapaneseMode(); },
            []() { SettingsManager::LaunchSettings(g_hInst); });
        _pLangBarBtn->SetJapaneseMode(_isJapaneseMode);
        if (FAILED(pLangBarMgr->AddItem(_pLangBarBtn))) {
            _pLangBarBtn->Release();
            _pLangBarBtn = nullptr;
        }
        pLangBarMgr->Release();
    }
    SyncOpenCloseCompartment();
    return S_OK;
}

void AddyTextService::SyncOpenCloseCompartment() {
    if (!_pThreadMgr) return;
    ITfCompartmentMgr* pCompMgr = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfCompartmentMgr, (void**)&pCompMgr)) && pCompMgr) {
        ITfCompartment* pComp = nullptr;
        if (SUCCEEDED(pCompMgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &pComp)) && pComp) {
            VARIANT var;
            VariantInit(&var);
            var.vt = VT_I4;
            var.lVal = _isJapaneseMode ? 1 : 0;
            pComp->SetValue(_tfClientId, &var);
            pComp->Release();
        }
        pCompMgr->Release();
    }
}

void AddyTextService::ToggleJapaneseMode() {
    if (_isJapaneseMode && IsComposing() && _pLastContext) {
        RequestEdit(_pLastContext, EditAction::CommitComposition);
    }
    _isJapaneseMode = !_isJapaneseMode;
    SyncOpenCloseCompartment();
    if (_pLangBarBtn) {
        _pLangBarBtn->SetJapaneseMode(_isJapaneseMode);
    }
}

STDMETHODIMP AddyTextService::Deactivate() {
    _candWin.StopAutoConvertTimer();
    _candWin.Hide();
    _candWin.Destroy();
    SetLastContext(nullptr);

    ReleaseCompositionRef();

    if (_pThreadMgr) {
        if (_pLangBarBtn) {
            ITfLangBarItemMgr* pLangBarMgr = nullptr;
            if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfLangBarItemMgr, (void**)&pLangBarMgr)) && pLangBarMgr) {
                pLangBarMgr->RemoveItem(_pLangBarBtn);
                pLangBarMgr->Release();
            }
            _pLangBarBtn->Release();
            _pLangBarBtn = nullptr;
        }
        ITfKeystrokeMgr* pKeystrokeMgr = nullptr;
        if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void**)&pKeystrokeMgr)) && pKeystrokeMgr) {
            pKeystrokeMgr->UnadviseKeyEventSink(_tfClientId);
            pKeystrokeMgr->Release();
        }
        if (_dwThreadMgrEventSinkCookie != TF_INVALID_COOKIE) {
            ITfSource* pSource = nullptr;
            if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfSource, (void**)&pSource)) && pSource) {
                pSource->UnadviseSink(_dwThreadMgrEventSinkCookie);
                pSource->Release();
            }
            _dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;
        }
        _pThreadMgr->Release();
        _pThreadMgr = nullptr;
    }

    _tfClientId = TF_CLIENTID_NULL;
    _dict.ReleaseMsIme();
    ResetState();
    return S_OK;
}

STDMETHODIMP AddyTextService::OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) {
    _candWin.StopAutoConvertTimer();
    _candWin.Hide();
    // If focus moved to a different document/input box while a composition was active,
    // cleanly commit & release the old composition so the new input box never inherits a stale ITfComposition!
    if (pdimFocus != pdimPrevFocus) {
        if (_pComposition && _pCompContext) {
            RequestEdit(_pCompContext, EditAction::CommitComposition, true);
        }
        if (_pComposition || IsComposing()) {
            ReleaseCompositionRef();
            ResetState();
        }
    }
    SetLastContext(nullptr);
    return S_OK;
}

STDMETHODIMP AddyTextService::OnCompositionTerminated(TfEditCookie, ITfComposition*) {
    _candWin.StopAutoConvertTimer();
    ReleaseCompositionRef();
    _candWin.Hide();
    ResetState();
    return S_OK;
}

void AddyTextService::ResetState() {
    _candWin.StopAutoConvertTimer();
    _isAutoPreview = false;
    _isClauseMode = false;
    _isAutoClauseMode = false;
    _rawAscii.clear();
    _readingKana.clear();
    _romajiBuf.clear();
    _streamingDisplay.clear();
    _candidates.clear();
    _selectedCand = 0;
    _clauses.clear();
    _focusedClause = 0;
    _turnedDown = {};
    _f9Cycle = 0;
    _f10Cycle = 0;
}

std::wstring AddyTextService::CurrentCompositionText() const {
    if (_isClauseMode && !_clauses.empty()) {
        std::wstring out;
        for (const auto& cl : _clauses) {
            out += cl.CurrentText();
        }
        return out;
    }
    if (_isAutoPreview && _selectedCand >= 0 && _selectedCand < (int)_candidates.size()) {
        return _candidates[_selectedCand].text;
    }
    if (!_streamingDisplay.empty()) {
        return _streamingDisplay;
    }
    return _readingKana + _romajiBuf;
}

bool AddyTextService::IsToggleKey(WPARAM wParam, LPARAM lParam) const {
    if (wParam == 0xF3 || wParam == 0xF4 || wParam == VK_KANJI) return true;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (alt && wParam == VK_OEM_3) return true;
    // JIS 106/109 keyboard Hankaku/Zenkaku physical scan code (0x29)
    UINT scanCode = (UINT)((lParam >> 16) & 0xFF);
    if (scanCode == 0x29 && !ctrl && !shift && !alt) {
        if (PRIMARYLANGID(LOWORD(GetKeyboardLayout(0))) == LANG_JAPANESE) {
            return true;
        }
    }
    return false;
}

bool AddyTextService::IsPrintableInputKey(WPARAM wParam, LPARAM lParam, wchar_t& outChar) const {
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (wParam >= 'A' && wParam <= 'Z') {
        outChar = (wchar_t)(shift ? wParam : (wParam - 'A' + 'a'));
        return true;
    }

    // Digits are ALWAYS half-width and ALWAYS handled by IME when IME is ON
    // (except when explicitly selecting candidate 1-9 in manual Space clause mode!).
    bool isManualClauseCandDigit = false;
    if (_isClauseMode && !_isAutoClauseMode && !shift && wParam >= '1' && wParam <= '9') {
        int idx = (int)(wParam - '1');
        if (_focusedClause >= 0 && _focusedClause < (int)_clauses.size() &&
            idx < (int)_clauses[_focusedClause].candidates.size()) {
            isManualClauseCandDigit = true;
        }
    }
    if (!isManualClauseCandDigit) {
        if (!shift && wParam >= '0' && wParam <= '9') {
            outChar = (wchar_t)wParam;
            return true;
        }
        if (wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9) {
            outChar = (wchar_t)(L'0' + (wParam - VK_NUMPAD0));
            return true;
        }
    }

    // Numpad math operators
    switch (wParam) {
    case VK_ADD: outChar = L'+'; return true;
    case VK_SUBTRACT: outChar = L'-'; return true;
    case VK_MULTIPLY: outChar = L'*'; return true;
    case VK_DIVIDE: outChar = L'/'; return true;
    case VK_DECIMAL: outChar = L'.'; return true;
    }

    // Use keyboard layout translation so JIS (Shift+;='+', Shift+:='*', Shift+-='=', Shift+8='(') & US keyboards both work!
    BYTE ks[256] = {};
    if (GetKeyboardState(ks)) {
        // Clear Ctrl/Alt bits just in case
        ks[VK_CONTROL] = 0; ks[VK_LCONTROL] = 0; ks[VK_RCONTROL] = 0;
        ks[VK_MENU] = 0; ks[VK_LMENU] = 0; ks[VK_RMENU] = 0;
        wchar_t ubuf[4] = {};
        UINT scan = (UINT)((lParam >> 16) & 0xFF);
        int rc = ToUnicode((UINT)wParam, scan, ks, ubuf, 4, 4); // flag 4 = do not change keyboard state!
        if (rc == 1) {
            wchar_t c = ubuf[0];
            if (c == L'-' || c == L'.' || c == L',' || c == L'[' || c == L']' ||
                c == L'/' || c == L'!' || c == L'?' || c == L';' || c == L'(' ||
                (_romajiBuf == L"n" && c == L'\'') ||
                (_romajiBuf == L"z" && (c == L':' || c == L'~' || c == L'<' || c == L'>' || c == L')')) ||
                (IsComposing() && (c == L'+' || c == L'*' || c == L'=' || c == L')' || c == L'^' || c == L'%' || c == L'_' || c == L'#')) ||
                (!IsComposing() && c == L'#')) {
                outChar = c;
                return true;
            }
        }
    }

    if (!shift) {
        switch (wParam) {
        case VK_OEM_MINUS: outChar = L'-'; return true;
        case VK_OEM_PERIOD: outChar = L'.'; return true;
        case VK_OEM_COMMA: outChar = L','; return true;
        case VK_OEM_4: outChar = L'['; return true;
        case VK_OEM_6: outChar = L']'; return true;
        case VK_OEM_2: outChar = L'/'; return true;
        case VK_OEM_1: outChar = L';'; return true;
        }
    } else {
        if (wParam == '1') { outChar = L'!'; return true; }
        if (wParam == VK_OEM_2) { outChar = L'?'; return true; }
        if (IsComposing() && wParam == VK_OEM_MINUS) { outChar = L'_'; return true; }
    }
    return false;
}

void AddyTextService::ScheduleAutoConvert(ITfContext* pic) {
    const auto& cfg = _settingsMgr.Get();
    _candWin.StopAutoConvertTimer();
    _isAutoPreview = false;
    _candidates.clear();
    _selectedCand = 0;
    _streamingDisplay.clear();

    if (!cfg.autoConvert) return;

    // ZERO-LAG ARCHITECTURE:
    // Never run heavy dictionary / Viterbi / MS-IME conversion synchronously inside OnKeyDown!
    // Use 60ms minimum debounce so fast burst typing (8-12 keys/sec) NEVER stalls the UI thread.
    SetLastContext(pic);
    UINT delayMs = (cfg.autoConvertDelayMs <= 0) ? 25u : (UINT)cfg.autoConvertDelayMs;
    _candWin.StartAutoConvertTimer(delayMs);
}

void AddyTextService::RunAutoConvertNow() {
    const auto& cfg = _settingsMgr.Get();
    if (!cfg.autoConvert || (_isClauseMode && !_isAutoClauseMode)) return;

    // ULTRA-FAST LIVE AUTO-CONVERT:
    // Run 100% on our 0.04ms local mmap dictionary + Viterbi DP (NO slow MS-IME COM calls on live timer!).
    // Pressing Space (StartClauseConversion) still uses full MS-IME + local dictionary for maximum precision!
    bool isEn = cfg.autoEnglishMix && _dict.IsLikelyEnglish(_rawAscii);
    bool hasUser = _dict.HasUserWord(_readingKana, _rawAscii);
    std::wstring mathProbe, unitProbeLbl;
    bool isMath = DictionaryEngine::TryEvaluateUnitOrRadix(_rawAscii, mathProbe, unitProbeLbl) ||
                  DictionaryEngine::TryEvaluateMathExpr(_rawAscii, mathProbe);
    std::wstring mixedCanon, mixedExact;
    bool isMixed = !isMath && cfg.autoEnglishMix && _dict.TryMixedSentenceConvert(_rawAscii, false, mixedCanon, mixedExact, cfg.enableLearning);

    _streamingDisplay.clear();
    _clauses.clear();
    _focusedClause = 0;
    _isClauseMode = false;
    _isAutoClauseMode = false;

    // Auto-show multi-word clause bar UI whenever 2+ words/clauses are recognized (0.04ms local Viterbi!)
    if (!isEn && !hasUser && !isMath && !isMixed && _romajiBuf.empty() && _readingKana.size() >= 2) {
        // v1.2.10: with digits in it, too (10じにえきで); only a number alone is left to Convert()
        bool anyKana = false;
        for (wchar_t c : _readingKana) {
            if (c >= 0x3041 && c <= 0x30FF) { anyKana = true; break; }
        }
        if (anyKana) {
            std::wstring before, beforeReading;
            Said(before, beforeReading);
            auto batch = _dict.SegmentAndConvertBatch(
                _readingKana, false, cfg.maxCandidates, cfg.autoCorrectTypo, cfg.enableLearning,
                cfg.enablePrediction, cfg.enableDynamicConvert, _lastCommittedSurface, before, beforeReading);
            if (batch.size() >= 2) {
                for (auto& kv : batch) {
                    ClauseSegment seg;
                    seg.reading = std::move(kv.first);
                    seg.candidates = std::move(kv.second);
                    if (seg.candidates.empty()) {
                        CandidateItem raw;
                        raw.text = seg.reading;
                        seg.candidates.push_back(raw);
                    }
                    seg.Filled();
                    _clauses.push_back(std::move(seg));
                }
                _focusedClause = 0;
                _isClauseMode = true;
                _isAutoClauseMode = true;
                _isAutoPreview = false;
                _candidates.clear();
                _selectedCand = 0;
                return;
            }
        }
    }

    if (isMath || isMixed || isEn || hasUser || (_romajiBuf.empty() && _readingKana.size() >= 2) || (cfg.autoCorrectTypo && _rawAscii.size() >= 4)) {
        std::wstring queryReading = _readingKana;
        if (!_romajiBuf.empty() && _romajiBuf == L"n" && !isEn) {
            queryReading += L"ん";
        } else if (!_romajiBuf.empty() && !isEn) {
            queryReading += _romajiBuf;
        }
        _candidates = _dict.Convert(queryReading, _rawAscii, false, cfg.autoEnglishMix, cfg.maxCandidates,
                                    cfg.autoCorrectTypo, cfg.enableLearning, cfg.enablePrediction,
                                    cfg.enableDynamicConvert, _lastCommittedSurface);
        _selectedCand = 0;
        _isAutoPreview = !_candidates.empty();
    } else {
        _isAutoPreview = false;
        _candidates.clear();
        _selectedCand = 0;
    }
}

void AddyTextService::OnAutoConvertTimer() {
    if (!IsComposing() || (_isClauseMode && !_isAutoClauseMode) || !_pLastContext) return;
    RunAutoConvertNow();
    if (_isAutoPreview || _isAutoClauseMode || !_streamingDisplay.empty()) {
        RequestEdit(_pLastContext, EditAction::UpdateComposition);
    }
}

void AddyTextService::OnCandidateClicked(int index) {
    if (!_pLastContext || !HasActiveCandidates()) return;
    _candWin.StopAutoConvertTimer();
    if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
        auto& seg = _clauses[_focusedClause];
        if (index >= 0 && index < (int)seg.candidates.size()) {
            seg.selected = index;
            if (_focusedClause + 1 < (int)_clauses.size()) {
                _focusedClause++;
                RequestEdit(_pLastContext, EditAction::UpdateComposition);
            } else {
                RequestEdit(_pLastContext, EditAction::CommitComposition);
            }
        }
    } else if (_isAutoPreview && index >= 0 && index < (int)_candidates.size()) {
        _selectedCand = index;
        RequestEdit(_pLastContext, EditAction::CommitComposition);
    }
}

void AddyTextService::OnClauseClicked(int clauseIdx) {
    if (!_pLastContext || !_isClauseMode) return;
    if (clauseIdx >= 0 && clauseIdx < (int)_clauses.size()) {
        _isAutoClauseMode = false;
        _focusedClause = clauseIdx;
        RequestEdit(_pLastContext, EditAction::UpdateComposition);
    }
}

void AddyTextService::OnCandidateWheeled(int step) {
    if (!_pLastContext || !HasActiveCandidates()) return;
    if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
        auto& seg = _clauses[_focusedClause];
        if (!seg.candidates.empty()) {
            int n = (int)seg.candidates.size();
            seg.selected = (seg.selected + step + n) % n;
            RequestEdit(_pLastContext, EditAction::UpdateComposition);
        }
    } else if (_isAutoPreview && !_candidates.empty()) {
        int n = (int)_candidates.size();
        _selectedCand = (_selectedCand + step + n) % n;
        RequestEdit(_pLastContext, EditAction::UpdateComposition);
    }
}

void AddyTextService::OnCandidateContextAction(int index, int action) {
    if (!_pLastContext || !HasActiveCandidates()) return;
    _candWin.StopAutoConvertTimer();

    auto copyToClipboard = [](const std::wstring& s) {
        if (s.empty() || !OpenClipboard(nullptr)) return;
        EmptyClipboard();
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * sizeof(wchar_t));
        if (hMem) {
            void* p = GlobalLock(hMem);
            if (p) {
                memcpy(p, s.c_str(), (s.size() + 1) * sizeof(wchar_t));
                GlobalUnlock(hMem);
                SetClipboardData(CF_UNICODETEXT, hMem);
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();
    };

    if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
        auto& seg = _clauses[_focusedClause];
        if (index < 0 || index >= (int)seg.candidates.size()) return;
        std::wstring surf = seg.candidates[index].text;
        if (action == 20) { copyToClipboard(surf); return; }
        if (action == 10) {
            SettingsManager::LaunchQuickAdd(g_hInst, seg.reading, surf, L"");
            return;
        }
        _dict.AdjustCandidatePref(seg.reading, surf, action);
        RebuildClauseCandidates(seg, !_isAutoClauseMode);
        RequestEdit(_pLastContext, EditAction::UpdateComposition);
    } else if (_isAutoPreview && index >= 0 && index < (int)_candidates.size()) {
        std::wstring surf = _candidates[index].text;
        if (action == 20) { copyToClipboard(surf); return; }
        std::wstring queryReading = _readingKana;
        if (action == 10) {
            SettingsManager::LaunchQuickAdd(g_hInst, queryReading, surf, _rawAscii);
            return;
        }
        _dict.AdjustCandidatePref(queryReading, surf, action);
        const auto& cfg = _settingsMgr.Get();
        _candidates = _dict.Convert(queryReading, _rawAscii, false, cfg.autoEnglishMix, cfg.maxCandidates,
                                    cfg.autoCorrectTypo, cfg.enableLearning, cfg.enablePrediction,
                                    cfg.enableDynamicConvert, _lastCommittedSurface);
        _selectedCand = 0;
        _isAutoPreview = !_candidates.empty();
        RequestEdit(_pLastContext, EditAction::UpdateComposition);
    }
}

// v1.2.11: remembers a commit, and the sentence it belongs to.
void AddyTextService::NoteCommit(ITfContext* pic, const std::wstring& reading, const std::wstring& text, const std::wstring& key) {
    const ULONGLONG now = GetTickCount64();
    if (pic != _pLastCommitContext || now - _lastCommitTick > 180000) _said.clear();
    // (letters typed as they are: the text is its own reading)
    if (!text.empty()) _said.emplace_back(reading.empty() ? text : reading, text);
    size_t length = 0;
    for (const auto& s : _said) length += s.first.size();
    while (length > 80 && _said.size() > 1) { length -= _said[0].first.size(); _said.erase(_said.begin()); }
    _lastCommittedReading = reading;
    _lastCommittedSurface = text;
    _lastCommittedKey = key;
    _lastCommitTick = now;
    _pLastCommitContext = pic;
}

// The text before the caret as far as it is known to belong to what is typed next, in pieces (DictionaryEngine::kPiece between them).
void AddyTextService::Said(std::wstring& text, std::wstring& reading) const {
    text.clear();
    reading.clear();
    if (_pLastContext != _pLastCommitContext || GetTickCount64() - _lastCommitTick > 180000) return;
    for (const auto& s : _said) {
        if (!text.empty()) { text += DictionaryEngine::kPiece; reading += DictionaryEngine::kPiece; }
        reading += s.first;
        text += s.second;
    }
}

// Is the last commit still what stands before the caret (`at` = where the next text goes)? After a click elsewhere or a change made by the
// application it is not, and what was said belongs to another place. An application that does not show its text is taken on trust.
void AddyTextService::CheckSaid(TfEditCookie ec, ITfContext* pic, ITfRange* at) {
    if (_said.empty() || pic != _pLastCommitContext || !at) return;
    const std::wstring& last = _said.back().second;
    const size_t n = std::min<size_t>(last.size(), 16);
    ITfRange* r = nullptr;
    if (n == 0 || FAILED(at->Clone(&r)) || !r) return;
    LONG shifted = 0;
    wchar_t buf[16];
    ULONG got = 0;
    if (SUCCEEDED(r->Collapse(ec, TF_ANCHOR_START)) && SUCCEEDED(r->ShiftStart(ec, -(LONG)n, &shifted, nullptr)) && shifted < 0 &&
        SUCCEEDED(r->GetText(ec, 0, buf, (ULONG)n, &got)) && got > 0 && got <= n && last.compare(last.size() - got, got, buf, got) != 0) _said.clear();
    r->Release();
}

void AddyTextService::RebuildClauseCandidates(ClauseSegment& seg, bool allowMsIme) {
    const auto& cfg = _settingsMgr.Get();
    std::wstring prevCtx = _lastCommittedSurface, before, beforeReading;
    Said(before, beforeReading);
    // v1.2.10: the clause before this one, whichever clause it is (until v1.2.9 only for the focused one)
    if (_isClauseMode) for (size_t k = 0; k < _clauses.size() && &_clauses[k] != &seg; ++k) {
        prevCtx = _clauses[k].CurrentText();
        if (!before.empty()) { before += DictionaryEngine::kPiece; beforeReading += DictionaryEngine::kPiece; }
        before += prevCtx;
        beforeReading += _clauses[k].reading;
    }
    seg.candidates = _dict.Convert(seg.reading, seg.reading, allowMsIme && cfg.useMsImeFallback, false,
                                   cfg.maxCandidates, cfg.autoCorrectTypo, cfg.enableLearning,
                                   cfg.enablePrediction, cfg.enableDynamicConvert, prevCtx, before, beforeReading);
    seg.Filled();
}

void AddyTextService::StartClauseConversion(ITfContext* pic) {
    _candWin.StopAutoConvertTimer();
    _romaji.FlushPendingN(_romajiBuf, _readingKana);
    if (_readingKana.empty() && _rawAscii.empty()) return;

    const auto& cfg = _settingsMgr.Get();
    _clauses.clear();
    _focusedClause = 0;
    _isAutoPreview = false;
    _candidates.clear();

    // Check if entire input is a math expression, mixed EN/JP sentence, standalone English token, or user word first
    SetLastContext(pic);
    _isAutoClauseMode = false;
    std::wstring mathProbe, unitProbeLbl;
    bool isMathExpr = DictionaryEngine::TryEvaluateUnitOrRadix(_rawAscii, mathProbe, unitProbeLbl) ||
                      DictionaryEngine::TryEvaluateMathExpr(_rawAscii, mathProbe);
    std::wstring mixedProbeCanon, mixedProbeExact;
    bool isMixedSentence = !isMathExpr && cfg.autoEnglishMix && _dict.TryMixedSentenceConvert(_rawAscii, cfg.useMsImeFallback, mixedProbeCanon, mixedProbeExact, cfg.enableLearning);
    if (isMathExpr || (cfg.autoEnglishMix && (_dict.IsLikelyEnglish(_rawAscii) || isMixedSentence)) || _dict.HasUserWord(_readingKana, _rawAscii)) {
        ClauseSegment single;
        single.reading = _readingKana.empty() ? _rawAscii : _readingKana;
        single.candidates = _dict.Convert(_readingKana, _rawAscii, cfg.useMsImeFallback, cfg.autoEnglishMix,
                                          cfg.maxCandidates, cfg.autoCorrectTypo, cfg.enableLearning,
                                          cfg.enablePrediction, cfg.enableDynamicConvert, _lastCommittedSurface);
        single.Filled();
        _clauses.push_back(std::move(single));
        _isClauseMode = true;
        RequestEdit(pic, EditAction::UpdateComposition);
        return;
    }

    // Split sentence into individual word/clause segments and convert all in 1 single IPC round-trip!
    std::wstring before, beforeReading;
    Said(before, beforeReading);
    auto batch = _dict.SegmentAndConvertBatch(
        _readingKana, cfg.useMsImeFallback, cfg.maxCandidates, cfg.autoCorrectTypo, cfg.enableLearning,
        cfg.enablePrediction, cfg.enableDynamicConvert, _lastCommittedSurface, before, beforeReading);
    for (auto& kv : batch) {
        ClauseSegment seg;
        seg.reading = std::move(kv.first);
        seg.candidates = std::move(kv.second);
        if (seg.candidates.empty()) {
            CandidateItem raw;
            raw.text = seg.reading;
            seg.candidates.push_back(raw);
        }
        seg.Filled();
        _clauses.push_back(std::move(seg));
    }

    _isClauseMode = !_clauses.empty();
    RequestEdit(pic, EditAction::UpdateComposition);
}

void AddyTextService::ResizeFocusedClause(ITfContext* pic, int delta) {
    if (!_isClauseMode || _clauses.empty()) return;
    if (_focusedClause < 0 || _focusedClause >= (int)_clauses.size()) return;

    if (delta < 0) {
        // Shrink focused clause by 1 char, moving trailing char to next clause (creating one if needed)
        if (_clauses[_focusedClause].reading.size() <= 1) return;
        wchar_t moved = _clauses[_focusedClause].reading.back();
        _clauses[_focusedClause].reading.pop_back();
        if (_focusedClause + 1 >= (int)_clauses.size()) _clauses.emplace_back();
        auto& nxt = _clauses[_focusedClause + 1];
        nxt.reading.insert(nxt.reading.begin(), moved);
        RebuildClauseCandidates(_clauses[_focusedClause]);
        RebuildClauseCandidates(nxt);
    } else if (delta > 0) {
        // Expand focused clause by 1 char from next clause
        if (_focusedClause + 1 >= (int)_clauses.size()) return;
        auto& cur = _clauses[_focusedClause];
        auto& nxt = _clauses[_focusedClause + 1];
        if (nxt.reading.empty()) return;
        wchar_t moved = nxt.reading.front();
        nxt.reading.erase(nxt.reading.begin());
        cur.reading.push_back(moved);
        RebuildClauseCandidates(cur);

        if (nxt.reading.empty()) {
            _clauses.erase(_clauses.begin() + _focusedClause + 1);
        } else {
            RebuildClauseCandidates(nxt);
        }
    }

    RequestEdit(pic, EditAction::UpdateComposition);
}

STDMETHODIMP AddyTextService::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    const auto& cfg = _settingsMgr.Get();
    if (cfg.quickAddShortcut.Matches(wParam) || cfg.settingsShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    if (IsToggleKey(wParam, lParam)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    // v1.2.11: what was committed is no longer the text before the caret
    if (!IsComposing()) switch (wParam) {
        case VK_RETURN: case VK_BACK: case VK_DELETE: case VK_ESCAPE: case VK_TAB: case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
        case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
            if (wParam != VK_BACK || (GetKeyState(VK_CONTROL) & 0x8000) == 0) _said.clear(); // (Ctrl+BS takes the last commit back)
            break;
    }

    if (!_isJapaneseMode) return S_OK;

    // Do not intercept keys in read-only controls
    if (pic) {
        TF_STATUS st = {};
        if (SUCCEEDED(pic->GetStatus(&st)) && (st.dwDynamicFlags & TF_SD_READONLY)) {
            return S_OK;
        }
    }

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl && !alt && wParam == VK_BACK) {
        if (IsComposing()) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (cfg.enableUndoCommit && !_lastCommittedSurface.empty() && !_lastCommittedReading.empty() &&
            pic == _pLastCommitContext && (GetTickCount64() - _lastCommitTick) <= 10000) {
            *pfEaten = TRUE;
            return S_OK;
        }
    }
    if (ctrl && !alt && IsComposing()) {
        // Emacs / macOS / Google IME style Ctrl keybindings while composing
        if (wParam == 'U' || wParam == 'I' || wParam == 'O' || wParam == 'P' || wParam == 'T' ||
            wParam == 'M' || wParam == 'G' || wParam == 'H' ||
            (_isClauseMode && _clauses.size() >= 2 && wParam == VK_DOWN) ||
            (HasActiveCandidates() && (wParam == 'N' || wParam == 'J' || wParam == 'K'))) {
            *pfEaten = TRUE;
            return S_OK;
        }
    }
    if (ctrl || alt) return S_OK;

    // Shift+Space when NOT composing -> insert full-width space (　)
    if (!IsComposing() && wParam == VK_SPACE && ((GetKeyState(VK_SHIFT) & 0x8000) != 0)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    if (IsComposing()) {
        if (wParam == VK_SPACE || wParam == VK_CONVERT || wParam == VK_NONCONVERT ||
            wParam == VK_RETURN || wParam == VK_ESCAPE ||
            wParam == VK_BACK || wParam == VK_UP || wParam == VK_DOWN ||
            wParam == VK_TAB || wParam == VK_F6 || wParam == VK_F7 ||
            wParam == VK_F8 || wParam == VK_F9 || wParam == VK_F10) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (HasActiveCandidates() && (wParam == VK_NEXT || wParam == VK_PRIOR || wParam == VK_HOME || wParam == VK_END)) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (_isClauseMode && (wParam == VK_LEFT || wParam == VK_RIGHT)) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (_isClauseMode && !_isAutoClauseMode && wParam >= '1' && wParam <= '9') {
            int idx = (int)(wParam - '1');
            if (_focusedClause >= 0 && _focusedClause < (int)_clauses.size() &&
                idx < (int)_clauses[_focusedClause].candidates.size()) {
                *pfEaten = TRUE;
                return S_OK;
            }
        }
    }

    wchar_t ch = 0;
    if (IsPrintableInputKey(wParam, lParam, ch)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    return S_OK;
}

STDMETHODIMP AddyTextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    const auto& cfg = _settingsMgr.Get();

    // 1. Quick-Add Word Shortcut (passes reading, surface, AND input key!)
    if (cfg.quickAddShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        _candWin.StopAutoConvertTimer();
        std::wstring readingToPass;
        std::wstring surfaceToPass;
        std::wstring keyToPass;

        if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
            readingToPass = _clauses[_focusedClause].reading;
            surfaceToPass = _clauses[_focusedClause].CurrentText();
            keyToPass = (_clauses.size() == 1) ? _rawAscii : L"";
        } else if (IsComposing()) {
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            readingToPass = _readingKana.empty() ? _rawAscii : _readingKana;
            surfaceToPass = CurrentCompositionText();
            keyToPass = _rawAscii;
        } else if (cfg.rememberLastCommitted && (!_lastCommittedReading.empty() || !_lastCommittedKey.empty())) {
            readingToPass = _lastCommittedReading;
            surfaceToPass = _lastCommittedSurface;
            keyToPass = _lastCommittedKey;
        }

        SettingsManager::LaunchQuickAdd(g_hInst, readingToPass, surfaceToPass, keyToPass);
        return S_OK;
    }

    // 2. IME Settings Shortcut
    if (cfg.settingsShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        SettingsManager::LaunchSettings(g_hInst);
        return S_OK;
    }

    // 3. Toggle Japanese / Direct input (Hankaku/Zenkaku key)
    if (IsToggleKey(wParam, lParam)) {
        *pfEaten = TRUE;
        SetLastContext(pic);
        ToggleJapaneseMode();
        return S_OK;
    }

    if (!_isJapaneseMode) return S_OK;

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl && !alt && wParam == VK_BACK) {
        if (IsComposing()) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            RequestEdit(pic, EditAction::CancelComposition);
            return S_OK;
        }
        // Undo Last Commit (確定取り消し: ATOK / Google IME style!)
        if (cfg.enableUndoCommit && !_lastCommittedSurface.empty() && !_lastCommittedReading.empty() &&
            pic == _pLastCommitContext && (GetTickCount64() - _lastCommitTick) <= 10000) {
            *pfEaten = TRUE;
            _undoRestored = false;
            RequestEdit(pic, EditAction::UndoLastCommit, true);
            if (_undoRestored) {
                _undoRestored = false;
                StartClauseConversion(pic);
            }
            return S_OK;
        }
    }
    // Partial Clause Commit (部分確定: Ctrl+Down in multi-clause mode commits focused clause & keeps remaining!)
    if (ctrl && !alt && _isClauseMode && _clauses.size() >= 2 && wParam == VK_DOWN) {
        *pfEaten = TRUE;
        _candWin.StopAutoConvertTimer();
        RequestEdit(pic, EditAction::CommitPartialClauses, true);
        return S_OK;
    }

    // Map Emacs / macOS / Google IME style Ctrl keybindings while composing to standard actions!
    if (ctrl && !alt && IsComposing()) {
        if (wParam == 'U') { wParam = VK_F6; ctrl = false; }
        else if (wParam == 'I') { wParam = VK_F7; ctrl = false; }
        else if (wParam == 'O') { wParam = VK_F8; ctrl = false; }
        else if (wParam == 'P') { wParam = VK_F9; ctrl = false; }
        else if (wParam == 'T') { wParam = VK_F10; ctrl = false; }
        else if (wParam == 'M') { wParam = VK_RETURN; ctrl = false; }
        else if (wParam == 'G') { wParam = VK_ESCAPE; ctrl = false; }
        else if (wParam == 'H') { wParam = VK_BACK; ctrl = false; }
        else if (HasActiveCandidates() && (wParam == 'N' || wParam == 'J')) { wParam = VK_DOWN; ctrl = false; }
        else if (HasActiveCandidates() && wParam == 'K') { wParam = VK_UP; ctrl = false; }
    }
    if (ctrl || alt) return S_OK;

    // Shift+Space when NOT composing -> insert full-width space (　)
    if (!IsComposing() && wParam == VK_SPACE && ((GetKeyState(VK_SHIFT) & 0x8000) != 0)) {
        *pfEaten = TRUE;
        RequestEdit(pic, EditAction::InsertFullWidthSpace, true);
        return S_OK;
    }

    // 4. Keys during composition
    if (IsComposing()) {
        if (wParam == VK_ESCAPE) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            if (_isClauseMode || _isAutoPreview) {
                _isClauseMode = false;
                _isAutoPreview = false;
                _clauses.clear();
                _candidates.clear();
                _selectedCand = 0;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            } else {
                RequestEdit(pic, EditAction::CancelComposition);
            }
            return S_OK;
        }

        if (wParam == VK_RETURN) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (shiftDown && _isClauseMode && _clauses.size() >= 2 && _focusedClause + 1 < (int)_clauses.size()) {
                RequestEdit(pic, EditAction::CommitPartialClauses, true);
                return S_OK;
            }
            if (!HasActiveCandidates()) {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
                if (cfg.autoConvert && !_streamingDisplay.empty()) {
                    RunAutoConvertNow();
                }
            }
            RequestEdit(pic, EditAction::CommitComposition);
            return S_OK;
        }

        if (wParam == VK_BACK) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();

            // Case 1: Trailing uncommitted romaji letters (e.g. "かk" -> "か", "sh" -> "s")
            if (!_isClauseMode && !_isAutoPreview && _streamingDisplay.empty() && !_romajiBuf.empty()) {
                _romajiBuf.pop_back();
                if (!_rawAscii.empty()) _rawAscii.pop_back();
                if (_rawAscii.empty() && _readingKana.empty() && _romajiBuf.empty()) {
                    RequestEdit(pic, EditAction::CancelComposition);
                } else {
                    RequestEdit(pic, EditAction::UpdateComposition);
                    ScheduleAutoConvert(pic);
                }
                return S_OK;
            }

            // Case 2: Delete 1 displayed unit directly from what is currently shown on screen!
            // Never decompose converted Kanji or Hiragana back into Romaji letters.
            std::wstring displayed = CurrentCompositionText();
            if (!displayed.empty()) {
                auto isSmallKana = [](wchar_t c) {
                    return c == L'ゃ' || c == L'ゅ' || c == L'ょ' ||
                           c == L'ぁ' || c == L'ぃ' || c == L'ぅ' || c == L'ぇ' || c == L'ぉ' || c == L'ゎ' ||
                           c == L'ャ' || c == L'ュ' || c == L'ョ' ||
                           c == L'ァ' || c == L'ィ' || c == L'ゥ' || c == L'ェ' || c == L'ォ' || c == L'ヮ';
                };
                if (displayed.size() >= 2 &&
                    displayed.back() >= 0xDC00 && displayed.back() <= 0xDFFF &&
                    displayed[displayed.size() - 2] >= 0xD800 && displayed[displayed.size() - 2] <= 0xDBFF) {
                    // UTF-16 surrogate pair (e.g. emoji)
                    displayed.resize(displayed.size() - 2);
                } else if (displayed.size() >= 2 && isSmallKana(displayed.back()) &&
                           ((displayed[displayed.size() - 2] >= 0x3041 && displayed[displayed.size() - 2] <= 0x3096) ||
                            (displayed[displayed.size() - 2] >= 0x30A1 && displayed[displayed.size() - 2] <= 0x30FA))) {
                    // Combining Japanese mora (e.g. "しゃ", "きゃ", "ふぁ") deleted as 1 unit!
                    displayed.resize(displayed.size() - 2);
                } else {
                    displayed.pop_back();
                }
            }

            _isClauseMode = false;
            _isAutoClauseMode = false;
            _isAutoPreview = false;
            _clauses.clear();
            _focusedClause = 0;
            _candidates.clear();
            _selectedCand = 0;
            _streamingDisplay.clear();
            _romajiBuf.clear();
            _rawAscii.clear();
            _readingKana = displayed;
            _candWin.Hide();

            if (_readingKana.empty()) {
                RequestEdit(pic, EditAction::CancelComposition);
            } else {
                RequestEdit(pic, EditAction::UpdateComposition);
                // Only re-run auto-convert if the remaining text is pure hiragana (preserve already-converted kanji as-is!)
                bool allHiragana = true;
                for (wchar_t c : _readingKana) {
                    if (!(c >= 0x3041 && c <= 0x3096) && c != L'ー') { allHiragana = false; break; }
                }
                if (allHiragana) {
                    ScheduleAutoConvert(pic);
                }
            }
            return S_OK;
        }

        // Clause navigation & resizing (Left / Right, Shift+Left / Shift+Right)
        if (_isClauseMode && (wParam == VK_LEFT || wParam == VK_RIGHT)) {
            *pfEaten = TRUE;
            _isAutoClauseMode = false;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (shift) {
                ResizeFocusedClause(pic, (wParam == VK_LEFT) ? -1 : +1);
            } else if (!_clauses.empty()) {
                if (wParam == VK_LEFT) {
                    _focusedClause = (_focusedClause - 1 + (int)_clauses.size()) % (int)_clauses.size();
                } else {
                    _focusedClause = (_focusedClause + 1) % (int)_clauses.size();
                }
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        // Space / VK_CONVERT (変換) / Shift+Space / Down / Tab -> Start clause decomposition or cycle candidate of focused clause
        if (wParam == VK_SPACE || wParam == VK_CONVERT || (HasActiveCandidates() && (wParam == VK_DOWN || wParam == VK_TAB))) {
            *pfEaten = TRUE;
            _nonConvCycle = 0;
            if (!_isClauseMode) {
                StartClauseConversion(pic);
            } else if (_focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                if (!seg.candidates.empty()) {
                    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    if ((wParam == VK_TAB || wParam == VK_SPACE) && shift) {
                        seg.selected = (seg.selected - 1 + (int)seg.candidates.size()) % (int)seg.candidates.size();
                    } else {
                        seg.selected = (seg.selected + 1) % (int)seg.candidates.size();
                    }
                    RequestEdit(pic, EditAction::UpdateComposition);
                }
            }
            return S_OK;
        }

        // Home / End -> Jump straight to first or last candidate
        if (HasActiveCandidates() && (wParam == VK_HOME || wParam == VK_END)) {
            *pfEaten = TRUE;
            bool toEnd = (wParam == VK_END);
            if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                if (!seg.candidates.empty()) {
                    seg.selected = toEnd ? ((int)seg.candidates.size() - 1) : 0;
                    RequestEdit(pic, EditAction::UpdateComposition);
                }
            } else if (_isAutoPreview && !_candidates.empty()) {
                _selectedCand = toEnd ? ((int)_candidates.size() - 1) : 0;
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        // PageDown / PageUp -> Fast 9-item page jump in candidate list
        if (HasActiveCandidates() && (wParam == VK_NEXT || wParam == VK_PRIOR)) {
            *pfEaten = TRUE;
            int step = (wParam == VK_NEXT) ? 9 : -9;
            if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                int n = (int)seg.candidates.size();
                if (n > 0) {
                    int nextIdx = seg.selected + step;
                    if (nextIdx >= n) nextIdx = 0;
                    else if (nextIdx < 0) nextIdx = ((n - 1) / 9) * 9;
                    seg.selected = nextIdx;
                    RequestEdit(pic, EditAction::UpdateComposition);
                }
            } else if (_isAutoPreview && !_candidates.empty()) {
                int n = (int)_candidates.size();
                int nextIdx = _selectedCand + step;
                if (nextIdx >= n) nextIdx = 0;
                else if (nextIdx < 0) nextIdx = ((n - 1) / 9) * 9;
                _selectedCand = nextIdx;
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (HasActiveCandidates() && wParam == VK_UP) {
            *pfEaten = TRUE;
            if (!_isClauseMode) {
                StartClauseConversion(pic);
            } else if (_focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                if (!seg.candidates.empty()) {
                    seg.selected = (seg.selected - 1 + (int)seg.candidates.size()) % (int)seg.candidates.size();
                    RequestEdit(pic, EditAction::UpdateComposition);
                }
            }
            return S_OK;
        }

        if (_isClauseMode && !_isAutoClauseMode && wParam >= '1' && wParam <= '9') {
            if (_focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                auto& seg = _clauses[_focusedClause];
                int pageStart = (seg.selected / 9) * 9;
                int idx = pageStart + (int)(wParam - '1');
                if (idx < (int)seg.candidates.size()) {
                    *pfEaten = TRUE;
                    seg.selected = idx;
                    if (_focusedClause + 1 < (int)_clauses.size()) {
                        _focusedClause++;
                        RequestEdit(pic, EditAction::UpdateComposition);
                    } else {
                        RequestEdit(pic, EditAction::CommitComposition);
                    }
                    return S_OK;
                }
            }
        }

        // JIS 無変換キー (VK_NONCONVERT): Cycle ひらがな -> 全角カタカナ -> 半角カタカナ -> 半角英数
        if (wParam == VK_NONCONVERT) {
            static const WPARAM kCycleKeys[4] = { VK_F6, VK_F7, VK_F8, VK_F10 };
            wParam = kCycleKeys[_nonConvCycle % 4];
            _nonConvCycle = (_nonConvCycle + 1) % 4;
        }

        if (wParam == VK_F6) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            _f9Cycle = 0; _f10Cycle = 0;
            if (_isClauseMode && _clauses.size() >= 2 && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                seg.candidates.clear();
                seg.candidates.push_back({ seg.reading, L"ひらがな", false, false });
                seg.selected = 0;
                RequestEdit(pic, EditAction::UpdateComposition);
            } else {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
                _turnedDown = { _readingKana, ShownText() }; // v1.2.10
                _isAutoPreview = false;
                _isClauseMode = false;
                _streamingDisplay.clear();
                _clauses.clear();
                _candidates.clear();
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_F7) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            _f9Cycle = 0; _f10Cycle = 0;
            if (_isClauseMode && _clauses.size() >= 2 && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                std::wstring kata = RomajiConverter::HiraganaToKatakana(seg.reading);
                seg.candidates.clear();
                seg.candidates.push_back({ kata, L"全角カタカナ", false, false });
                seg.selected = 0;
                RequestEdit(pic, EditAction::UpdateComposition);
            } else {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
                std::wstring kata = RomajiConverter::HiraganaToKatakana(_readingKana);
                std::wstring shown = ShownText();
                _clauses.clear();
                ClauseSegment seg;
                seg.reading = _readingKana;
                seg.shown = shown.empty() ? _readingKana : shown; // v1.2.10
                seg.candidates.push_back({ kata, L"全角カタカナ", false, false });
                _clauses.push_back(std::move(seg));
                _focusedClause = 0;
                _isClauseMode = true;
                _isAutoClauseMode = false;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_F8) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            _f9Cycle = 0; _f10Cycle = 0;
            if (_isClauseMode && _clauses.size() >= 2 && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                _isAutoClauseMode = false;
                auto& seg = _clauses[_focusedClause];
                std::wstring hkata = RomajiConverter::HiraganaToHalfKatakana(seg.reading);
                seg.candidates.clear();
                seg.candidates.push_back({ hkata, L"半角カタカナ", false, false });
                seg.selected = 0;
                RequestEdit(pic, EditAction::UpdateComposition);
            } else {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
                std::wstring hkata = RomajiConverter::HiraganaToHalfKatakana(_readingKana);
                _clauses.clear();
                ClauseSegment seg;
                seg.reading = _readingKana;
                seg.candidates.push_back({ hkata, L"半角カタカナ", false, false });
                _clauses.push_back(std::move(seg));
                _focusedClause = 0;
                _isClauseMode = true;
                _isAutoClauseMode = false;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_F9) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            _f10Cycle = 0;
            std::wstring src = _rawAscii.empty() ? _readingKana : _rawAscii;
            if (!src.empty()) {
                std::wstring cased = RomajiConverter::CycleAsciiCase(src, _f9Cycle % 3);
                std::wstring full = RomajiConverter::AsciiToFullWidth(cased);
                _f9Cycle = (_f9Cycle + 1) % 3;
                _clauses.clear();
                ClauseSegment seg;
                seg.reading = src;
                seg.candidates.push_back({ full, L"全角英数", false, true });
                _clauses.push_back(std::move(seg));
                _focusedClause = 0;
                _isClauseMode = true;
                _isAutoClauseMode = false;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_F10) {
            *pfEaten = TRUE;
            _candWin.StopAutoConvertTimer();
            _f9Cycle = 0;
            std::wstring src = _rawAscii.empty() ? _readingKana : _rawAscii;
            if (!src.empty()) {
                std::wstring cased = RomajiConverter::CycleAsciiCase(src, _f10Cycle % 3);
                _f10Cycle = (_f10Cycle + 1) % 3;
                _clauses.clear();
                ClauseSegment seg;
                seg.reading = src;
                seg.candidates.push_back({ cased, L"半角英数", false, true });
                _clauses.push_back(std::move(seg));
                _focusedClause = 0;
                _isClauseMode = true;
                _isAutoClauseMode = false;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }
    }

    // 5. Printable character (Romaji, English mixed, half-width digits, or math operators)
    wchar_t ch = 0;
    if (IsPrintableInputKey(wParam, lParam, ch)) {
        *pfEaten = TRUE;
        if (_isClauseMode && !_isAutoClauseMode) {
            // Manual clause mode: commit synchronously BEFORE starting a new composition!
            RequestEdit(pic, EditAction::CommitComposition, true);
            if (_isClauseMode) {
                ResetState();
            }
        } else if (_isAutoClauseMode) {
            // Auto multi-word clause preview: seamlessly continue typing without committing!
            _isClauseMode = false;
            _isAutoClauseMode = false;
            _clauses.clear();
            _focusedClause = 0;
        }
        // Only run English-context check when typing '.' or ',' (O(1) fast path for all letters & digits!)
        bool preferHalf = (ch == L'.' || ch == L',') && cfg.autoEnglishMix && _dict.IsLikelyEnglish(_rawAscii);
        _rawAscii += ch;
        _romaji.Feed(ch, _romajiBuf, _readingKana, cfg.punctuationMode, preferHalf);
        // ZERO-LAG: echo newly typed character to the screen IMMEDIATELY, then schedule async conversion!
        _candWin.StopAutoConvertTimer();
        _isAutoPreview = false;
        _candidates.clear();
        _selectedCand = 0;
        _streamingDisplay.clear();
        RequestEdit(pic, EditAction::UpdateComposition);
        ScheduleAutoConvert(pic);
        return S_OK;
    }

    return S_OK;
}

STDMETHODIMP AddyTextService::OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

STDMETHODIMP AddyTextService::OnKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

STDMETHODIMP AddyTextService::OnPreservedKey(ITfContext*, REFGUID, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

void AddyTextService::RequestEdit(ITfContext* pic, EditAction action, bool sync) {
    if (!pic) return;
    auto* pSession = new AddyEditSession(this, pic, action);
    HRESULT hrSession = S_OK;
    // Prefer synchronous edit session for deterministic ordering across Chromium/Electron/Notepad/Office,
    // automatically falling back to async if the host text store cannot grant an immediate lock!
    DWORD flags = sync ? (TF_ES_SYNC | TF_ES_READWRITE) : (TF_ES_ASYNCDONTCARE | TF_ES_READWRITE);
    HRESULT hr = pic->RequestEditSession(_tfClientId, pSession, flags, &hrSession);
    if (sync && (FAILED(hr) || hrSession == TF_E_SYNCHRONOUS)) {
        hrSession = S_OK;
        pic->RequestEditSession(_tfClientId, pSession, TF_ES_ASYNC | TF_ES_READWRITE, &hrSession);
    }
    pSession->Release();
}

HRESULT AddyTextService::DoUpdateComposition(TfEditCookie ec, ITfContext* pic) {
    if (!pic) return E_INVALIDARG;
    std::wstring text = CurrentCompositionText();

    // If the active composition belongs to a DIFFERENT ITfContext (e.g. user clicked another input box),
    // release the stale reference so we cleanly start a composition in the current input box!
    if (_pComposition && _pCompContext != pic) {
        ReleaseCompositionRef();
    }

    if (!_pComposition) {
        ITfRange* pRange = nullptr;
        ITfInsertAtSelection* pInsert = nullptr;
        if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void**)&pInsert)) && pInsert) {
            if (FAILED(pInsert->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &pRange))) {
                pRange = nullptr;
            }
            pInsert->Release();
        }
        // Fallback for controls (Office, RichEdit, some WebView2/Electron inputs) where TF_IAS_QUERYONLY fails:
        if (!pRange) {
            TF_SELECTION sel = {};
            ULONG fetched = 0;
            if (SUCCEEDED(pic->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) && fetched > 0 && sel.range) {
                pRange = sel.range;
            }
        }
        if (pRange) {
            CheckSaid(ec, pic, pRange); // v1.2.11
            ITfContextComposition* pCtxComp = nullptr;
            if (SUCCEEDED(pic->QueryInterface(IID_ITfContextComposition, (void**)&pCtxComp)) && pCtxComp) {
                if (SUCCEEDED(pCtxComp->StartComposition(ec, pRange, static_cast<ITfCompositionSink*>(this), &_pComposition)) && _pComposition) {
                    _pCompContext = pic;
                    _pCompContext->AddRef();
                }
                pCtxComp->Release();
            }
            pRange->Release();
        }
    }

    if (_pComposition) {
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
            pRange->SetText(ec, 0, text.c_str(), (LONG)text.size());

            ITfRange* pEnd = nullptr;
            if (SUCCEEDED(pRange->Clone(&pEnd)) && pEnd) {
                pEnd->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION sel = {};
                sel.range = pEnd;
                sel.style.ase = TF_AE_END; // Standard TSF end anchor (required by Chromium/Electron/WinUI!)
                sel.style.fInterimChar = FALSE;
                pic->SetSelection(ec, 1, &sel);
                pEnd->Release();
            }
            pRange->Release();
        }
    }

    if (HasActiveCandidates()) {
        UpdateCandidateWindow(pic, ec);
    } else {
        _candWin.Hide();
    }

    return S_OK;
}

// v1.2.10: what the conversion shows for the whole composition ("" = the Kana as typed)
std::wstring AddyTextService::ShownText() const {
    if (_isClauseMode && !_clauses.empty()) {
        std::wstring t;
        for (const auto& c : _clauses) t += c.shown;
        return t;
    }
    if (_isAutoPreview && !_candidates.empty()) return _candidates[0].text;
    return _turnedDown.first == _readingKana ? _turnedDown.second : std::wstring();
}

// v1.2.10: the engine learns only what the user took instead of `shown` (what was accepted as shown it learns only without the
// statistical model, as v1.2.9 did). Ctrl+BS takes back what it learned.
void AddyTextService::Learn(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext, const std::wstring& shown, bool isAutoCorrected) {
    if (isAutoCorrected || reading.empty() || surface.empty()) return;
    const std::wstring instead = shown == surface ? std::wstring() : shown;
    if (instead.empty() && !DictionaryEngine::IsSafeToLearn(reading, surface)) return;
    if (_dict.RecordLearning(reading, surface, prevContext, instead)) _lastLearnedEntries.push_back({ reading, surface, prevContext });
}

HRESULT AddyTextService::DoCommitComposition(TfEditCookie ec, ITfContext* pic) {
    std::wstring committedText = CurrentCompositionText();
    std::wstring committedReading = _readingKana.empty() ? _rawAscii : _readingKana;
    std::wstring committedKey = _rawAscii;

    if (_pComposition && _pCompContext == pic) {
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
            pRange->SetText(ec, 0, committedText.c_str(), (LONG)committedText.size());
            ITfRange* pEnd = nullptr;
            if (SUCCEEDED(pRange->Clone(&pEnd)) && pEnd) {
                pEnd->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION sel = {};
                sel.range = pEnd;
                sel.style.ase = TF_AE_END;
                sel.style.fInterimChar = FALSE;
                pic->SetSelection(ec, 1, &sel);
                pEnd->Release();
            }
            pRange->Release();
        }
        _pComposition->EndComposition(ec);
        ReleaseCompositionRef();
    } else {
        ReleaseCompositionRef();
        // Fallback: if host terminated composition early or StartComposition failed, insert directly at selection!
        if (pic && !committedText.empty()) {
            ITfInsertAtSelection* pInsert = nullptr;
            ITfRange* pInserted = nullptr;
            if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void**)&pInsert)) && pInsert) {
                if (SUCCEEDED(pInsert->InsertTextAtSelection(ec, 0, committedText.c_str(), (LONG)committedText.size(), &pInserted)) && pInserted) {
                    pInserted->Collapse(ec, TF_ANCHOR_END);
                    TF_SELECTION sel = {};
                    sel.range = pInserted;
                    sel.style.ase = TF_AE_END;
                    sel.style.fInterimChar = FALSE;
                    pic->SetSelection(ec, 1, &sel);
                    pInserted->Release();
                }
                pInsert->Release();
            }
        }
    }

    if (!committedReading.empty() || !committedKey.empty()) {
        std::wstring prevSurfForLearn = _lastCommittedSurface;
        NoteCommit(pic, committedReading, committedText, committedKey);

        // Record conversion learning safely:
        // - NEVER learn auto-corrected typos (prevents typo pollution!)
        // - NEVER learn unreviewed auto-clause previews (only explicit manual conversions or clean single commits!)
        // - Track _lastLearnedEntries so Ctrl+BS (Undo) immediately erases any mistaken commit from learning!
        _lastLearnedEntries.clear();
        const auto& cfg = _settingsMgr.Get();
        if (cfg.enableLearning) {
            if (_isClauseMode && !_clauses.empty()) {
                std::wstring rollingPrev = prevSurfForLearn;
                for (const auto& cl : _clauses) {
                    bool isAutoCorr = (!cl.candidates.empty() && cl.selected >= 0 &&
                                       cl.selected < (int)cl.candidates.size() &&
                                       cl.candidates[cl.selected].isAutoCorrected);
                    std::wstring curText = cl.CurrentText();
                    // (in the live preview only what the user picked with the mouse)
                    if (!_isAutoClauseMode || (!cl.shown.empty() && cl.shown != curText)) Learn(cl.reading, curText, rollingPrev, cl.shown, isAutoCorr);
                    rollingPrev = curText;
                }
            } else if (!_isClauseMode) {
                bool isAutoCorr = (_isAutoPreview && !_candidates.empty() && _selectedCand >= 0 &&
                                   _selectedCand < (int)_candidates.size() &&
                                   _candidates[_selectedCand].isAutoCorrected);
                Learn(committedReading, committedText, prevSurfForLearn, _isAutoPreview && !_candidates.empty() ? _candidates[0].text : _turnedDown.first == committedReading ? _turnedDown.second : std::wstring(), isAutoCorr);
            }
        }

        // Optional local diagnostic conversion history (ONLY when enabled in Settings!)
        if (cfg.saveConversionHistory && !committedText.empty()) {
            std::wstring modeStr = _isClauseMode ? (_isAutoClauseMode ? L"auto_clause" : L"clause")
                                 : (_isAutoPreview ? L"auto" : L"direct");
            std::wstring topCands;
            const std::vector<CandidateItem>* candList = nullptr;
            if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
                candList = &_clauses[_focusedClause].candidates;
            } else if (!_candidates.empty()) {
                candList = &_candidates;
            }
            if (candList) {
                size_t lim = std::min((size_t)5, candList->size());
                for (size_t i = 0; i < lim; ++i) {
                    if (i > 0) topCands += L" | ";
                    topCands += (*candList)[i].text;
                }
            }
            _dict.LogHistory(modeStr, committedKey, committedReading, committedText, topCands, cfg.punctuationMode);
        }
    }

    _candWin.Hide();
    ResetState();
    return S_OK;
}

// Partial Clause Commit (部分確定: Shift+Enter / Ctrl+Down in multi-clause mode)
// Commits clauses [0.._focusedClause] and seamlessly continues composing remaining clauses!
HRESULT AddyTextService::DoCommitPartialClauses(TfEditCookie ec, ITfContext* pic) {
    if (!_isClauseMode || _clauses.size() < 2 || _focusedClause < 0 || _focusedClause >= (int)_clauses.size()) {
        return DoCommitComposition(ec, pic);
    }
    if (_focusedClause + 1 >= (int)_clauses.size()) {
        return DoCommitComposition(ec, pic);
    }

    std::wstring commitText;
    std::wstring commitReading;
    std::wstring prevSurfForLearn = _lastCommittedSurface;
    const auto& cfg = _settingsMgr.Get();
    _lastLearnedEntries.clear(); // (v1.2.10: Ctrl+BS after this takes back what is learned here)
    for (int i = 0; i <= _focusedClause; ++i) {
        std::wstring ct = _clauses[i].CurrentText();
        commitText += ct;
        commitReading += _clauses[i].reading;
        if (cfg.enableLearning) {
            const auto& cl = _clauses[i];
            Learn(cl.reading, ct, prevSurfForLearn, cl.shown, !cl.candidates.empty() && cl.selected >= 0 && cl.selected < (int)cl.candidates.size() && cl.candidates[cl.selected].isAutoCorrected);
        }
        prevSurfForLearn = ct;
    }

    // Commit the left prefix and end current composition
    if (_pComposition && _pCompContext == pic) {
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
            pRange->SetText(ec, 0, commitText.c_str(), (LONG)commitText.size());
            ITfRange* pEnd = nullptr;
            if (SUCCEEDED(pRange->Clone(&pEnd)) && pEnd) {
                pEnd->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION sel = {};
                sel.range = pEnd;
                sel.style.ase = TF_AE_END;
                sel.style.fInterimChar = FALSE;
                pic->SetSelection(ec, 1, &sel);
                pEnd->Release();
            }
            pRange->Release();
        }
        _pComposition->EndComposition(ec);
        ReleaseCompositionRef();
    }

    NoteCommit(pic, commitReading, commitText, L"");

    // Keep remaining clauses active in a fresh composition!
    std::vector<ClauseSegment> remaining(_clauses.begin() + _focusedClause + 1, _clauses.end());
    _clauses = std::move(remaining);
    _focusedClause = 0;
    _isAutoClauseMode = false;
    _readingKana.clear();
    for (const auto& seg : _clauses) _readingKana += seg.reading;
    _rawAscii.clear();
    _romajiBuf.clear();
    _streamingDisplay.clear();

    return DoUpdateComposition(ec, pic);
}

HRESULT AddyTextService::DoInsertFullWidthSpace(TfEditCookie ec, ITfContext* pic) {
    if (!pic) return E_INVALIDARG;
    const wchar_t fwSpace[2] = { 0x3000, 0 };
    ITfInsertAtSelection* pInsert = nullptr;
    ITfRange* pInserted = nullptr;
    if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void**)&pInsert)) && pInsert) {
        if (SUCCEEDED(pInsert->InsertTextAtSelection(ec, 0, fwSpace, 1, &pInserted)) && pInserted) {
            pInserted->Collapse(ec, TF_ANCHOR_END);
            TF_SELECTION sel = {};
            sel.range = pInserted;
            sel.style.ase = TF_AE_END;
            sel.style.fInterimChar = FALSE;
            pic->SetSelection(ec, 1, &sel);
            pInserted->Release();
        }
        pInsert->Release();
    }
    return S_OK;
}

HRESULT AddyTextService::DoCancelComposition(TfEditCookie ec, ITfContext*) {
    if (_pComposition) {
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
            pRange->SetText(ec, 0, L"", 0);
            pRange->Release();
        }
        _pComposition->EndComposition(ec);
        ReleaseCompositionRef();
    }
    _candWin.Hide();
    ResetState();
    return S_OK;
}

HRESULT AddyTextService::DoUndoLastCommit(TfEditCookie ec, ITfContext* pic) {
    if (!pic || _lastCommittedSurface.empty() || _lastCommittedReading.empty()) return S_OK;
    TF_SELECTION sel = {};
    ULONG fetched = 0;
    if (FAILED(pic->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched == 0 || !sel.range) {
        return S_OK;
    }
    ITfRange* pRange = nullptr;
    if (SUCCEEDED(sel.range->Clone(&pRange)) && pRange) {
        pRange->Collapse(ec, TF_ANCHOR_START);
        LONG wantLen = (LONG)_lastCommittedSurface.size();
        LONG shifted = 0;
        if (SUCCEEDED(pRange->ShiftStart(ec, -wantLen, &shifted, nullptr)) && shifted == -wantLen) {
            std::wstring buf((size_t)wantLen, L'\0');
            ULONG got = 0;
            if (SUCCEEDED(pRange->GetText(ec, 0, &buf[0], (ULONG)wantLen, &got)) &&
                got == (ULONG)wantLen && buf == _lastCommittedSurface) {
                pRange->SetText(ec, 0, L"", 0);
                _readingKana = _lastCommittedReading;
                _rawAscii = _lastCommittedKey;
                _romajiBuf.clear();
                if (!_said.empty()) _said.pop_back(); // v1.2.11
                if (_said.empty()) _lastCommitTick = 0; // (the sentence before it stays known)
                else _lastCommittedSurface.clear();
                _undoRestored = true;
                // Auto-Unlearn: immediately erase any learning entries recorded by the undone commit!
                for (const auto& le : _lastLearnedEntries) {
                    _dict.UnlearnEntry(le.reading, le.surface, le.prevCtx);
                }
                _lastLearnedEntries.clear();
            }
        }
        pRange->Release();
    }
    sel.range->Release();
    return S_OK;
}

void AddyTextService::UpdateCandidateWindow(ITfContext* pic, TfEditCookie ec) {
    POINT pt = { 200, 200 };
    bool gotPos = false;

    if (_pComposition && pic) {
        ITfContextView* pView = nullptr;
        if (SUCCEEDED(pic->GetActiveView(&pView)) && pView) {
            ITfRange* pRange = nullptr;
            if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
                RECT rc = {};
                BOOL clipped = FALSE;
                if (SUCCEEDED(pView->GetTextExt(ec, pRange, &rc, &clipped))) {
                    pt.x = rc.left;
                    pt.y = rc.bottom + 4;
                    gotPos = true;
                }
                pRange->Release();
            }
            pView->Release();
        }
    }

    if (!gotPos) {
        GUITHREADINFO gti = { sizeof(gti) };
        if (GetGUIThreadInfo(0, &gti) && gti.hwndCaret) {
            pt.x = gti.rcCaret.left;
            pt.y = gti.rcCaret.bottom + 4;
            ClientToScreen(gti.hwndCaret, &pt);
        }
    }

    const auto& cfg = _settingsMgr.Get();
    bool isDark = SettingsManager::ResolveDarkTheme(cfg.themeMode);

    if (_isClauseMode && _focusedClause >= 0 && _focusedClause < (int)_clauses.size()) {
        std::vector<std::wstring> clauseTexts;
        clauseTexts.reserve(_clauses.size());
        for (const auto& cl : _clauses) clauseTexts.push_back(cl.CurrentText());
        const auto& foc = _clauses[_focusedClause];
        _candWin.Show(foc.candidates, foc.selected, pt, cfg.quickAddShortcut.display, isDark, cfg.autoConvert, clauseTexts, _focusedClause);
    } else {
        _candWin.Show(_candidates, _selectedCand, pt, cfg.quickAddShortcut.display, isDark, cfg.autoConvert);
    }
}
