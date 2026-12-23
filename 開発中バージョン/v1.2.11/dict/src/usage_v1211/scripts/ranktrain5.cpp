// ranktrain <folder of rankdata.py> <out folder or -> key=value ... : fits the ranker (RankModel.h) by maximum likelihood of the right renderings (log-linear model, AdaGrad)
//   train=<sets> all sets of the training data; loso=1: one more model without each of them (<out>\<set>.w), else only <out>\all.w
//   eval=name:set+set,... (sets not in train; with loso=1 also "own": every training set by the model without it)
//   epochs=4 lr=0.05 l2=0 l1=0 tw=4 (weight of the sets d*) minc=2 (a feature has to occur in that many sentences) avg=1 (average of the weights from epoch `from` on) threads=12
//   .w: 7 floats (cost, characters, rare, own, pairs, words, 0), uint32 n, n * (uint64 feature, float weight)
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <map>
#include <algorithm>
#include <fstream>
#include <cstdint>
#include <random>
#include <thread>
#include <atomic>
#include <mutex>
using namespace std;
static map<string, string> opt;
static double num(const char* k, double d) { auto i = opt.find(k); return i == opt.end() ? d : atof(i->second.c_str()); }
static string str(const char* k, const char* d) { auto i = opt.find(k); return i == opt.end() ? d : i->second; }
static vector<string> split(const string& s, char c) { vector<string> v; if (s.empty()) return v; size_t p = 0; while (true) { size_t q = s.find(c, p); v.push_back(s.substr(p, q == string::npos ? q : q - p)); if (q == string::npos) break; p = q + 1; } return v; }
static const int ND = 12; // six for a sentence, six for one clause on its own (its fifth number: the characters' cost as a whole sentence)
struct Path { float x[ND]; bool ok; uint32_t at; uint16_t n; };
struct Sent { uint32_t at; uint16_t n; bool now, use; };
struct Set { string name; vector<Sent> s; vector<Path> p; vector<uint64_t> f; vector<int32_t> id; };
struct Model { vector<float> w; double a[ND]; };
static string group(const string& s) { return s[0] != 'g' && s[0] != 'h' && s[0] != 'a' && s[0] != 'n' && s[0] != 'w' ? s : s[1] == 'd' || s[1] == 'p' ? s.substr(1) : "f" + s.substr(1); }
int main(int argc, char** argv) {
    for (int i = 3; i < argc; ++i) { string s = argv[i]; size_t e = s.find('='); opt[s.substr(0, e)] = s.substr(e + 1); }
    const string dir = argv[1], out = argv[2]; vector<string> train = split(str("train", "f0,f1,f2,f3,f4,f5,f6,f7,f8,f9,d2,d3,d4,d5,d6,d7,d8,d9,d10,d11"), ','); vector<pair<string, vector<string>>> eval;
    for (auto& e : split(str("eval", "dev:d12+p2,d13:d13"), ',')) { size_t t = e.find(':'); eval.emplace_back(e.substr(0, t), split(e.substr(t + 1), '+')); }
    vector<Set> sets; map<string, int> at; for (auto& t : train) { at[t] = (int)sets.size(); sets.emplace_back(); sets.back().name = t; } for (auto& e : eval) for (auto& t : e.second) if (!at.count(t)) { at[t] = (int)sets.size(); sets.emplace_back(); sets.back().name = t; }
    const int cores = (int)num("threads", 12); atomic<int> next(0);
    const auto parallel = [&](int n, auto f) { next = 0; vector<thread> th; for (int t = 0; t < min(cores, n); ++t) th.emplace_back([&] { for (int k; (k = next++) < n;) f(k); }); for (auto& t : th) t.join(); };
    parallel((int)sets.size(), [&](int k) { Set& s = sets[(size_t)k]; ifstream b(dir + "\\" + s.name + ".bin", ios::binary), o(dir + "\\" + s.name + ".ok", ios::binary); string l;
        while (getline(o, l)) { uint16_t n = 0; b.read((char*)&n, 2); if (!b) { printf("short file %s\n", s.name.c_str()); exit(1); } Sent x{ (uint32_t)s.p.size(), n, l[0] == '1', false }; bool good = false, bad = false; if (l.size() != n + 2u) { printf("%s: files differ\n", s.name.c_str()); exit(1); }
            for (int i = 0; i < n; ++i) { Path p; b.read((char*)p.x, sizeof p.x); for (int q = 0; q < 11; ++q) if (q != 4 && q != 5) p.x[q] /= 500.f; b.read((char*)&p.n, 2); p.at = (uint32_t)s.f.size(); s.f.resize(s.f.size() + p.n); b.read((char*)(s.f.data() + p.at), 8 * p.n); p.ok = l[2 + i] == '1'; (p.ok ? good : bad) = true; s.p.push_back(p); }
            x.use = good && bad; s.s.push_back(x); } });
    // the features that occur in enough training sentences
    unordered_map<uint64_t, int32_t> number; { const int mc = (int)num("minc", 2); unordered_map<uint64_t, pair<int, int>> m; int no = 0; for (auto& t : train) { Set& s = sets[(size_t)at[t]]; for (auto& x : s.s) { ++no; if (!x.use) continue; for (int i = 0; i < x.n; ++i) { const Path& p = s.p[x.at + i]; for (int q = 0; q < p.n; ++q) { auto& e = m[s.f[p.at + q]]; if (e.second != no) { e.second = no; ++e.first; } } } } }
        for (auto& e : m) if (e.second.first >= mc) number.emplace(e.first, (int32_t)number.size()); }
    const size_t NF = number.size(); parallel((int)sets.size(), [&](int k) { Set& s = sets[(size_t)k]; s.id.resize(s.f.size()); for (size_t i = 0; i < s.f.size(); ++i) { auto e = number.find(s.f[i]); s.id[i] = e == number.end() ? -1 : e->second; } vector<uint64_t>().swap(s.f); });
    vector<uint64_t> name(NF); for (auto& e : number) name[(size_t)e.second] = e.first; unordered_map<uint64_t, int32_t>().swap(number);
    printf("%zu sets, %zu features\n", sets.size(), NF); fflush(stdout);
    const double lr = num("lr", 0.05), l1 = num("l1", 0), l2 = num("l2", 0), lrd = num("lrd", 0.01); const int epochs = (int)num("epochs", 4), tw = (int)num("tw", 4), from = (int)num("from", 2); const bool avg = num("avg", 1) != 0; const double margin = num("margin", 0), drop = num("drop", 0); const uint32_t dropAt = (uint32_t)(drop * 4294967296.0);
    const auto score = [](const Model& m, const Set& s, const Path& p) { double v = 0; for (int i = 0; i < ND; ++i) v += m.a[i] * p.x[i]; const int32_t* f = s.id.data() + p.at; for (int q = 0; q < p.n; ++q) if (f[q] >= 0) v += m.w[(size_t)f[q]]; return v; };
    struct Count { int right = 0, now = 0, total = 0, nl = 0; double ll = 0; void add(const Count& c) { right += c.right; now += c.now; total += c.total; nl += c.nl; ll += c.ll; } };
    const auto test = [&](const Model& m, const Set& s) { Count c; for (auto& x : s.s) { ++c.total; c.now += x.now; bool ok = x.now; if (x.n) { double best = -1e18, za = 0, zg = 0; static thread_local vector<double> sc; sc.resize(x.n); for (int i = 0; i < x.n; ++i) { sc[i] = score(m, s, s.p[x.at + i]); if (sc[i] > best) { best = sc[i]; ok = s.p[x.at + i].ok; } } if (x.use) { for (int i = 0; i < x.n; ++i) { const double e = exp(sc[i] - best); za += e; if (s.p[x.at + i].ok) zg += e; } ++c.nl; c.ll -= log(max(1e-300, zg / za)); } } c.right += ok; } return c; };
    const auto fit = [&](const string& without, vector<string>* log) { Model m; m.w.assign(NF, 0.f); const double a0[ND] = { -0.6, -0.75, -1.6, -0.65, 0.4, -0.04, -0.6, -0.3, -0.6, -0.65, -0.1, -0.04 }; copy(a0, a0 + ND, m.a); vector<float> g2(NF, 0.f); double ga[ND] = { 0 }; vector<double> sum(avg ? NF : 0, 0.0); double sa[ND] = { 0 }; int ns = 0;
        vector<pair<int, uint32_t>> tr; const double gw = num("gw", 1), aw = num("aw", 1), nw = num("nw", 1), hw = num("hw", gw), ww = num("ww", 1); for (auto& t : train) if (group(t) != without) { const Set& s = sets[(size_t)at[t]]; for (int r = 0; r < (group(t)[0] == 'd' ? tw : t[0] == 'w' ? max(1, (int)ww) : 1); ++r) if (r == 0 || t[0] == 'd' || t[0] == 'w' || r < tw * (t[0] == 'a' ? aw : t[0] == 'n' ? nw : t[0] == 'h' ? hw : gw)) for (size_t i = 0; i < s.s.size(); ++i) if (s.s[i].use) tr.emplace_back(at[t], (uint32_t)i); }
        mt19937 rng((unsigned)num("seed", 5)); uint32_t salt = 0; const auto gone = [&](int32_t f) { uint32_t h = ((uint32_t)f ^ salt) * 0x9E3779B1u; h ^= h >> 15; h *= 0x85EBCA77u; h ^= h >> 13; h *= 0xC2B2AE3Du; h ^= h >> 16; return h < dropAt; };
        const auto scored = [&](const Model& m, const Set& s, const Path& p) { if (!dropAt) return score(m, s, p); double v = 0; for (int i = 0; i < ND; ++i) v += m.a[i] * p.x[i]; const int32_t* f = s.id.data() + p.at; for (int q = 0; q < p.n; ++q) if (f[q] >= 0 && !gone(f[q])) v += m.w[(size_t)f[q]]; return v; };
        vector<double> sc; vector<pair<int32_t, float>> gr; const auto put = [&](const char* what, const Model& q) { if (!log) return; string l = what; for (auto& e : eval) { Count c; for (auto& t : e.second) c.add(test(q, sets[(size_t)at[t]])); double bestL = 1e18, bestT = 1; if (what[0] == 'a') { vector<vector<double>> S; vector<vector<char>> O; for (auto& t : e.second) { const Set& s = sets[(size_t)at[t]]; for (auto& x : s.s) if (x.use) { S.emplace_back(x.n); O.emplace_back(x.n); for (int i = 0; i < x.n; ++i) { S.back()[i] = score(q, s, s.p[x.at + i]); O.back()[i] = s.p[x.at + i].ok; } } } for (double T = 0.5; T <= 3.0; T *= 1.1) { double ll = 0; for (size_t i = 0; i < S.size(); ++i) { double mx = -1e18, za = 0, zg = 0; for (double v : S[i]) mx = max(mx, v); for (size_t j = 0; j < S[i].size(); ++j) { const double v = exp((S[i][j] - mx) * T); za += v; if (O[i][j]) zg += v; } ll -= std::log(max(1e-300, zg / za)); } ll /= max<size_t>(1, S.size()); if (ll < bestL) { bestL = ll; bestT = T; } } } char b[100]; snprintf(b, sizeof b, " | %s %d/%d %.4f", e.first.c_str(), c.right, c.total, c.ll / max(1, c.nl)); if (bestL < 1e17) snprintf(b + strlen(b), sizeof b - strlen(b), " (%.4f at %.2f)", bestL, bestT); l += b; } log->push_back(l); };
        put("start", m);
        for (int ep = 1; ep <= epochs; ++ep) { shuffle(tr.begin(), tr.end(), rng); size_t step = 0;
            for (auto& r : tr) { ++step; const Set& s = sets[(size_t)r.first]; const Sent& x = s.s[r.second]; sc.resize(x.n); double mx = -1e18, za = 0, zg = 0; if (dropAt) salt = (uint32_t)rng(); for (int i = 0; i < x.n; ++i) { sc[i] = scored(m, s, s.p[x.at + i]) + (s.p[x.at + i].ok ? 0 : margin); mx = max(mx, sc[i]); } for (int i = 0; i < x.n; ++i) { sc[i] = exp(sc[i] - mx); za += sc[i]; if (s.p[x.at + i].ok) zg += sc[i]; }
                double gd[ND] = { 0 }; gr.clear(); for (int i = 0; i < x.n; ++i) { const Path& p = s.p[x.at + i]; const double d = (p.ok ? sc[i] / max(1e-300, zg) : 0) - sc[i] / za; if (fabs(d) < 1e-5) continue; for (int k = 0; k < ND; ++k) gd[k] += d * p.x[k]; const int32_t* f = s.id.data() + p.at; for (int q = 0; q < p.n; ++q) if (f[q] >= 0 && !(dropAt && gone(f[q]))) gr.emplace_back(f[q], (float)d); }
                for (int k = 0; k < ND; ++k) if (gd[k] != 0) { ga[k] += gd[k] * gd[k]; m.a[k] += lrd * gd[k] / sqrt(ga[k] + 1); }
                sort(gr.begin(), gr.end(), [](const pair<int32_t, float>& p, const pair<int32_t, float>& q) { return p.first < q.first; });
                for (size_t i = 0; i < gr.size();) { size_t j = i; double d = 0; while (j < gr.size() && gr[j].first == gr[i].first) d += gr[j++].second; const size_t f = (size_t)gr[i].first; i = j; if (l2 > 0) d -= l2 * m.w[f]; if (d == 0) continue; g2[f] += (float)(d * d); const double e = lr / sqrt(g2[f] + 1.0); double v = m.w[f] + e * d; if (l1 > 0) v = v > e * l1 ? v - e * l1 : v < -e * l1 ? v + e * l1 : 0; m.w[f] = (float)v; }
                if (avg && ep >= from && step % (tr.size() / 4) == 0) { ++ns; for (size_t i = 0; i < NF; ++i) sum[i] += m.w[i]; for (int i = 0; i < ND; ++i) sa[i] += m.a[i]; } }
            char b[40]; snprintf(b, sizeof b, "epoch %d", ep); put(b, m); }
        if (ns) { for (size_t i = 0; i < NF; ++i) m.w[i] = (float)(sum[i] / ns); for (int i = 0; i < ND; ++i) m.a[i] = sa[i] / ns; }
        if (drop > 0) for (auto& w : m.w) w *= (float)(1 - drop);
        put("average", m);
        return m; };
    const auto save = [&](const Model& m, const string& f) { ofstream o(out + "\\" + f + ".w", ios::binary); float a[ND + 1] = { 0 }; for (int i = 0; i < ND; ++i) a[i] = (float)m.a[i]; o.write((const char*)a, sizeof a); uint32_t n = 0; for (float w : m.w) n += w != 0; o.write((const char*)&n, 4); for (size_t i = 0; i < NF; ++i) if (m.w[i] != 0) { o.write((const char*)&name[i], 8); o.write((const char*)&m.w[i], 4); } };
    vector<string> jobs = { "" }; if (num("loso", 0) != 0) for (auto& t : train) if (group(t) == t) jobs.push_back(t); vector<string> log; map<string, Count> own; mutex mu; Model all;
    parallel((int)jobs.size(), [&](int k) { Model m = fit(jobs[(size_t)k], k == 0 ? &log : nullptr); if (out != "-") save(m, k == 0 ? "all" : jobs[(size_t)k]); if (k) { Count c = test(m, sets[(size_t)at[jobs[(size_t)k]]]); lock_guard<mutex> g(mu); own[jobs[(size_t)k][0] == 'd' ? "tun" : "tx"].add(c); for (auto& t : train) if (t != jobs[(size_t)k] && group(t) == jobs[(size_t)k]) own[string(jobs[(size_t)k][0] == 'd' ? "tun " : "tx ") + t[0]].add(test(m, sets[(size_t)at[t]])); } else { lock_guard<mutex> g(mu); all = m; } });
    for (auto& l : log) printf("%s\n", l.c_str()); for (auto& e : own) printf("own %s %d/%d %.4f\n", e.first.c_str(), e.second.right, e.second.total, e.second.ll / max(1, e.second.nl));
    printf("costs, characters, rare, own, pairs (solo: as a sentence), words:"); for (int i = 0; i < ND; ++i) printf(" %.3f", all.a[i]); size_t nz[4] = { 0 }; for (float w : all.w) { nz[0] += w != 0; nz[1] += fabs(w) > 0.016; nz[2] += fabs(w) > 0.03; nz[3] += fabs(w) > 0.05; } printf("\nweights %zu, over 0.016 %zu, over 0.03 %zu, over 0.05 %zu\n", nz[0], nz[1], nz[2], nz[3]);
}
