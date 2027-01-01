#pragma once
#include "ModelChecksum.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <new>
#if !defined(ADDY_SCALAR) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define ADDY_CPU_FAST134
#endif

// v1.3.4. A pairwise model of homophones (dict/src/usage_v134).
// The input is the text on the LEFT and RIGHT of the differing span. Neither
// spelling is visible to the recurrent layers. One pass per direction suffices
// even if 20 words in the sentence have alternatives. Spelling scores cannot
// introduce a word or change a reading: only existing paths are compared.
class AddyContextModel {
    static constexpr size_t H = 160, D = 128, G = H * 4, MaxText = 96;
    static constexpr size_t MatrixSize = 2 * G * (1 + H + D) + (1 + 2 * H) * D;
    static constexpr size_t KVSize = (H + 1) * 2 * D, QuerySize = (2 * H + D + 1) * D;
    static constexpr size_t AttentionSize = KVSize + QuerySize + (D + 1) * D;
    struct Header {
        char magic[4];
        uint32_t version, hidden, dim, chars, bigrams, forms, pairs, bytes, crc;
    };
    struct Row { float scale; int8_t v[D]; };
    struct Form {
        wchar_t text[6];
        // In ADCT the high 16 bits of the old length are always zero.
        // ADNG uses them for a quantized log count, without changing stride.
        uint16_t len, frequency;
        std::wstring_view View() const { return {text, len}; }
    };
    struct Pair {
        uint32_t key;                   // first differing characters
        uint16_t a, b, first, second;   // forms and corpus frequencies
        uint8_t prefix, suffix;         // common part belonging inside the word
        uint16_t reserved;
    };
    static_assert(sizeof(Header) == 40 && sizeof(Row) == 132 && sizeof(Form) == 16 && sizeof(Pair) == 16, "ADCT layout");

    HANDLE file_ = INVALID_HANDLE_VALUE, mapping_ = nullptr;
    const uint8_t* base_ = nullptr;
    Header h_ = {};
    const uint16_t* alphabet_ = nullptr;
    const uint32_t* bigrams_ = nullptr;
    const Form* forms_ = nullptr;
    const Pair* pairs_ = nullptr;
    const Row *letters_ = nullptr, *digrams_ = nullptr, *spelling_ = nullptr;
    const float* weights_ = nullptr;

    static uint32_t Checksum(const uint8_t* data, size_t n) {
        return AddyModelFile::Crc32(data,n);
    }

    bool Bind(size_t n, bool spans, bool glyphs) {
        std::memcpy(&h_, base_, sizeof(h_));
        if (glyphs) {
            if (std::memcmp(h_.magic, "ADGL", 4) || h_.version != 1 || h_.pairs ||
                h_.forms > 65532 || h_.forms + 4 != h_.chars) return false;
        } else if (spans) {
            if (std::memcmp(h_.magic, "ADNG", 4) || h_.version != 1 || h_.pairs || h_.forms > 250000) return false;
        } else {
            if (std::memcmp(h_.magic, "ADCT", 4) || (h_.version != 3 && h_.version != 4) ||
                !h_.pairs || h_.pairs > 1000000 || h_.forms > 65535) return false;
        }
        if (h_.hidden != H || h_.dim != D || h_.chars < 5 || h_.chars > 65536 ||
            h_.bigrams > 100000 || !h_.forms || n != sizeof(Header) + (uint64_t)h_.bytes) return false;
        const size_t floats = MatrixSize + (h_.version == 4 ? AttentionSize : 0);
        const size_t bytes = 65536 * sizeof(uint16_t) + h_.bigrams * sizeof(uint32_t) +
            h_.forms * sizeof(Form) + h_.pairs * sizeof(Pair) +
            (h_.chars + h_.bigrams + 1 + h_.forms) * sizeof(Row) + floats * sizeof(float);
        if (h_.bytes != bytes || Checksum(base_ + sizeof(Header), bytes) != h_.crc) return false;
        alphabet_ = reinterpret_cast<const uint16_t*>(base_ + sizeof(Header));
        bigrams_ = reinterpret_cast<const uint32_t*>(alphabet_ + 65536);
        forms_ = reinterpret_cast<const Form*>(bigrams_ + h_.bigrams);
        pairs_ = reinterpret_cast<const Pair*>(forms_ + h_.forms);
        letters_ = reinterpret_cast<const Row*>(pairs_ + h_.pairs);
        digrams_ = letters_ + h_.chars;
        spelling_ = digrams_ + 1 + h_.bigrams;
        weights_ = reinterpret_cast<const float*>(spelling_ + h_.forms);
        // ADGL has exactly one input and one output for each real character.
        // Padding and sentence markers are internal. All other UTF-16 code
        // units must map to the unknown character, never an alias of a form.
        std::vector<uint8_t> indexed;
        if (glyphs) indexed.resize(h_.chars);
        size_t mapped = 0;
        for (size_t i = 0; i < 65536; ++i) {
            const auto id = alphabet_[i];
            if (id >= h_.chars || (glyphs && id < 3)) return false;
            if (glyphs && id != 3) {
                if (indexed[id]) return false;
                indexed[id] = 1;
                ++mapped;
            }
        }
        if (glyphs && mapped != h_.forms) return false;
        std::wstring_view last;
        for (size_t i = 0; i < h_.forms; ++i) {
            if (!forms_[i].len || forms_[i].len > (spans ? 5 : 6) ||
                (forms_[i].frequency != 0) != spans) return false;
            if (glyphs && (forms_[i].len != 1 || !forms_[i].text[0] ||
                (forms_[i].text[0] >= 0xd800 && forms_[i].text[0] < 0xe000) ||
                alphabet_[(uint16_t)forms_[i].text[0]] < 4)) return false;
            std::wstring_view s(forms_[i].text, forms_[i].len);
            if (s <= last) return false;
            last = s;
        }
        for (size_t i = 0; i < h_.pairs; ++i) {
            const auto& p = pairs_[i];
            if (p.a >= h_.forms || p.b >= h_.forms || !p.first || !p.second || p.reserved ||
                (i && pairs_[i-1].key > p.key)) return false;
            const auto a = forms_[p.a].View(), b = forms_[p.b].View();
            if (p.prefix + size_t(p.suffix) >= std::min(a.size(), b.size()) ||
                a[p.prefix] != (p.key >> 16) || b[p.prefix] != (p.key & 65535u) || a[p.prefix] == b[p.prefix] ||
                a.substr(0, p.prefix) != b.substr(0, p.prefix) ||
                a.substr(a.size() - p.suffix) != b.substr(b.size() - p.suffix)) return false;
        }
        for (size_t i = 0; i < h_.bigrams; ++i) {
            const auto key = bigrams_[i];
            if ((key >> 16) >= h_.chars || (key & 65535u) >= h_.chars || (i && bigrams_[i-1] >= key)) return false;
        }
        for (size_t i = 0; i < floats; ++i) if (!(std::abs(weights_[i]) < 100.f)) return false;
        for (auto r = letters_; r < spelling_ + h_.forms; ++r)
            if (!(r->scale > 0.f && r->scale < 10.f)) return false;
#ifdef ADDY_CPU_FAST134
        PrepareTiles(floats);
#endif
        return true;
    }

    // tanh with bounded input. Maximum absolute error below 0.00011.
    static float Squash(float v) {
        const float x = std::max(-5.f, std::min(5.f, v)), a = x*x;
        return x * (135135.f + a * (17325.f + a * (378.f + a))) /
                   (135135.f + a * (62370.f + a * (3150.f + a * 28.f)));
    }
    static float Sigmoid(float x) { return .5f + .5f * Squash(.5f * x); }

    // The baseline loop works on all target PCs. Use AVX2/FMA only where
    // supported by both the OS and the processor, without changing build flags.
    template<size_t M, size_t N>
    static void Linear(const float* x, const float* w, float* y) {
        std::memcpy(y, w, N * sizeof(float));
        w += N;
        for (size_t i = 0; i < M; ++i)
            for (size_t j = 0; j < N; ++j) y[j] += x[i] * w[i*N+j];
    }
#ifdef ADDY_CPU_FAST134
    // Arrange 64 output columns together so one pass through the weights
    // accumulates eight independent AVX registers in input order. This
    // changes the memory layout only. The mapped model stays read-only.
    std::unique_ptr<float[]> packed_;
    static constexpr size_t Tile = 64;
    template<size_t M, size_t N>
    static void Pack(const float* src, float* dst) {
        static_assert(N % Tile == 0);
        for (size_t j=0; j<N; j+=Tile)
            for (size_t i=0; i<=M; ++i, dst+=Tile)
                std::memcpy(dst, src+i*N+j, Tile*sizeof(float));
    }
    void PrepareTiles(size_t count) {
        if (!__builtin_cpu_supports("avx2") || !__builtin_cpu_supports("fma")) return;
        const size_t bytes = count*sizeof(float);
        size_t space = bytes+64;
        packed_.reset(new(std::nothrow) float[space/sizeof(float)]);
        if (!packed_) return;
        void* buffer = packed_.get();
        auto* w = static_cast<float*>(std::align(64,bytes,buffer,space));
        if (!w) { packed_.reset(); return; }
        constexpr size_t SideSize = (1+D+H)*G;
        Pack<D+H,G>(weights_,w);
        Pack<D+H,G>(weights_+SideSize,w+SideSize);
        Pack<2*H,D>(weights_+2*SideSize,w+2*SideSize);
        if (h_.version==4) {
            constexpr size_t offset = MatrixSize+KVSize;
            Pack<H,2*D>(weights_+MatrixSize,w+MatrixSize);
            Pack<2*H+D,D>(weights_+offset,w+offset);
            Pack<D,D>(weights_+offset+QuerySize,w+offset+QuerySize);
        }
        weights_=w;
    }
    template<size_t M, size_t N>
    __attribute__((target("avx2,fma"))) static void Fast(const float* x, const float* w, float* y) {
        static_assert(N % Tile == 0);
        for (size_t j=0; j<N; j+=Tile) {
            __m256 acc[Tile/8];
            for (size_t k=0; k<Tile/8; ++k) acc[k]=_mm256_load_ps(w+8*k);
            w+=Tile;
#if defined(__clang__)
#pragma clang loop unroll(disable)
#endif
            for (size_t i=0; i<M; ++i, w+=Tile) {
                const auto a=_mm256_set1_ps(x[i]);
                for (size_t k=0; k<Tile/8; ++k)
                    acc[k]=_mm256_fmadd_ps(a,_mm256_load_ps(w+8*k),acc[k]);
            }
            for (size_t k=0; k<Tile/8; ++k) _mm256_storeu_ps(y+j+8*k,acc[k]);
        }
    }
#endif
    template<size_t M, size_t N>
    void Multiply(const float* x, const float* w, float* y) const {
#ifdef ADDY_CPU_FAST134
        if (packed_) return Fast<M,N>(x,w,y);
#endif
        Linear<M,N>(x,w,y);
    }

    struct Step {
        std::array<float, H> out, cell;
        std::array<float, D*2> kv;
        uint32_t id;
    };
    using Side = std::vector<Step>;

    const float* Encode(Side& states, std::wstring_view text, size_t upto, bool reverse) const {
        if (states.capacity() < text.size()+1) states.reserve(text.size()+1);
        // Position zero is the beginning (or end) marker. Never feed a
        // character from inside the changed region to its own prediction.
        for (size_t i = 0; i <= upto; ++i) {
            const uint32_t id = i ? alphabet_[(uint16_t)text[reverse ? text.size()-i : i-1]] : (reverse ? 2 : 1);
            if (i < states.size()) {
                if (states[i].id == id) continue;
                states.resize(i); // A different candidate only invalidates the part after the fork.
            }
            const uint32_t previous = i ? states.back().id : 0;
            const uint32_t key = reverse ? (id << 16) | previous : (previous << 16) | id;
            const auto* end = bigrams_ + h_.bigrams;
            const auto* pos = std::lower_bound(bigrams_, end, key);
            const Row& token = letters_[id];
            const Row& pair = digrams_[pos != end && *pos == key ? 1 + (pos-bigrams_) : 0];
            alignas(32) float x[D + H] = {}, gates[G];
            for (size_t j = 0; j < D; ++j) x[j] = token.v[j] * token.scale + pair.v[j] * pair.scale;
            if (i) std::memcpy(x + D, states.back().out.data(), H*sizeof(float));
            Multiply<D+H,G>(x, weights_ + (reverse ? (1+D+H)*G : 0), gates);
            auto& step = states.emplace_back();
            step.id = id;
            for (size_t j = 0; j < H; ++j) {
                const float prev = i ? states[i-1].cell[j] : 0.f;
                step.cell[j] = Sigmoid(gates[H+j]) * prev + Sigmoid(gates[j]) * Squash(gates[2*H+j]);
                step.out[j] = Sigmoid(gates[3*H+j]) * Squash(step.cell[j]);
            }
            if (h_.version == 4) Multiply<H,D*2>(step.out.data(), weights_ + MatrixSize, step.kv.data());
        }
        return states[upto].out.data();
    }

public:
    AddyContextModel() = default;
    AddyContextModel(const AddyContextModel&) = delete;
    AddyContextModel& operator=(const AddyContextModel&) = delete;
    ~AddyContextModel() { Close(); }
    void Close() {
        if (base_) UnmapViewOfFile(base_);
        if (mapping_) CloseHandle(mapping_);
        if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
        base_ = nullptr;
        mapping_ = nullptr;
        file_ = INVALID_HANDLE_VALUE;
        alphabet_ = nullptr;
        bigrams_ = nullptr;
        forms_ = nullptr;
        pairs_ = nullptr;
        letters_ = digrams_ = spelling_ = nullptr;
        weights_ = nullptr;
#ifdef ADDY_CPU_FAST134
        packed_.reset();
#endif
    }
    bool IsOpen() const { return weights_ != nullptr; }
    uint32_t PayloadCrc() const { return IsOpen() ? h_.crc : 0; }
    bool Open(const std::wstring& path, bool spans = false) { return OpenModel(path, spans, false); }
    bool OpenGlyph(const std::wstring& path) { return OpenModel(path, true, true); }
private:
    bool OpenModel(const std::wstring& path, bool spans, bool glyphs) {
        Close();
        file_ = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file_ == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size = {};
        if (!GetFileSizeEx(file_, &size) || size.QuadPart < (LONGLONG)sizeof(Header) || size.QuadPart > (128LL << 20)) {
            Close();
            return false;
        }
        mapping_ = CreateFileMappingW(file_, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (mapping_) base_ = static_cast<const uint8_t*>(MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, 0));
        if (!base_ || !Bind((size_t)size.QuadPart, spans, glyphs)) { Close(); return false; }
        return true;
    }

public:
    // Scratch space belongs to a single engine. It is shared only while
    // converting a sentence, and it never stores or writes the original text.
    struct Workspace {
        Side left, right;
        void Clear() { left.clear(); right.clear(); }
    };

    class Sentence {
        const AddyContextModel& net;
        std::wstring_view base;
        Workspace own;
        Workspace& work;
        // Reuse the projection for alternatives at the same masked position.
        size_t lastLeft = std::wstring_view::npos, lastRight = std::wstring_view::npos;
        std::array<float, D> prediction;
        const Form* FindSpan(std::wstring_view part) const {
            if (part.empty() || part.size() > 5) return nullptr;
            const Form* end = net.forms_ + net.h_.forms;
            const Form* f = std::lower_bound(net.forms_, end, part,
                [](const Form& row, std::wstring_view s) { return row.View() < s; });
            return f != end && f->View() == part ? f : nullptr;
        }
        void Project(size_t left, size_t right) {
            if (left == lastLeft && right == lastRight) return;
            alignas(32) float h[H*2], y[D];
            std::memcpy(h, net.Encode(work.left, base, left, false), H*sizeof(float));
            std::memcpy(h+H, net.Encode(work.right, base, right, true), H*sizeof(float));
            net.Multiply<H*2,D>(h, net.weights_ + 2*(1+D+H)*G, y);
            for (size_t j = 0; j < D; ++j) prediction[j] = Squash(y[j]);
            lastLeft = left;
            lastRight = right;
        }
        // Four attention heads. Only positions outside the differing text
        // are eligible. The query includes both options symmetrically.
        void Attend(size_t left, size_t right, float* h, const Row& u, const Row& v, float* y) const {
            constexpr size_t heads = 4, width = D / heads;
            constexpr float scale = .1767766952966369f; // 1 / sqrt(32)
            const auto* weights = net.weights_ + MatrixSize + KVSize;
            for (size_t j = 0; j < D; ++j) h[2*H+j] = u.v[j]*u.scale + v.v[j]*v.scale;
            alignas(32) float query[D], input[D] = {}, output[D];
            net.Multiply<2*H+D,D>(h, weights, query);
            const size_t count = left + right + 2; // include both boundary markers
            const float* rows[MaxText+2];
            for (size_t k = 0; k <= left; ++k) rows[k] = work.left[k].kv.data();
            for (size_t k = 0; k <= right; ++k) rows[left+1+k] = work.right[k].kv.data();
            for (size_t at = 0; at < D; at += width) {
                float logit[MaxText+2], peak = -1e30f;
                for (size_t k = 0; k < count; ++k) {
                    float dot = 0;
                    for (size_t j = at; j < at+width; ++j) dot += rows[k][j] * query[j];
                    logit[k] = dot * scale;
                    peak = std::max(peak, logit[k]);
                }
                float sum = 0;
                for (size_t k = 0; k < count; ++k) {
                    const float p = std::exp(logit[k] - peak);
                    sum += p;
                    for (size_t j = at; j < at+width; ++j) input[j] += p * rows[k][D+j];
                }
                for (size_t j = at; j < at+width; ++j) input[j] /= sum;
            }
            net.Multiply<D,D>(input, weights + QuerySize, output);
            for (size_t j = 0; j < D; ++j) y[j] += output[j];
        }
    public:
        Sentence(const AddyContextModel& model, std::wstring_view text) : net(model), base(text), work(own) {}
        Sentence(const AddyContextModel& model, std::wstring_view text, Workspace& w) : net(model), base(text), work(w) {}
        std::wstring_view Original() const { return base; }
        Sentence(const Sentence&) = delete;
        Sentence& operator=(const Sentence&) = delete;
        static bool CalendarStart(std::wstring_view s) {
            constexpr std::wstring_view times[] = {L"今日",L"明日",L"昨日",L"今朝",L"昨夜",L"今夜",L"毎日",
                L"来週",L"今週",L"先週",L"来月",L"先月",L"今年",L"去年",L"今度",L"明後日",L"一昨日"};
            for (auto t : times) if (s.substr(0, t.size()) == t) return true;
            return false;
        }
        // v1.3.5. A caller may use the shape of the full word pair
        // (家事 / 火事, not just 家 / 火) to calibrate its contribution.
        struct Match {
            size_t context = 0;
            int support = 0, peak = 0;
            float logPrior = 0.f;
            bool linked = false, ending = false, twoKanji = false, calendar = false;
        };
        // ADNG has independent span labels. Compare both spellings using a
        // shared context. Neither target (or its boundary digrams) enters it.
        struct Scores {
            float first = 0.f, second = 0.f, logFirst = 0.f, logSecond = 0.f;
            float Margin() const { return second - first; }
        };
        bool Span(size_t left, size_t right, std::wstring_view replacement, Scores& out) {
            out = {};
            if (!net.IsOpen() || net.h_.pairs || base.size() > MaxText || left >= base.size() ||
                right >= base.size() - left || !(left + right)) return false;
            const auto* a = FindSpan(base.substr(left, base.size()-left-right));
            const auto* b = FindSpan(replacement);
            if (a) out.logFirst = (a->frequency-1) * (1.f/2048.f);
            if (b) out.logSecond = (b->frequency-1) * (1.f/2048.f);
            if (!a || !b || a == b) return false;
            Project(left, right);
            const auto &u = net.spelling_[a-net.forms_], &v = net.spelling_[b-net.forms_];
            for (size_t j = 0; j < D; ++j) {
                out.first += prediction[j] * u.v[j];
                out.second += prediction[j] * v.v[j];
            }
            out.first *= u.scale;
            out.second *= v.scale;
            return true;
        }
        // ADGL shares the two encoders with ADNG but predicts a single
        // hidden character. The prediction sees neither adjacent bigram.
        bool Glyph(size_t pos, float& score, float& logCount) {
            if (!net.IsOpen() || net.h_.pairs || pos >= base.size() || base.size()>MaxText) return false;
            const auto* f = FindSpan(base.substr(pos,1));
            if (!f) return false;
            Project(pos, base.size()-1-pos);
            const auto& v = net.spelling_[f-net.forms_];
            float dot = 0.f;
            for (size_t j = 0; j < D; ++j) dot += prediction[j] * v.v[j];
            score = dot * v.scale;
            logCount = (f->frequency-1) * (1.f/2048.f);
            return true;
        }
        // Positive = the context favors alternative over base. A missing
        // pair or an unsupported edit never affects the original ranking.
        float Difference(std::wstring_view alternative, int minSupport = 1, bool* bothKanji = nullptr,
                         float prior = 0.f, int protect = 0, Match* match = nullptr) {
            if (match) *match = {};
            if (bothKanji) *bothKanji = false;
            if (!net.IsOpen() || base.size() > MaxText || alternative.size() > MaxText) return 0;
            size_t head = 0, end = 0;
            const size_t common = std::min(base.size(), alternative.size());
            while (head < common && base[head] == alternative[head]) ++head;
            while (head + end < common && base[base.size()-1-end] == alternative[alternative.size()-1-end]) ++end;
            if (head + end < 2 || head + end == common) return 0;
            const size_t na = base.size()-head-end, nb = alternative.size()-head-end;
            if (na > 6 || nb > 6) return 0;
            // E.g. the minimum edit for 家事 / 火事 is 家 / 火. Look up
            // the complete pair first so 事 is not mistaken for a clue.
            const uint32_t key = (uint32_t(base[head]) << 16) | uint32_t(alternative[head]);
            const Pair* last = net.pairs_ + net.h_.pairs;
            const Pair* pair = std::lower_bound(net.pairs_, last, key,
                [](const Pair& x, uint32_t k) { return x.key < k; });
            for (; pair != last && pair->key == key; ++pair) {
                if (pair->prefix > head || pair->suffix > end) continue;
                const auto a = net.forms_[pair->a].View(), b = net.forms_[pair->b].View();
                const size_t extra = pair->prefix + pair->suffix;
                if (na + extra != a.size() || nb + extra != b.size()) continue;
                if (base.substr(head - pair->prefix, a.size()) == a &&
                    alternative.substr(head - pair->prefix, b.size()) == b) break;
            }
            if (pair == last || pair->key != key || pair->first < minSupport || pair->second < minSupport) return 0;
            head -= pair->prefix;
            end -= pair->suffix;
            if (head + end < 2) return 0;
            // A single character learned as an independent word has a
            // different role inside a compound such as 点滴中. Use the
            // sequence model there. A matched full word can still compete.
            const auto ideograph = [](wchar_t c) { return c >= 0x4e00 && c <= 0x9fff; };
            if ((protect & 1) && head && end && net.forms_[pair->a].len == 1 && net.forms_[pair->b].len == 1 &&
                ideograph(base[head-1]) && ideograph(base[base.size()-end])) return 0;
            // A bare name with a title offers no evidence about which
            // person's spelling is intended. Leave it to the name list.
            if ((protect & 2) && !head && end && end <= 6) {
                const auto tail = base.substr(base.size()-end);
                if (tail.substr(0, 2) == L"さん" || tail.substr(0, 3) == L"ちゃん" ||
                    tail.substr(0, 2) == L"くん" || tail.substr(0, 2) == L"さま" ||
                    tail.front() == L'様' || tail.front() == L'君') return 0;
            }
            if (bothKanji) {
                const auto kanji = [](std::wstring_view s) {
                    for (const auto c : s) if (c >= 0x4e00 && c <= 0x9fff) return true;
                    return false;
                };
                *bothKanji = kanji(net.forms_[pair->a].View()) && kanji(net.forms_[pair->b].View());
            }
            alignas(32) float h[H*2+D], y[D];
            std::memcpy(h, net.Encode(work.left, base, head, false), H*sizeof(float));
            std::memcpy(h+H, net.Encode(work.right, base, end, true), H*sizeof(float));
            net.Multiply<H*2,D>(h, net.weights_ + 2*(1+D+H)*G, y);
            const Row &u = net.spelling_[pair->a], &v = net.spelling_[pair->b];
            if (net.h_.version == 4) Attend(head, end, h, u, v, y);
            float sum = 0;
            for (size_t j = 0; j < D; ++j)
                sum += Squash(y[j]) * (v.v[j]*v.scale - u.v[j]*u.scale);
            if (prior || match) {
                const float odds = std::log(float(pair->second) / pair->first);
                sum += prior * odds;
                if (match) {
                    match->logPrior = odds;
                    match->support = std::min(pair->first, pair->second);
                    match->peak = std::max(pair->first, pair->second);
                    match->context = head + end;
                    const auto a = net.forms_[pair->a].View(), b = net.forms_[pair->b].View();
                    const auto left = base.substr(0, head), right = base.substr(base.size() - end);
                    const auto link = [](wchar_t ch) { return ch == L'の' || ch == L'と' || ch == L'や'; };
                    match->linked = head + end <= 4 &&
                        ((!head && end && link(right.front())) ||
                         (head && link(left.back()) && (end == 0 || right == L"を")));
                    match->twoKanji = a.size() == 2 && b.size() == 2 &&
                        std::all_of(a.begin(), a.end(), ideograph) && std::all_of(b.begin(), b.end(), ideograph);
                    match->calendar = !head && (CalendarStart(a) || CalendarStart(b));
                    // Also catch a single-character comparison that left
                    // the first Kanji of the word in the context (新鮮).
                    match->ending = (match->twoKanji && !head && end <= 6 &&
                        std::all_of(right.begin(), right.end(), [](wchar_t c) { return c >= L'ぁ' && c <= L'ゖ'; })) ||
                        (a.size() == 1 && b.size() == 1 && head == 1 && ideograph(left.front()) && end && end <= 5 &&
                         (right.front() == L'だ' || right.front() == L'な' || right.front() == L'で'));
                }
            }
            return sum;
        }
    };
};
#undef ADDY_CPU_FAST134
