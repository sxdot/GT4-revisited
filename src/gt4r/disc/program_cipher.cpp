#include "gt4r/disc/program_cipher.h"

#include "disc/core_image.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace gt4r {

namespace {

// Salsa20/20's block function over a 16-word state (the constants "expand 16-byte k" for a 16-byte key).
void salsa20_block(const ProgramKey& key, std::span<const u8, 8> nonce, u64 counter, u8 out[64]) {
    auto word = [](const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; };
    static constexpr char kTau[] = "expand 16-byte k";
    const u8* t = reinterpret_cast<const u8*>(kTau);
    const u32 k0 = word(&key[0]), k1 = word(&key[4]), k2 = word(&key[8]), k3 = word(&key[12]);
    const u32 in[16] = {word(t),      k0, k1, k2, k3, word(t + 4), word(&nonce[0]), word(&nonce[4]),
                        u32(counter), u32(counter >> 32), word(t + 8), k0, k1, k2, k3, word(t + 12)};
    u32 x[16];
    std::memcpy(x, in, sizeof x);
    auto quarter = [&x](int a, int b, int c, int d) {
        x[b] ^= std::rotl(x[a] + x[d], 7);
        x[c] ^= std::rotl(x[b] + x[a], 9);
        x[d] ^= std::rotl(x[c] + x[b], 13);
        x[a] ^= std::rotl(x[d] + x[c], 18);
    };
    for (int round = 0; round < 10; ++round) {
        quarter(0, 4, 8, 12), quarter(5, 9, 13, 1), quarter(10, 14, 2, 6), quarter(15, 3, 7, 11); // columns
        quarter(0, 1, 2, 3), quarter(5, 6, 7, 4), quarter(10, 11, 8, 9), quarter(15, 12, 13, 14); // rows
    }
    for (int i = 0; i < 16; ++i) {
        const u32 v = x[i] + in[i];
        out[4 * i] = u8(v), out[4 * i + 1] = u8(v >> 8), out[4 * i + 2] = u8(v >> 16), out[4 * i + 3] = u8(v >> 24);
    }
}

constexpr size_t kNonce = 8, kCheck = 4;

// Whether the first bytes of a decrypted program are a packed program's header: u16 0x0101, then an unpacked size
// larger than the packed data and within a PlayStation 2's memory.
bool plausible_header(ByteSpan head, size_t packed_size) {
    if (head.size() < 6 || rd16(head, 0) != 0x0101) return false;
    const u32 unpacked = rd32(head, 2);
    return unpacked > packed_size && unpacked <= 0x02000000;
}

} // namespace

void salsa20_xor(std::span<u8> data, const ProgramKey& key, std::span<const u8, 8> nonce) {
    u8 stream[64];
    for (size_t at = 0, block = 0; at < data.size(); at += 64, ++block) {
        salsa20_block(key, nonce, block, stream);
        const size_t n = std::min<size_t>(64, data.size() - at);
        for (size_t i = 0; i < n; ++i) data[at + i] ^= stream[i];
    }
}

Bytes decrypt_program(ByteSpan encrypted, const ProgramKey& key) {
    if (encrypted.size() < kNonce + kCheck + 6) throw FormatError("encrypted program: too short");
    Bytes body(encrypted.begin() + kNonce, encrypted.end() - kCheck);
    salsa20_xor(body, key, encrypted.first<kNonce>());
    return body;
}

std::optional<ProgramKey> find_program_key(ByteSpan boot, ByteSpan encrypted) {
    if (encrypted.size() < kNonce + kCheck + 64) return std::nullopt;
    const size_t packed_size = encrypted.size() - kNonce - kCheck;
    const ByteSpan first = encrypted.subspan(kNonce, 64);
    for (size_t at = 0; at + 16 <= boot.size(); at += 4) {
        ProgramKey key;
        for (size_t i = 0; i < 16; ++i) key[i] = boot[at + i] ^ 0x55;
        Bytes head(first.begin(), first.end());
        salsa20_xor(head, key, encrypted.first<kNonce>());
        if (!plausible_header(head, packed_size)) continue;
        try { // the whole program has to unpack with it
            gt3r::CoreImage::decode(decrypt_program(encrypted, key));
            return key;
        } catch (const std::exception&) {
        }
    }
    return std::nullopt;
}

} // namespace gt4r
