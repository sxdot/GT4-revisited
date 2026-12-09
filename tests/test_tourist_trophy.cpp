// Tourist Trophy's encrypted program (program_cipher.h): the cipher against a published Salsa20 test vector, the key
// search on a made-up boot program and program (no game data), then the disc named by GT4R_TT_DISC.

#include "test_framework.h"

#include "disc/core_image.h"
#include "gt4r/disc/program_cipher.h"

#include <zlib.h>

#include <cstring>

using namespace gt4r;

namespace {

// A packed program in the layout CoreImage::decode reads: u16 0x0101, u32 unpacked size, raw DEFLATE of
// 256 bytes of header block, u32 0, u32 1 segment, u32 entry, then one segment.
Bytes made_up_program() {
    Bytes image(0x10C + 8 + 0x400, 0);
    auto put32 = [&image](size_t o, u32 v) { std::memcpy(image.data() + o, &v, 4); };
    put32(0x104, 1), put32(0x108, 0x100008), put32(0x10C, 0x100000), put32(0x110, 0x400);
    for (size_t i = 0; i < 0x400; ++i) image[0x114 + i] = u8(i * 7);
    Bytes packed(compressBound(uLong(image.size())) + 64);
    z_stream z{};
    deflateInit2(&z, 9, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
    z.next_in = image.data(), z.avail_in = uInt(image.size());
    z.next_out = packed.data() + 6, z.avail_out = uInt(packed.size() - 6);
    deflate(&z, Z_FINISH);
    packed.resize(6 + z.total_out);
    deflateEnd(&z);
    packed[0] = 1, packed[1] = 1;
    const u32 size = u32(image.size());
    std::memcpy(packed.data() + 2, &size, 4);
    return packed;
}

} // namespace

TEST(salsa20_test_vector) {
    // Salsa20/20, 128-bit key 80 00 .. 00, nonce 0: the first 16 bytes of the key stream.
    ProgramKey key{};
    key[0] = 0x80;
    const u8 nonce[8] = {};
    Bytes data(64, 0);
    salsa20_xor(data, key, std::span<const u8, 8>(nonce));
    static const u8 expected[16] = {0x4D, 0xFA, 0x5E, 0x48, 0x1D, 0xA2, 0x3E, 0xA0, 0x9A, 0x31, 0x02, 0x20, 0x50, 0x85, 0x99, 0x36};
    CHECK(std::memcmp(data.data(), expected, 16) == 0);
}

TEST(program_key_found_in_boot_program) {
    const Bytes plain = made_up_program();
    ProgramKey key;
    for (size_t i = 0; i < 16; ++i) key[i] = u8(0x31 + 13 * i);
    const u8 nonce[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    Bytes encrypted(nonce, nonce + 8);
    Bytes body = plain;
    salsa20_xor(body, key, std::span<const u8, 8>(nonce));
    encrypted.insert(encrypted.end(), body.begin(), body.end());
    encrypted.insert(encrypted.end(), {0, 0, 0, 0}); // the check value (not read)

    Bytes boot(0x2000, 0xA5);
    for (size_t i = 0; i < 16; ++i) boot[0x1230 + i] = key[i] ^ 0x55;
    const auto found = find_program_key(boot, encrypted);
    CHECK(found && *found == key);
    if (found) CHECK(decrypt_program(encrypted, *found) == plain);

    Bytes no_key(0x2000, 0xA5);
    CHECK(!find_program_key(no_key, encrypted));
}

TEST(tourist_trophy_disc) {
    const char* path = std::getenv("GT4R_TT_DISC");
    if (!path || !*path) SKIP("GT4R_TT_DISC not set");
    const auto disc = Disc::open(path);
    CHECK(disc->info().game == Game::TouristTrophy);
    CHECK(disc->info().verified);
    CHECK(disc->volumes().size() == 1 && disc->volumes()[0].paged);
    CHECK(disc->files().size() == 7088);
    const gt3r::CoreImage core = gt3r::CoreImage::decode(disc->read_program());
    CHECK(core.load_address == 0x100000 && core.entry_point == 0x100008 && core.image_size == 0x51B5FC);
    CHECK(disc->file("crs/tt_tsukuba") && disc->file("rider/lod/agv_0001") && disc->file("car/lod/ttap0001"));
}
