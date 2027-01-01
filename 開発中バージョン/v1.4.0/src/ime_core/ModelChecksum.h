#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// CRC-32/ISO-HDLC for the on-disk models, identical to zlib.crc32(payload).
// Eight independent lookups per block reduce the delay at the first keystroke.
// The model headers and weights already require little-endian Windows.
namespace AddyModelFile {
using Table = std::array<std::array<uint32_t,256>,8>;

constexpr Table Tables() {
    Table t{};
    for (uint32_t i=0; i<256; ++i) {
        uint32_t v=i;
        for (int j=0; j<8; ++j) v=(v>>1) ^ ((v&1) ? 0xedb88320u : 0u);
        t[0][i]=v;
    }
    for (size_t k=1; k<t.size(); ++k) {
        for (size_t i=0; i<256; ++i) {
            const auto v=t[k-1][i];
            t[k][i]=(v>>8) ^ t[0][v&255];
        }
    }
    return t;
}

inline uint32_t Crc32(const uint8_t* p, size_t n) {
    static constexpr Table t=Tables();
    uint32_t crc=~0u;
    while (n>=8) {
        uint32_t a;
        std::memcpy(&a,p,sizeof(a));
        a^=crc;
        crc=t[7][a&255] ^ t[6][(a>>8)&255] ^ t[5][(a>>16)&255] ^ t[4][a>>24] ^
            t[3][p[4]] ^ t[2][p[5]] ^ t[1][p[6]] ^ t[0][p[7]];
        p+=8;
        n-=8;
    }
    while (n--) crc=t[0][(crc^*p++)&255] ^ (crc>>8);
    return ~crc;
}
} // namespace AddyModelFile
