#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#pragma pack(push, 1)
struct AddyJpBinHeader {
    char magic[4]; // "ADDY"
    uint32_t version;
    uint32_t keyCount;
    uint32_t totalEntries;
};

struct AddyJpKeyRecord {
    uint32_t readingOffset;
    uint16_t readingLen;
    uint16_t candCount;
    uint32_t payloadOffset;
    uint32_t reserved;
};

struct AddyEnBinHeader {
    char magic[4]; // "ADEN"
    uint32_t version;
    uint32_t wordCount;
    uint32_t reserved;
};

struct AddyEnRecord {
    uint32_t offset;
    uint32_t length;
};
#pragma pack(pop)

struct MappedCandEntry {
    std::wstring text;
    std::wstring annotation;
};

class MappedJpDict {
public:
    MappedJpDict() = default;
    ~MappedJpDict() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        // Open with FILE_SHARE_READ only (no FILE_SHARE_DELETE) so Windows prevents deleting the standard LM while running!
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_hFile == INVALID_HANDLE_VALUE) return false;

        LARGE_INTEGER fsz = {};
        if (!GetFileSizeEx(_hFile, &fsz) || fsz.QuadPart < (LONGLONG)sizeof(AddyJpBinHeader)) {
            Close();
            return false;
        }
        _fileSize = (size_t)fsz.QuadPart;

        _hMap = CreateFileMappingW(_hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!_hMap) { Close(); return false; }

        _base = static_cast<const uint8_t*>(MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0));
        if (!_base) { Close(); return false; }

        const auto* hdr = reinterpret_cast<const AddyJpBinHeader*>(_base);
        if (std::memcmp(hdr->magic, "ADDY", 4) != 0 || hdr->version != 1) {
            Close();
            return false;
        }

        _keyCount = hdr->keyCount;
        _totalEntries = hdr->totalEntries;
        size_t indexBytes = (size_t)_keyCount * sizeof(AddyJpKeyRecord);
        if (sizeof(AddyJpBinHeader) + indexBytes > _fileSize) {
            Close();
            return false;
        }
        _index = reinterpret_cast<const AddyJpKeyRecord*>(_base + sizeof(AddyJpBinHeader));
        _data = _base + sizeof(AddyJpBinHeader) + indexBytes;
        _dataSize = _fileSize - (sizeof(AddyJpBinHeader) + indexBytes);
        BuildHiraganaBuckets();
        return true;
    }

    void Close() {
        if (_base) { UnmapViewOfFile(_base); _base = nullptr; }
        if (_hMap) { CloseHandle(_hMap); _hMap = nullptr; }
        if (_hFile != INVALID_HANDLE_VALUE) { CloseHandle(_hFile); _hFile = INVALID_HANDLE_VALUE; }
        _index = nullptr;
        _data = nullptr;
        _keyCount = 0;
        _totalEntries = 0;
        _fileSize = 0;
        _dataSize = 0;
        _bucketsReady = false;
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t TotalEntries() const { return _totalEntries; }
    uint32_t KeyCount() const { return _keyCount; }

    bool Contains(std::wstring_view reading) const {
        return FindRecord(reading) != nullptr;
    }

    static bool IsSymbolOrEmojiOnly(const wchar_t* s, size_t len) {
        if (len == 0) return true;
        for (size_t i = 0; i < len; ++i) {
            wchar_t c = s[i];
            if ((c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30FA) ||
                (c >= 0x4E00 && c <= 0x9FFF) || (c >= L'0' && c <= L'9') ||
                (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) {
                return false;
            }
        }
        return true;
    }

    static bool HasAsciiDigit(const wchar_t* s, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            if ((s[i] >= L'0' && s[i] <= L'9') || (s[i] >= L'０' && s[i] <= L'９')) return true;
        }
        return false;
    }

    static bool IsSyntheticMixedJunk(const wchar_t* s, size_t len) {
        if (len < 3) return false;
        wchar_t last = s[len - 1];
        if (last == L'ゃ' || last == L'ゅ' || last == L'ょ') {
            wchar_t prev = s[len - 2];
            if (prev >= 0x3041 && prev <= 0x3096) {
                for (size_t i = 0; i < len - 2; ++i) {
                    if (s[i] >= 0x4E00 && s[i] <= 0x9FFF) return true;
                }
            }
        }
        return false;
    }

    // Zero-vector-allocation everyday-ranked fast path for Viterbi DP lattice:
    // Scans up to 10 candidates and picks the cleanest everyday Japanese word
    // (avoids symbols, mysterious digits, law/Okinawa/archaic/name/station/synthetic junk!)
    bool LookupTop(std::wstring_view reading, std::wstring& outSurface) const {
        return ScoreTopCandidate(FindRecord(reading), reading, outSurface);
    }

    // v1.2.0-pre.13: Single binary search that returns BOTH the exact-match top candidate AND whether
    // ANY key starts with `reading` (Mozc-style common-prefix pruning for the Viterbi lattice).
    // Once prefixAlive == false for length L, no key of length > L can match -> caller skips further probes.
    bool LookupTopEx(std::wstring_view reading, std::wstring& outSurface, bool& prefixAlive,
                     bool* outVerifiedKata = nullptr) const {
        prefixAlive = false;
        const AddyJpKeyRecord* rec = LowerBoundRecord(reading, prefixAlive);
        return ScoreTopCandidate(rec, reading, outSurface, outVerifiedKata);
    }

    // pre.13 sim: a marker-less pure-Katakana surface that the dictionary lists FIRST for a reading which
    // does not look like a conjugated native phrase (タイヤ, サイズ, ボタン, マイク, インク, タスク) is a real
    // loanword, not forced Katakana of a native word (シマス, シテル, アリマス, ツクヨ).
    static bool ReadingLooksInflected(std::wstring_view r) {
        static constexpr std::wstring_view kEnds[] = {
            L"ます", L"ません", L"ました", L"てる", L"てた", L"です", L"でした", L"ですが", L"ない", L"たい",
            L"よ", L"ね", L"だよ", L"だね", L"てね"
        };
        for (auto e : kEnds) {
            if (r.size() > e.size() && r.substr(r.size() - e.size()) == e) return true;
        }
        return false;
    }

    bool HasPrefix(std::wstring_view reading) const {
        bool alive = false;
        LowerBoundRecord(reading, alive);
        return alive;
    }

private:
    bool ScoreTopCandidate(const AddyJpKeyRecord* rec, std::wstring_view reading, std::wstring& outSurface,
                           bool* outVerifiedKata = nullptr) const {
        if (outVerifiedKata) *outVerifiedKata = false;
        if (!rec || rec->candCount == 0 || rec->payloadOffset >= _dataSize) return false;
        const bool inflectedReading = ReadingLooksInflected(reading);
        bool bestVerified = false;
        const bool readingHasDigit = HasAsciiDigit(reading.data(), reading.size());
        const uint8_t* p = _data + rec->payloadOffset;
        const uint8_t* end = _data + _dataSize;
        uint16_t lim = rec->candCount < 10 ? rec->candCount : 10;
        const wchar_t* bestPtr = nullptr;
        uint16_t bestLen = 0;
        int bestScore = 1000000;

        for (uint16_t i = 0; i < lim; ++i) {
            if (p + 2 > end) break;
            uint16_t sLen = *reinterpret_cast<const uint16_t*>(p); p += 2;
            if (p + (size_t)sLen * 2 > end) break;
            const wchar_t* sPtr = reinterpret_cast<const wchar_t*>(p);
            p += (size_t)sLen * 2;

            if (p + 2 > end) break;
            uint16_t aLen = *reinterpret_cast<const uint16_t*>(p); p += 2;
            if (p + (size_t)aLen * 2 > end) break;
            const wchar_t* aPtr = reinterpret_cast<const wchar_t*>(p);
            p += (size_t)aLen * 2;

            if (sLen == 0) continue;
            std::wstring_view ann(aPtr, aLen);
            int score = (int)i; // mild tie-break preserving dictionary order among equal-tier words
            bool verifiedKata = false;
            if (IsSymbolOrEmojiOnly(sPtr, sLen) || ann == L"絵文字" || ann == L"記号") {
                score += 95;
            } else {
                if (IsSyntheticMixedJunk(sPtr, sLen)) score += 75;
                if (!readingHasDigit && HasAsciiDigit(sPtr, sLen)) score += 65;
                // Penalize forced pure-Katakana brand/horse/song names without loanword markers (e.g. チャント, ソロソロ, ダカラ, アレバ)
                bool allKata = true;
                bool hasLoan = false;
                for (uint16_t k = 0; k < sLen; ++k) {
                    wchar_t c = sPtr[k];
                    if (!((c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC)) { allKata = false; break; }
                    if (c == 0x30FC || c == L'ァ' || c == L'ィ' || c == L'ゥ' || c == L'ェ' || c == L'ォ' ||
                        c == L'ャ' || c == L'ュ' || c == L'ョ' || c == L'ヴ') hasLoan = true;
                }
                if (allKata && !hasLoan) {
                    if (i == 0 && !inflectedReading && reading.size() >= 2) verifiedKata = true; // dictionary-first loanword
                    else score += 45;
                }
                if (ann == L"法律" || ann == L"沖縄" || ann == L"古語" || ann == L"旧字") score += 55;
                else if (ann == L"人名" || ann == L"地名" || ann == L"駅名") score += 45;
                else if (ann == L"連想") score += 30;
                else if (ann == L"複合") score += 15;
                else if (ann == L"活用" && reading.size() <= 2) score += 20;
            }
            if (score < bestScore) {
                bestScore = score;
                bestPtr = sPtr;
                bestLen = sLen;
                bestVerified = verifiedKata;
                if (score == 0) break; // Optimal #0 everyday candidate found immediately!
            }
        }
        if (bestPtr && bestLen > 0) {
            outSurface.assign(bestPtr, bestLen);
            if (outVerifiedKata) *outVerifiedKata = bestVerified;
            return true;
        }
        return false;
    }

    // Lower-bound search inside the first-char bucket. Returns the exact record (or nullptr) and sets
    // prefixAlive = true when the smallest key >= reading starts with reading (i.e. some key has this prefix).
    const AddyJpKeyRecord* LowerBoundRecord(std::wstring_view reading, bool& prefixAlive) const {
        prefixAlive = false;
        if (!_index || _keyCount == 0 || reading.empty()) return nullptr;
        uint32_t lo = 0, hi = _keyCount;
        wchar_t fc = reading[0];
        if (_bucketsReady && fc >= kHiraBase && fc < (wchar_t)(kHiraBase + kHiraBuckets)) {
            size_t b = (size_t)(fc - kHiraBase);
            lo = _hiraBucketPos[b];
            hi = _hiraBucketPos[b + 1];
        }
        const wchar_t* q = reading.data();
        size_t qLen = reading.size();
        uint32_t l = lo, r = hi;
        while (l < r) {
            uint32_t mid = l + (r - l) / 2;
            const auto& rec = _index[mid];
            if (rec.readingOffset + (size_t)rec.readingLen * 2 > _dataSize) return nullptr;
            const wchar_t* key = reinterpret_cast<const wchar_t*>(_data + rec.readingOffset);
            size_t kLen = rec.readingLen;
            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(key, q, minLen);
            if (cmp == 0 && kLen < qLen) cmp = -1;
            if (cmp < 0) l = mid + 1;
            else r = mid;
        }
        if (l >= hi) return nullptr;
        const auto& rec = _index[l];
        if (rec.readingOffset + (size_t)rec.readingLen * 2 > _dataSize) return nullptr;
        if (rec.readingLen < qLen) return nullptr;
        const wchar_t* key = reinterpret_cast<const wchar_t*>(_data + rec.readingOffset);
        if (std::wmemcmp(key, q, qLen) != 0) return nullptr;
        prefixAlive = true;
        return (rec.readingLen == qLen) ? &rec : nullptr;
    }

public:
    bool Lookup(std::wstring_view reading, std::vector<MappedCandEntry>& out, size_t maxItems = 16) const {
        const AddyJpKeyRecord* rec = FindRecord(reading);
        if (!rec) return false;
        if (rec->payloadOffset >= _dataSize) return false;

        const uint8_t* p = _data + rec->payloadOffset;
        const uint8_t* end = _data + _dataSize;
        uint16_t count = rec->candCount;
        size_t expect = (size_t)count < maxItems ? (size_t)count : maxItems;
        if (out.capacity() < out.size() + expect) out.reserve(out.size() + expect);
        for (uint16_t i = 0; i < count && out.size() < maxItems; ++i) {
            if (p + 2 > end) break;
            uint16_t sLen = *reinterpret_cast<const uint16_t*>(p); p += 2;
            if (p + (size_t)sLen * 2 > end) break;
            std::wstring surf(reinterpret_cast<const wchar_t*>(p), sLen);
            p += (size_t)sLen * 2;

            if (p + 2 > end) break;
            uint16_t aLen = *reinterpret_cast<const uint16_t*>(p); p += 2;
            if (p + (size_t)aLen * 2 > end) break;
            std::wstring ann(reinterpret_cast<const wchar_t*>(p), aLen);
            p += (size_t)aLen * 2;

            out.push_back({ std::move(surf), std::move(ann) });
        }
        return !out.empty();
    }

    // O(log N) prefix search: finds compound / related words starting with `prefix`
    // (even when `prefix` is not a standalone exact dictionary entry!)
    bool LookupPrefix(std::wstring_view prefix, std::vector<MappedCandEntry>& out, size_t maxItems = 12) const {
        if (!_index || _keyCount == 0 || prefix.empty() || maxItems == 0) return false;
        uint32_t lo = 0, hi = _keyCount;
        wchar_t fc = prefix[0];
        if (_bucketsReady && fc >= kHiraBase && fc < (wchar_t)(kHiraBase + kHiraBuckets)) {
            size_t b = (size_t)(fc - kHiraBase);
            lo = _hiraBucketPos[b];
            hi = _hiraBucketPos[b + 1];
        }
        const wchar_t* q = prefix.data();
        size_t qLen = prefix.size();

        // Lower bound for prefix
        uint32_t l = lo, r = hi;
        while (l < r) {
            uint32_t mid = l + (r - l) / 2;
            const auto& rec = _index[mid];
            if (rec.readingOffset + (size_t)rec.readingLen * 2 > _dataSize) return false;
            const wchar_t* key = reinterpret_cast<const wchar_t*>(_data + rec.readingOffset);
            size_t kLen = rec.readingLen;
            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(key, q, minLen);
            if (cmp == 0) cmp = (kLen < qLen) ? -1 : 0;
            if (cmp < 0) l = mid + 1;
            else r = mid;
        }

        size_t added = 0;
        for (uint32_t idx = l; idx < hi && added < maxItems && idx < l + 64; ++idx) {
            const auto& rec = _index[idx];
            if (rec.readingOffset + (size_t)rec.readingLen * 2 > _dataSize) break;
            if (rec.readingLen < qLen) break;
            const wchar_t* key = reinterpret_cast<const wchar_t*>(_data + rec.readingOffset);
            if (std::wmemcmp(key, q, qLen) != 0) break;
            if (rec.readingLen == qLen) continue; // exact match already handled

            if (rec.payloadOffset >= _dataSize || rec.candCount == 0) continue;
            const uint8_t* p = _data + rec.payloadOffset;
            const uint8_t* end = _data + _dataSize;
            if (p + 2 > end) continue;
            uint16_t sLen = *reinterpret_cast<const uint16_t*>(p); p += 2;
            if (p + (size_t)sLen * 2 > end) continue;
            std::wstring surf(reinterpret_cast<const wchar_t*>(p), sLen);
            if (!surf.empty()) {
                out.push_back({ std::move(surf), L"関連語" });
                ++added;
            }
        }
        return added > 0;
    }

private:
    static constexpr wchar_t kHiraBase = 0x3040;
    static constexpr size_t kHiraBuckets = 96; // 0x3040..0x309F

    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const AddyJpKeyRecord* _index = nullptr;
    const uint8_t* _data = nullptr;
    size_t _fileSize = 0;
    size_t _dataSize = 0;
    uint32_t _keyCount = 0;
    uint32_t _totalEntries = 0;
    std::array<uint32_t, kHiraBuckets + 1> _hiraBucketPos{};
    bool _bucketsReady = false;

    uint32_t LowerBoundFirstChar(wchar_t target) const {
        uint32_t lo = 0, hi = _keyCount;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _index[mid];
            wchar_t fc = (rec.readingLen > 0 && rec.readingOffset + 2 <= _dataSize)
                ? *reinterpret_cast<const wchar_t*>(_data + rec.readingOffset)
                : 0;
            if (fc < target) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    void BuildHiraganaBuckets() {
        if (!_index || _keyCount == 0) { _bucketsReady = false; return; }
        for (size_t i = 0; i <= kHiraBuckets; ++i) {
            _hiraBucketPos[i] = LowerBoundFirstChar((wchar_t)(kHiraBase + i));
        }
        _bucketsReady = true;
    }

    const AddyJpKeyRecord* FindRecord(std::wstring_view reading) const {
        if (!_index || _keyCount == 0 || reading.empty()) return nullptr;
        uint32_t lo = 0, hi = _keyCount;
        wchar_t fc = reading[0];
        if (_bucketsReady && fc >= kHiraBase && fc < (wchar_t)(kHiraBase + kHiraBuckets)) {
            size_t b = (size_t)(fc - kHiraBase);
            lo = _hiraBucketPos[b];
            hi = _hiraBucketPos[b + 1];
        }
        const wchar_t* q = reading.data();
        size_t qLen = reading.size();

        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _index[mid];
            if (rec.readingOffset + (size_t)rec.readingLen * 2 > _dataSize) return nullptr;
            const wchar_t* key = reinterpret_cast<const wchar_t*>(_data + rec.readingOffset);
            size_t kLen = rec.readingLen;

            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(key, q, minLen);
            if (cmp == 0) {
                if (kLen == qLen) return &rec;
                cmp = (kLen < qLen) ? -1 : 1;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
        return nullptr;
    }
};

class MappedEnDict {
public:
    MappedEnDict() = default;
    ~MappedEnDict() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        // Open with FILE_SHARE_READ only (no FILE_SHARE_DELETE) so Windows prevents deleting the standard LM while running!
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_hFile == INVALID_HANDLE_VALUE) return false;

        LARGE_INTEGER fsz = {};
        if (!GetFileSizeEx(_hFile, &fsz) || fsz.QuadPart < (LONGLONG)sizeof(AddyEnBinHeader)) {
            Close();
            return false;
        }
        _fileSize = (size_t)fsz.QuadPart;

        _hMap = CreateFileMappingW(_hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!_hMap) { Close(); return false; }

        _base = static_cast<const uint8_t*>(MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0));
        if (!_base) { Close(); return false; }

        const auto* hdr = reinterpret_cast<const AddyEnBinHeader*>(_base);
        if (std::memcmp(hdr->magic, "ADEN", 4) != 0 || hdr->version != 1) {
            Close();
            return false;
        }

        _wordCount = hdr->wordCount;
        size_t indexBytes = (size_t)_wordCount * sizeof(AddyEnRecord);
        if (sizeof(AddyEnBinHeader) + indexBytes > _fileSize) {
            Close();
            return false;
        }
        _index = reinterpret_cast<const AddyEnRecord*>(_base + sizeof(AddyEnBinHeader));
        _data = reinterpret_cast<const char*>(_base + sizeof(AddyEnBinHeader) + indexBytes);
        _dataSize = _fileSize - (sizeof(AddyEnBinHeader) + indexBytes);
        BuildAlphaBuckets();
        return true;
    }

    void Close() {
        if (_base) { UnmapViewOfFile(_base); _base = nullptr; }
        if (_hMap) { CloseHandle(_hMap); _hMap = nullptr; }
        if (_hFile != INVALID_HANDLE_VALUE) { CloseHandle(_hFile); _hFile = INVALID_HANDLE_VALUE; }
        _index = nullptr;
        _data = nullptr;
        _wordCount = 0;
        _fileSize = 0;
        _dataSize = 0;
        _bucketsReady = false;
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t WordCount() const { return _wordCount; }

    bool ContainsLowerAscii(std::string_view lowerWord) const {
        if (!_index || _wordCount == 0 || lowerWord.empty()) return false;
        uint32_t lo = 0, hi = _wordCount;
        char fc = lowerWord[0];
        if (_bucketsReady && fc >= 'a' && fc <= 'z') {
            size_t b = (size_t)(fc - 'a');
            lo = _alphaBucketPos[b];
            hi = _alphaBucketPos[b + 1];
        }
        const char* q = lowerWord.data();
        size_t qLen = lowerWord.size();

        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _index[mid];
            if (rec.offset + rec.length > _dataSize) return false;
            const char* key = _data + rec.offset;
            size_t kLen = rec.length;

            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::memcmp(key, q, minLen);
            if (cmp == 0) {
                if (kLen == qLen) return true;
                cmp = (kLen < qLen) ? -1 : 1;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
        return false;
    }

private:
    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const AddyEnRecord* _index = nullptr;
    const char* _data = nullptr;
    size_t _fileSize = 0;
    size_t _dataSize = 0;
    uint32_t _wordCount = 0;
    std::array<uint32_t, 27> _alphaBucketPos{};
    bool _bucketsReady = false;

    uint32_t LowerBoundFirstChar(char target) const {
        uint32_t lo = 0, hi = _wordCount;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _index[mid];
            char fc = (rec.length > 0 && rec.offset < _dataSize) ? _data[rec.offset] : 0;
            if (fc < target) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    void BuildAlphaBuckets() {
        if (!_index || _wordCount == 0) { _bucketsReady = false; return; }
        for (size_t i = 0; i <= 26; ++i) {
            _alphaBucketPos[i] = LowerBoundFirstChar((char)('a' + i));
        }
        _bucketsReady = true;
    }
};

#pragma pack(push, 1)
struct AddyLmHeader {
    char magic[4]; // "ADLM"
    uint32_t version;
    uint32_t unigramCount;
    uint32_t bigramCount;
    uint32_t dataOffset;
    uint32_t reserved;
};

struct AddyLmUniRecord {
    uint32_t keyOffset;
    uint16_t keyLen;
    uint32_t surfOffset;
    uint16_t surfLen;
    int16_t costBias;
    uint8_t posClass;
    uint8_t reserved;
};

struct AddyLmBiRecord {
    uint32_t keyOffset;
    uint16_t keyLen;
    uint32_t surfOffset;
    uint16_t surfLen;
    int16_t costBonus;
    uint16_t reserved;
};
#pragma pack(pop)

// Zero-Copy Memory-Mapped Pre-Trained Statistical Language Model (Mozc / azooKey inspired!)
class MappedLmDict {
public:
    MappedLmDict() = default;
    ~MappedLmDict() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        // Open with FILE_SHARE_READ only (no FILE_SHARE_DELETE) so Windows prevents deleting the standard LM while running!
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_hFile == INVALID_HANDLE_VALUE) return false;

        LARGE_INTEGER fsz = {};
        if (!GetFileSizeEx(_hFile, &fsz) || fsz.QuadPart < (LONGLONG)sizeof(AddyLmHeader)) {
            Close(); return false;
        }
        _fileSize = (size_t)fsz.QuadPart;

        _hMap = CreateFileMappingW(_hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!_hMap) { Close(); return false; }

        _base = static_cast<const uint8_t*>(MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0));
        if (!_base) { Close(); return false; }

        const auto* hdr = reinterpret_cast<const AddyLmHeader*>(_base);
        if (std::memcmp(hdr->magic, "ADLM", 4) != 0 || hdr->version != 1) {
            Close(); return false;
        }
        size_t expectedDataOff = sizeof(AddyLmHeader)
            + (size_t)hdr->unigramCount * sizeof(AddyLmUniRecord)
            + (size_t)hdr->bigramCount * sizeof(AddyLmBiRecord);
        if (hdr->dataOffset < expectedDataOff || hdr->dataOffset > _fileSize) {
            Close(); return false;
        }

        _uniCount = hdr->unigramCount;
        _biCount = hdr->bigramCount;
        _uniIndex = reinterpret_cast<const AddyLmUniRecord*>(_base + sizeof(AddyLmHeader));
        _biIndex = reinterpret_cast<const AddyLmBiRecord*>(_base + sizeof(AddyLmHeader) + (size_t)_uniCount * sizeof(AddyLmUniRecord));
        _data = _base + hdr->dataOffset;
        _dataSize = _fileSize - hdr->dataOffset;
        return true;
    }

    void Close() {
        if (_base) { UnmapViewOfFile(_base); _base = nullptr; }
        if (_hMap) { CloseHandle(_hMap); _hMap = nullptr; }
        if (_hFile != INVALID_HANDLE_VALUE) { CloseHandle(_hFile); _hFile = INVALID_HANDLE_VALUE; }
        _uniIndex = nullptr;
        _biIndex = nullptr;
        _data = nullptr;
        _fileSize = 0;
        _dataSize = 0;
        _uniCount = 0;
        _biCount = 0;
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t UnigramCount() const { return _uniCount; }
    uint32_t BigramCount() const { return _biCount; }
    uint32_t TotalCount() const { return _uniCount + _biCount; }

    bool LookupUnigram(std::wstring_view reading, std::wstring& outSurf, int& outCostBias, int& outPosClass) const {
        if (!_uniIndex || _uniCount == 0 || reading.empty()) return false;
        const wchar_t* q = reading.data();
        size_t qLen = reading.size();
        uint32_t lo = 0, hi = _uniCount;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _uniIndex[mid];
            if (rec.keyOffset + (size_t)rec.keyLen * 2 > _dataSize) return false;
            const wchar_t* k = reinterpret_cast<const wchar_t*>(_data + rec.keyOffset);
            size_t kLen = rec.keyLen;
            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(k, q, minLen);
            if (cmp == 0) {
                if (kLen == qLen) {
                    if (rec.surfOffset + (size_t)rec.surfLen * 2 > _dataSize) return false;
                    outSurf.assign(reinterpret_cast<const wchar_t*>(_data + rec.surfOffset), rec.surfLen);
                    outCostBias = (int)rec.costBias;
                    outPosClass = (int)rec.posClass;
                    return !outSurf.empty();
                }
                cmp = (kLen < qLen) ? -1 : 1;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
        return false;
    }

    // v1.2.0-pre.13: exact unigram lookup + common-prefix liveness in ONE lower-bound search.
    bool LookupUnigramEx(std::wstring_view reading, std::wstring& outSurf, int& outCostBias, int& outPosClass,
                         bool& prefixAlive) const {
        prefixAlive = false;
        if (!_uniIndex || _uniCount == 0 || reading.empty()) return false;
        const wchar_t* q = reading.data();
        size_t qLen = reading.size();
        uint32_t lo = 0, hi = _uniCount;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _uniIndex[mid];
            if (rec.keyOffset + (size_t)rec.keyLen * 2 > _dataSize) return false;
            const wchar_t* k = reinterpret_cast<const wchar_t*>(_data + rec.keyOffset);
            size_t kLen = rec.keyLen;
            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(k, q, minLen);
            if (cmp == 0 && kLen < qLen) cmp = -1;
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
        if (lo >= _uniCount) return false;
        const auto& rec = _uniIndex[lo];
        if (rec.keyOffset + (size_t)rec.keyLen * 2 > _dataSize || rec.keyLen < qLen) return false;
        const wchar_t* k = reinterpret_cast<const wchar_t*>(_data + rec.keyOffset);
        if (std::wmemcmp(k, q, qLen) != 0) return false;
        prefixAlive = true;
        if (rec.keyLen != qLen) return false;
        if (rec.surfOffset + (size_t)rec.surfLen * 2 > _dataSize) return false;
        outSurf.assign(reinterpret_cast<const wchar_t*>(_data + rec.surfOffset), rec.surfLen);
        outCostBias = (int)rec.costBias;
        outPosClass = (int)rec.posClass;
        return !outSurf.empty();
    }

    bool LookupBigram(std::wstring_view prevSurface, std::wstring_view nextReading,
                      std::wstring& outSurf, int& outCostBonus, std::wstring& scratchKey) const {
        if (!_biIndex || _biCount == 0 || prevSurface.empty() || nextReading.empty()) return false;
        scratchKey.clear();
        scratchKey.append(prevSurface.data(), prevSurface.size());
        scratchKey.push_back(L'\t');
        scratchKey.append(nextReading.data(), nextReading.size());

        const wchar_t* q = scratchKey.data();
        size_t qLen = scratchKey.size();
        uint32_t lo = 0, hi = _biCount;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            const auto& rec = _biIndex[mid];
            if (rec.keyOffset + (size_t)rec.keyLen * 2 > _dataSize) return false;
            const wchar_t* k = reinterpret_cast<const wchar_t*>(_data + rec.keyOffset);
            size_t kLen = rec.keyLen;
            size_t minLen = (kLen < qLen) ? kLen : qLen;
            int cmp = std::wmemcmp(k, q, minLen);
            if (cmp == 0) {
                if (kLen == qLen) {
                    if (rec.surfOffset + (size_t)rec.surfLen * 2 > _dataSize) return false;
                    outSurf.assign(reinterpret_cast<const wchar_t*>(_data + rec.surfOffset), rec.surfLen);
                    outCostBonus = (int)rec.costBonus;
                    return !outSurf.empty();
                }
                cmp = (kLen < qLen) ? -1 : 1;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid;
        }
        return false;
    }

private:
    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const AddyLmUniRecord* _uniIndex = nullptr;
    const AddyLmBiRecord* _biIndex = nullptr;
    const uint8_t* _data = nullptr;
    size_t _fileSize = 0;
    size_t _dataSize = 0;
    uint32_t _uniCount = 0;
    uint32_t _biCount = 0;
};
