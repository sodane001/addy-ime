// Test the shared payload checksum against the v1.3.7 byte-wise implementation.
#include "ModelChecksum.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <random>
#include <vector>

static uint32_t oldCrc(const uint8_t* data, size_t n) {
    uint32_t table[256];
    for (uint32_t i=0; i<256; ++i) {
        uint32_t x=i;
        for (int k=0; k<8; ++k) x=(x>>1) ^ (x&1 ? 0xedb88320u : 0u);
        table[i]=x;
    }
    uint32_t v=~0u;
    for (size_t i=0; i<n; ++i) v=table[(v^data[i])&255] ^ (v>>8);
    return ~v;
}

int wmain(int argc,wchar_t** argv) {
    using namespace AddyModelFile;
    if (Crc32(nullptr,0) || Crc32(reinterpret_cast<const uint8_t*>("123456789"),9)!=0xcbf43926u) return 1;
    std::mt19937 rng(138);
    std::vector<uint8_t> bytes(65536+32);
    for (auto& v:bytes) v=static_cast<uint8_t>(rng());
    size_t tests=2;
    for (int off=0; off<32; ++off) {
        for (size_t j=0; j<576; ++j) {
            const auto* s=bytes.data()+off;
            const size_t n=j<512 ? j : rng()%65537;
            if (Crc32(s,n)!=oldCrc(s,n)) return 2;
            ++tests;
        }
    }
    printf("%zu samples passed\n",tests);
    using Clock=std::chrono::steady_clock;
    using Ms=std::chrono::duration<double,std::milli>;
    std::vector<std::vector<uint8_t>> files;
    size_t size=0;
    for (int i=1; i<argc; ++i) {
        std::ifstream f(argv[i],std::ios::binary|std::ios::ate);
        if (!f || f.tellg()<=0) return 3;
        auto& data=files.emplace_back(size_t(f.tellg()));
        f.seekg(0);
        if (!f.read(reinterpret_cast<char*>(data.data()),data.size())) return 4;
        size+=data.size();
    }
    if (!size) return 0;
    for (int i=0;i<5;++i) {
        std::vector<uint32_t> old,now;
        auto a=Clock::now();
        for (const auto& file:files) old.push_back(oldCrc(file.data(),file.size()));
        auto b=Clock::now();
        for (const auto& file:files) now.push_back(Crc32(file.data(),file.size()));
        auto c=Clock::now();
        if (old!=now) return 5;
        printf("%zu bytes from %zu files    byte %.3f ms    block %.3f ms\n",
               size,files.size(),Ms(b-a).count(),Ms(c-b).count());
    }
    return 0;
}
