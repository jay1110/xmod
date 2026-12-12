#pragma once

#include <cstdint>
#include <string>

// N!tmod uses standard SHA-1 module IDs. Existing Xmod account IDs have a separate format.
inline std::string luaModuleSha1(const char *source, size_t length)
{
    std::string message(source, length);
    message.push_back(static_cast<char>(0x80));
    message.append((56 + 64 - message.size() % 64) % 64, '\0');
    const uint64_t bits = static_cast<uint64_t>(length) * 8;
    for (int shift = 56; shift >= 0; shift -= 8) message.push_back(static_cast<char>(bits >> shift));

    const auto rotate = [](uint32_t x, unsigned n) { return (x << n) | (x >> (32 - n)); };
    uint32_t hash[] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u};
    for (size_t block = 0; block < message.size(); block += 64) {
        uint32_t words[80];
        for (int i = 0; i < 16; ++i) {
            const unsigned char *p = reinterpret_cast<const unsigned char *>(message.data() + block + 4*i);
            words[i] = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
        }
        for (int i = 16; i < 80; ++i)
            words[i] = rotate(words[i-3] ^ words[i-8] ^ words[i-14] ^ words[i-16], 1);

        uint32_t a = hash[0], b = hash[1], c = hash[2], d = hash[3], e = hash[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5a827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ed9eba1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdcu; }
            else { f = b ^ c ^ d; k = 0xca62c1d6u; }
            const uint32_t next = rotate(a, 5) + f + e + k + words[i];
            e = d; d = c; c = rotate(b, 30); b = a; a = next;
        }
        hash[0] += a; hash[1] += b; hash[2] += c; hash[3] += d; hash[4] += e;
    }
    const char digits[] = "0123456789ABCDEF";
    std::string hex;
    hex.reserve(40);
    for (uint32_t word : hash)
        for (int shift = 28; shift >= 0; shift -= 4) hex.push_back(digits[(word >> shift) & 15]);
    return hex;
}
