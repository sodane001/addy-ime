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
        case EditAction::UpdateComposition:
            return _pService->DoUpdateComposition(ec, _pContext);
        case EditAction::CommitComposition:
            return _pService->DoCommitComposition(ec, _pContext);
        case EditAction::CancelComposition:
            return _pService->DoCancelComposition(ec, _pContext);
        default:
            return S_OK;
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
    if (_pComposition) {
        _pComposition->Release();
        _pComposition = nullptr;
    }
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

    if (*ppvObj) {
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) AddyTextService::AddRef() {
    return InterlockedIncrement(&_cRef);
}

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

    // Advise ThreadMgrEventSink
    ITfSource* pSource = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfSource, (void**)&pSource)) && pSource) {
        pSource->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &_dwThreadMgrEventSinkCookie);
        pSource->Release();
    }

    // Advise KeyEventSink
    ITfKeystrokeMgr* pKeystrokeMgr = nullptr;
    if (SUCCEEDED(_pThreadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void**)&pKeystrokeMgr)) && pKeystrokeMgr) {
        pKeystrokeMgr->AdviseKeyEventSink(_tfClientId, static_cast<ITfKeyEventSink*>(this), TRUE);
        pKeystrokeMgr->Release();
    }

    _candWin.Create(g_hInst);
    _settingsMgr.ReloadIfChanged();
    _dict.EnsureLoaded();
    return S_OK;
}

STDMETHODIMP AddyTextService::Deactivate() {
    _candWin.Hide();
    _candWin.Destroy();

    if (_pComposition) {
        _pComposition->Release();
        _pComposition = nullptr;
    }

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

STDMETHODIMP AddyTextService::OnSetFocus(ITfDocumentMgr* /*pdimFocus*/, ITfDocumentMgr* /*pdimPrevFocus*/) {
    _candWin.Hide();
    return S_OK;
}

STDMETHODIMP AddyTextService::OnCompositionTerminated(TfEditCookie /*ecWrite*/, ITfComposition* /*pComposition*/) {
    if (_pComposition) {
        _pComposition->Release();
        _pComposition = nullptr;
    }
    _candWin.Hide();
    ResetState();
    return S_OK;
}

void AddyTextService::ResetState() {
    _isConverting = false;
    _readingKana.clear();
    _romajiBuf.clear();
    _displayText.clear();
    _candidates.clear();
    _selectedCand = 0;
}

std::wstring AddyTextService::CurrentCompositionText() const {
    if (_isConverting && _selectedCand >= 0 && _selectedCand < (int)_candidates.size()) {
        return _candidates[_selectedCand].text;
    }
    return _readingKana + _romajiBuf;
}

bool AddyTextService::IsToggleKey(WPARAM wParam) const {
    if (wParam == 0xF3 || wParam == 0xF4 || wParam == VK_KANJI) {
        return true;
    }
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (alt && wParam == VK_OEM_3) {
        return true;
    }
    return false;
}

bool AddyTextService::IsPrintableRomajiKey(WPARAM wParam, wchar_t& outChar) const {
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (wParam >= 'A' && wParam <= 'Z') {
        outChar = (wchar_t)(shift ? wParam : (wParam - 'A' + 'a'));
        return true;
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

STDMETHODIMP AddyTextService::OnTestKeyDown(ITfContext* /*pic*/, WPARAM wParam, LPARAM /*lParam*/, BOOL* pfEaten) {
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

    if (!_isJapaneseMode) {
        return S_OK;
    }

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) {
        return S_OK;
    }

    if (IsComposing()) {
        if (wParam == VK_SPACE || wParam == VK_RETURN || wParam == VK_ESCAPE ||
            wParam == VK_BACK || wParam == VK_UP || wParam == VK_DOWN ||
            wParam == VK_TAB || wParam == VK_F6 || wParam == VK_F7 || wParam == VK_F10) {
            *pfEaten = TRUE;
            return S_OK;
        }
        if (_isConverting && wParam >= '1' && wParam <= '9') {
            int idx = (int)(wParam - '1');
            if (idx < (int)_candidates.size()) {
                *pfEaten = TRUE;
                return S_OK;
            }
        }
    }

    wchar_t ch = 0;
    if (IsPrintableRomajiKey(wParam, ch)) {
        *pfEaten = TRUE;
        return S_OK;
    }

    return S_OK;
}

STDMETHODIMP AddyTextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM /*lParam*/, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    const auto& cfg = _settingsMgr.Get();

    // 1. Quick-Add Word Shortcut (Core Addy IME feature!)
    if (cfg.quickAddShortcut.Matches(wParam)) {
        *pfEaten = TRUE;
        std::wstring readingToPass;
        std::wstring surfaceToPass;

        if (IsComposing()) {
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            readingToPass = _readingKana;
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

    if (!_isJapaneseMode) {
        return S_OK;
    }

    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl || alt) {
        return S_OK;
    }

    // 4. Keys during composition
    if (IsComposing()) {
        if (wParam == VK_ESCAPE) {
            *pfEaten = TRUE;
            if (_isConverting) {
                _isConverting = false;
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
            if (!_isConverting) {
                _romaji.FlushPendingN(_romajiBuf, _readingKana);
            }
            RequestEdit(pic, EditAction::CommitComposition);
            return S_OK;
        }

        if (wParam == VK_BACK) {
            *pfEaten = TRUE;
            if (_isConverting) {
                _isConverting = false;
                _candidates.clear();
                _selectedCand = 0;
                _candWin.Hide();
                RequestEdit(pic, EditAction::UpdateComposition);
                return S_OK;
            }
            if (!_romajiBuf.empty()) {
                _romajiBuf.pop_back();
            } else if (!_readingKana.empty()) {
                _readingKana.pop_back();
            }
            if (_readingKana.empty() && _romajiBuf.empty()) {
                RequestEdit(pic, EditAction::CancelComposition);
            } else {
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (wParam == VK_SPACE || (_isConverting && (wParam == VK_DOWN || wParam == VK_TAB))) {
            *pfEaten = TRUE;
            if (!_isConverting) {
                StartConversion(pic);
            } else if (!_candidates.empty()) {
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

        if (_isConverting && wParam == VK_UP) {
            *pfEaten = TRUE;
            if (!_candidates.empty()) {
                _selectedCand = (_selectedCand - 1 + (int)_candidates.size()) % (int)_candidates.size();
                RequestEdit(pic, EditAction::UpdateComposition);
            }
            return S_OK;
        }

        if (_isConverting && wParam >= '1' && wParam <= '9') {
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
            _isConverting = false;
            _candWin.Hide();
            RequestEdit(pic, EditAction::UpdateComposition);
            return S_OK;
        }

        if (wParam == VK_F7) {
            *pfEaten = TRUE;
            _romaji.FlushPendingN(_romajiBuf, _readingKana);
            std::wstring kata = RomajiConverter::HiraganaToKatakana(_readingKana);
            _candidates.clear();
            _candidates.push_back({ kata, L"カタカナ", false });
            _selectedCand = 0;
            _isConverting = true;
            _candWin.Hide();
            RequestEdit(pic, EditAction::UpdateComposition);
            return S_OK;
        }
    }

    // 5. Printable romaji character
    wchar_t ch = 0;
    if (IsPrintableRomajiKey(wParam, ch)) {
        *pfEaten = TRUE;
        if (_isConverting) {
            // Auto-commit current candidate before starting new input
            RequestEdit(pic, EditAction::CommitComposition);
        }
        _romaji.Feed(ch, _romajiBuf, _readingKana);
        RequestEdit(pic, EditAction::UpdateComposition);
        return S_OK;
    }

    return S_OK;
}

STDMETHODIMP AddyTextService::OnTestKeyUp(ITfContext* /*pic*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

STDMETHODIMP AddyTextService::OnKeyUp(ITfContext* /*pic*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

STDMETHODIMP AddyTextService::OnPreservedKey(ITfContext* /*pic*/, REFGUID /*rguid*/, BOOL* pfEaten) {
    if (pfEaten) *pfEaten = FALSE;
    return S_OK;
}

void AddyTextService::StartConversion(ITfContext* pic) {
    _romaji.FlushPendingN(_romajiBuf, _readingKana);
    if (_readingKana.empty()) return;

    const auto& cfg = _settingsMgr.Get();
    _candidates = _dict.Convert(_readingKana, cfg.useMsImeFallback, cfg.maxCandidates);
    _selectedCand = 0;
    _isConverting = !_candidates.empty();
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

            // Move caret to end of composition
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

    if (_isConverting && !_candidates.empty()) {
        UpdateCandidateWindow(pic, ec);
    } else {
        _candWin.Hide();
    }

    return S_OK;
}

HRESULT AddyTextService::DoCommitComposition(TfEditCookie ec, ITfContext* pic) {
    std::wstring committedText = CurrentCompositionText();
    std::wstring committedReading = _readingKana;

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

HRESULT AddyTextService::DoCancelComposition(TfEditCookie ec, ITfContext* /*pic*/) {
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
    _candWin.Show(_candidates, _selectedCand, pt, cfg.quickAddShortcut.display);
}
