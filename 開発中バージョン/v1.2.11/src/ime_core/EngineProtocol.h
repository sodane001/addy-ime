#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "Dictionary.h"

namespace AddyIpc {

static constexpr const wchar_t* PIPE_NAME = L"\\\\.\\pipe\\AddyIME_Engine_v1";
static constexpr const wchar_t* MUTEX_NAME = L"Local\\AddyIME_Engine_SingleInstance_v1";
static constexpr const wchar_t* ENGINE_VERSION = L"1.2.11";

// v1.2.10: some requests have a new last field. It is read only when it is there, so that a DLL loaded before an update goes on working:
// OP_TRY_MIXED: enableLearning (1 when missing); OP_CONVERT: the whole text before a clause that was cut anew (ConvertClause());
// OP_RECORD_LEARNING: the text that was shown first, before another candidate was chosen. It answers 1 when something was learned.
enum OpCode : uint8_t {
    OP_PING = 0,
    OP_IS_LIKELY_ENGLISH = 1,
    OP_HAS_USER_WORD = 2,
    OP_TRY_MIXED = 3,
    OP_SEGMENT_CLAUSES = 4,
    OP_CONVERT = 5,
    OP_RECORD_LEARNING = 6,
    OP_LOG_HISTORY = 7,
    OP_SEGMENT_AND_CONVERT = 8,
    OP_ADJUST_CAND_PREF = 9,
    OP_UNLEARN_ENTRY = 10
};

struct BinWriter {
    std::vector<uint8_t> buf;

    void Reserve(size_t n) { buf.reserve(n); }

    void WriteU8(uint8_t v) { buf.push_back(v); }

    void WriteU32(uint32_t v) {
        uint8_t b[4] = {
            (uint8_t)(v & 0xFF),
            (uint8_t)((v >> 8) & 0xFF),
            (uint8_t)((v >> 16) & 0xFF),
            (uint8_t)((v >> 24) & 0xFF)
        };
        buf.insert(buf.end(), b, b + 4);
    }

    void WriteI32(int32_t v) { WriteU32((uint32_t)v); }

    void WriteWStr(const std::wstring& s) {
        uint32_t len = (uint32_t)s.size();
        WriteU32(len);
        if (len > 0) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(s.data());
            buf.insert(buf.end(), p, p + len * sizeof(wchar_t));
        }
    }

    void WriteCandidates(const std::vector<CandidateItem>& items) {
        WriteU32((uint32_t)items.size());
        for (const auto& c : items) {
            WriteWStr(c.text);
            WriteWStr(c.annotation);
            uint8_t flags = (c.isUserWord ? 1 : 0)
                          | (c.isAutoEnglish ? 2 : 0)
                          | (c.isAutoCorrected ? 4 : 0)
                          | (c.isLearned ? 8 : 0);
            WriteU8(flags);
        }
    }
};

struct BinReader {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t pos = 0;

    BinReader(const uint8_t* d, size_t s) : data(d), size(s), pos(0) {}

    bool ReadU8(uint8_t& out) {
        if (pos + 1 > size) return false;
        out = data[pos++];
        return true;
    }

    bool ReadU32(uint32_t& out) {
        if (pos + 4 > size) return false;
        out = (uint32_t)data[pos]
            | ((uint32_t)data[pos + 1] << 8)
            | ((uint32_t)data[pos + 2] << 16)
            | ((uint32_t)data[pos + 3] << 24);
        pos += 4;
        return true;
    }

    bool ReadI32(int32_t& out) {
        uint32_t u = 0;
        if (!ReadU32(u)) return false;
        out = (int32_t)u;
        return true;
    }

    bool ReadWStr(std::wstring& out) {
        uint32_t len = 0;
        if (!ReadU32(len)) return false;
        size_t bytes = (size_t)len * sizeof(wchar_t);
        if (len > 1000000 || pos + bytes > size) return false;
        out.resize(len);
        if (len > 0) {
            std::memcpy(&out[0], data + pos, bytes);
            pos += bytes;
        }
        return true;
    }

    bool ReadCandidates(std::vector<CandidateItem>& out) {
        uint32_t count = 0;
        if (!ReadU32(count) || count > 10000) return false;
        out.clear();
        out.reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            CandidateItem item;
            uint8_t flags = 0;
            if (!ReadWStr(item.text) || !ReadWStr(item.annotation) || !ReadU8(flags)) return false;
            item.isUserWord = (flags & 1) != 0;
            item.isAutoEnglish = (flags & 2) != 0;
            item.isAutoCorrected = (flags & 4) != 0;
            item.isLearned = (flags & 8) != 0;
            out.push_back(std::move(item));
        }
        return true;
    }
};

inline bool WriteAll(HANDLE hPipe, const uint8_t* data, DWORD len) {
    DWORD total = 0;
    while (total < len) {
        DWORD written = 0;
        if (!WriteFile(hPipe, data + total, len - total, &written, nullptr) || written == 0) {
            return false;
        }
        total += written;
    }
    return true;
}

inline bool ReadAll(HANDLE hPipe, uint8_t* data, DWORD len) {
    DWORD total = 0;
    while (total < len) {
        DWORD got = 0;
        if (!ReadFile(hPipe, data + total, len - total, &got, nullptr) || got == 0) {
            return false;
        }
        total += got;
    }
    return true;
}

inline bool SendFrame(HANDLE hPipe, const std::vector<uint8_t>& payload) {
    uint32_t len = (uint32_t)payload.size();
    uint8_t stackBuf[4096];
    if (len + 4 <= sizeof(stackBuf)) {
        stackBuf[0] = (uint8_t)(len & 0xFF);
        stackBuf[1] = (uint8_t)((len >> 8) & 0xFF);
        stackBuf[2] = (uint8_t)((len >> 16) & 0xFF);
        stackBuf[3] = (uint8_t)((len >> 24) & 0xFF);
        if (len > 0) std::memcpy(stackBuf + 4, payload.data(), len);
        return WriteAll(hPipe, stackBuf, len + 4);
    }
    std::vector<uint8_t> framed(len + 4);
    framed[0] = (uint8_t)(len & 0xFF);
    framed[1] = (uint8_t)((len >> 8) & 0xFF);
    framed[2] = (uint8_t)((len >> 16) & 0xFF);
    framed[3] = (uint8_t)((len >> 24) & 0xFF);
    if (len > 0) std::memcpy(framed.data() + 4, payload.data(), len);
    return WriteAll(hPipe, framed.data(), len + 4);
}

inline bool RecvFrame(HANDLE hPipe, std::vector<uint8_t>& outPayload) {
    uint8_t hdr[4] = {};
    if (!ReadAll(hPipe, hdr, 4)) return false;
    uint32_t len = (uint32_t)hdr[0]
        | ((uint32_t)hdr[1] << 8)
        | ((uint32_t)hdr[2] << 16)
        | ((uint32_t)hdr[3] << 24);
    if (len > 8 * 1024 * 1024) return false;
    outPayload.resize(len);
    if (len > 0 && !ReadAll(hPipe, outPayload.data(), len)) return false;
    return true;
}

} // namespace AddyIpc
