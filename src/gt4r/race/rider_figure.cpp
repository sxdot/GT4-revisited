#include "gt4r/race/rider_figure.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace gt4r::race {

using namespace posture;
namespace ee = gt3r::ee;

namespace {

Skeleton skeleton_of(const std::array<float, 15>& sizes, float scale) {
    std::array<F, 15> z;
    for (size_t i = 0; i < z.size(); ++i) z[i] = f(sizes[i] * scale);
    return build_skeleton(z);
}

} // namespace

void fit_rider(RiderNumbers& n, const std::vector<mdls::Bone>& clothes) {
    const auto place_of = [&](int node, render::Vec3& at) {
        for (const mdls::Bone& b : clothes) {
            if (b.name != kNodeNames[node]) continue;
            const render::Mat4& m = b.inverse_bind;
            float v[3];
            for (int i = 0; i < 3; ++i) v[i] = -(m.at(0, i) * m.at(0, 3) + m.at(1, i) * m.at(1, 3) + m.at(2, i) * m.at(2, 3));
            at = {v[0], v[1], v[2]};
            return true;
        }
        return false;
    };
    render::Vec3 hip, knee;
    if (!place_of(kLThigh, hip) || !place_of(kLShank, knee) || !(n.sizes[1] > 0)) return;
    const render::Vec3 d = knee - hip;
    const float scale = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) / n.sizes[1];
    if (scale > 0.5f && scale < 2) n.skeleton = skeleton_of(n.sizes, scale);
}

RiderNumbers read_rider_numbers(ByteSpan d) {
    if (d.size() < 0x20 || !gt3r::has_magic(d, "RPA0")) throw FormatError("not a rider's numbers");
    std::map<u32, float> n;
    for (size_t at = 0x20; at + 8 <= d.size(); at += 8) {
        const u32 id = rd32(d, at);
        if (id < 0xE000 || id > 0xFFFF) break; // (the numbers' end)
        float v;
        std::memcpy(&v, d.data() + at + 4, 4);
        if (!std::isfinite(v)) throw FormatError("a rider's number out of range");
        n[id] = v;
    }
    const auto get = [&](u32 id) {
        const auto it = n.find(id);
        if (it == n.end()) throw FormatError("a rider's number is missing");
        return it->second;
    };
    RiderNumbers out;
    for (u32 i = 0; i < out.sizes.size(); ++i) out.sizes[i] = get(0xE100 + i);
    out.skeleton = skeleton_of(out.sizes, 1);
    for (u32 k = 0; k < kForms; ++k) {
        const u32 base = 0xF000 + 0x100 * k;
        RidingForm& r = out.forms[k];
        r.shift = get(base + 0x02), r.body_lean = get(base + 0x04), r.knee = get(base + 0x05), r.nod = get(base + 0x06);
        r.twist = get(base + 0x07), r.elbow = get(base + 0x08), r.drop = get(base + 0x09);
        r.recline_hung = get(base + 0x11), r.head_level = get(base + 0x12), r.recline = get(base + 0x13), r.seat_back = get(base + 0x14);
    }
    return out;
}

void RiderMotion::step(float roll_now, float dt) {
    constexpr float kFull = 0.523598f; // 30 degrees
    roll = roll_now;
    rate += ((std::clamp(roll / kFull, -1.0f, 1.0f) - hang) * 100.0f - rate * 20.0f) * dt;
    hang += rate * dt;
}

namespace {

V3 vec(const render::Vec3& v) { return {f(v.x), f(v.y), f(v.z)}; }
// The solver's frame: the model's with x and z negated.
V3 about(V3 v) { return {-v.x, v.y, -v.z}; }
V3 place(const std::array<float, 3>& v) { return {f(v[0]), f(v[1]), f(v[2])}; }

// What the body aims at.
struct Aim {
    V3 seat, hand[2], foot[2]; // in the solver's frame
    F recline;
};

// The back's angle from upright at which the arms reach the grips, and the most it may have.
void back_angles(const Skeleton& s, const Aim& a, F& reach, F& most) {
    const F y = ((a.hand[0].y + a.hand[1].y) * f(0.5f)) - a.seat.y;
    const F z = ee::min(a.hand[0].z, a.hand[1].z) - a.seat.z;
    const F d = ee::sqrt((y * y) + (z * z));
    const F back = ((s[kPelvis].len + s[kLowerSpine].len) + s[kMiddleSpine].len) + s[kScapula].len;
    const F arm = (s[kLUpperArm].len + s[kLForearm].len) + s[kLHand].len;
    const F c = clamp((((d * d) + (back * back)) - (arm * arm)) * f(0.5f) / (d * back), f(-1), f(1));
    const F sn = ee::sqrt(f(1) - (c * c));
    reach = asin(clamp(((ee::abs(z) / d) * c) - ((ee::abs(y) / d) * sn), f(-1), f(1)));
    most = posture::atan2(z, y) - f(kPi / 9);
}

Target target_of(Controls& c, const Skeleton& s, const Aim& a, Quat turn) {
    Target t;
    t.turn = turn;
    F reach, most;
    back_angles(s, a, reach, most);
    F sn, cs;
    ee::sincos(ee::min(reach + a.recline, most), sn, cs);
    const F back = ((s[kPelvis].len + s[kLowerSpine].len) + s[kMiddleSpine].len) + s[kScapula].len;
    const V3 along = rotate(axis_angle({f(0), -sn, cs}, c.lean), {f(0), cs, sn});
    t.pelvis = rotate(turn, a.seat + c.seat_offset);
    t.chest = rotate(turn, (along * (back * f(0.92f))) + a.seat + c.seat_offset);
    // (No further from the seat than the back is long.)
    const V3 up = t.chest - t.pelvis;
    const F far = back * f(0.97f);
    if (far * far < dot(up, up)) t.chest = t.pelvis + (normalized(up) * far);
    for (int k = 0; k < 2; ++k) t.hand[k] = rotate(turn, a.hand[k]), t.foot[k] = rotate(turn, a.foot[k]);
    t.chest_forward = rotate(turn, {f(0), sn, -cs});
    c.head_yaw_range = c.head_up_part = f(0.75f);
    return t;
}

// How far a leg opens for its knee to stand over `x` (the model's), from its place in the solve so far.
float knee_opening(V3 hip, V3 knee, float x, int side) {
    const float dx = (knee.x - hip.x).host(), dz = (knee.z - hip.z).host(), r = std::sqrt(dx * dx + dz * dz);
    if (r < 1e-4f) return 0;
    const auto angle = [&](float to) { return std::acos(std::clamp((to - hip.x.host()) / r, -1.0f, 1.0f)); };
    const float open = side == 0 ? angle(x) - angle(knee.x.host()) : angle(knee.x.host()) - angle(x);
    return std::clamp(open / kHalfPi, 0.0f, 1.0f);
}

} // namespace

void pose_rider(Skeleton& s, const RidingForm& form, const car::BikeRest& rest, const render::Mat4& head, const RiderMotion& m) {
    const Quat turn = mul(identity(), {f(0), f(1), f(0), f(0)}); // (half a turn about y: the solver's frame in the model's)
    const F zero = f(0), one = f(1), quarter = f(kPi / 4), roll = f(m.roll);
    const float hang = m.hang, over = std::fabs(hang);

    // The places: the grips 1.5 cm over the file's and 2 cm toward the front wheel.
    Aim a;
    a.seat = about(place(rest.seat) + V3{zero, zero, f(form.seat_back)});
    V3 bar[2];
    for (int k = 0; k < 2; ++k) {
        a.hand[k] = about(vec(head.transform_point({rest.grip[k][0], rest.grip[k][1], rest.grip[k][2]})) + V3{zero, f(0.015f), f(-0.02f)});
        a.foot[k] = about(place(rest.peg[k]));
        const render::Vec3 b = head.transform_point({rest.bar[k][0], rest.bar[k][1], rest.bar[k][2]}) - head.transform_point({0, 0, 0});
        bar[k] = normalized(vec(b));
    }
    a.recline = f(form.recline_hung * over + form.recline * (1 - over));

    Controls c;
    c.lean = clamp((f(form.body_lean) * roll) / quarter, -quarter, quarter);
    c.twist = clamp((f(form.twist) * roll) / quarter, f(-0.942477643f), f(0.942477643f));
    const float tilt = std::clamp(form.shift * 150.0f - 21.0f, 0.0f, 25.0f) * (kPi / 180.0f);
    c.pelvis_roll = clamp(f(hang * tilt), -quarter, quarter);
    const float past = over <= 0.05f ? 0.0f : hang > 0 ? hang - 0.05f : hang + 0.05f;
    c.seat_offset = {f(std::clamp(past * 0.5f, -form.shift, form.shift)), f(-hang * hang * form.drop), zero};
    c.head_pitch = f(form.nod);
    F sn, cs;
    ee::sincos(roll * f(form.head_level), sn, cs);
    c.head_up = rotate(turn, rotate(about_x(f(-0.628318548f)), {sn, cs, zero}));
    for (int k = 0; k < 2; ++k) c.elbow[k] = c.knee[k] = zero, c.shank_in[k] = one;
    const V3 look = rotate(turn, about({zero, f(-2.5f), f(-10)}));

    // The body first; then the arms and legs again, the knees out over the pegs or with the lean, and the
    // hands turned to the bars.
    Target t = target_of(c, s, a, turn);
    solve_target(c, s, t, &look);
    c.spine = c.head_on = 0;
    static constexpr int kThigh[2] = {kLThigh, kRThigh}, kShank[2] = {kLShank, kRShank};
    for (int k = 0; k < 2; ++k) {
        const float side = k ? -1.0f : 1.0f; // (the left's is the model's -x)
        const float open = knee_opening(s[kThigh[k]].pos, s[kShank[k]].pos, rest.peg[k][0] - side * 0.05f, k);
        const float leaned = std::clamp(form.knee * (side * m.roll / 0.174532920f - 1.0f), 0.0f, form.knee);
        c.knee[k] = f(std::clamp(std::max(open, leaned), 0.0f, 1.0f));
        c.elbow[k] = clamp(f(form.elbow), zero, one);
        t.palm[k] = bar[k]; // (the hand's outer edge, outward along the bar)
        c.hand_turn[k] = one;
    }
    solve_target(c, s, t, &look);
}

} // namespace gt4r::race
