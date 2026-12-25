#include "gt4r/sim/tt_bike_row.h"

#include "gt4r/sim/ai/ee_math.h"
#include "gt4r/sim/car_spec.h"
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

// 0x2FEA08, in its order.
void derive(TtBikeRow& r) {
    r.length84 = gt3r::ee::sqrt(r.at(0x18) * r.at(0x18) + r.at(0x1C) * r.at(0x1C));
    r.angle80 = ai::atan2(-(r.at(0x2C) - r.at(0x24)), -(r.at(0x28) - r.at(0x20)));
    // ❓ cosf / sinf (0x4A5C50 / 0x4A5D18, Gran Turismo 4's 0x57D1F0 / 0x57D2B8): the shared engine's (base/ee_math.h).
    const F c = gt3r::ee::cos(r.angle80), s = gt3r::ee::sin(r.angle80);
    r.at8C = (r.at(0x34) - r.at(0x38) * c) - r.at(0x3C) * s;
    r.at88 = (r.at(0x30) + r.at(0x38) * s) - r.at(0x3C) * c;
    r.at94 = r.at(0x74) * c;
    r.at9C = r.at(0x70) * c;
    r.wheelbase90 = r.at(0x1C) - r.at8C;
}

std::optional<u32> settings_block(const Program& program);
std::optional<u32> block_byte(const Program& program, u32 block, u32 o);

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
    derive(r);
    return r;
}

std::optional<TtBikeRow> tt_bike_row(const Program& program, const Spec& spec) {
    std::optional<TtBikeRow> out = tt_bike_row(program);
    const auto blk = out ? settings_block(program) : std::nullopt;
    const auto less = blk ? block_byte(program, *blk, 0x2A) : std::nullopt;
    if (!less || (spec.bike[14] & 0x7FFFFFFF) == 0) return out; // (no front tire: not a bike's CHASSIS row)
    TtBikeRow& r = *out;
    // The CHASSIS row's float at +0x08 + 4 i.
    auto g = [&](u32 o) { return F::raw(spec.bike[(o - 8) / 4]); };
    auto put = [&](u32 o, F v) { r.f[o / 4] = v; };
    const F half = F::raw(0x3F000000), worn = gt3r::ee::int_to_f(s32(*less)) * F::raw(0x38D1B715);
    put(0x00, g(0x40) - g(0x44) * half), put(0x04, g(0x40) - worn), put(0x08, g(0x44));
    put(0x0C, g(0x48) - g(0x4C) * half), put(0x10, g(0x48) - worn), put(0x14, g(0x4C));
    put(0x18, g(0x08)), put(0x1C, g(0x0C));
    put(0x20, g(0x10)), put(0x24, g(0x14)), put(0x30, g(0x10)), put(0x34, g(0x14));
    put(0x28, g(0x18)), put(0x2C, g(0x1C));
    put(0x38, g(0x20)), put(0x3C, g(0x24));
    put(0x74, g(0x28)), put(0x70, g(0x2C)), put(0x6C, -g(0x30));
    put(0x7C, g(0x38)), put(0x78, g(0x3C));
    derive(r);
    return out;
}

std::optional<TtLeanLimit> tt_lean_limit(const Program& program, F height, F front_width, std::span<const std::array<float, 2>> points) {
    const auto blk = settings_block(program);
    const auto most = blk ? block_byte(program, *blk, 0x61) : std::nullopt, margin = blk ? block_byte(program, *blk, 0x62) : std::nullopt;
    if (!most || !margin) return std::nullopt;
    F angle = gt3r::ee::int_to_f(s32(*most)) * F::raw(0x3C8EFA34);
    const F spare = gt3r::ee::int_to_f(s32(*margin)) * F::raw(0x3AE4C385), half = front_width * F::raw(0x3F000000);
    for (const std::array<float, 2>& p : points) {
        F x = F(p[0]);
        if (x < F()) x = -x;
        if (x < half) continue; // (within the tire)
        // The lean at which the point meets the road, the tire's round crown under it: three rounds from upright.
        const F y = (height + F(p[1])) - half;
        F a = F::raw(0x3FC90FDA);
        for (int i = 0; i < 3; ++i) a = ai::atan2(y, x - half / gt3r::ee::sin(a));
        a = a - spare;
        if (a < angle) angle = a;
    }
    return TtLeanLimit{angle, gt3r::ee::tan(angle)};
}

F tt_head_angle(const TtBikeRow& row, u8 spec_29) {
    return spec_29 != 0 ? gt3r::ee::int_to_f(spec_29) * F::raw(0x3C8EFA34) : row.angle80;
}

F tt_trail(const TtBikeRow& row, F head_angle, F front_radius) {
    // ❓ tanf (0x4A5DE0, Gran Turismo 4's 0x57D380) and cosf: the shared engine's.
    const F t = front_radius * gt3r::ee::tan(head_angle);
    return t - row.at(0x38) / gt3r::ee::cos(head_angle);
}

namespace {

std::optional<u32> settings_block(const Program& program) {
    constexpr u32 kLui = 0x2FF4B0, kAddiu = 0x2FF4C0;
    u32 lui = 0, addiu = 0;
    if (!word(program, kLui, lui) || !word(program, kAddiu, addiu)) return std::nullopt;
    // lui $v1, hi / addiu $fp, $v1, lo
    if ((lui & 0xFFFF0000u) != 0x3C030000u || (addiu & 0xFFFF0000u) != 0x247E0000u) return std::nullopt;
    return (lui << 16) + u32(s32(s16(u16(addiu & 0xFFFF))));
}

std::optional<u32> block_byte(const Program& program, u32 block, u32 o) {
    u32 w = 0;
    if (!word(program, (block + o) & ~3u, w)) return std::nullopt;
    return (w >> (8 * ((block + o) & 3))) & 0xFF;
}

} // namespace

std::optional<TtBikeSettings> tt_bike_settings(const Program& program) {
    const auto blk = settings_block(program);
    if (!blk) return std::nullopt;
    auto byte = [&](u32 o) { return block_byte(program, *blk, o); };
    TtBikeSettings s;
    const auto a = byte(0x58), b = byte(0x59), c = byte(0x5C), d = byte(0x5E), e = byte(0x66);
    if (!a || !b || !c || !d || !e) return std::nullopt;
    s.roll_on = *a, s.trail_on = *b, s.lat_cos_on = *c, s.lean_radius_on = *d, s.steer_mode = *e;
    return s;
}

std::optional<TtCamber> tt_camber(const Program& program) {
    using gt3r::ee::int_to_f;
    const auto blk = settings_block(program);
    if (!blk) return std::nullopt;
    bool ok = true;
    auto b = [&](u32 o) -> u32 {
        const auto v = block_byte(program, *blk, o);
        if (!v) ok = false;
        return v ? *v : 0;
    };
    const F one = F::raw(0x3F800000), centi = F::raw(0x3C23D70A), kmh = F::raw(0x3E8E38E3);
    TtCamber k;
    k.inv_ref = b(0x20) ? one / int_to_f(s32(b(0x20))) : F();
    k.gain = int_to_f(s32(b(0x21))) * centi;
    k.ramp_lo = int_to_f(s32(b(0x22))) * kmh, k.ramp_hi = int_to_f(s32(b(0x23))) * kmh;
    k.ramp_slope = k.ramp_lo < k.ramp_hi ? one / (k.ramp_hi - k.ramp_lo) : F();
    k.slide_lo = int_to_f(s32(b(0x26))) * kmh, k.slide_hi = int_to_f(s32(b(0x27))) * kmh;
    k.slide_floor = one - int_to_f(100 - s32(b(0x28))) * centi;
    k.slide_slope = b(0x26) < b(0x27) ? (k.slide_floor - one) / (k.slide_hi - k.slide_lo) : F();
    k.slide_both = b(0x29), k.combined = b(0x64);
    if (!ok) return std::nullopt;
    return k;
}

F tt_camber_ramp(const TtCamber& k, F v) {
    if (v < F()) v = -v;
    if (v <= k.ramp_lo) return F();
    if (k.ramp_hi <= v) return F::raw(0x3F800000);
    return (v - k.ramp_lo) * k.ramp_slope;
}

F tt_camber_slide(const TtCamber& k, F v) {
    if (v < F()) v = -v;
    if (v <= k.slide_lo) return F::raw(0x3F800000);
    if (k.slide_hi <= v) return k.slide_floor;
    // ❓ as the program has it: above 1 between the two speeds (the slope is the floor less 1 over the band)
    return F::raw(0x3F800000) - (v - k.slide_lo) * k.slide_slope;
}

std::optional<TtRider> tt_rider(const Program& program, s16 spec_20) {
    using gt3r::ee::int_to_f;
    const auto blk = settings_block(program);
    if (!blk) return std::nullopt;
    bool ok = true;
    auto b = [&](u32 o) -> u32 {
        const auto v = block_byte(program, *blk, o);
        if (!v) ok = false;
        return v ? *v : 0;
    };
    auto sb = [&](u32 o) { return s32(int8_t(u8(b(o)))); };
    auto sh = [&](u32 o) { return s32(s16(u16(b(o) | (b(o + 1) << 8)))); };
    const F milli = F::raw(0x3A83126F), tenth = F::raw(0x3DCCCCCC), micro = F::raw(0x358637BB), deg = F::raw(0x3C8EFA34);
    const F gravity = F::raw(0x411CCCCC), hundred = F::raw(0x42C80000), one = F::raw(0x3F800000);
    TtRider r;
    r.gravity_gain = int_to_f(sh(0x00)) * milli;
    r.force_gain = int_to_f(sh(0x02)) * milli;
    r.force_gain7 = int_to_f(sh(0x04)) * milli;
    r.gyro_gain = int_to_f(sh(0x06)) * milli;
    const F weight_k = int_to_f(sh(0x08)) * tenth, inertia_k = int_to_f(sh(0x0A)) * tenth;
    r.rate_damp = (int_to_f(sb(0x0C)) * micro) / deg;
    r.lean_band = int_to_f(s32(b(0x0D))) * deg;
    r.band = int_to_f(s32(b(0x0E))) * deg;
    r.drive_gain = int_to_f(sb(0x0F)) * milli;
    r.lean_slew = hundred / int_to_f(s32(b(0x31)));
    r.friction_new = b(0x5A) != 0;
    r.away = int_to_f(s32(b(0x68))) * tenth, r.toward = int_to_f(s32(b(0x69))) * tenth;
    r.damp_away = int_to_f(s32(b(0x6A))) * tenth, r.damp_toward = int_to_f(s32(b(0x6B))) * tenth;
    const u32 rmax = b(0x6C);
    r.rate_max = rmax != 0 ? int_to_f(s32(rmax)) * deg : F::raw(0x42FB53CF);
    r.yaw_gain = int_to_f(s32(b(0x6D))) * deg;
    r.friction = int_to_f(s32(b(0x6E))) * tenth;
    r.airborne_spring = b(0x6F) != 0;
    r.cpu_away = int_to_f(s32(b(0x70))) * tenth, r.cpu_toward = int_to_f(s32(b(0x71))) * tenth;
    // The converter (0x3089F8, a bike): with +0x7F set, the spec's +0x20 (150 where 0) / 100 scales both.
    const F gw = weight_k * gravity; // (9.8 x the setting, as 0x30985C)
    if (b(0x7F) != 0) {
        const F m = int_to_f(spec_20 != 0 ? s32(spec_20) : 150) / hundred;
        r.weight = (m * gravity) * weight_k, r.inv_inertia = m / inertia_k;
    } else r.weight = gw, r.inv_inertia = one / inertia_k;
    if (!ok) return std::nullopt;
    return r;
}

u8 tt_program_byte(const Program& program, u32 addr) {
    const ByteSpan img = program.image();
    if (addr < program.base() || addr - program.base() >= img.size()) return 0;
    return img[addr - program.base()];
}

std::optional<u32> tt_static_block(const Program& program) {
    u32 lui = 0, addiu = 0;
    if (!word(program, 0x3A0CBC, lui) || !word(program, 0x3A0E78, addiu)) return std::nullopt;
    // lui $t7, hi / addiu $v0, $t7, lo
    if ((lui & 0xFFFF0000u) != 0x3C0F0000u || (addiu & 0xFFFF0000u) != 0x25E20000u) return std::nullopt;
    return (lui << 16) + u32(s32(s16(u16(addiu & 0xFFFF))));
}

std::optional<TtBalance> tt_balance(const Program& program) {
    using gt3r::ee::int_to_f;
    const auto blk = settings_block(program);
    if (!blk) return std::nullopt;
    bool ok = true;
    auto b = [&](u32 o) -> s32 {
        const auto v = block_byte(program, *blk, o);
        if (!v) ok = false;
        return v ? s32(*v) : 0;
    };
    auto sb = [&](u32 o) { return s32(int8_t(u8(b(o)))); };
    const F hundredth = F::raw(0x3C23D70A), tenth = F::raw(0x3DCCCCCC), deg = F::raw(0x3C8EFA34), quarter = F::raw(0x3F490FD9);
    TtBalance r;
    r.torque_max = int_to_f(b(0x30)) * F::raw(0x411CCCCC);
    r.damp_peak = int_to_f(sb(0x3D)) * F::raw(0x3C9C74A8);
    r.gyro_steer = int_to_f(sb(0x43)) * tenth;
    r.gyro_yaw = {int_to_f(sb(0x44)) * tenth, int_to_f(sb(0x45)) * tenth};
    r.aim_limit = int_to_f(b(0x46)) * deg, r.cpu_aim_limit = int_to_f(b(0x47)) * deg;
    r.spring = (int_to_f(b(0x32)) * hundredth) / quarter, r.damp = int_to_f(b(0x36)) * hundredth;
    r.cpu_spring = (int_to_f(b(0x33)) * hundredth) / quarter, r.cpu_damp = int_to_f(b(0x37)) * hundredth;
    r.slide = int_to_f(b(0x3A)) * deg, r.slide_cancel = int_to_f(b(0x3B)) * hundredth, r.slide_spring = int_to_f(b(0x3C)) * hundredth;
    r.cpu_slide = int_to_f(b(0x4F)) * deg, r.cpu_slide_cancel = int_to_f(b(0x50)) * hundredth;
    r.cpu_slide_spring = int_to_f(b(0x51)) * hundredth;
    r.mix = int_to_f(b(0x17)) * hundredth;
    r.body_spring = int_to_f(b(0x12)) * F::raw(0x3F000000), r.body_damp = int_to_f(b(0x13)) * tenth;
    r.body_rate_max = int_to_f(b(0x15));
    r.body_band = int_to_f(b(0x1A)) * deg, r.body_return = int_to_f(b(0x1B));
    r.pitch_return = int_to_f(b(0x7D)) * tenth;
    if (!ok) return std::nullopt;
    return r;
}

std::optional<std::array<u8, 2>> tt_lean_grip(const Program& program) {
    const auto blk = settings_block(program);
    if (!blk) return std::nullopt;
    const auto p = block_byte(program, *blk, 0x2B), q = block_byte(program, *blk, 0x2C);
    if (!p || !q) return std::nullopt;
    return std::array<u8, 2>{u8(*p), u8(*q)};
}

} // namespace gt4r::sim
