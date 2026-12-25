#include "gt4r/formats/model/car_model.h"

#include "formats/course/course_model.h"
#include "formats/model/gtm1.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gt4r::car {

CarFile CarFile::parse(ByteSpan d) {
    if (!is_car(d)) throw FormatError("not a CAR4 car file");
    CarFile c;
    c.info = rd32(d, 0x10), c.collision = rd32(d, 0x14);
    c.body = rd32(d, 0x18), c.body_paint = rd32(d, 0x1C);
    c.wheel = rd32(d, 0x20), c.wheel_paint = rd32(d, 0x24), c.wing = rd32(d, 0x28);
    c.tire[0] = rd32(d, 0x2C), c.tire[1] = rd32(d, 0x30), c.driver = rd32(d, 0x34);
    for (u32 off : {c.body, c.wheel, c.tire[0], c.tire[1]})
        if (off && (off >= d.size() || !mdls::is_mdls(d.subspan(off)))) throw FormatError("CAR4: a part is not a model set");
    if (!c.body) throw FormatError("CAR4: no body");
    return c;
}

std::vector<SuspensionLink> suspension_links(ByteSpan d, const CarFile& c) {
    std::vector<SuspensionLink> out;
    if (!c.info || u64(c.info) + 0x50 > d.size()) return out;
    const u32 n = std::min<u32>(rd32(d, c.info + 0x48), u32(kMaxSuspensionLinks)), at = rd32(d, c.info + 0x4C);
    for (u32 k = 0; k < n && u64(at) + 0x38 * (u64(k) + 1) <= d.size(); ++k) {
        SuspensionLink l;
        for (size_t i = 0; i < 3; ++i) {
            const size_t o = at + 0x38 * size_t(k) + 0x10 * i;
            std::memcpy(l.points[i].pos, d.data() + o, 12);
            l.points[i].kind = s16(rd16(d, o + 0xC)), l.points[i].index = s16(rd16(d, o + 0xE));
        }
        out.push_back(l);
    }
    return out;
}

TireTops tire_tops(ByteSpan d, const CarFile& c) {
    TireTops t;
    if (!c.info || u64(c.info) + 0x60 > d.size()) return t;
    std::memcpy(t.top, d.data() + c.info + 0x58, 8);
    for (float& v : t.top)
        if (!std::isfinite(v) || v < 0) v = 0;
    return t;
}

std::optional<BikeGeometry> bike_geometry(ByteSpan d, const CarFile& c) {
    if (!c.info || u64(c.info) + 0x64 > d.size()) return std::nullopt;
    const u32 at = rd32(d, c.info + 0x60);
    if (!at || u64(at) + 0x60 > d.size() || at < c.info + 0x64) return std::nullopt;
    float f[24];
    std::memcpy(f, d.data() + at, sizeof f);
    for (float v : f)
        if (!std::isfinite(v) || std::abs(v) > 10) return std::nullopt;
    // The x of each point is 0 (the middle line): +0x00 the head's, +0x10 the axis point's, +0x34
    // the rear axle's.
    if (f[0] != 0 || f[1] != 0 || f[4] != 0 || f[13] != 0) return std::nullopt;
    BikeGeometry g;
    g.head[0] = f[2], g.head[1] = f[3], g.axis[0] = f[5], g.axis[1] = f[6], g.rear_axle[0] = f[14], g.rear_axle[1] = f[15];
    g.fork_offset = f[7], g.fork_length = f[8], g.travel[0] = f[9], g.travel[1] = f[10], g.lock[0] = f[11], g.lock[1] = f[12];
    g.swing[0] = f[16], g.swing[1] = f[17];
    for (int axle = 0; axle < 2; ++axle) {
        g.rim_radius[axle] = f[18 + 3 * axle], g.tire_radius[axle] = f[19 + 3 * axle], g.half_width[axle] = f[20 + 3 * axle];
        if (g.tire_radius[axle] <= 0.1f || g.tire_radius[axle] > 0.6f || g.rim_radius[axle] >= g.tire_radius[axle] || g.half_width[axle] <= 0)
            return std::nullopt;
    }
    // The steering axis leans back from the head; the rear axle is behind the head.
    if (g.head[0] <= g.axis[0] || g.rear_axle[1] <= g.head[1]) return std::nullopt;
    return g;
}

std::optional<BikeRest> bike_rest(ByteSpan d, const CarFile& c) {
    if (!bike_geometry(d, c)) return std::nullopt;
    const u32 at = rd32(d, c.info + 0x60);
    constexpr size_t kFrom = 0x84, kFloats = 24;
    if (u64(at) + kFrom + 4 * kFloats > d.size()) return std::nullopt;
    float f[kFloats];
    std::memcpy(f, d.data() + at + kFrom, sizeof f);
    for (float v : f)
        if (!std::isfinite(v) || std::abs(v) > 10) return std::nullopt;
    const auto point = [&](size_t i) { return std::array<float, 3>{f[i], f[i + 1], f[i + 2]}; };
    BikeRest r;
    r.seat = point(0);
    for (size_t side = 0; side < 2; ++side) {
        const size_t grip = 6 + 6 * (1 - side);
        r.grip[side] = point(grip), r.bar[side] = point(grip + 3), r.peg[side] = point(18 + 3 * (1 - side));
        if (r.bar[side] == std::array<float, 3>{}) return std::nullopt;
    }
    return r;
}

std::vector<std::array<float, 2>> contact_points(ByteSpan d, const CarFile& c) {
    std::vector<std::array<float, 2>> out;
    if (!bike_geometry(d, c)) return out;
    const u32 n = std::min<u32>(rd32(d, c.info + 0x30), 64), at = rd32(d, c.info + 0x34);
    for (u32 k = 0; k < n && u64(at) + 0x10 * (u64(k) + 1) <= d.size(); ++k) {
        float f[2];
        std::memcpy(f, d.data() + at + 0x10 * k, sizeof f);
        if (std::isfinite(f[0]) && std::isfinite(f[1])) out.push_back({f[0], f[1]});
    }
    return out;
}

void BikeGeometry::front_axle(float wheelbase, float out[2]) const {
    out[0] = ground() + tire_radius[0];
    if (wheelbase > 0) {
        out[1] = rear_axle[1] - wheelbase;
        return;
    }
    out[1] = head[1] + (out[0] - head[0]) * (head[1] - axis[1]) / (head[0] - axis[0]);
}

float BikeGeometry::rake() const { return std::atan((axis[1] - head[1]) / (axis[0] - head[0])); }
float BikeGeometry::swing_rest() const { return rear_axle[1] != 0 ? -std::atan(rear_axle[0] / rear_axle[1]) : 0.0f; }
float BikeGeometry::swing_length() const { return std::hypot(rear_axle[0], rear_axle[1]); }

u32 paint_count(ByteSpan pat) { return pat.size() >= 0x20 && gt3r::has_magic(pat, "Pat0") ? rd16(pat, 0x10) : 0; }

Bytes apply_paint(ByteSpan set, ByteSpan pat, u32 paint) {
    const u32 size = mdls::read_header(set).size;
    Bytes out(set.begin(), set.begin() + size);
    const u32 paints = paint_count(pat);
    if (paint >= paints) return out;
    const u32 patches = rd16(pat, 0x12);
    for (u32 k = 0; k < patches; ++k) {
        const u32 at = rd32(pat, 0x20 + 4 * (size_t(paint) * patches + k));
        const u32 target = rd32(pat, at), bytes = rd32(pat, at + 4);
        if (at + 8 + u64(bytes) > pat.size() || u64(target) + bytes > out.size()) throw FormatError("Pat0: patch out of range");
        std::memcpy(out.data() + target, pat.data() + at + 8, bytes);
    }
    return out;
}

namespace {

// A model's extent along x, and its largest distance from the x axis.
struct Extent {
    float x0 = 0, x1 = 0, radius = 0;
};
Extent extent(const gt3r::scene::Model& m) {
    Extent e;
    bool first = true;
    for (const gt3r::scene::Mesh& mesh : m.meshes)
        for (const gt3r::scene::Vertex& v : mesh.vertices) {
            if (first || v.pos[0] < e.x0) e.x0 = v.pos[0];
            if (first || v.pos[0] > e.x1) e.x1 = v.pos[0];
            e.radius = std::max(e.radius, std::hypot(v.pos[1], v.pos[2]));
            first = false;
        }
    return e;
}

// Puts a part in place: scaled along x and across it, turned half round about y for the
// right side, then moved (column-major matrix; mesh.transform is applied after the mesh's own).
void place(gt3r::scene::Model& m, float sx, float sr, bool right, float x, float y, float z) {
    for (gt3r::scene::Mesh& mesh : m.meshes) {
        for (gt3r::scene::Vertex& v : mesh.vertices) {
            float px = v.pos[0] * sx, pz = v.pos[2] * sr;
            float nx = v.normal[0], nz = v.normal[2];
            if (right) px = -px, pz = -pz, nx = -nx, nz = -nz;
            v.pos[0] = px + x, v.pos[1] = v.pos[1] * sr + y, v.pos[2] = pz + z;
            v.normal[0] = nx, v.normal[2] = nz;
        }
    }
}

// A part of a bike built with its draw program's alpha test and culling, as a race car's are
// (race/car_visual.cpp car_options()): the brake discs', sprockets' and chain's pictures are
// cut-outs (texel alpha 0 or 255), drawn whole without the test as dark squares.
gt3r::scene::Model build_bike_part(ByteSpan set, const mdls::Options& mo, const std::string& name) {
    gt3r::gtm1::Options o;
    o.node = mo.model;
    o.run.lod = mo.lod;
    o.run.texture_lod = mo.texture_list;
    o.textures = mo.textures;
    o.program_alpha_test = true;
    o.program_cull = true;
    return mdls::build_model(set, o, mo.scene, name);
}

// A bike's tire set sized (size_bike_tire), then moved to the hub.
void place_bike_tire(gt3r::scene::Model& m, const BikeGeometry& g, int axle, float y, float z) {
    size_bike_tire(m, g, axle, 1.0f);
    for (gt3r::scene::Mesh& mesh : m.meshes)
        for (gt3r::scene::Vertex& v : mesh.vertices) v.pos[1] += y, v.pos[2] += z;
}

// A bike's two wheels (bike_geometry()): one on each axle on the middle line, the wheel set's left
// models (0 front, 2 rear) scaled by the rim's radius, the front and rear tire sets reshaped to the
// tire's size.
void add_bike_wheels(gt3r::scene::Model& model, ByteSpan file, const CarFile& c, const BikeGeometry& g, float wheelbase, const mdls::Options& mo) {
    float hub[2][2];
    g.front_axle(wheelbase, hub[0]);
    hub[1][0] = g.rear_axle[0], hub[1][1] = g.rear_axle[1];
    for (int axle = 0; axle < 2; ++axle) {
        const u32 tire_at = c.tire[axle] ? c.tire[axle] : c.tire[0];
        if (tire_at) {
            mdls::Options to = mo;
            to.model = 0;
            gt3r::scene::Model tire = build_bike_part(file.subspan(tire_at), to, "tire");
            const Extent te = extent(tire);
            if (te.radius > 0 && te.x1 > te.x0) {
                place_bike_tire(tire, g, axle, hub[axle][0], hub[axle][1]);
                for (gt3r::scene::Mesh& mesh : tire.meshes) mesh.name = "tire";
                gt3r::course::append_model(model, std::move(tire));
            }
        }
        mdls::Options wo = mo;
        wo.model = axle * 2;
        wo.scene.outside_sets[mdls::kWheelFaceSlot] = mdls::kWheelFaceSet;
        wo.scene.wheel_face = 0;
        gt3r::scene::Model w = build_bike_part(file.subspan(c.wheel), wo, "wheel");
        const float rim = g.rim_radius[axle];
        place(w, rim, rim, false, 0, hub[axle][0], hub[axle][1]);
        for (gt3r::scene::Mesh& mesh : w.meshes) mesh.name = "wheel";
        gt3r::course::append_model(model, std::move(w));
    }
}

} // namespace

void size_bike_tire(gt3r::scene::Model& m, const BikeGeometry& g, int axle, float unit) {
    const Extent e = extent(m);
    if (!(e.radius > 0) || !(e.x1 > e.x0) || !(unit > 0)) return;
    const float rim = g.rim_radius[axle] / unit, radius = g.tire_radius[axle] / unit;
    const float sx = 2.0f * g.half_width[axle] / unit / (e.x1 - e.x0), cx = 0.5f * (e.x0 + e.x1);
    const float out = e.radius > 1.0f ? (radius - rim) / (e.radius - 1.0f) : radius / e.radius;
    for (gt3r::scene::Mesh& mesh : m.meshes)
        for (gt3r::scene::Vertex& v : mesh.vertices) {
            const float r = std::hypot(v.pos[1], v.pos[2]);
            const float to = r <= 1.0f || e.radius <= 1.0f ? r * (e.radius > 1.0f ? rim : radius / e.radius) : rim + (r - 1.0f) * out;
            const float k = r > 0 ? to / r : 0;
            v.pos[0] = (v.pos[0] - cx) * sx, v.pos[1] *= k, v.pos[2] *= k;
        }
}

gt3r::scene::Model build_car(ByteSpan file, ByteSpan pat, const Wheels* wheels, const Options& opt, const std::string& name) {
    const CarFile c = CarFile::parse(file);
    mdls::Options mo;
    mo.textures = opt.textures;
    mo.lod = opt.lod;
    // The body's models: 0 the body, 1 its light shadow, 2 its contact shadow, 3 the exhaust flame.
    mo.model = 0;
    if (c.body_paint && c.body_paint < file.size()) pat = file.subspan(c.body_paint);
    const std::optional<BikeGeometry> bike = bike_geometry(file, c);
    const Bytes painted = paint_count(pat) ? apply_paint(file.subspan(c.body), pat, opt.paint) : Bytes{};
    const ByteSpan body = painted.empty() ? file.subspan(c.body) : ByteSpan(painted);
    gt3r::scene::Model model = bike ? build_bike_part(body, mo, name) : mdls::build_model(body, mo, name);
    model.name = name;
    if (bike) {
        if (opt.wheels && c.wheel) add_bike_wheels(model, file, c, *bike, wheels ? wheels->wheelbase : 0, mo);
        model.compute_bounds();
        return model;
    }
    if (!opt.wheels || !wheels || !wheels->valid() || !c.wheel) {
        model.compute_bounds();
        return model;
    }
    // The wheel and tire sets are in units of their own: the tire one unit wide from its outer
    // face at x = 0, the rim's radius 0.8 where the tire's outer radius is about 1.3. Both are
    // scaled across by the tire's radius over the tire model's, and along by the tire's width.
    // A set's models are a left wheel; the right side's is turned half round.
    for (int axle = 0; axle < 2; ++axle) {
        const u32 tire_at = c.tire[axle] ? c.tire[axle] : c.tire[0];
        if (!tire_at) continue;
        mdls::Options to = mo;
        to.model = 0;
        const gt3r::scene::Model tire = mdls::build_model(file.subspan(tire_at), to, "tire");
        const Extent te = extent(tire);
        if (te.radius <= 0 || te.x1 <= te.x0) continue;
        const float radius = wheels->tire_diameter[axle] * 0.5f, width = wheels->tire_width[axle];
        const float sr = radius / te.radius, sx = width / (te.x1 - te.x0);
        const float z = (axle == 0 ? 0.5f : -0.5f) * wheels->wheelbase; // the front is +z
        for (int side = 0; side < 2; ++side) {
            const float x = (side == 0 ? -0.5f : 0.5f) * wheels->outer_width[axle];
            gt3r::scene::Model t = tire;
            place(t, sx, sr, side == 1, x, radius, z);
            for (gt3r::scene::Mesh& mesh : t.meshes) mesh.name = "tire";
            gt3r::course::append_model(model, std::move(t));
            mdls::Options wo = mo;
            wo.model = axle * 2 + side;
            wo.scene.outside_sets[mdls::kWheelFaceSlot] = mdls::kWheelFaceSet;
            wo.scene.wheel_face = 0; // each wheel's still face: the set its program asks for
            gt3r::scene::Model w = mdls::build_model(file.subspan(c.wheel), wo, "wheel");
            place(w, sx, sr, side == 1, x, radius, z);
            for (gt3r::scene::Mesh& mesh : w.meshes) mesh.name = "wheel";
            gt3r::course::append_model(model, std::move(w));
        }
    }
    model.compute_bounds();
    return model;
}

} // namespace gt4r::car
