#include <windows.h>
#include <initguid.h>
#include <msctf.h>
#include <olectl.h>
#include <strsafe.h>
#include "Guids.h"
#include "TextService.h"

HINSTANCE g_hInst = nullptr;
LONG g_cDllRef = 0;

class AddyClassFactory : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppvObj = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&g_cDllRef); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&g_cDllRef); }

    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (pUnkOuter) return CLASS_E_NOAGGREGATION;

        auto* pService = new AddyTextService();
        HRESULT hr = pService->QueryInterface(riid, ppvObj);
        pService->Release();
        return hr;
    }

    STDMETHODIMP LockServer(BOOL fLock) override {
        if (fLock) InterlockedIncrement(&g_cDllRef);
        else InterlockedDecrement(&g_cDllRef);
        return S_OK;
    }
};

static AddyClassFactory g_classFactory;

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID) {
    if (dwReason == DLL_PROCESS_ATTACH) {
        g_hInst = hInstance;
        DisableThreadLibraryCalls(hInstance);
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppvObj) {
    if (!IsEqualCLSID(rclsid, CLSID_AddyIME)) return CLASS_E_CLASSNOTAVAILABLE;
    return g_classFactory.QueryInterface(riid, ppvObj);
}

STDAPI DllCanUnloadNow() {
    return (g_cDllRef == 0) ? S_OK : S_FALSE;
}

static bool RegisterComServer() {
    wchar_t clsidStr[64] = {};
    StringFromGUID2(CLSID_AddyIME, clsidStr, 64);

    wchar_t subKey[128] = {};
    wsprintfW(subKey, L"CLSID\\%s", clsidStr);

    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CLASSES_ROOT, subKey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    const wchar_t* desc = L"Addy IME";
    RegSetValueExW(hKey, nullptr, 0, REG_SZ, (const BYTE*)desc, (DWORD)((wcslen(desc) + 1) * sizeof(wchar_t)));

    HKEY hInproc = nullptr;
    if (RegCreateKeyExW(hKey, L"InprocServer32", 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hInproc, nullptr) == ERROR_SUCCESS) {
        wchar_t modPath[MAX_PATH] = {};
        GetModuleFileNameW(g_hInst, modPath, MAX_PATH);
        RegSetValueExW(hInproc, nullptr, 0, REG_SZ, (const BYTE*)modPath, (DWORD)((wcslen(modPath) + 1) * sizeof(wchar_t)));
        const wchar_t* model = L"Apartment";
        RegSetValueExW(hInproc, L"ThreadingModel", 0, REG_SZ, (const BYTE*)model, (DWORD)((wcslen(model) + 1) * sizeof(wchar_t)));
        RegCloseKey(hInproc);
    }
    RegCloseKey(hKey);
    return true;
}

static void UnregisterComServer() {
    wchar_t clsidStr[64] = {};
    StringFromGUID2(CLSID_AddyIME, clsidStr, 64);
    wchar_t subKey[128] = {};
    wsprintfW(subKey, L"CLSID\\%s\\InprocServer32", clsidStr);
    RegDeleteKeyW(HKEY_CLASSES_ROOT, subKey);
    wsprintfW(subKey, L"CLSID\\%s", clsidStr);
    RegDeleteKeyW(HKEY_CLASSES_ROOT, subKey);
}

static const GUID* kCategories[] = {
    &GUID_TFCAT_TIP_KEYBOARD,
    &ADDY_GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    &ADDY_GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
    &ADDY_GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    &ADDY_GUID_TFCAT_TIPCAP_SECUREMODE,
    &ADDY_GUID_TFCAT_TIPCAP_COMLESS
};

static const wchar_t* kAddyLayoutTip =
    L"0411:{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0100}{8F3A4C21-7D5E-4B9A-9E12-4C8B1D6A0101}";

static void CallInstallLayoutOrTip(DWORD dwFlags) {
    HMODULE hInput = LoadLibraryW(L"input.dll");
    if (!hInput) return;
    typedef BOOL (WINAPI *PFN_InstallLayoutOrTip)(LPCWSTR psz, DWORD dwFlags);
    auto pfn = (PFN_InstallLayoutOrTip)GetProcAddress(hInput, "InstallLayoutOrTip");
    if (pfn) {
        pfn(kAddyLayoutTip, dwFlags);
    }
    FreeLibrary(hInput);
}

STDAPI DllRegisterServer() {
    if (!RegisterComServer()) return E_FAIL;

    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ITfInputProcessorProfileMgr* pProfileMgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfInputProcessorProfileMgr, (void**)&pProfileMgr);

    wchar_t modPath[MAX_PATH] = {};
    GetModuleFileNameW(g_hInst, modPath, MAX_PATH);
    const wchar_t* desc = L"Addy IME";

    if (SUCCEEDED(hr) && pProfileMgr) {
        pProfileMgr->RegisterProfile(
            CLSID_AddyIME, 0x0411, GUID_AddyIME_Profile,
            desc, (ULONG)wcslen(desc),
            modPath, (ULONG)wcslen(modPath),
            (ULONG)(-IDI_ADDY_ICON), nullptr, 0, TRUE, 0);
        pProfileMgr->Release();
    } else {
        ITfInputProcessorProfiles* pProfiles = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
            IID_ITfInputProcessorProfiles, (void**)&pProfiles)) && pProfiles) {
            pProfiles->Register(CLSID_AddyIME);
            pProfiles->AddLanguageProfile(
                CLSID_AddyIME, 0x0411, GUID_AddyIME_Profile,
                desc, (ULONG)wcslen(desc),
                modPath, (ULONG)wcslen(modPath),
                (ULONG)(-IDI_ADDY_ICON));
            pProfiles->Release();
        }
    }

    ITfCategoryMgr* pCatMgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfCategoryMgr, (void**)&pCatMgr)) && pCatMgr) {
        for (const GUID* cat : kCategories) {
            pCatMgr->RegisterCategory(CLSID_AddyIME, *cat, CLSID_AddyIME);
        }
        pCatMgr->Release();
    }

    if (SUCCEEDED(hrInit)) CoUninitialize();
    CallInstallLayoutOrTip(0); // Register in user's keyboard layout list (Win+Space)
    return S_OK;
}

STDAPI DllUnregisterServer() {
    CallInstallLayoutOrTip(0x00000001); // ILOT_UNINSTALL
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ITfCategoryMgr* pCatMgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfCategoryMgr, (void**)&pCatMgr)) && pCatMgr) {
        for (const GUID* cat : kCategories) {
            pCatMgr->UnregisterCategory(CLSID_AddyIME, *cat, CLSID_AddyIME);
        }
        pCatMgr->Release();
    }

    ITfInputProcessorProfileMgr* pProfileMgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfInputProcessorProfileMgr, (void**)&pProfileMgr)) && pProfileMgr) {
        pProfileMgr->UnregisterProfile(CLSID_AddyIME, 0x0411, GUID_AddyIME_Profile, 0);
        pProfileMgr->Release();
    }

    ITfInputProcessorProfiles* pProfiles = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
        IID_ITfInputProcessorProfiles, (void**)&pProfiles)) && pProfiles) {
        pProfiles->Unregister(CLSID_AddyIME);
        pProfiles->Release();
    }

    if (SUCCEEDED(hrInit)) CoUninitialize();
    UnregisterComServer();
    return S_OK;
}
