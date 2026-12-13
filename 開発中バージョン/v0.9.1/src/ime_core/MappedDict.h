#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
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
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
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
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t TotalEntries() const { return _totalEntries; }
    uint32_t KeyCount() const { return _keyCount; }

    bool Contains(const std::wstring& reading) const {
        return FindRecord(reading) != nullptr;
    }

    bool Lookup(const std::wstring& reading, std::vector<MappedCandEntry>& out, size_t maxItems = 16) const {
        const AddyJpKeyRecord* rec = FindRecord(reading);
        if (!rec) return false;
        if (rec->payloadOffset >= _dataSize) return false;

        const uint8_t* p = _data + rec->payloadOffset;
        const uint8_t* end = _data + _dataSize;
        uint16_t count = rec->candCount;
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

private:
    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const AddyJpKeyRecord* _index = nullptr;
    const uint8_t* _data = nullptr;
    size_t _fileSize = 0;
    size_t _dataSize = 0;
    uint32_t _keyCount = 0;
    uint32_t _totalEntries = 0;

    const AddyJpKeyRecord* FindRecord(const std::wstring& reading) const {
        if (!_index || _keyCount == 0 || reading.empty()) return nullptr;
        uint32_t lo = 0, hi = _keyCount;
        const wchar_t* q = reading.c_str();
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
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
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
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t WordCount() const { return _wordCount; }

    bool ContainsLowerAscii(const std::string& lowerWord) const {
        if (!_index || _wordCount == 0 || lowerWord.empty()) return false;
        uint32_t lo = 0, hi = _wordCount;
        const char* q = lowerWord.c_str();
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
};
