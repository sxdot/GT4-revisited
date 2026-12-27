// Checks for the get-up clip's bone matrices (3F01B8 -> 769010). The
// synthetic checks build small motions by hand. The disc checks run only
// when TTR_DISC names the US disc image. They compare the EE
// arithmetic with the GT4 engine's host-float evaluator of the same program.
// ttfallcheck compares live samples against the original table.
#include "tt/rider_clip.h"

#include "base/file.h"
#include "tt/assets.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace tt::posture;
using Motion = gt4r::menu::SkeletonMotion;
namespace clip = tt::fall::clip;

void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
bool near(F a, float b, float tolerance = 2e-6f) { return std::abs(a.host() - b) <= tolerance; }
bool same(const clip::Mat4& a, const clip::Mat4& b) {
    for (int k = 0; k < 16; ++k)
        if (a.m[k].bits != b.m[k].bits) return false;
    return true;
}
bool identity(const clip::Mat4& a) {
    for (int k = 0; k < 16; ++k)
        if (a.m[k].bits != (k % 5 == 0 ? 0x3F800000u : 0u)) return false;
    return true;
}

Motion::Value constant(float v) { return {v, -1}; }
Motion::Op op(gt4r::u8 code, std::string name = {}, std::vector<Motion::Value> values = {}) {
    return {code, std::move(name), std::move(values)};
}
// One clip, one sequence of one entry that plays it from 0.
Motion motion(std::vector<Motion::Op> program, std::vector<Motion::Channel> channels = {}, float length = 2) {
    Motion m;
    Motion::Clip c;
    c.length = length;
    c.channels = std::move(channels);
    m.clips.push_back(c);
    Motion::Sequence s;
    s.length = length;
    Motion::Sequence::Entry e;
    e.clips = {0};
    e.duration = length;
    s.entries.push_back(e);
    m.sequences.push_back(s);
    m.program = std::move(program);
    return m;
}

void bezier() {
    // One piece from (0, 0) to (2, 3), controls 1 and 2: the line v = 3u.
    Motion::Channel c;
    c.start = 0, c.first = 0;
    c.pieces.push_back({1, 2, 2, 3});
    check(clip::channel(c, f(0)).bits == 0, "u = 0 gives the first value exactly");
    check(clip::channel(c, f(1)).bits == f(1.5f).bits, "a straight piece at its middle");
    check(clip::channel(c, f(2)).bits == f(3).bits, "u = 1 gives the end value");
    // 5616F0 does not clamp u: the last piece and the first piece extend.
    check(clip::channel(c, f(3)).bits == f(4.5f).bits, "past the last key the last piece extends");
    check(clip::channel(c, f(-1)).bits == f(-1.5f).bits, "before the first key the first piece extends");
    // A real curve: B(u) = (1-u)^3 v0 + 3u(1-u)^2 c1 + 3u^2(1-u) c2 + u^3 v1.
    Motion::Channel k;
    k.start = 0, k.first = 0;
    k.pieces.push_back({1, -1, 1, 0.25f});
    k.pieces.push_back({2, 2, 3, 1});
    const auto host = [](float v0, float c1, float c2, float v1, float u) {
        const float w = 1 - u;
        return w * w * w * v0 + 3 * w * w * u * c1 + 3 * w * u * u * c2 + u * u * u * v1;
    };
    check(near(clip::channel(k, f(0.25f)), host(0, 1, -1, 0.25f, 0.25f)), "first piece");
    check(near(clip::channel(k, f(2)), host(0.25f, 2, 2, 1, 0.5f)), "second piece");
    check(near(clip::channel(k, f(1)), 0.25f), "an interior key uses the earlier piece at u = 1");
    // Past the end the last piece continues as a cubic.
    check(near(clip::channel(k, f(4)), host(0.25f, 2, 2, 1, 1.5f), 1e-5f), "past the end, the second piece at u = 1.5");
}

void euler() {
    const Quat q = clip::euler(f(0), f(0), f(0));
    check(q.x.bits == 0 && q.y.bits == 0 && q.z.bits == 0 && q.w.bits == 0x3F800000u, "no turn");
    // x first, then y, then z: q = qz qy qx.
    const float x = 0.3f, y = -0.7f, z = 1.1f;
    const Quat e = clip::euler(f(x), f(y), f(z));
    const float sx = std::sin(x / 2), cx = std::cos(x / 2), sy = std::sin(y / 2), cy = std::cos(y / 2);
    const float sz = std::sin(z / 2), cz = std::cos(z / 2);
    check(near(e.x, sx * cy * cz - cx * sy * sz, 1e-6f) && near(e.y, cx * sy * cz + sx * cy * sz, 1e-6f) &&
              near(e.z, cx * cy * sz - sx * sy * cz, 1e-6f) && near(e.w, cx * cy * cz + sx * sy * sz, 1e-6f),
          "452318 order");
}

void program() {
    const float quarter = 1.57079637f;
    Motion m = motion({op(2), op(5, {}, {constant(1), constant(2), constant(3)}),
                       op(0x13, {}, {constant(0), constant(0), constant(quarter)}), op(4, "PELVIS"), op(2),
                       op(0x13, {}, {constant(quarter), constant(0), constant(0)}), op(4, "LTHIGH_BONE"), op(3),
                       op(4, "LSHANK_BONE"), op(4, "NOT_A_BONE"), op(3), op(4, "CRANIUM")});
    const clip::Matrices out = clip::matrices(m, f(0));
    const clip::Mat4& p = out[kPelvis];
    // Rows are the turned axes: z by +90 turns x to y and y to -x.
    check(near(p.m[0], 0) && near(p.m[1], 1) && near(p.m[4], -1) && near(p.m[5], 0) && near(p.m[10], 1), "turn about z");
    check(p.m[12].bits == f(1).bits && p.m[13].bits == f(2).bits && p.m[14].bits == f(3).bits, "translation row");
    // A child turns in its parent's frame: current = turn x parent.
    const clip::Mat4& t = out[kLThigh];
    check(near(t.m[0], 0) && near(t.m[1], 1) && near(t.m[2], 0), "the child's x is the parent's");
    check(near(t.m[4], 0) && near(t.m[5], 0) && near(t.m[6], 1), "the child's y is the parent's z");
    check(near(t.m[8], 1) && near(t.m[9], 0) && near(t.m[10], 0), "the child's z is minus the parent's y");
    check(same(out[kLShank], p), "pop restores the matrix bit for bit");
    check(identity(out[kCranium]), "the last pop returns to the identity");
    check(identity(out[kNeck]), "a node the program never names keeps the identity");
    const auto r = tt::fall::clip_rotations(m, f(0));
    for (int i = 0; i < 9; ++i) check(r[kLThigh].m[i].bits == t.m[4 * (i / 3) + i % 3].bits, "clip_rotations takes rows");

    bool threw = false;
    try {
        clip::matrices(motion({op(6, {}, {constant(1)})}), f(0));
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "an operation outside the get-up subset is refused");
}

void sequence_time() {
    Motion m = motion({}, {}, 2);
    check(clip::place(m, 0, f(0.5f)).time.bits == f(0.5f).bits, "inside the sequence");
    check(clip::place(m, 0, f(2)).time.bits == 0, "3F1AF0 wraps the full length to 0");
    check(near(clip::place(m, 0, f(2.5f)).time, 0.5f), "and past it");
    check(near(clip::place(m, 0, f(-0.5f)).time, 1.5f), "floor wraps a negative time");
    // Two entries: the second plays clip 1 from its offset, reversed.
    Motion::Clip second;
    m.clips.push_back(second);
    Motion::Sequence::Entry e;
    e.start = 1, e.offset = 0.25f, e.duration = 1, e.clips = {1}, e.reversed = true;
    m.sequences[0].entries.push_back(e);
    const clip::Place p = clip::place(m, 0, f(1.25f));
    check(p.entry == 1 && p.clip == 1, "3F1BA8 finds the second entry");
    // Reversed: (start + (start + duration)) - t, then less start, plus offset.
    check(near(p.time, (1 + (1 + 1) - 1.25f) - 1 + 0.25f), "reversed entry time");
    check(clip::place(m, 0, f(0.75f)).entry == 0, "the first entry before the second's start");
}

// Disc checks: the supplied clip against the GT4 engine's evaluator.
void disc() {
    const char* iso = std::getenv("TTR_DISC");
    if (!iso) {
        std::cout << "disc checks skipped (TTR_DISC unset)\n";
        return;
    }
    auto file = gt3r::File::open(iso);
    check(bool(file), "Cannot open TTR_DISC");
    auto image = tt::mount(*file);
    gt3r::Volume volume(image, 0, image.size(), "TT.VOL");
    const auto data = tt::require(volume, "pit/getupTEST");
    const gt3r::ByteSpan bytes(data);
    const Motion m = Motion::parse(bytes.subspan(gt3r::rd32(data, 4), gt3r::rd32(data, 8) - gt3r::rd32(data, 4)));
    check(m.sequences.size() == 1 && m.sequences[0].entries.size() == 1, "one sequence of one entry");
    for (const auto& op : m.program) check(op.code == 2 || op.code == 3 || op.code == 4 || op.code == 5 || op.code == 0x13, "subset");
    for (const auto& c : m.clips[0].channels) check(!c.pieces.empty(), "every channel has a piece");

    float worst = 0;
    for (int frame = 0; frame < 161; ++frame) {
        const float t = float(frame) / 60;
        const clip::Matrices ee = clip::matrices(m, f(t));
        const auto host = m.nodes(t, gt3r::render::Mat4::identity());
        check(host.size() == size_t(kNodes), "the program names all twenty nodes");
        for (int n = 0; n < kNodes; ++n) {
            const auto& h = host.at(kNodeNames[n]);
            for (int k = 0; k < 16; ++k) worst = std::max(worst, std::abs(ee[size_t(n)].m[k].host() - h.m[size_t(k)]));
            // Rotation rows stay unit length.
            for (int r = 0; r < 3; ++r) {
                const float x = ee[size_t(n)].m[4 * r].host(), y = ee[size_t(n)].m[4 * r + 1].host(),
                            z = ee[size_t(n)].m[4 * r + 2].host();
                check(std::abs(x * x + y * y + z * z - 1) < 1e-4f, "unit rows");
            }
        }
        const clip::Matrices again = clip::matrices(m, f(t));
        for (int n = 0; n < kNodes; ++n) check(same(ee[size_t(n)], again[size_t(n)]), "repeatable");
    }
    std::cout << "getupTEST: largest difference from the host-float evaluator " << worst << "\n";
    check(worst < 1e-4f, "agrees with the host-float evaluator");
}

} // namespace

int main() {
    try {
        bezier();
        euler();
        program();
        sequence_time();
        disc();
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
    std::cout << "rider clip checks passed\n";
}
