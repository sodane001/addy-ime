// Exercise both versions of TextService.cpp with no Windows registration.
// Build via live138.py only. The caller supplies an isolated profile and pipe.
#include <windows.h>
#include <msctf.h>
#include <initguid.h>
#include "TextService.cpp"
#include "TestContext138.h"
#include <cstdio>
#include <fstream>
#include <sstream>

HINSTANCE g_hInst=nullptr;
LONG g_cDllRef=0;

static void clearSentence(AddyTextService& service, Context& context) {
    service.ResetState();
    service.SetLastContext(&context);
    service._said.clear();
    service._lastCommittedSurface.clear();
    service._lastCommittedReading.clear();
    service._lastCommittedKey.clear();
    service._lastCommitTick=0;
    service._pLastCommitContext=nullptr;
}

// Keep the user's earlier conversions (including errors). The host never
// supplies gold text or future content. A complete segment ending in ん
// uses nn, so its reading is known before either kind of conversion.
static int sequence(AddyTextService& s, Context& context, const std::string& line,
                    std::ostream& out, size_t row) {
    std::istringstream cells(line);
    std::string key, kana;
    std::vector<std::pair<std::wstring,std::wstring>> parts;
    while (std::getline(cells,key,'\t')) {
        if (key.empty() || !std::getline(cells,kana,'\t') || kana.empty()) return 20;
        parts.emplace_back(SettingsManager::Utf8ToWide(key), SettingsManager::Utf8ToWide(kana));
    }
    if (parts.size()!=3) return 21;
    out << row;
    for (bool space: {false, true}) {
        clearSentence(s,context);
        std::wstring previous;
        for (const auto& [raw,reading]:parts) {
            if (!previous.empty()) {
                Range caret(previous);
                s.CheckSaid(0,&context,&caret);
                if (caret.refs!=1 || caret.begin!=caret.end) return 22;
            }
            s._rawAscii=raw;
            for (const auto c:raw) s._romaji.Feed(c,s._romajiBuf,s._readingKana,L"jp",false);
            if (s._readingKana!=reading || !s._romajiBuf.empty()) return 23;
            if (space) s.StartClauseConversion(&context);
            else s.RunAutoConvertNow();
            const auto shown=s.CurrentCompositionText();
            if (shown.empty() || FAILED(s.DoCommitComposition(0,&context)) ||
                s._lastCommittedSurface!=shown || s._lastCommittedReading!=reading ||
                !s._readingKana.empty() || !s._rawAscii.empty()) return 24;
            previous+=shown;
            out << '\t' << SettingsManager::WideToUtf8(shown);
        }
    }
    out << '\n';
    return 0;
}

static int run(const wchar_t* input, const wchar_t* output, Context& context, bool multi) {
    std::ifstream in(input, std::ios::binary);
    std::ofstream out(output, std::ios::binary);
    if (!in || !out) return 10;
    AddyTextService service;
    const auto& cfg = service._settingsMgr.Get();
    if (cfg.useMsImeFallback || !cfg.autoConvert || cfg.enableLearning) return 11;
    service._dict.EnsureLoaded(g_hInst);
    std::string line;
    size_t rows=0, pending=0;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (multi) {
            if (const auto status=sequence(service,context,line,out,++rows)) {
                std::fprintf(stderr,"commit failed at row %zu, code %d\n",rows,status);
                return status;
            }
            continue;
        }
        const auto tab = line.find('\t');
        if (tab==std::string::npos || tab==0) return 12;
        const auto raw = SettingsManager::Utf8ToWide(line.substr(0,tab));
        const auto reading = SettingsManager::Utf8ToWide(line.substr(tab+1));
        clearSentence(service,context);
        service._rawAscii=raw;
        for (const auto c:raw) service._romaji.Feed(c,service._romajiBuf,service._readingKana,L"jp",false);
        const auto buf=service._romajiBuf, kana=service._readingKana;
        if (buf==L"n") ++pending;
        service.RunAutoConvertNow();
        const auto live=service.CurrentCompositionText();
        if (buf!=service._romajiBuf || kana!=service._readingKana || service._rawAscii!=raw) return 13;
        service.StartClauseConversion(&context);
        const auto space=service.CurrentCompositionText();
        if (service._readingKana!=reading || live.empty() || space.empty()) {
            std::fprintf(stderr, "reading or empty-result mismatch at %zu\n",rows+1);
            return 14;
        }
        out << SettingsManager::WideToUtf8(raw) << '\t'
            << SettingsManager::WideToUtf8(live) << '\t'
            << SettingsManager::WideToUtf8(space) << '\t' << (buf==L"n") << '\n';
        ++rows;
    }
    out.flush();
    if (!out || !in.eof() || !rows || !service._dict.fallbackUsed) return 15;
    std::printf("rows=%zu pending=%zu\n",rows,pending);
    return 0;
}

int wmain(int argc,wchar_t** argv) {
    const auto* data=_wgetenv(L"ADDY_DATA");
    const bool multi=argc==4 && std::wcscmp(argv[3],L"--commits")==0;
    if ((argc!=3 && !multi) || !data || !std::wcsstr(AddyIpc::PIPE_NAME,L"AddyIME_Test_") ||
        SettingsManager::GetDataDir()!=std::wstring(data)+L"\\AddyIME") return 1;
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    g_hInst=GetModuleHandleW(nullptr);
    Context context;
    const int status=run(argv[1],argv[2],context,multi);
    CoUninitialize();
    return status ? status : (context.refs!=1 || Range::live || g_cDllRef) ? 3 : 0;
}
