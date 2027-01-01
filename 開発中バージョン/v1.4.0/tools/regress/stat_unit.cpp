// Addy IME v1.2.1: unit tests of the statistical engine (StatEngine.h + DictionaryEngine::StatDecode /
// CollectStatExtras). Personal data under %LOCALAPPDATA%\AddyIME is never read: only StatDecode is called.
//
//   stat_unit <dictDir> <report.txt>                              run every check (exit code 1 when a check fails)
//   stat_unit <dictDir> <report.txt> --decode <in.tsv> <out.tsv>  dump the raw StatDecode result of every reading
//        in.tsv : romaji \t reading \t expected ...   (the in_<set>.tsv files of this folder)
//        out.tsv: reading \t expected \t statText \t hit \t clause readings \t clause surfaces \t cost
//   stat_unit <dictDir> <report.txt> --probe <in.tsv> <out.txt>   cost breakdown of the best path and of alternatives
//        in.tsv : reading [\t alternative surface of the whole reading]...
//
// The report is UTF-8 (the console is cp932): one "PASS/FAIL  name   -> detail" line per check + a SUMMARY line.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include <fstream>
#include <iterator>
#include <limits>
#include <chrono>

static std::wstring U2W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
static std::string W2U(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
static bool IsHi(wchar_t c) { return c >= 0xD800 && c <= 0xDBFF; }
static bool IsLo(wchar_t c) { return c >= 0xDC00 && c <= 0xDFFF; }
// Printable form: lone surrogates and control characters are shown as \uXXXX.
static std::wstring Visible(const std::wstring& s) {
    std::wstring o;
    for (size_t i = 0; i < s.size(); ++i) {
        wchar_t c = s[i];
        if (IsHi(c) && i + 1 < s.size() && IsLo(s[i + 1])) { o += c; o += s[++i]; continue; }
        if (IsHi(c) || IsLo(c) || c < 0x20 || c == 0x7F) { wchar_t b[8]; swprintf(b, 8, L"\\u%04X", (unsigned)c); o += b; continue; }
        o += c;
    }
    return o;
}

static std::ofstream g_rep;
static int g_pass = 0, g_fail = 0;
static std::wstring g_current; // the input being processed (for the crash report)

static void Line(const std::wstring& s) { g_rep << W2U(s) << "\n"; g_rep.flush(); }
static void Info(const std::wstring& s) { Line(L"INFO  " + s); } // not counted, never changes the exit code
static void Check(bool ok, const std::wstring& name, const std::wstring& detail = L"") {
    (ok ? g_pass : g_fail)++;
    std::wstring s = ok ? L"PASS  " : L"FAIL  ";
    s += name;
    if (!detail.empty()) s += L"   -> " + detail;
    Line(s);
}
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep) {
    wchar_t b[64]; swprintf(b, 64, L"0x%08X", (unsigned)ep->ExceptionRecord->ExceptionCode);
    Line(std::wstring(L"FAIL  CRASH (exception ") + b + L") while processing: " + Visible(g_current));
    Line(L"SUMMARY: CRASHED after " + std::to_wstring(g_pass) + L" passed / " + std::to_wstring(g_fail) + L" failed checks");
    ExitProcess(3);
    return EXCEPTION_EXECUTE_HANDLER;
}

static std::wstring SegReadings(const StatResult& r) { std::wstring s; for (size_t i = 0; i < r.segments.size(); ++i) { if (i) s += L"|"; s += r.segments[i].reading; } return s; }
static std::wstring SegSurfaces(const StatResult& r) { std::wstring s; for (size_t i = 0; i < r.segments.size(); ++i) { if (i) s += L"|"; s += r.segments[i].surface; } return s; }

// Structural invariants of a decoded path. Returns "" when everything holds.
static std::wstring Validate(const StatLattice* L, const MappedStatDict& d, const std::wstring& in, const StatResult& r, int expectedCost) {
    if (r.words.empty() || r.segments.empty()) return L"no words / segments";
    size_t p = 0;
    for (const auto& w : r.words) {
        if (w.start != p || w.end <= w.start) return L"words are not contiguous";
        if (w.surface.empty()) return L"a word has an empty surface";
        p = w.end;
    }
    if (p != in.size()) return L"words do not cover the reading";
    p = 0;
    size_t wi = 0;
    std::wstring cat, scat;
    for (const auto& s : r.segments) {
        if (s.start != p || s.end <= s.start || s.end > in.size()) return L"segments are not contiguous";
        if (s.reading != in.substr(s.start, s.end - s.start)) return L"segment.reading is not the reading slice";
        if (s.reading.empty() || s.surface.empty()) return L"a segment has an empty reading / surface";
        if (s.firstWord != wi || s.wordCount == 0 || wi + s.wordCount > r.words.size()) return L"segment.firstWord / wordCount are inconsistent";
        std::wstring ws; bool user = false;
        if (r.words[wi].start != s.start) return L"segment start is not a word start";
        for (size_t k = 0; k < s.wordCount; ++k, ++wi) {
            ws += r.words[wi].surface;
            if (r.words[wi].source == StatLattice::SRC_USER || r.words[wi].source == StatLattice::SRC_LEARN) user = true;
        }
        if (r.words[wi - 1].end != s.end) return L"segment end is not a word end";
        if (ws != s.surface) return L"segment.surface is not the concatenation of its words";
        if (user != s.hasUserWord) return L"segment.hasUserWord does not match its words";
        cat += s.reading; scat += s.surface; p = s.end;
    }
    if (p != in.size() || cat != in) return L"segment readings do not concatenate back to the input";
    if (wi != r.words.size()) return L"segments do not cover every word";
    if (scat != r.Text()) return L"segment surfaces do not concatenate to Text()";
    if (r.cost >= StatLattice::kInf || r.cost != expectedCost) return L"result cost " + std::to_wstring(r.cost) + L" != expected " + std::to_wstring(expectedCost);
    long long c = 0; uint16_t prevRid = 0, prevFl = 0;
    for (const auto& w : r.words) { c += (L ? L->ConnCost(prevRid, w.lid, w.start, w.end - w.start < 2, prevFl, w.fl) : d.Conn(prevRid, w.lid)) + w.wcost; prevRid = w.rid; prevFl = w.fl; }
    c += d.Conn(prevRid, 0);
    if (c != r.cost) return L"cost " + std::to_wstring(r.cost) + L" != sum of word + connection costs " + std::to_wstring(c);
    return L"";
}
// A segment boundary inside a surrogate pair would hand half an emoji to the clause UI.
static bool SegmentSplitsSurrogate(const std::wstring& in, const StatResult& r) {
    for (const auto& s : r.segments) if (s.end < in.size() && IsHi(in[s.end - 1]) && IsLo(in[s.end])) return true;
    return false;
}
// Surface spelled by the words of `r` that lie inside [start, end); false when start / end are not word boundaries.
static bool SpanSurface(const StatResult& r, size_t start, size_t end, std::wstring& out) {
    out.clear();
    bool a = false, b = false;
    for (const auto& w : r.words) {
        if (w.start == start) a = true;
        if (w.start >= start && w.end <= end) out += w.surface;
        else if (w.start < end && w.end > start) return false; // straddles the span
        if (w.end == end) b = true;
    }
    return a && b;
}

struct Rng {
    uint32_t s;
    uint32_t Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    uint32_t Below(uint32_t n) { return Next() % n; }
};

static int DumpDecode(DictionaryEngine& eng, const wchar_t* inPath, const wchar_t* outPath) {
    std::ifstream in(inPath, std::ios::binary);
    std::ofstream out(outPath, std::ios::binary);
    if (!in || !out) { fwprintf(stderr, L"cannot open the dump files\n"); return 2; }
    std::string ln;
    size_t items = 0, nExp = 0, ok = 0, failed = 0;
    StatLattice lat;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.empty()) continue;
        std::wstring w = U2W(ln);
        std::vector<std::wstring> c; size_t p = 0;
        while (true) { size_t q = w.find(L'\t', p); c.push_back(w.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + 1; }
        if (c.size() < 2) continue;
        c.resize(3);
        ++items;
        StatResult r;
        bool good = eng.StatDecode(c[1], r, lat, false);
        if (!good) ++failed;
        std::wstring text = good ? r.Text() : L"";
        const bool hasExp = !c[2].empty();
        if (hasExp) { ++nExp; if (text == c[2]) ++ok; }
        out << W2U(c[1]) << "\t" << W2U(c[2]) << "\t" << W2U(text) << "\t" << (hasExp ? (text == c[2] ? "1" : "0") : "-") << "\t"
            << W2U(SegReadings(r)) << "\t" << W2U(SegSurfaces(r)) << "\t" << (good ? r.cost : -1) << "\n";
    }
    printf("items=%zu expected=%zu pass_stat=%zu decode_failed=%zu\n", items, nExp, ok, failed);
    return 0;
}

static void DumpPath(std::ofstream& o, const MappedStatDict& d, const std::wstring& in, const StatResult& r) {
    static const char* kSrc[] = { "dict", "user", "learn", "extra", "unknown", "run" };
    uint16_t prevRid = 0;
    for (size_t i = 0; i < r.words.size(); ++i) {
        const auto& w = r.words[i];
        bool segStart = false;
        for (const auto& s : r.segments) if (s.firstWord == i) segStart = true;
        o << "    " << (segStart ? "| " : "  ") << W2U(in.substr(w.start, w.end - w.start)) << " -> " << W2U(w.surface)
          << "   conn(" << prevRid << "," << w.lid << ")=" << d.Conn(prevRid, w.lid) << "  word=" << w.wcost
          << "  lid=" << w.lid << " rid=" << w.rid << "  " << (w.source < 6 ? kSrc[w.source] : "?") << "\n";
        prevRid = w.rid;
    }
    o << "      EOS   conn(" << prevRid << ",0)=" << d.Conn(prevRid, 0) << "\n";
}

// Cost breakdown of the best path of every reading and of the alternative whole-reading surfaces given with it.
// ("word" includes the sentence-edge penalty when the model has one; "|" marks the first word of a clause.)
static int Probe(DictionaryEngine& eng, const wchar_t* inPath, const wchar_t* outPath) {
    std::ifstream in(inPath, std::ios::binary);
    std::ofstream out(outPath, std::ios::binary);
    if (!in || !out) { fwprintf(stderr, L"cannot open the probe files\n"); return 2; }
    const MappedStatDict& d = eng.StatModel();
    std::string ln;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF && (unsigned char)ln[1] == 0xBB && (unsigned char)ln[2] == 0xBF) ln.erase(0, 3);
        if (ln.empty() || ln[0] == '#') continue;
        std::wstring w = U2W(ln);
        std::vector<std::wstring> c; size_t p = 0;
        while (true) { size_t q = w.find(L'\t', p); c.push_back(w.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + 1; }
        StatResult r; StatLattice lat;
        if (!eng.StatDecode(c[0], r, lat, false)) { out << W2U(c[0]) << "\n  StatDecode returned false\n\n"; continue; }
        out << W2U(c[0]) << "\n  best: " << W2U(r.Text()) << "   cost=" << r.cost << "   clauses: " << W2U(SegSurfaces(r)) << "   nodes=" << lat.NodeCount() << "\n";
        DumpPath(out, d, c[0], r);
        for (size_t i = 1; i < c.size(); ++i) {
            if (c[i].empty()) continue;
            StatResult a;
            int cc = lat.ConstrainedCost(0, c[0].size(), c[i], &a);
            if (cc >= StatLattice::kInf) { out << "  alt : " << W2U(c[i]) << "   unreachable (the lattice cannot spell it)\n"; continue; }
            out << "  alt : " << W2U(c[i]) << "   cost=" << cc << "   (+" << (cc - r.cost) << " over the best path)\n";
            DumpPath(out, d, c[0], a);
        }
        out << "\n";
    }
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) { fwprintf(stderr, L"usage: stat_unit <dictDir> <report.txt> [--decode <in.tsv> <out.tsv>]\n"); return 2; }
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    eng._userDict.clear(); eng._userKeyDict.clear(); eng._learningDict.clear();

    if (argc >= 6 && std::wstring(argv[3]) == L"--decode") {
        if (!eng.HasStatModel()) { fwprintf(stderr, L"addy_stat.bin not loaded\n"); return 3; }
        return DumpDecode(eng, argv[4], argv[5]);
    }
    if (argc >= 6 && std::wstring(argv[3]) == L"--probe") {
        if (!eng.HasStatModel()) { fwprintf(stderr, L"addy_stat.bin not loaded\n"); return 3; }
        return Probe(eng, argv[4], argv[5]);
    }

    g_rep.open(argv[2], std::ios::binary);
    if (!g_rep) { fwprintf(stderr, L"cannot open the report file\n"); return 2; }
    SetUnhandledExceptionFilter(CrashFilter);
    const MappedStatDict& model = eng.StatModel();
    const int kInf = StatLattice::kInf;

    // ---------------------------------------------------------------- 1. model
    Line(L"== 1. model ==");
    Check(eng.HasStatModel(), L"model loads (HasStatModel)");
    Check(eng.GetStatWordCount() > 1000000, L"token count > 1,000,000", L"tokens=" + std::to_wstring(eng.GetStatWordCount()) +
          L" keys=" + std::to_wstring(model.KeyCount()) + L" pos=" + std::to_wstring(model.PosCount()));
    if (!eng.HasStatModel()) { Line(L"SUMMARY: 0 passed, " + std::to_wstring(g_fail) + L" failed (model missing: nothing else can run)"); return 1; }
    Check(model.PosCount() >= 2672 && model.KeyCount() > 100000, L"POS / key counts are plausible");
    {
        uint32_t cnt = 0;
        const AddyStatToken* t = model.Lookup(L"きょう", cnt);
        bool has = false;
        for (uint32_t k = 0; t && k < cnt; ++k) if (model.Surface(t[k]) == L"今日") has = true;
        Check(has, L"Lookup(きょう) contains 今日", L"tokens=" + std::to_wstring(cnt));
        uint32_t c2 = 7;
        Check(model.Lookup(L"", c2) == nullptr && c2 == 0, L"Lookup of an empty key returns nothing");
        Check(model.Lookup(L"んんんんんんんんんんんんんんんんんんんん", c2) == nullptr && c2 == 0, L"Lookup of an unknown key returns nothing");
        Check(model.Conn(65535, 0) == 10000 && model.Conn(0, 65535) == 10000, L"Conn() guards out-of-range POS ids");
        Check(model.IsBoundary(65535, 0) && model.IsBoundary(0, 65535), L"IsBoundary() guards out-of-range POS ids");
    }
    {
        DictionaryEngine noStat;
        noStat.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                        dir + L"addy_extra.bin", dir + L"addy_lm.bin");
        StatResult r; StatLattice lat;
        Check(!noStat.HasStatModel() && noStat.GetStatWordCount() == 0, L"without the 6th argument no model is loaded");
        Check(!noStat.StatDecode(L"きょうはいいてんきです", r, lat), L"StatDecode returns false without a model");
        Check(!lat.Build(noStat.StatModel(), L"きょう", {}) && lat.BestCost() == kInf, L"StatLattice::Build returns false on a closed model");
    }

    // ---------------------------------------------------------------- 2. rejected input
    Line(L"== 2. rejected input ==");
    {
        StatResult r; StatLattice lat;
        Check(!eng.StatDecode(L"", r, lat), L"empty reading returns false");
        Check(!lat.Build(model, L"", {}), L"StatLattice::Build(empty) returns false");
        std::wstring tooLong(StatLattice::kMaxReading + 1, L'あ');
        g_current = tooLong;
        Check(!eng.StatDecode(tooLong, r, lat), L"reading of kMaxReading + 1 characters returns false");
        Check(!lat.Build(model, tooLong, {}), L"StatLattice::Build(kMaxReading + 1) returns false");
        Check(lat.BestCost() == kInf && !lat.Best(r) && lat.ConstrainedCost(0, 1, L"あ") == kInf,
              L"a failed Build leaves BestCost = kInf, Best() = false, ConstrainedCost = kInf");
        std::wstring big(5000, L'か');
        g_current = big;
        Check(!eng.StatDecode(big, r, lat), L"reading of 5,000 characters returns false");
        std::wstring maxLen; while (maxLen.size() < StatLattice::kMaxReading) maxLen += L"きょうはいいてんきです"; maxLen.resize(StatLattice::kMaxReading);
        g_current = maxLen;
        bool ok = eng.StatDecode(maxLen, r, lat);
        Check(ok && Validate(&lat, model, maxLen, r, lat.BestCost()).empty(), L"reading of exactly kMaxReading characters is decoded",
              ok ? Validate(&lat, model, maxLen, r, lat.BestCost()) : L"StatDecode returned false");
    }

    // v1.2.10: StatDecode() re-ranks the model's cheapest sentences with addy_use.bin. The checks of sections 3 - 5 are about
    // the lattice itself (the result is the cheapest path), so they run without it (use1210 = 0); `ranked` then decodes the
    // same reading with it: still a consistent path that spells the reading, at most swapMargin131 (12000; v1.3.1, until then useMargin = 4000) dearer than the best.
    auto alone = [&](bool on) { eng.SetTuneByName(L"use1210", on ? 0 : 0x7fffffff); };
    auto ranked = [&](const std::wstring& in, std::wstring& why) {
        alone(false);
        StatResult r; StatLattice lat;
        const bool ok = eng.StatDecode(in, r, lat, false);
        alone(true);
        if (!ok) { why = L"ranked: StatDecode returned false"; return false; }
        const int best = lat.BestCost();
        if (r.cost < best || r.cost > best + 12000) { why = L"ranked: cost " + std::to_wstring(r.cost) + L", best " + std::to_wstring(best); return false; }
        why = Validate(&lat, model, in, r, r.cost);
        if (!why.empty()) { why = L"ranked: " + why; return false; }
        const std::wstring text = r.Text();
        if ((in.size() + 1) * (text.size() + 1) <= 40000) {
            const int c = lat.ConstrainedCost(0, in.size(), text);
            if (c > r.cost || c < best) { why = L"ranked: ConstrainedCost " + std::to_wstring(c) + L" outside " + std::to_wstring(best) + L" - " + std::to_wstring(r.cost); return false; }
        }
        return true;
    };
    alone(true);

    // ---------------------------------------------------------------- 3. everyday sentences
    Line(L"== 3. unambiguous everyday sentences ==");
    struct Sent { const wchar_t* reading; const wchar_t* expected; };
    static const Sent kSents[] = {
        { L"きょうはいいてんきです", L"今日はいい天気です" },
        { L"わたしはがくせいです", L"私は学生です" },
        { L"らいげつおおさかにいきます", L"来月大阪に行きます" },
        { L"にほんごをべんきょうしています", L"日本語を勉強しています" },
        { L"でんしゃでがっこうにいきます", L"電車で学校に行きます" },
        { L"あたらしいくるまをかいました", L"新しい車を買いました" },
        { L"ともだちとえいがをみました", L"友達と映画を見ました" },
        { L"このほんはとてもおもしろいです", L"この本はとても面白いです" },
        { L"しゅくだいをわすれました", L"宿題を忘れました" },
        { L"とうきょうにすんでいます", L"東京に住んでいます" },
        { L"でんわばんごうをおしえてください", L"電話番号を教えてください" },
        { L"らいしゅうりょこうにいきます", L"来週旅行に行きます" },
        { L"かれはいしゃになりました", L"彼は医者になりました" },
        { L"まどをあけてください", L"窓を開けてください" },
        { L"にもつをおくりました", L"荷物を送りました" },
        { L"おかねがたりません", L"お金が足りません" },
        { L"しごとがおわりました", L"仕事が終わりました" },
        { L"へやをそうじしました", L"部屋を掃除しました" },
        { L"えきでともだちをまっています", L"駅で友達を待っています" },
        { L"まいあさこーひーをのみます", L"毎朝コーヒーを飲みます" },
    };
    for (const auto& s : kSents) {
        std::wstring in = s.reading;
        g_current = in;
        StatResult r; StatLattice lat;
        bool ok = eng.StatDecode(in, r, lat);
        std::wstring text = ok ? r.Text() : L"(StatDecode returned false)";
        Check(ok && text == s.expected, std::wstring(L"decode ") + s.reading + L" = " + s.expected,
              (ok && text == s.expected) ? L"" : (L"actual: " + text + L"  [" + SegSurfaces(r) + L"]"));
        if (!ok) continue;
        std::wstring v = Validate(&lat, model, in, r, lat.BestCost());
        Check(v.empty(), std::wstring(L"  structure of ") + s.reading + L" (segment readings concatenate to the input, no empty surface, cost)", v);
        int whole = lat.ConstrainedCost(0, in.size(), r.Text());
        Check(whole == lat.BestCost(), std::wstring(L"  ConstrainedCost(0, n, bestText) == BestCost for ") + s.reading,
              whole == lat.BestCost() ? L"" : (L"constrained=" + std::to_wstring(whole) + L" best=" + std::to_wstring(lat.BestCost())));
        std::wstring why;
        Check(ranked(in, why), std::wstring(L"  v1.2.10: re-ranked by the example texts, still a consistent path near the best: ") + s.reading, why);
        alone(false);
        StatResult q; StatLattice ql;
        Check(eng.StatDecode(in, q, ql, false) && q.Text() == s.expected, std::wstring(L"  v1.2.10: ... and the same text: ") + s.expected, q.Text());
        alone(true);
    }
    {
        StatResult r; StatLattice lat;
        std::wstring in = L"きょうはいいてんきです";
        bool ok = eng.StatDecode(in, r, lat);
        Check(ok && r.segments.size() >= 2 && r.segments[0].reading == L"きょうは", L"first clause of きょうはいいてんきです = きょうは", ok ? SegReadings(r) : L"decode failed");
        StatResult r3; StatLattice lat3;
        eng.StatDecode(L"ともだちとえいがをみました", r3, lat3);
        Check(SegReadings(r3) == L"ともだちと|えいがを|みました", L"clause split of ともだちとえいがをみました = ともだちと|えいがを|みました", SegReadings(r3));
        eng.StatDecode(L"かれはいしゃになりました", r3, lat3);
        Check(SegReadings(r3) == L"かれは|いしゃに|なりました", L"clause split of かれはいしゃになりました = かれは|いしゃに|なりました", SegReadings(r3));
        StatResult r2; StatLattice lat2;
        eng.StatDecode(L"でんしゃでがっこうにいきます", r2, lat2);
        Check(SegReadings(r2) == L"でんしゃで|がっこうに|いきます", L"clause split of でんしゃでがっこうにいきます = でんしゃで|がっこうに|いきます", SegReadings(r2));
    }

    // Sentences a person reads only one way but the model alone (word cost + POS connection cost, no word-to-word
    // collocation) gets wrong as of 2026-12-10. Informational: they show what the layers above StatDecode still
    // have to decide, and flip to "ok" here when the model or its tuning improves.
    {
        static const Sent kWeak[] = {
            { L"あしたはあめがふるでしょう", L"明日は雨が降るでしょう" },
            { L"きのうはあめでした", L"昨日は雨でした" },
            { L"はしをわたる", L"橋を渡る" },
            { L"くすりがきいた", L"薬が効いた" },
            { L"かみにかく", L"紙に書く" },
            { L"ぴあのをひく", L"ピアノを弾く" },
            { L"にもつがおもい", L"荷物が重い" },
            { L"ほてるにとまる", L"ホテルに泊まる" },
            { L"おなかすいたからなにかたべたい", L"お腹空いたから何か食べたい" },
            { L"よろしくおねがいします", L"よろしくお願いします" },
        };
        size_t okCount = 0, total = 0;
        for (const auto& s : kWeak) {
            std::wstring in = s.reading;
            g_current = in;
            StatResult r; StatLattice lat;
            bool ok = eng.StatDecode(in, r, lat);
            std::wstring text = ok ? r.Text() : L"(false)";
            int margin = ok ? lat.ConstrainedCost(0, in.size(), s.expected) : StatLattice::kInf;
            ++total;
            if (text == s.expected) { ++okCount; Info(std::wstring(L"collocation case ok   : ") + s.reading + L" = " + s.expected); }
            else Info(std::wstring(L"collocation case weak : ") + s.reading + L" -> " + text + L"   (wanted " + s.expected +
                      (margin >= StatLattice::kInf ? std::wstring(L", unreachable)") : L", +" + std::to_wstring(margin - lat.BestCost()) + L" cost)"));
        }
        Info(L"collocation cases decided correctly by StatDecode alone: " + std::to_wstring(okCount) + L" of " + std::to_wstring(total));
    }

    // ---------------------------------------------------------------- 4. ConstrainedCost
    Line(L"== 4. ConstrainedCost ==");
    {
        struct Homo { const wchar_t* reading; const wchar_t* wrong; };
        static const Homo kHomo[] = {
            { L"きょうはいいてんきです", L"今日はいい転機です" },
            { L"かれはいしゃになりました", L"彼は慰謝になりました" },
            { L"とうきょうにすんでいます", L"東京に済んでいます" },
        };
        for (const auto& h : kHomo) {
            std::wstring in = h.reading;
            g_current = in;
            StatResult r, p; StatLattice lat;
            if (!eng.StatDecode(in, r, lat)) { Check(false, std::wstring(L"decode ") + h.reading); continue; }
            int best = lat.BestCost();
            int cc = lat.ConstrainedCost(0, in.size(), h.wrong, &p);
            Check(r.Text() != h.wrong && cc > best && cc < kInf, std::wstring(L"wrong homophone ") + h.wrong + L" costs strictly more than " + r.Text() + L" and is finite",
                  L"best=" + std::to_wstring(best) + L" wrong=" + std::to_wstring(cc));
            if (cc < kInf) {
                std::wstring v = Validate(&lat, model, in, p, cc);
                Check(v.empty() && p.Text() == h.wrong, std::wstring(L"  outPath of ") + h.wrong + L" spells it and is a consistent path", v.empty() ? p.Text() : v);
            }
        }
        std::wstring in = L"きょうはいいてんきです";
        g_current = in;
        StatResult r, p; StatLattice lat;
        eng.StatDecode(in, r, lat);
        const int best = lat.BestCost();
        const size_t n = in.size();
        Check(lat.ConstrainedCost(0, n, L"東京特許許可局") == kInf, L"impossible surface (whole reading) = kInf");
        Check(lat.ConstrainedCost(0, 3, L"明日") == kInf, L"impossible surface (span きょう as 明日) = kInf");
        Check(lat.ConstrainedCost(0, n, L"今日はいい天気ですね") == kInf && lat.ConstrainedCost(0, n, L"今日はいい天気で") == kInf,
              L"surface one character too long / too short = kInf");
        Check(lat.ConstrainedCost(3, 3, L"は") == kInf && lat.ConstrainedCost(5, 3, L"は") == kInf && lat.ConstrainedCost(0, n + 1, L"今日") == kInf &&
              lat.ConstrainedCost(0, 3, L"") == kInf && lat.ConstrainedCost(n, n + 5, L"あ") == kInf,
              L"invalid spans / empty surface = kInf");
        // span きょう = [0, 3): the best path has 今日 there (checked above); force the homophone 京
        const size_t ts = 0, te = 3;
        std::wstring inside;
        int c1 = lat.ConstrainedCost(ts, te, L"京", &p);
        bool spelled = c1 < kInf && SpanSurface(p, ts, te, inside) && inside == L"京";
        Check(c1 > best && c1 < kInf && spelled, L"span きょう forced to 京: finite, more expensive, outPath spells 京 inside the span",
              L"best=" + std::to_wstring(best) + L" forced=" + std::to_wstring(c1) + L" path=" + (c1 < kInf ? SegSurfaces(p) : L"-"));
        if (c1 < kInf) {
            std::wstring v = Validate(&lat, model, in, p, c1);
            Check(v.empty(), L"  the forced path is a consistent full path whose cost is the returned cost", v);
            Check(p.Text().compare(0, 1, L"京") == 0 && p.Text().size() > 1, L"  the forced path starts with 京 and continues to the end of the reading", p.Text());
        }
        std::wstring bestInside;
        if (SpanSurface(r, ts, te, bestInside) && bestInside == L"今日") {
            int c2 = lat.ConstrainedCost(ts, te, bestInside, &p);
            Check(c2 == best && p.Text() == r.Text(), L"span きょう forced to the best path's own 今日 == BestCost and the same text",
                  L"best=" + std::to_wstring(best) + L" forced=" + std::to_wstring(c2));
        } else Check(false, L"best path has the word 今日 at [0, 3)", SegSurfaces(r));
        // a span in the middle of the sentence: every word of the best path, forced to itself and to a homophone
        {
            size_t mids = 0, bad = 0; std::wstring firstBad;
            for (size_t wi = 1; wi + 1 < r.words.size(); ++wi) {
                const StatWord& w = r.words[wi];
                StatResult q;
                int c = lat.ConstrainedCost(w.start, w.end, w.surface, &q);
                std::wstring got;
                ++mids;
                if (c != best || !SpanSurface(q, w.start, w.end, got) || got != w.surface || !Validate(&lat, model, in, q, c).empty()) { ++bad; if (firstBad.empty()) firstBad = w.surface; }
            }
            Check(mids > 0 && bad == 0, L"mid-sentence spans forced to the best path's own words == BestCost, outPath consistent",
                  std::to_wstring(mids) + L" spans, " + std::to_wstring(bad) + L" bad " + firstBad);
        }
        Check(lat.ConstrainedCost(ts, te, L"京") == c1 && lat.BestCost() == best, L"ConstrainedCost is repeatable and does not change BestCost");
    }
    // properties over all sentences: every segment / word of the best path, and every homophone of every word
    {
        size_t segChecks = 0, segBad = 0, altChecks = 0, altBelow = 0, altInf = 0, pathBad = 0;
        std::wstring firstBad;
        for (const auto& s : kSents) {
            std::wstring in = s.reading;
            g_current = in;
            StatResult r; StatLattice lat;
            if (!eng.StatDecode(in, r, lat)) continue;
            const int best = lat.BestCost();
            for (const auto& sg : r.segments) {
                StatResult p;
                int c = lat.ConstrainedCost(sg.start, sg.end, sg.surface, &p);
                ++segChecks;
                if (c != best) { ++segBad; if (firstBad.empty()) firstBad = in + L" segment " + sg.surface + L" cost " + std::to_wstring(c) + L" best " + std::to_wstring(best); }
                else if (!Validate(&lat, model, in, p, c).empty()) { ++pathBad; if (firstBad.empty()) firstBad = in + L" segment " + sg.surface + L": " + Validate(&lat, model, in, p, c); }
            }
            for (const auto& w : r.words) {
                if (w.source != StatLattice::SRC_DICT) continue;
                uint32_t cnt = 0;
                const AddyStatToken* t = model.Lookup(std::wstring_view(in.data() + w.start, w.end - w.start), cnt);
                for (uint32_t k = 0; t && k < cnt; ++k) {
                    std::wstring alt(model.Surface(t[k]));
                    if (alt.empty()) continue;
                    StatResult p;
                    int c = lat.ConstrainedCost(w.start, w.end, alt, &p);
                    ++altChecks;
                    std::wstring inside;
                    if (c >= kInf) { ++altInf; if (firstBad.empty()) firstBad = in + L" homophone " + alt + L" unreachable"; }
                    else if (c < best || (alt == w.surface && c != best)) { ++altBelow; if (firstBad.empty()) firstBad = in + L" homophone " + alt + L" cost " + std::to_wstring(c) + L" best " + std::to_wstring(best); }
                    else if (!Validate(&lat, model, in, p, c).empty() || !SpanSurface(p, w.start, w.end, inside) || inside != alt) { ++pathBad; if (firstBad.empty()) firstBad = in + L" homophone " + alt + L": bad outPath " + SegSurfaces(p); }
                }
            }
        }
        Check(segBad == 0, L"every clause of every best path: ConstrainedCost(clause span, clause surface) == BestCost", std::to_wstring(segChecks) + L" clauses, " + std::to_wstring(segBad) + L" bad");
        Check(altBelow == 0 && altInf == 0, L"every homophone of every best-path word: BestCost <= cost < kInf (Viterbi optimality)",
              std::to_wstring(altChecks) + L" homophones, below-best " + std::to_wstring(altBelow) + L", unreachable " + std::to_wstring(altInf));
        Check(pathBad == 0, L"every outPath above is a consistent path that spells the requested surface", pathBad ? firstBad : L"");
        if ((segBad || altBelow || altInf) && !firstBad.empty()) Line(L"      first failure: " + firstBad);
    }

    // ---------------------------------------------------------------- 5. robustness
    Line(L"== 5. robustness ==");
    size_t surrogateInputs = 0, surrogateSplit = 0;
    std::wstring surrogateExample;
    auto robust = [&](const std::wstring& in, std::wstring& why) -> bool {
        g_current = in;
        StatResult r; StatLattice lat;
        if (!eng.StatDecode(in, r, lat, false)) { why = L"StatDecode returned false"; return false; }
        why = Validate(&lat, model, in, r, lat.BestCost());
        if (!why.empty()) return false;
        std::wstring text = r.Text();
        if ((in.size() + 1) * (text.size() + 1) <= 40000) {
            int c = lat.ConstrainedCost(0, in.size(), text);
            if (c != lat.BestCost()) { why = L"ConstrainedCost(0, n, Text()) = " + std::to_wstring(c) + L" != BestCost " + std::to_wstring(lat.BestCost()); return false; }
        }
        if (!ranked(in, why)) return false; // v1.2.10
        bool hasPair = false;
        for (size_t i = 0; i + 1 < in.size(); ++i) if (IsHi(in[i]) && IsLo(in[i + 1])) { hasPair = true; break; }
        if (hasPair) {
            ++surrogateInputs;
            if (SegmentSplitsSurrogate(in, r)) { ++surrogateSplit; if (surrogateExample.empty()) surrogateExample = Visible(in) + L"  ->  " + Visible(SegReadings(r)); }
        }
        return true;
    };
    {
        std::vector<std::wstring> hand = {
            L"1", L"2026ねん12がつ10にち", L"3.14はえんしゅうりつ", L"1,000えんです", L"100えんと200えん", L"0.5", L"1.", L".5", L"12,",
            L"abc", L"iPhoneをかった", L"Windows11をつかう", L"file_name-v2.txtをひらく", L"A", L"aあbいc", L"USBめもり", L"Wi-Fiにつなぐ",
            L"カタカナ", L"コーヒーをのむ", L"きょうはカレーをたべた", L"ヴァイオリン", L"カ", L"アイウエオかきくけこサシスセソ",
            L"ー", L"ーーー", L"あーーー", L"らーめん", L"ーあ", L"コーーヒー",
            L"東京", L"東京にいく", L"人々がいる", L"々", L"今日は天気", L"時々あめ", L"漢字かな交じり文", L"山",
            L"！", L"？", L"！？", L"ほんとう！？", L"なに？", L"すごい！", L"!?", L"えっ?!", L"！！！！！", L"あ！い？う",
            L"、", L"。", L"、。", L"きょうは、いいてんきです。", L"。。。", L"、、、あ", L"はい。いいえ。",
            L"「", L"」", L"「こんにちは」", L"「きょうは」といった", L"・", L"とうきょう・おおさか", L"…", L"そうですね…", L"〜", L"きょう〜あした", L"「」・…〜々",
            L"\U0001F600", L"きょうは\U0001F600です", L"\U0001F600\U0001F600\U0001F600", L"\U0001F338がさいた", L"あ\U0001F600", L"\U0001F600あ",
            std::wstring(1, (wchar_t)0xD83D), std::wstring(1, (wchar_t)0xDE00), std::wstring(L"あ") + (wchar_t)0xD83D + L"い", std::wstring(L"あ") + (wchar_t)0xDE00 + (wchar_t)0xD83D + L"い",
            L" ", L"きょう は", L"　", L"きょう　あした", L"\t", std::wstring(L"あ\0い", 3), L"\x01", L"あ\r\nい",
            L"ＡＢＣ１２３", L"ｱｲｳ", L"ｶﾞｷﾞ", L"ぁぃぅぇぉっゃゅょ", L"っ", L"ん", L"を", L"ゔ", L"ゐゑ", L"んんんん", L"っっっっ", L"ゕゖ", L"が",
            L"@", L"#include", L"https://example.com/a?b=c", L"(かっこ)", L"【すみかっこ】", L"１＋１＝２", L"50%おふ", L"A&B", L"¥1,000", L"♪",
            std::wstring(StatLattice::kMaxReading, L'あ'), std::wstring(StatLattice::kMaxReading, L'ー'), std::wstring(StatLattice::kMaxReading, L'1'),
            std::wstring(StatLattice::kMaxReading, L'a'), std::wstring(StatLattice::kMaxReading, L'カ'), std::wstring(StatLattice::kMaxReading, L'漢'),
            std::wstring(StatLattice::kMaxReading, L'、'), std::wstring(StatLattice::kMaxReading, L'ん'), std::wstring(StatLattice::kMaxReading, L'！'),
        };
        { std::wstring e; for (size_t i = 0; i < StatLattice::kMaxReading / 2; ++i) e += L"\U0001F600"; hand.push_back(e); }
        size_t bad = 0; std::wstring first;
        for (const auto& in : hand) {
            std::wstring why;
            if (!robust(in, why)) { ++bad; if (first.empty()) first = Visible(in) + L": " + why; }
        }
        Check(bad == 0, L"hand-written inputs (digits, Latin, Katakana, kanji, ！？, 、。, ー, 「」・…〜々, emoji, lone surrogates, spaces, controls): decoded, consistent",
              std::to_wstring(hand.size()) + L" inputs, " + std::to_wstring(bad) + L" bad" + (bad ? L"; first: " + first : L""));
    }
    {
        static const wchar_t* kWords[] = {
            L"きょう", L"あした", L"きのう", L"わたし", L"あなた", L"かれ", L"かのじょ", L"ともだち", L"せんせい", L"がくせい", L"かいしゃ", L"がっこう",
            L"でんしゃ", L"くるま", L"えき", L"いえ", L"へや", L"ほん", L"えいが", L"おんがく", L"しごと", L"かいぎ", L"しりょう", L"れんらく", L"かくにん",
            L"じかん", L"てんき", L"あめ", L"ゆき", L"かぜ", L"は", L"が", L"を", L"に", L"で", L"と", L"も", L"の", L"から", L"まで", L"より", L"へ",
            L"です", L"ます", L"でした", L"ました", L"ません", L"だった", L"ない", L"たい", L"いく", L"いきます", L"くる", L"きます", L"たべる", L"たべます",
            L"のむ", L"みる", L"かう", L"かく", L"よむ", L"はなす", L"きく", L"する", L"します", L"している", L"おおきい", L"ちいさい", L"あたらしい", L"ふるい",
            L"たかい", L"やすい", L"おもしろい", L"むずかしい", L"とても", L"すこし", L"もう", L"まだ", L"そして", L"しかし", L"だから", L"こーひー", L"ぱそこん",
            L"すまほ", L"めーる", L"いんたーねっと", L"ください", L"おねがいします", L"ありがとうございます", L"よろしく",
        };
        const size_t nWords = sizeof(kWords) / sizeof(kWords[0]);
        static const wchar_t kKata[] = L"アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤユヨラリルレロワヲンガギグゲゴザジズゼゾダヂヅデドバビブベボパピプペポァィゥェォッャュョヴー";
        static const wchar_t kKanji[] = L"日本語東京天気今明年月人々時間会社学校電車新聞大小山川田中";
        static const wchar_t kPunct[] = L"、。！？「」・…〜ー々!?.,-_ 　()[]@#%&+=/:;";
        static const wchar_t kLatin[] = L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
        Rng rng{ 0x1234567u };
        auto pick = [&](const wchar_t* pool, size_t len) { return pool[rng.Below((uint32_t)len)]; };
        const int kIter = 4000;
        size_t bad[4] = {}, total[4] = {};
        std::wstring first[4];
        size_t reuseBad = 0, segBad = 0, segChecks = 0;
        std::wstring reuseFirst, segFirst;
        StatLattice reused;
        for (int it = 0; it < kIter; ++it) {
            const int mode = it % 4;
            size_t target = 1 + rng.Below((uint32_t)StatLattice::kMaxReading);
            if (rng.Below(8) == 0) target = StatLattice::kMaxReading;
            std::wstring in;
            if (mode == 0) {            // random hiragana
                while (in.size() < target) in += (wchar_t)(0x3041 + rng.Below(0x3094 - 0x3041));
            } else if (mode == 1) {     // everyday word soup
                while (in.size() < target) in += kWords[rng.Below((uint32_t)nWords)];
            } else if (mode == 2) {     // runs of every character class
                while (in.size() < target) {
                    const uint32_t cls = rng.Below(8), runLen = 1 + rng.Below(6);
                    if (cls == 0 || cls == 1) in += kWords[rng.Below((uint32_t)nWords)];
                    else if (cls == 2) for (uint32_t k = 0; k < runLen; ++k) in += pick(kKata, wcslen(kKata));
                    else if (cls == 3) for (uint32_t k = 0; k < runLen; ++k) in += (wchar_t)(L'0' + rng.Below(10));
                    else if (cls == 4) for (uint32_t k = 0; k < runLen; ++k) in += pick(kLatin, wcslen(kLatin));
                    else if (cls == 5) for (uint32_t k = 0; k < runLen; ++k) in += pick(kKanji, wcslen(kKanji));
                    else if (cls == 6) in += pick(kPunct, wcslen(kPunct));
                    else { in += (wchar_t)0xD83D; in += (wchar_t)(0xDE00 + rng.Below(0x40)); }
                }
            } else {                    // hostile: anything, including lone surrogates, controls and NUL
                while (in.size() < target) {
                    const uint32_t cls = rng.Below(10);
                    if (cls < 3) in += (wchar_t)(0x3041 + rng.Below(0x3094 - 0x3041));
                    else if (cls == 3) in += pick(kKata, wcslen(kKata));
                    else if (cls == 4) in += pick(kPunct, wcslen(kPunct));
                    else if (cls == 5) in += (wchar_t)(0xD800 + rng.Below(0x800));
                    else if (cls == 6) in += (wchar_t)rng.Below(0x80);
                    else if (cls == 7) in += (wchar_t)(0xFF00 + rng.Below(0xF0));
                    else if (cls == 8) in += pick(kKanji, wcslen(kKanji));
                    else in += (wchar_t)rng.Below(0x10000);
                }
            }
            if (in.size() > StatLattice::kMaxReading) in.resize(StatLattice::kMaxReading);
            ++total[mode];
            std::wstring why;
            if (!robust(in, why)) { ++bad[mode]; if (first[mode].empty()) first[mode] = Visible(in) + L": " + why; continue; }
            // a lattice object that is reused across readings must give the same answer as a fresh one
            StatResult a, b; StatLattice fresh;
            bool okA = eng.StatDecode(in, a, fresh, false), okB = eng.StatDecode(in, b, reused, false);
            if (okA != okB || a.cost != b.cost || a.Text() != b.Text() || SegReadings(a) != SegReadings(b)) { ++reuseBad; if (reuseFirst.empty()) reuseFirst = Visible(in); }
            if (mode == 1 && okA) {
                for (const auto& sg : a.segments) {
                    ++segChecks;
                    int c = fresh.ConstrainedCost(sg.start, sg.end, sg.surface);
                    if (c != fresh.BestCost()) { ++segBad; if (segFirst.empty()) segFirst = in + L" clause " + sg.surface + L" cost " + std::to_wstring(c) + L" best " + std::to_wstring(fresh.BestCost()); }
                }
            }
        }
        static const wchar_t* kModeName[4] = { L"random hiragana", L"everyday word soup", L"mixed character-class runs", L"hostile (lone surrogates, controls, NUL, any BMP char)" };
        for (int m = 0; m < 4; ++m) {
            Check(bad[m] == 0, std::wstring(L"fuzz: ") + kModeName[m] + L", length 1..120: never false, consistent, ConstrainedCost(whole) == BestCost",
                  std::to_wstring(total[m]) + L" inputs, " + std::to_wstring(bad[m]) + L" bad" + (bad[m] ? L"; first: " + first[m] : L""));
        }
        Check(reuseBad == 0, L"fuzz: a reused StatLattice gives the same result as a fresh one", reuseBad ? (std::to_wstring(reuseBad) + L" differ; first: " + reuseFirst) : L"");
        Check(segBad == 0, L"fuzz: ConstrainedCost(clause span, clause surface) == BestCost for every clause (word soup)",
              std::to_wstring(segChecks) + L" clauses, " + std::to_wstring(segBad) + L" bad" + (segBad ? L"; first: " + segFirst : L""));
    }
    // Not a FAIL: v1.2.0's clause splitter cuts emoji the same way and the committed text is intact, but the two
    // halves are separate clauses (one symbol node per UTF-16 unit in StatLattice::Build).
    Info(L"clause boundary inside an emoji surrogate pair: " + std::to_wstring(surrogateSplit) + L" of " + std::to_wstring(surrogateInputs) +
         L" inputs that contain a pair" + (surrogateSplit ? L"; e.g. " + surrogateExample : L""));

    // ---------------------------------------------------------------- 6. user dictionary / learning
    alone(false); // as shipped from here on
    Line(L"== 6. user dictionary and learning ==");
    {
        auto addUser = [&](const std::wstring& reading, const std::wstring& surface) {
            eng.NoteDynKeyLen(reading.size());
            eng._userDict[reading].push_back({ surface, L"ユーザー辞書", true, false, false, false });
        };
        auto userSegment = [&](const StatResult& r, const std::wstring& surface) {
            for (const auto& sg : r.segments) if (sg.surface.find(surface) != std::wstring::npos && sg.hasUserWord) return true;
            return false;
        };
        auto userWord = [&](const StatResult& r, const std::wstring& surface, uint8_t src) {
            for (const auto& w : r.words) if (w.surface == surface && w.source == src) return true;
            return false;
        };
        StatResult r; StatLattice lat;
        std::wstring in;

        // (a) a made-up reading
        addUser(L"ぐるぽんた", L"グルポン太");
        for (const wchar_t* s : { L"ぐるぽんた", L"きょうはぐるぽんたにあった", L"ぐるぽんたがきた", L"あしたぐるぽんたとあそぶ" }) {
            in = s; g_current = in;
            bool ok = eng.StatDecode(in, r, lat);
            bool hit = ok && r.Text().find(L"グルポン太") != std::wstring::npos && userSegment(r, L"グルポン太") && userWord(r, L"グルポン太", StatLattice::SRC_USER);
            Check(hit && Validate(&lat, model, in, r, lat.BestCost()).empty(), std::wstring(L"user word with a made-up reading appears, hasUserWord = true: ") + s,
                  ok ? (SegSurfaces(r) + L"  " + Validate(&lat, model, in, r, lat.BestCost())) : L"StatDecode returned false");
        }
        in = L"きょうはぐるぽんたにあった"; g_current = in;
        bool ok = eng.StatDecode(in, r, lat, false);
        Check(ok && userSegment(r, L"グルポン太"), L"user words are still used when enableLearning = false", ok ? SegSurfaces(r) : L"false");
        if (ok) {
            int c = lat.ConstrainedCost(0, in.size(), r.Text());
            Check(c == lat.BestCost(), L"ConstrainedCost(0, n, bestText) == BestCost with a user word on the path", std::to_wstring(c) + L" vs " + std::to_wstring(lat.BestCost()));
        }

        // (b) a reading that collides with a very frequent model word
        addUser(L"きょう", L"杏羽");
        for (const wchar_t* s : { L"きょう", L"きょうはいいてんきです", L"あしたときょうはやすみです", L"きょうのよていをおしえて" }) {
            in = s; g_current = in;
            ok = eng.StatDecode(in, r, lat);
            bool hit = ok && r.Text().find(L"杏羽") != std::wstring::npos && userSegment(r, L"杏羽") && userWord(r, L"杏羽", StatLattice::SRC_USER);
            Check(hit && Validate(&lat, model, in, r, lat.BestCost()).empty(), std::wstring(L"user word colliding with 今日 wins, hasUserWord = true: ") + s,
                  ok ? (SegSurfaces(r) + L"  " + Validate(&lat, model, in, r, lat.BestCost())) : L"StatDecode returned false");
        }
        // segments without the user word must not be flagged
        in = L"きょうはいいてんきです"; g_current = in;
        ok = eng.StatDecode(in, r, lat);
        bool leak = false;
        for (const auto& sg : r.segments) if (sg.hasUserWord && sg.surface.find(L"杏羽") == std::wstring::npos) leak = true;
        Check(ok && !leak, L"hasUserWord is set only on the clause that holds the user word", SegSurfaces(r));

        // (c) a user reading longer than 16 characters
        const std::wstring longKey = L"ぱぴぷぺぽぱぴぷぺぽぱぴぷぺぽぱぴぷぺぽ";
        addUser(longKey, L"PAPIPUPEPO-20");
        in = L"これは" + longKey + L"です"; g_current = in;
        ok = eng.StatDecode(in, r, lat);
        Check(ok && userSegment(r, L"PAPIPUPEPO-20"), L"user word with a 20-character reading is used", ok ? SegSurfaces(r) : L"false");

        // (d) several surfaces registered for one reading: the newest one is used
        addUser(L"ぐるぽんた", L"ぐるぽん太（新）");
        in = L"ぐるぽんたがきた"; g_current = in;
        ok = eng.StatDecode(in, r, lat);
        Check(ok && r.Text().find(L"ぐるぽん太（新）") != std::wstring::npos, L"the most recently registered surface of a reading is used", ok ? SegSurfaces(r) : L"false");

        // (e) removing the user dictionary restores the model's answer
        eng._userDict.clear();
        in = L"きょうはいいてんきです"; g_current = in;
        ok = eng.StatDecode(in, r, lat);
        bool anyUser = false; for (const auto& sg : r.segments) anyUser = anyUser || sg.hasUserWord;
        Check(ok && r.Text() == L"今日はいい天気です" && !anyUser, L"after clearing the user dictionary the model's answer is back", ok ? r.Text() : L"false");

        // (f) learned clauses. Until v1.2.9 a learned text was a word of the lattice and pushed the words of a sentence aside. Since
        // v1.2.10 it corrects the finished clause (ApplyLearned1210, tested in typing_unit.cpp); learn1210 = 0 is the old way.
        eng.NoteDynKeyLen(5);
        eng._learningDict[L"ぐるぽんた"] = { L"グルポン太" };
        in = L"きょうはぐるぽんたにあった"; g_current = in;
        ok = eng.StatDecode(in, r, lat, true);
        Check(ok && r.Text().find(L"グルポン太") == std::wstring::npos, L"a learned text is no word of the lattice (v1.2.10)", ok ? SegSurfaces(r) : L"false");
        eng.SetTuneByName(L"learn1210", 0);
        ok = eng.StatDecode(in, r, lat, true);
        Check(ok && userSegment(r, L"グルポン太") && userWord(r, L"グルポン太", StatLattice::SRC_LEARN), L"... with learn1210 = 0 it is, when enableLearning = true", ok ? SegSurfaces(r) : L"false");
        ok = eng.StatDecode(in, r, lat, false);
        anyUser = false; for (const auto& sg : r.segments) anyUser = anyUser || sg.hasUserWord;
        Check(ok && r.Text().find(L"グルポン太") == std::wstring::npos && !anyUser, L"... and ignored when enableLearning = false", ok ? SegSurfaces(r) : L"false");
        eng._learningDict[L"きょう"] = { L"杏羽" };
        in = L"きょうはいいてんきです"; g_current = in;
        ok = eng.StatDecode(in, r, lat, true);
        Check(ok && userSegment(r, L"杏羽"), L"... and wins against 今日 (learn1210 = 0)", ok ? SegSurfaces(r) : L"false");
        eng.tuneExtra.erase(L"learn1210");
        ok = eng.StatDecode(in, r, lat, true);
        Check(ok && r.Text() == L"今日はいい天気です", L"a learned text does not push 今日 aside (v1.2.10)", ok ? SegSurfaces(r) : L"false");
        // user dictionary beats learning for the same reading
        addUser(L"きょう", L"協（ユーザー）");
        ok = eng.StatDecode(in, r, lat, true);
        Check(ok && r.Text().find(L"協（ユーザー）") != std::wstring::npos, L"user dictionary beats a learned word of the same reading", ok ? SegSurfaces(r) : L"false");
        eng._userDict.clear(); eng._learningDict.clear();
    }

    // ---------------------------------------------------------------- 7. model file validation
    Line(L"== 7. model file validation ==");
    {
        MappedStatDict md;
        Check(!md.Open(dir + L"no_such_file.bin") && !md.IsOpen(), L"Open() of a missing file returns false");
        Check(!md.Open(dir + L"addy_dict.bin") && !md.IsOpen(), L"Open() of another dictionary format (addy_dict.bin) returns false");
        wchar_t self[MAX_PATH] = {}; GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring tmp = self; tmp = tmp.substr(0, tmp.find_last_of(L'\\') + 1) + L"tmp_stat_unit_model.bin";
        // Antivirus scanners open a freshly copied 56 MB file for a moment: share everything and retry.
        auto openRw = [&]() -> HANDLE {
            for (int attempt = 0; attempt < 100; ++attempt) {
                HANDLE h = CreateFileW(tmp.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (h != INVALID_HANDLE_VALUE) return h;
                Sleep(50);
            }
            return INVALID_HANDLE_VALUE;
        };
        size_t infraFail = 0;
        auto writeAt = [&](uint64_t off, const void* data, DWORD len) {
            HANDLE h = openRw();
            if (h == INVALID_HANDLE_VALUE) { ++infraFail; return false; }
            LARGE_INTEGER li; li.QuadPart = (LONGLONG)off; SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
            DWORD wr = 0; BOOL ok = WriteFile(h, data, len, &wr, nullptr);
            // read back
            std::vector<char> back(len); DWORD rd = 0;
            SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
            BOOL ok2 = ReadFile(h, back.data(), len, &rd, nullptr);
            CloseHandle(h);
            bool good = ok && wr == len && ok2 && rd == len && std::memcmp(back.data(), data, len) == 0;
            if (!good) ++infraFail;
            return good;
        };
        if (!CopyFileW((dir + L"addy_stat.bin").c_str(), tmp.c_str(), FALSE)) {
            Check(false, L"temporary copy of the model for the corruption tests", tmp);
        } else {
            SetFileAttributesW(tmp.c_str(), FILE_ATTRIBUTE_NORMAL);
            AddyStatHeader good = {};
            {
                HANDLE h = openRw(); DWORD rd = 0;
                if (h == INVALID_HANDLE_VALUE || !ReadFile(h, &good, sizeof(good), &rd, nullptr) || rd != sizeof(good)) ++infraFail;
                if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            }
            Check(md.Open(tmp) && md.TokenCount() == model.TokenCount(), L"an intact copy of the model opens"); md.Close();
            struct Mut { const wchar_t* name; AddyStatHeader h; };
            std::vector<Mut> muts;
            { Mut m{ L"wrong magic", good }; m.h.magic[0] = 'X'; muts.push_back(m); }
            { Mut m{ L"unknown version", good }; m.h.version = 2; muts.push_back(m); }
            { Mut m{ L"fileSize field mismatch", good }; m.h.fileSize -= 1; muts.push_back(m); }
            { Mut m{ L"posCount too small", good }; m.h.posCount = 100; muts.push_back(m); }
            { Mut m{ L"posCount too large", good }; m.h.posCount = 60000; muts.push_back(m); }
            { Mut m{ L"keyCount = 0", good }; m.h.keyCount = 0; muts.push_back(m); }
            { Mut m{ L"keyCount beyond the file", good }; m.h.keyCount = 0xFFFFFFFFu; muts.push_back(m); }
            { Mut m{ L"tokenCount beyond the file", good }; m.h.tokenCount = 0xFFFFFFFFu; muts.push_back(m); }
            { Mut m{ L"connOffset beyond the file", good }; m.h.connOffset = good.fileSize - 16; muts.push_back(m); }
            { Mut m{ L"rowClassCount = 0", good }; m.h.rowClassCount = 0; muts.push_back(m); }
            { Mut m{ L"rowBits beyond the file", good }; m.h.rowClassCount = 0xFFFFFFFFu; muts.push_back(m); }
            { Mut m{ L"surfPoolOffset beyond the file", good }; m.h.surfPoolOffset = good.fileSize + 2; muts.push_back(m); }
            { Mut m{ L"keyPoolOffset after surfPoolOffset", good }; m.h.keyPoolOffset = good.surfPoolOffset + 2; muts.push_back(m); }
            size_t accepted = 0; std::wstring which;
            for (const auto& m : muts) {
                writeAt(0, &m.h, sizeof(m.h));
                if (md.Open(tmp)) { ++accepted; which += std::wstring(m.name) + L"; "; }
                md.Close();
            }
            Check(accepted == 0 && infraFail == 0, L"Open() rejects every corrupted header",
                  std::to_wstring(muts.size()) + L" mutations, accepted: " + (accepted ? which : L"none") + (infraFail ? L"  (TEST INFRASTRUCTURE: could not rewrite the temporary copy)" : L""));
            writeAt(0, &good, sizeof(good));
            Check(md.Open(tmp), L"the restored header opens again"); md.Close();
            // the optional edge-penalty section (header field 15) pointing outside the file must be ignored or rejected
            {
                AddyStatHeader h2 = good; h2.reserved = good.fileSize - 2;
                writeAt(0, &h2, sizeof(h2));
                bool opened = md.Open(tmp);
                std::wstring v;
                if (opened) {
                    StatLattice lat; StatResult r; std::wstring in = L"きょうはいいてんきです";
                    g_current = L"[edge-penalty offset beyond the file] " + in;
                    if (lat.Build(md, in, {}) && lat.Best(r)) v = Validate(&lat, md, in, r, lat.BestCost());
                }
                Check(v.empty(), L"an edge-penalty offset beyond the file is rejected or ignored (no crash)", opened ? (L"opened; " + v) : L"rejected");
                md.Close();
                h2.reserved = 8; // inside the header itself
                writeAt(0, &h2, sizeof(h2));
                opened = md.Open(tmp);
                if (opened) { StatLattice lat; StatResult r; g_current = L"[edge-penalty offset = 8]"; if (lat.Build(md, L"きょうはいいてんきです", {})) lat.Best(r); }
                Check(true, L"an edge-penalty offset inside the header does not crash", opened ? L"opened" : L"rejected");
                md.Close();
                writeAt(0, &good, sizeof(good));
            }
            // truncated file
            {
                HANDLE h = openRw();
                bool cut = false;
                if (h != INVALID_HANDLE_VALUE) {
                    LARGE_INTEGER li; li.QuadPart = (LONGLONG)good.fileSize / 2; SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
                    cut = SetEndOfFile(h) != 0; CloseHandle(h);
                }
                Check(cut && !md.Open(tmp), L"Open() rejects a truncated file", cut ? L"" : L"TEST INFRASTRUCTURE: could not truncate the temporary copy"); md.Close();
            }
            // Random damage after the header (index, tokens, pools): decoding must neither crash nor produce an
            // inconsistent path. (The answers are garbage; only memory safety and structure are checked.)
            CopyFileW((dir + L"addy_stat.bin").c_str(), tmp.c_str(), FALSE);
            SetFileAttributesW(tmp.c_str(), FILE_ATTRIBUTE_NORMAL);
            Rng rng{ 0xC0FFEEu };
            size_t decodes = 0, badStruct = 0, rounds = 0; std::wstring firstBad;
            for (int round = 0; round < 12; ++round) {
                HANDLE h = openRw();
                if (h == INVALID_HANDLE_VALUE) { ++infraFail; break; }
                for (int k = 0; k < 4000; ++k) {
                    // most of the damage goes into the key index and the token table
                    uint32_t lo = good.keyIndexOffset, hi = (k % 4 == 0) ? good.fileSize - 4 : good.keyPoolOffset;
                    if (round >= 8) { lo = good.rowClassOffset; hi = good.keyIndexOffset; }
                    if (hi <= lo || hi > good.fileSize - 4) continue; // never write past the end of the copy
                    LARGE_INTEGER li; li.QuadPart = lo + rng.Below(hi - lo);
                    SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
                    uint32_t junk = rng.Next(); DWORD wr = 0; WriteFile(h, &junk, (k % 3 == 0) ? 4 : 1, &wr, nullptr);
                }
                CloseHandle(h);
                if (!md.Open(tmp)) { md.Close(); continue; }
                ++rounds;
                StatLattice lat;
                for (const auto& s : kSents) {
                    std::wstring in = s.reading;
                    g_current = L"[damaged model, round " + std::to_wstring(round) + L"] " + in;
                    StatResult r;
                    ++decodes;
                    if (!lat.Build(md, in, {})) continue;
                    if (!lat.Best(r)) continue;
                    std::wstring v = Validate(&lat, md, in, r, lat.BestCost());
                    if (!v.empty()) { ++badStruct; if (firstBad.empty()) firstBad = in + L": " + v; }
                    volatile int c = lat.ConstrainedCost(0, in.size(), r.Text()); (void)c;
                }
                md.Close();
            }
            Check(badStruct == 0 && rounds >= 10, L"a model damaged after the header never crashes the decoder and paths stay consistent",
                  std::to_wstring(rounds) + L" damaged models, " + std::to_wstring(decodes) + L" decodes, " + std::to_wstring(badStruct) + L" inconsistent" + (badStruct ? L"; first: " + firstBad : L""));
            DeleteFileW(tmp.c_str());
        }
        g_current.clear();
    }

    // ---------------------------------------------------------------- 7b. collocation table (v1.2.3)
    Line(L"== 7b. collocation table: lemma rows, modifier form (v1.2.3) ==");
    {
        g_current = L"[collocation table]";
        struct Conj { wchar_t klass; const wchar_t* rest; size_t stem; bool ok; const wchar_t* what; };
        const Conj conj[] = {
            { L'r', L"った", 1, true, L"撮る: とった" },          { L'r', L"らない", 1, true, L"撮る: とらない" },
            { L'r', L"ります", 1, true, L"撮る: とります" },      { L'r', L"りあえず", 1, false, L"とりあえず is not 撮る" },
            { L'r', L"っとく", 1, true, L"撮る: とっとく" },      { L'r', L"っと", 1, false, L"きっと / やっと are adverbs" },
            { L'k', L"く", 1, true, L"向く" },                    { L'k', L"くと", 1, true, L"向くと" },
            { L'k', L"くむ", 1, false, L"むくむ is not 向く" },    { L'k', L"くす", 1, false, L"かくす is not 書く" },
            { L'k', L"けば", 1, true, L"書けば" },                { L'k', L"いた", 1, true, L"書いた" },
            { L'm', L"んだ", 1, true, L"読んだ" },                { L'm', L"んた", 1, false, L"voiced ending needed" },
            { L'i', L"かった", 2, true, L"暑かった" },            { L'i', L"かう", 2, false, L"あつかう is not 暑い" },
            { L'i', L"くて", 2, true, L"暑くて" },                { L'1', L"て", 2, true, L"替えて" },
            { L'1', L"り", 2, false, L"かえり is not 替える" },    { L'1', L"る", 1, true, L"見る" },
            { L'1', L"かけ", 1, false, L"みかけ is not 見る" },   { L'1', L"るく", 1, false, L"みるく is not 見る" },
            { L'w', L"うやく", 1, false, L"ようやく is not 酔う" }, { L'r', L"るべく", 1, false, L"なるべく is not 鳴る" },
            { L'r', L"るべき", 1, true, L"撮るべき" },            { L'r', L"るため", 1, true, L"撮るため" },
            { L'1', L"るのは", 2, true, L"替えるのは" },          { L'1', L"るやす", 2, false, L"はるやすみ-like tails" },
        };
        size_t bad = 0; std::wstring first;
        for (const auto& c : conj) {
            if (CollocationTable::ConjOk(c.klass, c.rest, c.stem) != c.ok) { ++bad; if (first.empty()) first = c.what; }
        }
        Check(bad == 0, L"ConjOk accepts real conjugated endings only", std::to_wstring(sizeof(conj) / sizeof(conj[0])) + L" cases, " + std::to_wstring(bad) + L" wrong" + (bad ? L"; first: " + first : L""));
        Check(CollocationTable::IsGodanPotential(L'k', L"ける") && CollocationTable::IsGodanPotential(L'r', L"れた") &&
              !CollocationTable::IsGodanPotential(L'k', L"けば") && !CollocationTable::IsGodanPotential(L'1', L"ける") &&
              !CollocationTable::IsGodanPotential(L'k', L"いた"),
              L"IsGodanPotential: e-row + る / た (描ける, 撮れた), not the ば form");

        const CollocationTable& ct = CollocationTable::Get();
        std::wstring out; size_t rest = 0;
        bool hit = ct.DecideSecond(L"会場は", L"おさえてあります", out, &rest, true);
        Check(hit && out == L"押さえてあります" && rest == 5, L"lemma row, relaxed particle: 会場は|おさえてあります -> 押さえてあります",
              (hit ? out : std::wstring(L"(no row)")) + L"  rest=" + std::to_wstring(rest));
        out.clear(); hit = ct.DecideSecond(L"写真を", L"とりました", out, &rest);
        Check(hit && out == L"撮りました", L"写真を|とりました -> 撮りました", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideSecond(L"足が", L"むくむ", out, &rest);
        Check(!hit || out == L"むくむ", L"足が|むくむ is not a form of 向く", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideSecond(L"絵を", L"かける", out, &rest);
        Check(!hit || out != L"描ける", L"after を the reading かける is not the potential form 描ける", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideSecond(L"人員配置に", L"ついて", out, &rest);
        Check(!hit, L"配置に|ついて stays the particle について", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideFirst(L"かたは", L"おもしろいと", out);
        Check(!hit, L"relaxed particles go through the lemma row: かたは|おもしろいと is not 肩が重い", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideFirst(L"かたが", L"おもくて", out);
        Check(hit && out == L"肩が", L"かたが|おもくて -> 肩が", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideByModifiedNoun(L"とまった", L"やどは", out, &rest);
        Check(hit && out == L"泊まった", L"modifier form: とまった|やどは -> 泊まった", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideByModifiedNoun(L"いった", L"あと", out, &rest);
        Check(!hit, L"modifier form: a formal noun decides nothing (いった|あと)", hit ? out : std::wstring(L"(no row)"));
        out.clear(); hit = ct.DecideByModifiedNoun(L"たたんだ", L"あと", out, &rest);
        Check(!hit, L"modifier form: たたんだ|あと is not 絶たん + だ", hit ? out : std::wstring(L"(no row)"));
        g_current.clear();
    }

    // ---------------------------------------------------------------- 7c. v1.2.4: sentence rules, notation, Kana numerals
    Line(L"== 7c. v1.2.4: round-5 grammar rules, notation preferences, Kana numerals ==");
    {
        // The same steps as the Space key: clauses of the whole reading, then each clause with the text before it.
        auto sentence = [&](const std::wstring& kana) {
            g_current = kana;
            std::wstring out, ctx = eng.leftText; // (v1.2.10: the text committed before, as the engine server passes it)
            const auto segs = eng.SegmentIntoClauses(kana, false);
            for (size_t i = 0; i < segs.size(); ++i) {
                const auto& sg = segs[i];
                auto c = eng.Convert(sg, sg, false, false, 9, true, false, false, true, ctx, i);
                const std::wstring top = c.empty() ? sg : c[0].text;
                if (!c.empty()) ctx = c[0].text;
                out += top;
            }
            return out;
        };
        struct Case { const wchar_t* kana; const wchar_t* want; const wchar_t* what; const wchar_t* also = nullptr; };
        const Case cases[] = {
            { L"おちゃかみずにしてください", L"お茶か水にしてください", L"G43 lone か between nouns is the particle" },
            { L"おやすみちゅうにすみません", L"お休み中にすみません", L"G44 …中に, not 中二" },
            { L"ざいこがあわない", L"在庫が合わない", L"G45 thing が + あわない is 合わない" },
            { L"げんかんにかぎをおいたら、わすれなくなった", L"玄関に鍵を置いたら、忘れなくなった", L"G46 を + おいたら is 置いたら" },
            { L"ほんやによって、ざっしをかった", L"本屋に寄って、雑誌を買った", L"G47 place + によって、 is 寄って" },
            { L"みせによってねだんがちがう", L"店によって値段が違う", L"G47 keeps the particle によって when things differ" },
            { L"そのけん、しょうちしました", L"その件、承知しました", L"G52 その + けん is 件" },
            { L"こんきのもくひょうにはとどきません", L"今期の目標には届きません", L"G55 今期 in business talk" },
            { L"ゆうびんきょくはよるしちじまであいている", L"郵便局は夜七時まで開いている", L"G58 …まで + あいている is 開いている" },
            { L"あみものにはまってる", L"編み物にはまってる", L"notation: はまる in Hiragana" },
            { L"ひっこしさきがきまった", L"引っ越し先が決まった", L"notation: 引っ越し with okurigana" },
            { L"ここからくるまでにじかんです", L"ここから車で二時間です", L"Kana numerals: に = 二 after で", L"ここから車で2時間です" },
            { L"びーるをにほんください", L"ビールを二本ください", L"Kana numerals: を + にほん + ください is 二本" },
            { L"じゅうにがつにじゅうくにちからやすみです", L"十二月二十九日から休みです", L"Kana numerals: a date" },
            { L"じゅんびにじかんがかかる", L"準備に時間がかかる", L"Kana numerals: に + 時間 stays the particle" },
            { L"うけつけはにかいです", L"受付は二階です", L"Kana numerals: 階 with a place" },
            { L"むしばがにほんみつかった", L"虫歯が二本見つかった", L"Kana numerals: が + にほん + 見つかった is 二本, not 日本" },
            { L"ひるやすみにじゅうごふんだけめをとじる", L"昼休みに十五分だけ目を閉じる", L"Kana numerals: noun + に + 十五分 keeps the particle" },
            { L"ごしょうかいにあずかりましたたなかです", L"ご紹介にあずかりました田中です", L"G63 ご紹介にあずかり in Hiragana" },
            { L"ぜんしょくではぎんこうにごねんかんつとめておりました", L"前職では銀行に五年間勤めておりました", L"G66 organisation に + つとめ is 勤め" },
            { L"えあこんのききがわるい", L"エアコンの効きが悪い", L"G68 の + きき + が悪い is 効き" },
            { L"のーとかして", L"ノート貸して", L"G69 ノート + かして is 貸して" },
            { L"らいしゅうはきゅうこうです", L"来週は休講です", L"G70 きゅうこうです is 休講" },
            { L"ひはやくにじかんごにけしとめられた", L"火は約二時間後に消し止められた", L"G73 ひは in a fire report is 火は" },
            { L"このみちであってる？", L"この道で合ってる？", L"G79 で + あってる is 合ってる" },
            { L"がちゃでばくしした", L"ガチャで爆死した", L"sentence-initial がちゃ is ガチャ" },
            { L"へいわきねんこうえんのちかくでおりた", L"平和記念公園の近くで降りた", L"data: 平和 + きねん stays 記念" },
        };
        for (const auto& c : cases) {
            const std::wstring got = sentence(c.kana);
            const bool good = got == c.want || (c.also && got == c.also);
            Check(good, c.what, std::wstring(c.kana) + L" -> " + got + (good ? L"" : std::wstring(L"   (want ") + c.want + L")"));
        }
        // v1.2.5: round-6 rules (G83-G95), notation, Kana numerals, collocation data
        Line(L"== 7d. v1.2.5: round-6 grammar rules, notation, Kana numerals, collocations ==");
        const Case cases125[] = {
            { L"なにをいってもむだだ", L"何を言っても無駄だ", L"G83 を + いっても is 言っても" },
            { L"しつれいなことをいってしまった", L"失礼なことを言ってしまった", L"G83 ことを + いって is 言って" },
            { L"はじめてさんかしました", L"初めて参加しました", L"G84 sentence-initial はじめて is 初めて" },
            { L"じむにかよいはじめてさんかげつ", L"ジムに通い始めて三か月", L"G84 verb stem + はじめて stays 始めて" },
            { L"ねんのためかくにんしてください", L"念のため確認してください", L"G87 念のため" },
            { L"おおやさんにれんらくした", L"大家さんに連絡した", L"G89 おおやさん is 大家さん" },
            { L"おしのらいぶにいく", L"推しのライブに行く", L"G86 おしの is 推しの" },
            { L"ちちがなくなってごねんになる", L"父が亡くなって五年になる", L"G94 family が + なくなって is 亡くなって" },
            { L"ねんざしたあしがいたい", L"ねんざした足が痛い", L"notation: ねんざ / 捻挫 (both everyday Kanji since 2010)", L"捻挫した足が痛い" },
            { L"ぽいんとがたまった", L"ポイントがたまった", L"notation: たまる in Hiragana" },
            { L"こめをにごうたいた", L"米を二合炊いた", L"Kana numerals: 米 + にごう is 二合" },
            { L"えいがをにほんみた", L"映画を二本見た", L"Kana numerals: を + にほん + 見た is 二本" },
            { L"ばらのせんていをした", L"バラの剪定をした", L"data: バラ + 剪定" },
        };
        for (const auto& c : cases125) {
            const std::wstring got = sentence(c.kana);
            const bool good = got == c.want || (c.also && got == c.also);
            Check(good, c.what, std::wstring(c.kana) + L" -> " + got + (good ? L"" : std::wstring(L"   (want ") + c.want + L")"));
        }
        // v1.2.6: G96 / G97, notation rows, collocation data
        Line(L"== 7e. v1.2.6: G96 / G97, notation, collocations ==");
        const Case cases126[] = {
            { L"こまめにぬりなおすのがよい", L"こまめに塗り直すのがよい", L"G96 のが + よい in Hiragana" },
            { L"ごつごうのよいひにちをおしえてください", L"ご都合の良い日にちを教えてください", L"G96 都合の + 良い / よい", L"ご都合のよい日にちを教えてください" },
            { L"さんぽをつづけたかいがあった", L"散歩を続けたかいがあった", L"G97 た + かいがあった" },
            { L"すなはまでかいがらをひろった", L"砂浜で貝殻を拾った", L"G97 does not touch 貝殻" },
            { L"あるくのがつらかった", L"歩くのがつらかった", L"notation: つらい in Hiragana" },
            { L"おかげさまでぶじにおわりました", L"おかげさまで無事に終わりました", L"notation: おかげさま" },
            { L"たなおろしはげつまつです", L"棚卸しは月末です", L"notation: 棚卸し is not doubled" },
            { L"ちゅうしゃけんをていじしてください", L"駐車券を提示してください", L"data: 駐車券 + 提示" },
            { L"どうきとらーめんをたべにいった", L"同期とラーメンを食べに行った", L"data: 同期 + と" },
            { L"かぜぐすりがよくきいた", L"風邪薬がよく効いた", L"data: 風邪薬 + 効く" },
        };
        for (const auto& c : cases126) {
            const std::wstring got = sentence(c.kana);
            const bool good = got == c.want || (c.also && got == c.also);
            Check(good, c.what, std::wstring(c.kana) + L" -> " + got + (good ? L"" : std::wstring(L"   (want ") + c.want + L")"));
        }
        // v1.2.10: words typed alone, the usage table, the text committed before
        Line(L"== 7f. v1.2.10: usage table, words typed alone, text before ==");
        Check(eng._mappedUse.IsOpen() && eng._mappedUse.Count() > 1000000, L"addy_use.bin is open next to the model", std::to_wstring(eng._mappedUse.Count()) + L" strings");
        const Case cases1210[] = {
            { L"びざ", L"ビザ", L"alone: a loanword, not its Kana look-alike" },
            { L"ぱす", L"パス", L"alone: a loanword" },
            { L"うぃんどうず", L"Windows", L"alone: a curated Latin name stays" },
            { L"くろーど", L"Claude", L"alone: a curated Latin name stays" },
            { L"にほんがわ", L"日本側", L"alone: noun + suffix" },
            { L"にほんし", L"日本史", L"alone: noun + suffix" },
            { L"えんじょ", L"援助", L"alone: an everyday word before a buzzword" },
            { L"かせん", L"河川", L"alone: an everyday word before a net name" },
            { L"はちまんぐう", L"八幡宮", L"alone: a dictionary word" },
            { L"ぬれぎぬ", L"濡れ衣", L"alone: a dictionary word keeps its Kanji" },
            { L"ちょうねくたい", L"蝶ネクタイ", L"alone: a dictionary word keeps its Kanji" },
            { L"おとなり", L"お隣", L"alone: no doubled okurigana" },
            { L"じしん", L"地震", L"alone: the commonest word of the reading" },
            { L"かみ", L"紙", L"alone: the commonest word of the reading" },
            { L"さん", L"三", L"alone: the numeral" },
            { L"でーたいこう", L"データ移行", L"a noun, not データ行こう" },
            { L"からおけいこう", L"カラオケ行こう", L"... and the verb where it is one" },
            { L"びょういんのくすりをのむ", L"病院の薬を飲む", L"usage: 薬を + 飲む" },
            { L"あおはるをみた", L"アオハルを見た", L"usage: a curated new word stays in a sentence" },
            { L"きょうはぐーぐるまっぷのはなしをした", L"今日はGoogleマップの話をした", L"usage: a curated Latin name stays in a sentence" },
            { L"ないしょくをしている", L"内職をしている", L"usage: a word the texts hardly show stays whole" },
            { L"えんが", L"円が", L"alone: not 塩, a common word that is hardly ever read えん" },
            { L"つるを", L"鶴を", L"alone: not 弦, which is mostly read げん" },
            { L"ひとめで", L"一目で", L"alone: not 人目" },
            { L"ゆうべは", L"ゆうべは", L"alone: ゆうべ stays (昨夜 is typed さくや)" },
            { L"ゆうべのかぜすごかったね", L"ゆうべの風すごかったね", L"... and in a sentence" },
            { L"さくやはありがとうございました", L"昨夜はありがとうございました", L"... さくや is 昨夜" },
        };
        for (const auto& c : cases1210) {
            const std::wstring got = sentence(c.kana);
            const bool good = got == c.want || (c.also && got == c.also);
            Check(good, c.what, std::wstring(c.kana) + L" -> " + got + (good ? L"" : std::wstring(L"   (want ") + c.want + L")"));
        }
        const auto after = [&](const wchar_t* left, const wchar_t* kana) { eng.leftText = left; const std::wstring s = sentence(kana); eng.leftText.clear(); return s; };
        const std::wstring p1 = after(L"田中", L"さん"), p2 = after(L"第", L"さん"), p3 = sentence(L"さん");
        Check(p1 == L"さん" && p2 == L"三" && p3 == L"三", L"text before: 田中|さん, 第|三; nothing is left over for the next conversion", p1 + L" / " + p2 + L" / " + p3);
        // Clauses (clause1210): the pieces the arrow keys move over. The text is the same with and without it.
        const auto cut = [&](const wchar_t* kana) {
            std::wstring s;
            for (const auto& c : eng.SegmentIntoClauses(kana, false)) { if (!s.empty()) s += L'|'; s += c; }
            return s;
        };
        struct { const wchar_t* want; const wchar_t* what; } cuts1210[] = {
            { L"こうじは|さんかげつ|かかる", L"clauses: 三か月 is one" },
            { L"にかいの|へやを|つかう", L"clauses: 二階の" },
            { L"かいぎは|ごじまでです", L"clauses: 五時までです" },
            { L"こんげつまつまでに|だす", L"clauses: a noun and its particles" },
            { L"やまださんは|くるの", L"clauses: a name and さんは" },
            { L"ひとりずつ|ならんで", L"clauses: 一人ずつ" },
            { L"なに|きて|いこうかな", L"clauses: 何|着て is no number with a counter" },
            { L"だい|さん|げつようびは|きゅうかんびです", L"clauses: 第三|月曜日 neither" },
            { L"あした|ちゃんと|あやまろう", L"clauses: 明日|ちゃんと is not ちゃん + と" },
            { L"ろくじかん|いじょう|あけて|のむ", L"clauses: 以上 stays, the rules for 空ける look for it" },
            { L"したのに", L"clauses: typed alone, したのに is one clause (v1.2.10: した|のに)" },
        };
        for (const auto& c : cuts1210) {
            std::wstring kana = c.want;
            kana.erase(std::remove(kana.begin(), kana.end(), L'|'), kana.end());
            const std::wstring got = cut(kana.c_str());
            Check(got == c.want, c.what, got + (got == c.want ? L"" : std::wstring(L"   (want ") + c.want + L")"));
        }
        {
            const std::wstring joined = cut(L"えきいんさんにきいた");
            eng._userDict[L"えきいん"].push_back(CandidateItem{ L"駅員", L"テスト", true, false, false, false });
            const std::wstring kept = cut(L"えきいんさんにきいた");
            eng._userDict.erase(L"えきいん");
            Check(joined == L"えきいんさんに|きいた" && kept == L"えきいん|さんに|きいた", L"clauses: a word the user registered keeps its own", joined + L" / " + kept);
        }
        {
            DictionaryEngine plain; // without the statistical model nothing of v1.2.10 is on
            plain.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin");
            Check(!plain._mappedUse.IsOpen() && !plain.CuratedOn(1), L"without addy_stat.bin the usage table and the v1.2.10 rules are off");
        }
    }

    // ---------------------------------------------------------------- 7g. usage table file validation (v1.2.10)
    Line(L"== 7g. v1.2.10: usage table file validation ==");
    {
        const std::wstring real = dir + L"addy_use.bin";
        AddyUsageTable ut;
        Check(!ut.Open(dir + L"no_such_file.bin") && !ut.IsOpen() && ut.Cost(L"今日は晴れ") == 0.0 && ut.Together(L"今日は晴れ") == 0.0 && ut.Rare(L"塩", L"えん") == 0, L"a missing table: Open() returns false, Cost(), Together() and Rare() are 0");
        Check(!ut.Open(dir + L"addy_dict.bin") && !ut.IsOpen(), L"another file format is rejected");
        Check(ut.Open(real) && ut.Cost(L"薬を飲む") < ut.Cost(L"薬を呑む") && ut.Cost(L"") < 20.0, L"the shipped table opens and finds 薬を飲む more usual than 薬を呑む");
        Check(ut.Rare(L"塩", L"えん") > 500 && ut.Rare(L"塩", L"しお") == 0 && ut.Rare(L"弦", L"つる") > ut.Rare(L"弦", L"げん") && ut.Rare(L"今日", L"きょう") == 0 && ut.Rare(L"", L"") == 0, L"... 塩 is rarely read えん, 弦 rarely つる",
              std::to_wstring(ut.Rare(L"塩", L"えん")) + L" / " + std::to_wstring(ut.Rare(L"弦", L"つる")));
        ut.Close();
        std::ifstream f(real.c_str(), std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        AddyUsageTable::Header good = {};
        if (bytes.size() > sizeof(good)) std::memcpy(&good, bytes.data(), sizeof(good));
        wchar_t self[MAX_PATH] = {}; GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring tmp = self; tmp = tmp.substr(0, tmp.find_last_of(L'\\') + 1) + L"tmp_stat_unit_use.bin";
        auto write = [&](const std::string& data) {
            for (int attempt = 0; attempt < 100; ++attempt) { // (a virus scanner may hold a fresh file for a moment)
                std::ofstream o(tmp.c_str(), std::ios::binary | std::ios::trunc);
                if (o && o.write(data.data(), (std::streamsize)data.size())) return true;
                Sleep(50);
            }
            return false;
        };
        struct Mut { const wchar_t* name; AddyUsageTable::Header h; };
        std::vector<Mut> muts;
        const float nan = std::numeric_limits<float>::quiet_NaN();
        { Mut m{ L"wrong magic", good }; m.h.magic[0] = 'X'; muts.push_back(m); }
        { Mut m{ L"unknown version", good }; m.h.version = 2; muts.push_back(m); }
        { Mut m{ L"order 1", good }; m.h.order = 1; muts.push_back(m); }
        { Mut m{ L"order 9", good }; m.h.order = 9; muts.push_back(m); }
        { Mut m{ L"slots 0", good }; m.h.slots = 0; muts.push_back(m); }
        { Mut m{ L"slots beyond the file", good }; m.h.slots = 0xFFFFFFFFu; muts.push_back(m); }
        { Mut m{ L"no free slot", good }; m.h.count = good.slots; muts.push_back(m); }
        { Mut m{ L"pair slots 0", good }; m.h.pairSlots = 0; muts.push_back(m); }
        { Mut m{ L"pair slots beyond the file", good }; m.h.pairSlots = 0xFFFFFFFFu; muts.push_back(m); }
        { Mut m{ L"no free pair slot", good }; m.h.pairCount = good.pairSlots; muts.push_back(m); }
        { Mut m{ L"reading slots 0", good }; m.h.rareSlots = 0; muts.push_back(m); }
        { Mut m{ L"reading slots beyond the file", good }; m.h.rareSlots = 0xFFFFFFFFu; muts.push_back(m); }
        { Mut m{ L"cost unit 0", good }; m.h.costUnit = 0.0f; muts.push_back(m); }
        { Mut m{ L"cost unit not a number", good }; m.h.costUnit = nan; muts.push_back(m); }
        { Mut m{ L"unknown cost not a number", good }; m.h.unknown = nan; muts.push_back(m); }
        { Mut m{ L"pair unit negative", good }; m.h.pairUnit = -1.0f; muts.push_back(m); }
        size_t accepted = 0, unwritten = 0; std::wstring which;
        for (const auto& m : muts) {
            std::string b = bytes; std::memcpy(&b[0], &m.h, sizeof(m.h));
            if (!write(b)) { ++unwritten; continue; }
            if (ut.Open(tmp)) { ++accepted; which += std::wstring(m.name) + L"; "; }
            ut.Close();
        }
        Check(accepted == 0 && unwritten == 0, L"Open() rejects every corrupted header", std::to_wstring(muts.size()) + L" mutations, accepted: " + (accepted ? which : L"none") + (unwritten ? L"  (could not write the temporary copy)" : L""));
        Check(write(bytes.substr(0, bytes.size() / 2)) && !ut.Open(tmp), L"Open() rejects a truncated table"); ut.Close();
        {   // v1.2.11: the header of the ranker and the factors for single clauses
            AddyUsageTable::RankHeader rk;
            AddyUsageTable::SoloHeader so;
            const size_t soAt = bytes.size() - sizeof(so);
            std::memcpy(&rk, bytes.data() + sizeof(good), sizeof(rk));
            std::memcpy(&so, bytes.data() + soAt, sizeof(so));
            Check(good.version == 6 && rk.weightCount > 100000 && rk.classCount > 10000 && rk.unitCount > 10000 && rk.solo == 1, L"v1.2.11: the shipped table has word units, classes, weights and the factors for single clauses",
                  std::to_wstring(rk.unitCount) + L" units, " + std::to_wstring(rk.classCount) + L" with classes, " + std::to_wstring(rk.weightCount) + L" weights");
            struct Mut6 { const wchar_t* name; AddyUsageTable::RankHeader k; AddyUsageTable::SoloHeader s; };
            std::vector<Mut6> more;
            { Mut6 m{ L"unit slots 0", rk, so }; m.k.unitSlots = 0; more.push_back(m); }
            { Mut6 m{ L"unit slots beyond the file", rk, so }; m.k.unitSlots = 0xFFFFFFFFu; more.push_back(m); }
            { Mut6 m{ L"no free unit slot", rk, so }; m.k.unitCount = rk.unitSlots; more.push_back(m); }
            { Mut6 m{ L"weight slots too few", rk, so }; m.k.weightSlots = 3; more.push_back(m); }
            { Mut6 m{ L"weight slots beyond the file", rk, so }; m.k.weightSlots = 0xFFFFFFFFu; more.push_back(m); }
            { Mut6 m{ L"no free weight slot", rk, so }; m.k.weightCount = rk.weightSlots; more.push_back(m); }
            { Mut6 m{ L"class slots beyond the file", rk, so }; m.k.classSlots = 0xFFFFFFFFu; more.push_back(m); }
            { Mut6 m{ L"no free class slot", rk, so }; m.k.classCount = rk.classSlots; more.push_back(m); }
            { Mut6 m{ L"weight unit 0", rk, so }; m.k.weightUnit = 0.0f; more.push_back(m); }
            { Mut6 m{ L"theta not a number", rk, so }; m.k.theta = nan; more.push_back(m); }
            { Mut6 m{ L"factor negative", rk, so }; m.k.capped = -1.0f; more.push_back(m); }
            { Mut6 m{ L"single clauses: unknown kind", rk, so }; m.k.solo = 7; more.push_back(m); }
            { Mut6 m{ L"single clauses: theta not a number", rk, so }; m.s.theta = nan; more.push_back(m); }
            { Mut6 m{ L"single clauses: factor too large", rk, so }; m.s.capped = 1e9f; more.push_back(m); }
            size_t taken = 0; std::wstring names;
            for (const auto& m : more) {
                std::string b = bytes;
                std::memcpy(&b[sizeof(good)], &m.k, sizeof(m.k));
                std::memcpy(&b[soAt], &m.s, sizeof(m.s));
                if (!write(b) || ut.Open(tmp)) { ++taken; names += std::wstring(m.name) + L"; "; }
                ut.Close();
            }
            Check(taken == 0, L"v1.2.11: Open() rejects every corrupted second header", std::to_wstring(more.size()) + L" mutations, accepted: " + (taken ? names : L"none"));
        }
        Check(write(bytes.substr(0, 20)) && !ut.Open(tmp), L"Open() rejects a file shorter than its header"); ut.Close();
        // Damage after the header: the answers are garbage, but every decode ends, quickly, with a consistent path.
        Rng rng{ 0xBADF00Du };
        size_t decodes = 0, bad = 0; std::wstring first;
        const auto t0 = std::chrono::high_resolution_clock::now();
        for (int round = 0; round < 4; ++round) {
            std::string b = bytes;
            const size_t from = sizeof(good) + sizeof(AddyUsageTable::RankHeader), to = b.size() - sizeof(AddyUsageTable::SoloHeader); // (the headers of v1.2.11 are checked below)
            if (round < 3) for (int k = 0; k < 200000; ++k) b[from + rng.Below((uint32_t)(to - from))] = (char)rng.Next();
            else for (size_t k = from; k < to; ++k) b[k] = (char)(1 + rng.Below(255)); // not one free entry left
            eng._mappedUse.Close(); // (an open table cannot be overwritten)
            if (!write(b) || !eng._mappedUse.Open(tmp)) { ++bad; if (first.empty()) first = L"round " + std::to_wstring(round) + L": not opened"; continue; }
            for (const auto& s : kSents) {
                const std::wstring in = s.reading;
                g_current = L"[damaged usage table, round " + std::to_wstring(round) + L"] " + in;
                StatResult r; StatLattice lat;
                ++decodes;
                if (!eng.StatDecode(in, r, lat, false) || !Validate(&lat, model, in, r, r.cost).empty()) { ++bad; if (first.empty()) first = in; }
            }
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
        Check(bad == 0 && ms < 60000.0, L"a table damaged after the header (also without a free entry) neither crashes nor hangs the decoder",
              std::to_wstring(decodes) + L" decodes in " + std::to_wstring((int)ms) + L" ms, " + std::to_wstring(bad) + L" bad" + (bad ? L"; first: " + first : L""));
        Check(eng._mappedUse.Open(real), L"the shipped table opens again");
        DeleteFileW(tmp.c_str());
        g_current.clear();
    }

    // ---------------------------------------------------------------- 8. timing
    Line(L"== 8. timing ==");
    {
        const std::wstring in = L"きょうはてんきがいいのでともだちとこうえんでさんぽしてからかいものにいきました";
        g_current = in;
        StatResult r; StatLattice lat;
        eng.StatDecode(in, r, lat);
        const int kIter = 1000;
        auto t0 = std::chrono::high_resolution_clock::now();
        size_t sink = 0;
        for (int i = 0; i < kIter; ++i) { StatResult rr; StatLattice fresh; eng.StatDecode(in, rr, fresh); sink += rr.words.size(); }
        auto t1 = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < kIter; ++i) { StatResult rr; eng.StatDecode(in, rr, lat); sink += rr.words.size(); }
        auto t2 = std::chrono::high_resolution_clock::now();
        const double msFresh = std::chrono::duration<double, std::milli>(t1 - t0).count() / kIter;
        const double msReuse = std::chrono::duration<double, std::milli>(t2 - t1).count() / kIter;
        std::wstring worst; while (worst.size() < StatLattice::kMaxReading) worst += in; worst.resize(StatLattice::kMaxReading);
        g_current = worst;
        auto t3 = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < 200; ++i) { StatResult rr; eng.StatDecode(worst, rr, lat); sink += rr.words.size(); }
        auto t4 = std::chrono::high_resolution_clock::now();
        const double msWorst = std::chrono::duration<double, std::milli>(t4 - t3).count() / 200;
        eng.StatDecode(worst, r, lat);
        const size_t worstNodes = lat.NodeCount();
        eng.StatDecode(in, r, lat);
        auto t5 = std::chrono::high_resolution_clock::now();
        volatile int cc = 0;
        for (int i = 0; i < kIter; ++i) cc = lat.ConstrainedCost(0, in.size(), L"今日は天気がいいので友達と公園で散歩してから買い物に行きました");
        auto t6 = std::chrono::high_resolution_clock::now();
        const double msCons = std::chrono::duration<double, std::milli>(t6 - t5).count() / kIter;
        wchar_t b[512];
        swprintf(b, 512, L"%zu kana, %zu lattice nodes: fresh lattice %.4f ms, reused lattice %.4f ms per StatDecode (1,000 iterations); result: %ls",
                 in.size(), lat.NodeCount(), msFresh, msReuse, r.Text().c_str());
        Check(msFresh < 5.0 && msReuse < 5.0, L"StatDecode of a ~40-kana sentence averages under 5 ms", b);
        swprintf(b, 512, L"%zu kana, %zu lattice nodes: %.4f ms per StatDecode (200 iterations); whole-sentence ConstrainedCost on the 39-kana lattice: %.4f ms (cost %d, sink %zu)",
                 worst.size(), worstNodes, msWorst, msCons, (int)cc, sink);
        Check(msWorst < 20.0, L"StatDecode of a kMaxReading-long reading averages under 20 ms", b);
    }

    Line(L"");
    Line(L"SUMMARY: " + std::to_wstring(g_pass) + L" passed, " + std::to_wstring(g_fail) + L" failed");
    printf("stat_unit: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
