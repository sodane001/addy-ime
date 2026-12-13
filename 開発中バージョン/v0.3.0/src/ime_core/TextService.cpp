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
        case EditAction::CancelComposition: return _pService->DoCancelComposition(ec, _pContext);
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
    _candWin.Destroy();
    if (_pComposition) { _pComposition->Release(); _pComposition = nullptr; }
    InterlockedDecrement(&g_cDllRef);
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

STDMETHODIMP AddyTextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD /*dwFlags*/) {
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
    _settingsMgr.ReloadIfChanged();
    _dict.EnsureLoaded(g_hInst);
    return S_OK;
}

STDMETHODIMP AddyTextService::Deactivate() {
    _candWin.Hide();
    _candWin.Destroy();

    if (_pComposition) { _pComposition->Release(); _pComposition = nullptr; }

    if (_pThreadMgr) {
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

STDMETHODIMP AddyTextService::OnSetFocus(ITfDocumentMgr*, ITfDocumentMgr*) {
    _candWin.Hide();
    return S_OK;
}

STDMETHODIMP AddyTextService::OnCompositionTerminated(TfEditCookie, ITfComposition*) {
    if (_pComposition) { _pComposition->Release(); _pComposition = nullptr; }
    _candWin.Hide();
    ResetState();
    return S_OK;
}

void AddyTextService::ResetState() {
    _isAutoPreview = false;
    _isManualSelecting = false;
    _rawAscii.clear();
    _readingKana.clear();
    _romajiBuf.clear();
    _candidates.clear();
    _selectedCand = 0;
}

std::wstring AddyTextService::CurrentCompositionText() const {
    if (HasActiveCandidates() && _selectedCand >= 0 && _selectedCand < (int)_candidates.size()) {
        return _candidates[_selectedCand].text;
    }
    return _readingKana + _romajiBuf;
}

bool AddyTextService::IsToggleKey(WPARAM wParam) const {
    if (wParam == 0xF3 || wParam == 0xF4 || wParam == VK_KANJI) return true;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (alt && wParam == VK_OEM_3) return true;
    return false;
}

bool AddyTextService::IsPrintableInputKey(WPARAM wParam, wchar_t& outChar) const {
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (wParam >= 'A' && wParam <= 'Z') {
        outChar = (wchar_t)(shift ? wParam : (wParam - 'A' + 'a'));
        return true;
    }
    // Allow digits / underscore when composing English-like identifier
    if (IsComposing() && !_isManualSelecting && _dict.IsLikelyEnglish(_rawAscii)) {
        if (!shift && wParam >= '0' && wParam <= '9') {
            outChar = (wchar_t)wParam;
            return true;
        }
        if (shift && wParam == VK_OEM_MINUS) {
            outChar = L'_';
            return true;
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
        }
    } else {
        if (wParam == '1') { outChar = L'!'; return true; }
        if (wParam == VK_OEM_2) { outChar = L'?'; return true; }
    }
    return false;
}

void AddyTextService::UpdateAutoConvert() {
    const auto& cfg = _settingsMgr.Get();
    if (!cfg.autoConvert) {
        _isAutoPreview = false;
        _candidates.clear();
        _selectedCand = 0;
        return;
    }

    bool isEn = cfg.autoEnglishMix && _dict.IsLikelyEnglish(_rawAscii);
    bool hasUser = _dict.HasUserWord(_readingKana, _rawAscii);

    // Trigger live auto-conversion when:
    // - English word/identifier detected (EN/JP mixed auto-convert!)
    // - Exact match in Addy user dictionary
    // - At least 2 hiragana chars with no unfinished romaji consonant
    if (isEn || hasUser || (_romajiBuf.empty() && _readingKana.size() >= 2)) {
        std::wstring queryReading = _readingKana;
        if (!_romajiBuf.empty() && _romajiBuf == L"n" && !isEn) {
            queryReading += L"ん";
        }
        _candidates = _dict.Convert(queryReading, _rawAscii, cfg.useMsImeFallback, cfg.autoEnglishMix, cfg.maxCandidates);
        _selectedCand = 0;
        _isAutoPreview = !_candidates.empty();
    } else {
        _isAutoPreview = false;
        _candidates.clear();
        _selectedCand = 0;
    }
}

STDMETHODIMP AddyTextService::OnTestKeyDown(ITfContext*, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    const auto& cfg = _settingsMgr.Get();
    if (cfg.quickAddShortcut.Matches(wParam) || cfg.settingsShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    if (IsToggleKey(wParam)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    if (!_isJapaneseMode) return S_OK;

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) return S_OK;

    if (IsComposing()) {
        if (wParam == VK_SPACE || wParam == VK_RETURN || wParam == VK_ESCAPE ||
            wParam == VK_BACK || wParam == VK_UP || wParam == VK_DOWN ||
            wParam == VK_TAB || wParam == VK_F6 || wParam == VK_F7 || wParam == VK_F10) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (_isManualSelecting && wParam >= '1' && wParam <= '9') {
            int idx = (int)(wParam - '1');
            if (idx < (int)_candidates.size()) {
                *pfEaten = TRUE;
                return S_OK;
            }
        }
    }

    wchar_t ch = 0;
    if (IsPrintableInputKey(wParam, ch)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    return S_OK;
}

STDMETHODIMP AddyTextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    const auto& cfg = _settingsMgr.Get();

    // 1. Quick-Add Word Shortcut
    if (cfg.quickAddShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        std::wstring readingToPass;
        std::wstring surfaceToPass;

        if (IsComposing()) {
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            readingToPass = _readingKana.empty() ? _rawAscii : _readingKana;
            surfaceToPass = CurrentCompositionText();
        } else if (cfg.rememberLastCommitted && !_lastCommittedReading.empty()) {
            readingToPass = _lastCommittedReading;
            surfaceToPass = _lastCommittedSurface;
        }

        SettingsManager::LaunchQuickAdd(g_hInst, readingToPass, surfaceToPass);
        return S_OK;
    }

    // 2. IME Settings Shortcut
    if (cfg.settingsShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        SettingsManager::LaunchSettings(g_hInst);
        return S_OK;
    }

    // 3. Toggle Japanese / Direct input
    if (IsToggleKey(wParam)) {
        *pfEaten = TRUE;
        if (_isJapaneseMode && IsComposing()) {
            RequestEdit(pic, EditAction::CommitComposition);
        }
        _isJapaneseMode = !_isJapaneseMode;
        return S_OK;
    }

    if (!_isJapaneseMode) return S_OK;

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) return S_OK;

    // 4. Keys during composition
    if (IsComposing()) {
        if (wParam == VK_ESCAPE) {
            *pfEaten = TRUE;
            if (_isManualSelecting || _isAutoPreview) {
                _isManualSelecting = false;
                _isAutoPreview = false;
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
            if (!HasActiveCandidates()) {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
            }
            RequestEdit(pic, EditAction::CommitComposition);
            return S_OK;
        }

        if (wParam == VK_BACK) {
            *pfEaten = TRUE;
            if (_isManualSelecting) {
                _isManualSelecting = false;
                _isAutoPreview = false;
                _candidates.clear();
                _selectedCand = 0;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
                return S_OK;
            }
            if (!_rawAscii.empty()) {
                _rawAscii.pop_back();
                _romaji.RebuildFromRaw(_rawAscii, _readingKana, _romajiBuf);
            } else if (!_romajiBuf.empty()) {
                _romajiBuf.pop_back();
            } else if (!_readingKana.empty()) {
                _readingKana.pop_back();
            }

            if (_rawAscii.empty() && _readingKana.empty() && _romajiBuf.empty()) {
                RequestEdit(pic, EditAction::CancelComposition);
            } else {
                UpdateAutoConvert();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_SPACE || (HasActiveCandidates() && (wParam == VK_DOWN || wParam == VK_TAB))) {
            *pfEaten = TRUE;
            if (!HasActiveCandidates()) {
                StartManualConversion(pic);
            } else {
                _isManualSelecting = true;
                bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (wParam == VK_TAB && shift) {
                    _selectedCand = (_selectedCand - 1 + (int)_candidates.size()) % (int)_candidates.size();
                } else {
                    _selectedCand = (_selectedCand + 1) % (int)_candidates.size();
                }
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (HasActiveCandidates() && wParam == VK_UP) {
            *pfEaten = TRUE;
            _isManualSelecting = true;
            _selectedCand = (_selectedCand - 1 + (int)_candidates.size()) % (int)_candidates.size();
            RequestEdit(pic, EditAction::UpdateComposition);
            return S_OK;
        }

        if (_isManualSelecting && wParam >= '1' && wParam <= '9') {
            int idx = (int)(wParam - '1');
            if (idx < (int)_candidates.size()) {
                *pfEaten = TRUE;
                _selectedCand = idx;
                RequestEdit(pic, EditAction::CommitComposition);
                return S_OK;
            }
        }

        if (wParam == VK_F6) {
            *pfEaten = TRUE;
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            _isAutoPreview = false;
            _isManualSelecting = false;
            _candidates.clear();
            _candWin.Hide();
            RequestEdit(pic, EditAction::UpdateComposition);
            return S_OK;
        }

        if (wParam == VK_F7) {
            *pfEaten = TRUE;
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            std::wstring kata = RomajiConverter::HiraganaToKatakana(_readingKana);
            _candidates.clear();
            _candidates.push_back({ kata, L"カタカナ", false, false });
            _selectedCand = 0;
            _isManualSelecting = true;
            _candWin.Hide();
            RequestEdit(pic, EditAction::UpdateComposition);
            return S_OK;
        }

        if (wParam == VK_F10) {
            *pfEaten = TRUE;
            if (!_rawAscii.empty()) {
                _candidates.clear();
                _candidates.push_back({ _rawAscii, L"英字", false, true });
                _selectedCand = 0;
                _isManualSelecting = true;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }
    }

    // 5. Printable character (Romaji or English mixed)
    wchar_t ch = 0;
    if (IsPrintableInputKey(wParam, ch)) {
        *pfEaten = TRUE;
        if (_isManualSelecting) {
            RequestEdit(pic, EditAction::CommitComposition);
        }
        _rawAscii += ch;
        _romaji.Feed(ch, _romajiBuf, _readingKana);
        UpdateAutoConvert();
        RequestEdit(pic, EditAction::UpdateComposition);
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

void AddyTextService::StartManualConversion(ITfContext* pic) {
    _romaji.FlushPendingN(_romajiBuf, _readingKana);
    if (_readingKana.empty() && _rawAscii.empty()) return;

    const auto& cfg = _settingsMgr.Get();
    _candidates = _dict.Convert(_readingKana, _rawAscii, cfg.useMsImeFallback, cfg.autoEnglishMix, cfg.maxCandidates);
    _selectedCand = 0;
    _isManualSelecting = !_candidates.empty();
    RequestEdit(pic, EditAction::UpdateComposition);
}

void AddyTextService::RequestEdit(ITfContext* pic, EditAction action) {
    if (!pic) return;
    auto* pSession = new AddyEditSession(this, pic, action);
    HRESULT hrSession = S_OK;
    pic->RequestEditSession(_tfClientId, pSession, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hrSession);
    pSession->Release();
}

HRESULT AddyTextService::DoUpdateComposition(TfEditCookie ec, ITfContext* pic) {
    std::wstring text = CurrentCompositionText();

    if (!_pComposition) {
        ITfInsertAtSelection* pInsert = nullptr;
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(pic->QueryInterface(IID_ITfInsertAtSelection, (void**)&pInsert)) && pInsert) {
            pInsert->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, &pRange);
            pInsert->Release();
        }
        if (pRange) {
            ITfContextComposition* pCtxComp = nullptr;
            if (SUCCEEDED(pic->QueryInterface(IID_ITfContextComposition, (void**)&pCtxComp)) && pCtxComp) {
                pCtxComp->StartComposition(ec, pRange, static_cast<ITfCompositionSink*>(this), &_pComposition);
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
                sel.style.ase = TF_AE_NONE;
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

HRESULT AddyTextService::DoCommitComposition(TfEditCookie ec, ITfContext* pic) {
    std::wstring committedText = CurrentCompositionText();
    std::wstring committedReading = _readingKana.empty() ? _rawAscii : _readingKana;

    if (_pComposition) {
        ITfRange* pRange = nullptr;
        if (SUCCEEDED(_pComposition->GetRange(&pRange)) && pRange) {
            pRange->SetText(ec, 0, committedText.c_str(), (LONG)committedText.size());
            ITfRange* pEnd = nullptr;
            if (SUCCEEDED(pRange->Clone(&pEnd)) && pEnd) {
                pEnd->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION sel = {};
                sel.range = pEnd;
                sel.style.ase = TF_AE_NONE;
                sel.style.fInterimChar = FALSE;
                pic->SetSelection(ec, 1, &sel);
                pEnd->Release();
            }
            pRange->Release();
        }
        _pComposition->EndComposition(ec);
        _pComposition->Release();
        _pComposition = nullptr;
    }

    if (!committedReading.empty()) {
        _lastCommittedReading = committedReading;
        _lastCommittedSurface = committedText;
    }

    _candWin.Hide();
    ResetState();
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
        _pComposition->Release();
        _pComposition = nullptr;
    }
    _candWin.Hide();
    ResetState();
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
    _candWin.Show(_candidates, _selectedCand, pt, cfg.quickAddShortcut.display, isDark, cfg.autoConvert);
}
