// Smoke test for each DLL in build/bin. Never register or activate a text
// service. The constructor and QueryInterface don't access the user's profile.
#include <windows.h>
#include <initguid.h>
#include <msctf.h>
#include <olectl.h>
#include "Guids.h"
#include <cstdio>

#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)
using GetFactory = HRESULT (STDAPICALLTYPE *)(REFCLSID, REFIID, void**);
using CanUnload = HRESULT (STDAPICALLTYPE *)();

static int test(const wchar_t* path) {
    constexpr int loads=16, perLoad=32;
    const IID* interfaces[] = {&IID_ITfTextInputProcessor, &ADDY_IID_ITfTextInputProcessorEx,
                               &IID_ITfThreadMgrEventSink, &IID_ITfKeyEventSink, &IID_ITfCompositionSink};
    for (int i=0; i<loads; ++i) {
        HMODULE dll=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        REQUIRE(dll);
        auto factory=reinterpret_cast<GetFactory>(GetProcAddress(dll,"DllGetClassObject"));
        auto freeNow=reinterpret_cast<CanUnload>(GetProcAddress(dll,"DllCanUnloadNow"));
        REQUIRE(factory && freeNow && freeNow()==S_OK);
        for (int j=0; j<perLoad; ++j) {
            IClassFactory* cls=nullptr;
            REQUIRE(factory(CLSID_AddyIME,IID_IClassFactory,reinterpret_cast<void**>(&cls))==S_OK && cls);
            REQUIRE(freeNow()==S_FALSE);
            REQUIRE(cls->LockServer(TRUE)==S_OK);
            IUnknown* service=nullptr;
            REQUIRE(cls->CreateInstance(nullptr,IID_IUnknown,reinterpret_cast<void**>(&service))==S_OK && service);
            REQUIRE(cls->LockServer(FALSE)==S_OK);
            cls->Release();
            REQUIRE(freeNow()==S_FALSE);
            for (const auto* iid:interfaces) {
                IUnknown *face=nullptr,*identity=nullptr;
                REQUIRE(service->QueryInterface(*iid,reinterpret_cast<void**>(&face))==S_OK && face);
                REQUIRE(face->QueryInterface(IID_IUnknown,reinterpret_cast<void**>(&identity))==S_OK);
                REQUIRE(identity==service);
                identity->Release();
                face->Release();
            }
            REQUIRE(service->Release()==0);
            REQUIRE(freeNow()==S_OK);
        }
        REQUIRE(FreeLibrary(dll));
    }
    std::printf("PASS %u-bit DLL, loads=%d instances=%d interface identities=%d, unload checks passed\n",
                static_cast<unsigned>(sizeof(void*)*8),loads,loads*perLoad,
                loads*perLoad*static_cast<int>(sizeof(interfaces)/sizeof(*interfaces)));
    return 0;
}

int wmain(int argc,wchar_t** argv) {
    if (argc!=2 || FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    int status=test(argv[1]);
    CoUninitialize();
    return status;
}
