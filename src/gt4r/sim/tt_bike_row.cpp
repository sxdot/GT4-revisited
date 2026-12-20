#include "gt4r/sim/tt_bike_row.h"

#include "gt4r/sim/ai/ee_math.h"
#include "gt4r/sim/program.h"
#include "base/ee_math.h"

namespace gt4r::sim {

namespace {

using gt3r::ee::F;

constexpr u32 kRowRoutineLui = 0x2FE97C, kRowRoutineAddiu = 0x2FE984;

bool word(const Program& program, u32 addr, u32& out) {
    const ByteSpan img = program.image();
    if (addr < program.base() || addr - program.base() + 4 > img.size()) return false;
    const u32 o = addr - program.base();
    out = u32(img[o]) | (u32(img[o + 1]) << 8) | (u32(img[o + 2]) << 16) | (u32(img[o + 3]) << 24);
    return true;
}

} // namespace

std::optional<TtBikeRow> tt_bike_row(const Program& program) {
    u32 lui = 0, addiu = 0;
    if (!word(program, kRowRoutineLui, lui) || !word(program, kRowRoutineAddiu, addiu)) return std::nullopt;
    // lui $v0, hi / addiu $s0, $v0, lo
    if ((lui & 0xFFFF0000u) != 0x3C020000u || (addiu & 0xFFFF0000u) != 0x24500000u) return std::nullopt;
    const u32 table = (lui << 16) + u32(s32(s16(u16(addiu & 0xFFFF))));
    TtBikeRow r;
    for (u32 i = 0; i < r.f.size(); ++i) {
        u32 w = 0;
        if (!word(program, table + 4 * i, w)) return std::nullopt;
        r.f[i] = F::raw(w);
    }
    // 0x2FEA08, in its order.
    r.length84 = gt3r::ee::sqrt(r.at(0x18) * r.at(0x18) + r.at(0x1C) * r.at(0x1C));
    r.angle80 = ai::atan2(-(r.at(0x2C) - r.at(0x24)), -(r.at(0x28) - r.at(0x20)));
    // ❓ cosf / sinf (0x4A5C50 / 0x4A5D18, Gran Turismo 4's 0x57D1F0 / 0x57D2B8): the shared engine's (base/ee_math.h).
    const F c = gt3r::ee::cos(r.angle80), s = gt3r::ee::sin(r.angle80);
    r.at8C = (r.at(0x34) - r.at(0x38) * c) - r.at(0x3C) * s;
    r.at88 = (r.at(0x30) + r.at(0x38) * s) - r.at(0x3C) * c;
    r.at94 = r.at(0x74) * c;
    r.at9C = r.at(0x70) * c;
    r.wheelbase90 = r.at(0x1C) - r.at8C;
    return r;
}

F tt_head_angle(const TtBikeRow& row, u8 spec_29) {
    return spec_29 != 0 ? gt3r::ee::int_to_f(spec_29) * F::raw(0x3C8EFA34) : row.angle80;
}

F tt_trail(const TtBikeRow& row, F head_angle, F front_radius) {
    // ❓ tanf (0x4A5DE0, Gran Turismo 4's 0x57D380) and cosf: the shared engine's.
    const F t = front_radius * gt3r::ee::tan(head_angle);
    return t - row.at(0x38) / gt3r::ee::cos(head_angle);
}

std::optional<TtBikeSettings> tt_bike_settings(const Program& program) {
    constexpr u32 kLui = 0x2FF4B0, kAddiu = 0x2FF4C0;
    u32 lui = 0, addiu = 0;
    if (!word(program, kLui, lui) || !word(program, kAddiu, addiu)) return std::nullopt;
    // lui $v1, hi / addiu $fp, $v1, lo
    if ((lui & 0xFFFF0000u) != 0x3C030000u || (addiu & 0xFFFF0000u) != 0x247E0000u) return std::nullopt;
    const u32 block = (lui << 16) + u32(s32(s16(u16(addiu & 0xFFFF))));
    auto byte = [&](u32 o) -> std::optional<u32> {
        u32 w = 0;
        if (!word(program, (block + o) & ~3u, w)) return std::nullopt;
        return (w >> (8 * ((block + o) & 3))) & 0xFF;
    };
    TtBikeSettings s;
    const auto a = byte(0x58), b = byte(0x59), c = byte(0x5C), d = byte(0x5E), e = byte(0x66);
    if (!a || !b || !c || !d || !e) return std::nullopt;
    s.roll_on = *a, s.trail_on = *b, s.lat_cos_on = *c, s.lean_radius_on = *d, s.steer_mode = *e;
    return s;
}

} // namespace gt4r::sim
