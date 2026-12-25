#pragma once

// A car file (car/lod/<model>, car/menu/<model>): "CAR4", a header of offsets to the car's
// parts; docs/formats/model.md "Cars".

#include "gt4r/base/types.h"
#include "gt4r/formats/model/mdls.h"

#include <optional>
#include <string>
#include <vector>

namespace gt4r::car {

struct CarFile {
    u32 info = 0;        // +0x10: lamps, camera mounts, the driver's place
    u32 collision = 0;   // +0x14
    u32 body = 0;        // +0x18: MDLS
    u32 body_paint = 0;  // +0x1C: Pat0 (0: in the file next to this one, <model>.pat)
    u32 wheel = 0;       // +0x20: MDLS, four models (front left, front right, rear left, rear right)
    u32 wheel_paint = 0; // +0x24
    u32 wing = 0;        // +0x28: MDLS
    u32 tire[2] = {};    // +0x2C, +0x30: MDLS, front and rear
    u32 driver = 0;      // +0x34

    static bool is_car(ByteSpan d) { return d.size() >= 0x40 && gt3r::has_magic(d, "CAR4"); }
    // Throws FormatError.
    static CarFile parse(ByteSpan file);
};

// A suspension link (info +0x48: count, offset; 0x38 bytes each): a part of the body drawn in
// a frame built each frame from three points (docs/formats/model.md "Suspension link").
struct SuspensionLink {
    struct Point {
        float pos[3] = {};
        s16 kind = 0;  // 0 a point of the body, 1 of wheel `index`'s frame, 2 of link `index`'s frame
        s16 index = 0;
    };
    Point points[3]; // the origin, a point along x, a point fixing the roll
};
constexpr size_t kMaxSuspensionLinks = 16; // the game builds at most 16 (callbacks 20-35)
// The car's links, at most kMaxSuspensionLinks (none for a file without them).
std::vector<SuspensionLink> suspension_links(ByteSpan file, const CarFile& c);

// The height the top of each axle's tire may reach in the model's frame (info +0x58 front, +0x5C
// rear, metres; docs/formats/model.md "Car info"): 0 for no limit, and for a file without them.
struct TireTops {
    float top[2] = {};
};
TireTops tire_tops(ByteSpan file, const CarFile& c);

// A bike's geometry (Tourist Trophy's bike files: info +0x60 -> 24 floats; docs/formats/model.md
// "Bike geometry"), in the model's frame (y up, the front at -z), metres and radians. The steering axis
// runs through `head` and `axis`; both tires stand on one ground, the rear one under `rear_axle`. The
// model's origin is the swingarm's pivot.
struct BikeGeometry {
    float head[2] = {};      // +0x08: y, z of a point at the steering axis's top
    float axis[2] = {};      // +0x14: y, z of a lower point on the steering axis
    float fork_offset = 0;   // +0x1C: the front axle ahead of the steering axis
    float fork_length = 0;   // +0x20: the front axle below `head` along the axis
    float travel[2] = {};    // +0x24, +0x28: the fork's bounds (the axle's place along the axis, negated)
    float lock[2] = {};      // +0x2C, +0x30: the steering's bounds
    float rear_axle[2] = {}; // +0x38: y, z
    float swing[2] = {};     // +0x40, +0x44: the swingarm's bounds about its angle at rest
    float rim_radius[2] = {}, tire_radius[2] = {}, half_width[2] = {}; // +0x48: front, then rear
    // The ground's height: under the rear tire.
    float ground() const { return rear_axle[0] - tire_radius[1]; }
    // The front axle's y, z: its tire on the ground, `wheelbase` ahead of the rear axle (0: where
    // the steering axis is at that height).
    void front_axle(float wheelbase, float out[2]) const;
    // The steering axis's lean back from upright.
    float rake() const;
    // The swingarm's angle at rest (about x, from the pivot back to the rear axle) and its length.
    float swing_rest() const;
    float swing_length() const;
};
// Where a bike holds its rider (the same block): the seat, and by side (0 left, the model's -x) the handlebar's grip and
// the bar's direction outward there, both in the steering head's frame, and the peg.
struct BikeRest {
    std::array<float, 3> seat{};                        // +0x84
    std::array<std::array<float, 3>, 2> grip{}, bar{}; // +0x9C: {the right's grip, its bar}, the left's
    std::array<std::array<float, 3>, 2> peg{};          // +0xCC: the right's, the left's
};
// Nothing for a car's file.
std::optional<BikeRest> bike_rest(ByteSpan file, const CarFile& c);
// A bike's tire set (in units of its rim's radius, the tire from about 0.84 to 1.30, its inside within
// the rim) reshaped to axle `axle`'s tire in units of `unit` (1: metres; the rim's radius: the wheel's
// own units): the part inside the rim scaled by the rim's radius, the rest stretched to reach the
// tire's; across, the set's width made the tire's, centered on the axle.
void size_bike_tire(gt3r::scene::Model& tire, const BikeGeometry& g, int axle, float unit);

// Nothing for a file without one (every car's).
std::optional<BikeGeometry> bike_geometry(ByteSpan file, const CarFile& c);
// The points of a bike that touch the road when it leans (info +0x30: its pegs, stand, exhaust, bars): x across, y up from the
// model's origin, metres. None for a car's file.
std::vector<std::array<float, 2>> contact_points(ByteSpan file, const CarFile& c);

// "Pat0": a car's paints as patches of its model set. Header: +0x10 s16 paints, +0x12 s16
// patches per paint; +0x20 u32 offsets[paints x patches], each -> u32 target (from the model
// set's start), u32 bytes, the bytes. A paint is put on by copying its patches over the set.
u32 paint_count(ByteSpan pat);
// The model set with a paint's patches applied. Throws FormatError.
Bytes apply_paint(ByteSpan mdls, ByteSpan pat, u32 paint);

// Where a car's wheels go, from the database (specdb.h car_wheels()). Index 0 front, 1 rear.
struct Wheels {
    float wheelbase = 0;      // m
    float outer_width[2] = {}; // m: across the tires' outer faces
    float tire_diameter[2] = {};
    float tire_width[2] = {};
    bool valid() const { return wheelbase > 0 && tire_diameter[0] > 0 && tire_width[0] > 0; }
};

struct Options {
    u32 paint = 0;
    bool wheels = true;
    bool textures = true;
    int lod = 0;
};
// The whole car as a still model: the painted body, and with `wheels` its four wheels and
// tires. `pat`: the paint file's bytes when the car file has none inside (empty: unpainted).
gt3r::scene::Model build_car(ByteSpan file, ByteSpan pat, const Wheels* wheels, const Options& opt = {}, const std::string& name = {});

} // namespace gt4r::car
