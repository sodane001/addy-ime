#pragma once
#include <windows.h>
#include <msctf.h>
#include <ctfutb.h>
#include <oleauto.h>
#include <olectl.h>
#include <functional>
#include "Guids.h"
#include "Settings.h"

extern HINSTANCE g_hInst;

// Standard TSF Language Bar Item Button constants & COM interface
// (MinGW's ctfutb.h provides ITfLangBarItem / ITfLangBarItemMgr / ITfLangBarItemSink, but omits ITfLangBarItemButton)
#ifndef TF_LBI_STYLE_BTN_BUTTON
#define TF_LBI_STYLE_BTN_BUTTON 0x00010000
#endif
#ifndef TF_LBI_STYLE_SHOWNINTRAY
#define TF_LBI_STYLE_SHOWNINTRAY 0x00000008
#endif
#ifndef TF_LBI_ICON
#define TF_LBI_ICON 0x00000001
#endif
#ifndef TF_LBI_TEXT
#define TF_LBI_TEXT 0x00000002
#endif
#ifndef TF_LBI_TOOLTIP
#define TF_LBI_TOOLTIP 0x00000004
#endif
#ifndef TF_LBI_STATUS
#define TF_LBI_STATUS 0x00000010
#endif

enum AddyTfLBIClick {
    ADDY_TF_LBI_CLK_RIGHT = 1,
    ADDY_TF_LBI_CLK_LEFT = 2
};

// IID_ITfLangBarItemButton {28C7F1D0-DE25-11D2-AFDD-00105A2799B5}
static const GUID ADDY_IID_ITfLangBarItemButton =
{ 0x28c7f1d0, 0xde25, 0x11d2, { 0xaf, 0xdd, 0x00, 0x10, 0x5a, 0x27, 0x99, 0xb5 } };

struct IAddyTfLangBarItemButton : public ITfLangBarItem {
    virtual HRESULT STDMETHODCALLTYPE OnClick(AddyTfLBIClick click, POINT pt, const RECT* prcArea) = 0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(IUnknown* pMenu) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT wID) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON* phIcon) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR* pbstrText) = 0;
};

// Windows 10/11 Taskbar IME Tray Icon & Input Mode Button (GUID_LBI_INPUTMODE)
class AddyLangBarButton : public IAddyTfLangBarItemButton, public ITfSource {
public:
    AddyLangBarButton(std::function<void()> onToggleMode, std::function<void()> onOpenSettings)
        : _cRef(1), _onToggleMode(std::move(onToggleMode)), _onOpenSettings(std::move(onOpenSettings)) {}

    ~AddyLangBarButton() {
        if (_pSink) {
            _pSink->Release();
            _pSink = nullptr;
        }
    }

    void SetJapaneseMode(bool isJapanese) {
        if (_isJapanese == isJapanese) return;
        _isJapanese = isJapanese;
        NotifyUpdate(TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_TOOLTIP | TF_LBI_STATUS);
    }

    void NotifyUpdate(DWORD dwFlags) {
        if (_pSink) {
            _pSink->OnUpdate(dwFlags);
        }
    }

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfLangBarItem) || IsEqualIID(riid, ADDY_IID_ITfLangBarItemButton)) {
            *ppvObj = static_cast<IAddyTfLangBarItemButton*>(this);
        } else if (IsEqualIID(riid, IID_ITfSource)) {
            *ppvObj = static_cast<ITfSource*>(this);
        }
        if (*ppvObj) {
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

    // ITfLangBarItem
    STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* pInfo) override {
        if (!pInfo) return E_INVALIDARG;
        pInfo->clsidService = CLSID_AddyIME;
        pInfo->guidItem = ADDY_GUID_LBI_INPUTMODE;
        pInfo->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
        pInfo->ulSort = 0;
        wcscpy_s(pInfo->szDescription, ARRAYSIZE(pInfo->szDescription), L"Addy IME");
        return S_OK;
    }

    STDMETHODIMP GetStatus(DWORD* pdwStatus) override {
        if (!pdwStatus) return E_INVALIDARG;
        *pdwStatus = 0;
        return S_OK;
    }

    STDMETHODIMP Show(BOOL) override {
        return E_NOTIMPL;
    }

    STDMETHODIMP GetTooltipString(BSTR* pbstrTool) override {
        if (!pbstrTool) return E_INVALIDARG;
        const wchar_t* tip = _isJapanese
            ? L"Addy IME (日本語入力) - クリックで切替 / 右クリックで設定"
            : L"Addy IME (直接入力) - クリックで切替 / 右クリックで設定";
        *pbstrTool = SysAllocString(tip);
        return (*pbstrTool != nullptr) ? S_OK : E_OUTOFMEMORY;
    }

    // ITfLangBarItemButton
    STDMETHODIMP OnClick(AddyTfLBIClick click, POINT, const RECT*) override {
        if (click == ADDY_TF_LBI_CLK_LEFT) {
            if (_onToggleMode) _onToggleMode();
        } else if (click == ADDY_TF_LBI_CLK_RIGHT) {
            if (_onOpenSettings) _onOpenSettings();
        }
        return S_OK;
    }

    STDMETHODIMP InitMenu(IUnknown*) override { return E_NOTIMPL; }
    STDMETHODIMP OnMenuSelect(UINT) override { return E_NOTIMPL; }

    STDMETHODIMP GetIcon(HICON* phIcon) override {
        if (!phIcon) return E_INVALIDARG;
        int cx = GetSystemMetrics(SM_CXSMICON);
        int cy = GetSystemMetrics(SM_CYSMICON);
        if (cx <= 0) cx = 16;
        if (cy <= 0) cy = 16;
        // Return a dedicated HICON copy (TSF destroys the returned icon handle)
        *phIcon = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_ADDY_ICON), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
        return (*phIcon != nullptr) ? S_OK : E_FAIL;
    }

    STDMETHODIMP GetText(BSTR* pbstrText) override {
        if (!pbstrText) return E_INVALIDARG;
        *pbstrText = SysAllocString(_isJapanese ? L"あ" : L"A");
        return (*pbstrText != nullptr) ? S_OK : E_OUTOFMEMORY;
    }

    // ITfSource
    STDMETHODIMP AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) override {
        if (!punk || !pdwCookie) return E_INVALIDARG;
        if (!IsEqualIID(riid, IID_ITfLangBarItemSink)) return CONNECT_E_CANNOTCONNECT;
        if (_pSink) return CONNECT_E_ADVISELIMIT;

        if (FAILED(punk->QueryInterface(IID_ITfLangBarItemSink, (void**)&_pSink)) || !_pSink) {
            return E_NOINTERFACE;
        }
        *pdwCookie = kSinkCookie;
        return S_OK;
    }

    STDMETHODIMP UnadviseSink(DWORD dwCookie) override {
        if (dwCookie != kSinkCookie || !_pSink) return CONNECT_E_NOCONNECTION;
        _pSink->Release();
        _pSink = nullptr;
        return S_OK;
    }

private:
    static constexpr DWORD kSinkCookie = 0xADD10001;
    LONG _cRef;
    bool _isJapanese = true;
    ITfLangBarItemSink* _pSink = nullptr;
    std::function<void()> _onToggleMode;
    std::function<void()> _onOpenSettings;
};
