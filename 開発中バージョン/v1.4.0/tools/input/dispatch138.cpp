// Drive the TSF key handlers with local state and a mock context. There is no
// activation, real keyboard state, application window, or generated OS input.
#include "TestKeys138.h"

static int check(AddyTextService& s, Context& c, const std::wstring& raw,
                 const std::wstring& kana, size_t row, std::ostream& out) {
    size_t paused=0;
    bool advanced=false;
    std::wstring previewText;
    out << row;
    // 0: immediate Space. 1: pause then Enter. On a fixed sample also
    // drive Space after a displayed conversion. For a multi-clause result
    // Space cycles the focused clause. That is not a top-1 conversion.
    for(int mode=0;mode<((row-1)%32==0 ? 3:2);++mode) {
        s.ResetState();
        s.SetLastContext(&c);
        s._said.clear();
        s._lastCommittedSurface.clear();
        s._lastCommittedReading.clear();
        s._lastCommittedKey.clear();
        s._lastCommitTick=0;
        s._pLastCommitContext=nullptr;
        for(size_t j=0;j<raw.size();++j) {
            if (!letter(s,c,raw[j])) return 20;
            if (mode==1 && (row-1)%16==0 && j+1<raw.size() && s._romajiBuf==L"n") {
                if (!preview(s)) return 21;
                ++paused;
            }
        }
        if (s._rawAscii!=raw || !s._lastCommittedSurface.empty()) return 22;
        if (mode>0 && !preview(s)) return 23;
        if (mode!=1) {
            const bool autoClause=s._isAutoClauseMode;
            const auto count=autoClause ? s._clauses.at(0).candidates.size() : 0;
            if (!press(s,c,VK_SPACE) || !s._isClauseMode || s._clauses.empty()) return 24;
            if (s._clauses[0].selected!=(count>1 ? 1 : 0)) return 25;
            advanced=count>1;
        }
        const auto shown=s.CurrentCompositionText();
        if (mode==1) previewText=shown;
        // An inactive preview can display a literal 'n' (e.g. "pan" in
        // v1.3.7). Enter flushes it to ん. Preserve both observations.
        const bool flush=mode==1 && !s.HasActiveCandidates() && s._romajiBuf==L"n" &&
                         s._streamingDisplay.empty() && shown==s._readingKana+L"n";
        const auto expected=flush ? s._readingKana+L"ん" : shown;
        if (shown.empty() || !press(s,c,VK_RETURN) || s.IsComposing()) return 26;
        if (s._lastCommittedSurface!=expected || s._lastCommittedKey!=raw) return 27;
        out << '\t' << SettingsManager::WideToUtf8(s._lastCommittedSurface)
            << '\t' << (s._lastCommittedReading==kana);
    }
    out << '\t' << SettingsManager::WideToUtf8(previewText)
        << '\t' << paused << '\t' << advanced << '\n';
    return 0;
}

static int run(const wchar_t* input, const wchar_t* output, Context& context, bool server) {
    std::ifstream in(input,std::ios::binary);
    std::ofstream out(output,std::ios::binary);
    AddyTextService service;
    const auto& cfg=service._settingsMgr.Get();
    if (!in || !out || cfg.useMsImeFallback!=bool(ADDY_DISPATCH_MS) ||
        !cfg.autoConvert || cfg.enableLearning) return 10;
    service._dict.EnsureLoaded(g_hInst);
    if (server) {
        std::wstring version;
        const ULONGLONG deadline=GetTickCount64()+45000;
        while (!service._dict.Ping(version)) {
            if (GetTickCount64()>deadline) return 13;
            Sleep(10);
        }
        if (version.empty()) return 14;
    }
    std::string line;
    size_t rows=0;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        const auto pos=line.find('\t');
        if (pos==std::string::npos || pos==0) return 11;
        const auto raw=SettingsManager::Utf8ToWide(line.substr(0,pos));
        const auto kana=SettingsManager::Utf8ToWide(line.substr(pos+1));
        int status=check(service,context,raw,kana,++rows,out);
        if (status) {
            std::fprintf(stderr,"key simulation failed: %d at %zu\n",status,rows);
            return status;
        }
    }
    out.flush();
    if (!out || !in.eof() || !rows) return 12;
    if (server ? service._dict.fallbackUsed!=0 : service._dict.fallbackUsed==0) return 15;
    std::printf("rows=%zu\n",rows);
    return 0;
}

int wmain(int argc,wchar_t** argv) {
    const auto* data=_wgetenv(L"ADDY_DATA");
    const bool server=argc==4 && std::wcscmp(argv[3],L"--server")==0;
    if ((argc!=3 && !server) || !data || !std::wcsstr(AddyIpc::PIPE_NAME,L"AddyIME_Test_") ||
        SettingsManager::GetDataDir()!=std::wstring(data)+L"\\AddyIME") return 1;
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    g_hInst=GetModuleHandleW(nullptr);
    Context c;
    const int status=run(argv[1],argv[2],c,server);
    CoUninitialize();
    return status ? status : (c.refs!=1 || Range::live || g_cDllRef) ? 3 : 0;
}
