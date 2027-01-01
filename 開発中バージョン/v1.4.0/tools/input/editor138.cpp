// Reopen the just-inserted text, then commit its clauses in a writable TSF mock.
// Build through editor138.py to isolate the service and its per-user data.
#include "TestKeys138.h"
#include "TestEditor138.h"

static const std::wstring left=L"前\U0001F4DD「", right=L"」\U0001F338後";

static bool document(const Editor& c, const std::wstring& body, bool composing) {
    const auto& d=c.doc;
    return d.valid && d.text==left+body+right && d.from==d.to &&
        d.to==LONG(left.size()+body.size()) && d.active==size_t(composing) &&
        d.started==d.ended+d.active;
}

static bool ignoresUndo(AddyTextService& s, Editor& c) {
    ctrlHeld=true;
    BOOL eaten=TRUE;
    auto hr=s.OnTestKeyDown(&c,VK_BACK,0,&eaten);
    ctrlHeld=false;
    return SUCCEEDED(hr) && !eaten;
}

static int exercise(AddyTextService& s, Editor& c, Editor& other, size_t row,
                    const std::wstring& raw, const std::wstring& kana, std::ostream& out) {
    if (c.doc.active || s.IsComposing() || Range::live) return 20;
    s.ResetState();
    s.SetLastContext(&c);
    s._said.clear();
    s._lastCommittedSurface.clear();
    s._lastCommittedReading.clear();
    s._lastCommittedKey.clear();
    s._lastCommitTick=0;
    s._pLastCommitContext=nullptr;
    const bool sample=(row-1)%32==0;
    c.refuseComposition=false;
    c.refuseQuery=(row%2==0);
    const auto middle=(row%4<2 ? L"置換対象" : L"");
    c.doc={left+middle+right,LONG(left.size()),LONG(left.size()+std::wcslen(middle))};

    for (const auto key:raw) {
        if (!letter(s,c,key) || !document(c,s.CurrentCompositionText(),true)) return 21;
    }
    if (!preview(s) || !document(c,s.CurrentCompositionText(),true)) return 22;
    if (!press(s,c,VK_RETURN) || s.IsComposing() || s._lastCommittedSurface.empty()) return 23;
    const std::wstring committed=s._lastCommittedSurface;
    if (!document(c,committed,false) || s._lastCommittedKey!=raw) return 24;
    const bool recorded=s._lastCommittedReading==kana;
    if (sample) {
        // Other field, expired time limit, changed contents and moved caret.
        if (!ignoresUndo(s,other)) return 25;
        const auto tick=s._lastCommitTick;
        s._lastCommitTick=GetTickCount64()-11000;
        if (!ignoresUndo(s,c)) return 26;
        s._lastCommitTick=tick;
        auto& d=c.doc;
        const auto saved=d.text;
        const auto end=d.to;
        const auto count=d.writes;
        d.text[end-1]=L'◇';
        if (!press(s,c,VK_BACK,false,true) || d.writes!=count || s.IsComposing()) return 27;
        d.text=saved;
        d.from=d.to=1;
        if (!press(s,c,VK_BACK,false,true) || d.writes!=count || s.IsComposing()) return 28;
        d.from=d.to=end;
    }
    if (!press(s,c,VK_BACK,false,true) || !s._isClauseMode || s._clauses.empty()) return 29;
    const auto reopened=s.CurrentCompositionText();
    if (!document(c,reopened,true) || s._rawAscii!=raw) return 30;
    const bool restored=s._readingKana==kana;
    bool partial=false;
    if (s._clauses.size()>1) {
        const auto first=s._clauses.front().CurrentText();
        const auto count=s._clauses.size();
        if (!press(s,c,VK_DOWN,false,true) || s._lastCommittedSurface!=first ||
            s._clauses.size()!=count-1 || first+s.CurrentCompositionText()!=reopened ||
            !document(c,reopened,true)) return 31;
        partial=true;
    }
    if (!press(s,c,VK_RETURN) || s.IsComposing() || !document(c,reopened,false)) return 32;
    if (sample) {
        // Discard uncommitted input. Then simulate a host without compositions,
        // where committing must insert the text once via ITfInsertAtSelection.
        if (!letter(s,c,L'a') || !press(s,c,VK_BACK,false,true) ||
            s.IsComposing() || !document(c,reopened,false)) return 33;
        c.refuseComposition=true;
        if (!letter(s,c,L'a') || !press(s,c,VK_RETURN) || c.doc.direct!=1 ||
            !document(c,reopened+L"あ",false)) return 34;
    }
    if (!c.doc.queries || Range::live) return 35;
    out << row << '\t' << SettingsManager::WideToUtf8(committed) << '\t'
        << recorded << '\t' << restored << '\t' << partial << '\t'
        << sample << '\t' << c.refuseQuery << '\t' << bool(*middle) << '\t'
        << (committed==reopened) << '\n';
    return 0;
}

static int run(const wchar_t* input, const wchar_t* output, Editor& context, bool server) {
    std::ifstream in(input,std::ios::binary);
    std::ofstream out(output,std::ios::binary);
    Editor other;
    AddyTextService service;
    const auto& cfg=service._settingsMgr.Get();
    if (!in || !out || cfg.useMsImeFallback!=bool(ADDY_DISPATCH_MS) ||
        !cfg.autoConvert || !cfg.enableUndoCommit || cfg.enableLearning) return 10;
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
        int status=exercise(service,context,other,++rows,raw,kana,out);
        if (status) {
            std::fprintf(stderr,"editor simulation failed: %d at %zu\n",status,rows);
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
    Editor c;
    const int status=run(argv[1],argv[2],c,server);
    CoUninitialize();
    return status ? status : (c.refs!=1 || Range::live || g_cDllRef) ? 3 : 0;
}
