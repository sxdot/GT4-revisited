#pragma once

#include "gt4r/base/types.h"

#include <array>
#include <optional>

namespace gt4r {

// The encrypted program file of Tourist Trophy (CORE.TT); docs/FORMATS.md "Tourist Trophy".
//
//   0x00      u8[8] nonce
//   0x08      the packed program (the layout of CORE.GT4), Salsa20/20 with a 16-byte key
//   end - 4   u32 check value
//
// The key is in the disc's boot program, every byte XOR 0x55. It is found there by trying each
// aligned 16 bytes as the key until the first block decrypts to a packed program's header.

using ProgramKey = std::array<u8, 16>;

// XORs `data` with the Salsa20/20 key stream of a 16-byte key and an 8-byte nonce, from block 0.
void salsa20_xor(std::span<u8> data, const ProgramKey& key, std::span<const u8, 8> nonce);

// The key in a boot program, or none.
std::optional<ProgramKey> find_program_key(ByteSpan boot, ByteSpan encrypted);

// The packed program inside an encrypted one (throws FormatError when it is too short).
Bytes decrypt_program(ByteSpan encrypted, const ProgramKey& key);

} // namespace gt4r
