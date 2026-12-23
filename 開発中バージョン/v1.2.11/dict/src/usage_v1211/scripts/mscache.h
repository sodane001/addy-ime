// mscache.h : for the simulators only (g++ -include mscache.h). Remembers the answers of MS-IME (IFELanguage) in files, so that
// runs with MS-IME on can be repeated quickly and side by side. Folder: environment variable ADDY_MSCACHE (not set = no change).
#pragma once
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace AddyMsCache {
#pragma pack(push, 1)
struct Wdd { WORD disp, read, cchDisp, cchRead; DWORD res; WORD pos; WORD flags; VOID* reserved; };
struct Mor {
    DWORD dwSize; WCHAR* pwchOutput; WORD cchOutput; WCHAR* pwchRead; WORD cchRead; WORD* pchInputPos; WORD* pchOutputIdxWDD;
    WORD* pchReadIdxWDD; WORD* paMonoRubyPos; Wdd* pWDD; INT cWDD; VOID* pPrivate; WCHAR BLKBuff[1];
};
#pragma pack(pop)
struct Lang : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Open() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetJMorphResult(DWORD, DWORD, INT, const WCHAR*, DWORD*, Mor**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversionModeCaps(DWORD*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPhonetic(BSTR, LONG, LONG, BSTR*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversion(BSTR, LONG, LONG, BSTR*) = 0;
};
struct Entry { HRESULT hr = E_FAIL; bool some = false; std::wstring out; std::vector<Wdd> wdd; };

class Proxy : public Lang {
    std::unordered_map<std::wstring, Entry> _map;
    std::wstring _dir;
    CLSID _clsid; IID _iid;
    Lang* _real = nullptr;
    bool _tried = false;
    FILE* _add = nullptr;
    template <class T> static bool Get(const char*& p, const char* e, T& v) { if ((size_t)(e - p) < sizeof(T)) return false; memcpy(&v, p, sizeof(T)); p += sizeof(T); return true; }
    static bool GetText(const char*& p, const char* e, std::wstring& s) {
        DWORD k; if (!Get(p, e, k) || (size_t)(e - p) < (size_t)k * 2) return false;
        s.assign((const wchar_t*)p, k); p += (size_t)k * 2; return true;
    }
    void Load() {
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((_dir + L"\\*.msc").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            FILE* f = _wfopen((_dir + L"\\" + fd.cFileName).c_str(), L"rb"); if (!f) continue;
            std::vector<char> b; fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET); b.resize((size_t)n);
            const size_t got = fread(b.data(), 1, b.size(), f); fclose(f);
            const char* p = b.data(); const char* e = p + got;
            while (p < e) {
                std::wstring key; Entry x; BYTE some; DWORD k;
                if (!GetText(p, e, key) || !Get(p, e, x.hr) || !Get(p, e, some) || !GetText(p, e, x.out) || !Get(p, e, k) || (size_t)(e - p) < k * sizeof(Wdd)) break;
                x.some = some != 0; x.wdd.resize(k); if (k) memcpy(x.wdd.data(), p, k * sizeof(Wdd)); p += k * sizeof(Wdd);
                _map.emplace(std::move(key), std::move(x));
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    void Save(const std::wstring& key, const Entry& x) {
        if (!_add) {
            wchar_t name[64]; swprintf(name, 64, L"\\%lu_%llu.tmp", GetCurrentProcessId(), (unsigned long long)GetTickCount64());
            _name = _dir + name; _add = _wfopen(_name.c_str(), L"wb"); if (!_add) return;
        }
        auto put = [&](const void* q, size_t n) { fwrite(q, 1, n, _add); };
        DWORD k = (DWORD)key.size(); put(&k, 4); put(key.data(), k * 2); put(&x.hr, sizeof(x.hr)); BYTE s = x.some ? 1 : 0; put(&s, 1);
        k = (DWORD)x.out.size(); put(&k, 4); put(x.out.data(), k * 2); k = (DWORD)x.wdd.size(); put(&k, 4); if (k) put(x.wdd.data(), k * sizeof(Wdd));
    }
    std::wstring _name;
    Lang* Real() {
        if (!_tried) {
            _tried = true; void* p = nullptr;
            if (SUCCEEDED(::CoCreateInstance(_clsid, nullptr, CLSCTX_INPROC_SERVER, _iid, &p)) && p) { _real = (Lang*)p; if (FAILED(_real->Open())) { _real->Release(); _real = nullptr; } }
        }
        return _real;
    }
public:
    size_t asked = 0, missed = 0;
    Proxy(const std::wstring& dir, REFCLSID c, REFIID i) : _dir(dir), _clsid(c), _iid(i) { Load(); }
    void Done() {
        if (_add) { fclose(_add); _add = nullptr; std::wstring to = _name.substr(0, _name.size() - 4) + L".msc"; MoveFileW(_name.c_str(), to.c_str()); }
        if (getenv("ADDY_MSCACHE_STAT")) fprintf(stderr, "MS-IME: %zu asked, %zu new\n", asked, missed);
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** p) override { *p = this; return S_OK; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE Open() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE Close() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetConversionModeCaps(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPhonetic(BSTR, LONG, LONG, BSTR*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetJMorphResult(DWORD req, DWORD mode, INT n, const WCHAR* text, DWORD*, Mor** res) override {
        *res = nullptr; ++asked;
        wchar_t head[40]; swprintf(head, 40, L"%lx|%lx|", (unsigned long)req, (unsigned long)mode);
        const std::wstring key = head + std::wstring(text, (size_t)n);
        auto it = _map.find(key);
        if (it == _map.end()) {
            ++missed; Entry x; Lang* r = Real(); if (!r) return E_FAIL;
            Mor* m = nullptr; x.hr = r->GetJMorphResult(req, mode, n, text, nullptr, &m);
            if (SUCCEEDED(x.hr) && m) {
                x.some = true; if (m->pwchOutput && m->cchOutput) x.out.assign(m->pwchOutput, m->cchOutput);
                if (m->pWDD && m->cWDD > 0) { x.wdd.assign(m->pWDD, m->pWDD + m->cWDD); for (auto& w : x.wdd) w.reserved = nullptr; }
                CoTaskMemFree(m);
            }
            Save(key, x); it = _map.emplace(key, std::move(x)).first;
        }
        const Entry& x = it->second;
        if (FAILED(x.hr) || !x.some) return x.hr;
        const size_t a = sizeof(Mor), b = a + (x.out.size() + 1) * 2, c = b + x.wdd.size() * sizeof(Wdd);
        char* p = (char*)CoTaskMemAlloc(c + 16); if (!p) return E_OUTOFMEMORY;
        memset(p, 0, c + 16); Mor* m = (Mor*)p; m->dwSize = (DWORD)c;
        if (!x.out.empty()) { memcpy(p + a, x.out.data(), x.out.size() * 2); m->pwchOutput = (WCHAR*)(p + a); m->cchOutput = (WORD)x.out.size(); }
        if (!x.wdd.empty()) { memcpy(p + b, x.wdd.data(), x.wdd.size() * sizeof(Wdd)); m->pWDD = (Wdd*)(p + b); m->cWDD = (INT)x.wdd.size(); }
        *res = m; return x.hr;
    }
    HRESULT STDMETHODCALLTYPE GetConversion(BSTR in, LONG start, LONG len, BSTR* out) override {
        *out = nullptr; ++asked;
        const std::wstring key = L"C|" + std::to_wstring(start) + L"|" + std::to_wstring(len) + L"|" + std::wstring(in, SysStringLen(in));
        auto it = _map.find(key);
        if (it == _map.end()) {
            ++missed; Entry x; Lang* r = Real(); if (!r) return E_FAIL;
            BSTR o = nullptr; x.hr = r->GetConversion(in, start, len, &o);
            if (SUCCEEDED(x.hr) && o) { x.some = true; x.out.assign(o, SysStringLen(o)); SysFreeString(o); }
            Save(key, x); it = _map.emplace(key, std::move(x)).first;
        }
        const Entry& x = it->second;
        if (SUCCEEDED(x.hr) && x.some) *out = SysAllocStringLen(x.out.data(), (UINT)x.out.size());
        return x.hr;
    }
};
inline Proxy*& One() { static Proxy* p = nullptr; return p; }
inline void Finish() { if (One()) One()->Done(); }
inline HRESULT Create(REFCLSID c, LPUNKNOWN outer, DWORD ctx, REFIID iid, void** pp) {
    static const IID kLang = { 0x019f7152, 0xe6db, 0x11d0, { 0x83, 0xc3, 0x00, 0xc0, 0x4f, 0xdd, 0xb8, 0x2e } };
    const wchar_t* dir = _wgetenv(L"ADDY_MSCACHE");
    if (!dir || !*dir || !IsEqualIID(iid, kLang)) return ::CoCreateInstance(c, outer, ctx, iid, pp);
    if (!One()) { One() = new Proxy(dir, c, iid); atexit(Finish); }
    *pp = One(); return S_OK;
}
}
#define CoCreateInstance AddyMsCache::Create
