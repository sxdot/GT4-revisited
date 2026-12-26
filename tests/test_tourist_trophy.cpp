// Tourist Trophy's encrypted program (program_cipher.h): the cipher against a published Salsa20 test vector, the key
// search on a made-up boot program and program (no game data), then the disc named by GT4R_TT_DISC: the disc, the bike
// database's wheel layouts and the showroom bikes with their two wheels.

#include "test_framework.h"

#include "disc/core_image.h"
#include "gt4r/disc/disc.h"
#include "gt4r/disc/program_cipher.h"
#include "gt4r/formats/db/specdb.h"
#include "gt4r/formats/model/car_model.h"
#include "gt4r/menu/layout.h"
#include "gt4r/race/car_pose.h"
#include "gt4r/race/rider_figure.h"
#include "gt4r/script/adc.h"
#include "gt4r/sim/car_spec.h"
#include "gt4r/sim/program.h"
#include "gt4r/sim/rules_chassis.h"
#include "gt4r/sim/showroom.h"
#include "gt4r/sim/tt_bike_row.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>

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

TEST(two_wheeler_fills_the_cars_wheel_slots) {
    race::CarState s;
    s.wheels[0].ground = 1, s.wheels[0].slip = 0.25f, s.wheels[0].smoke = 0.5f;
    s.wheels[1].ground = 2, s.wheels[1].slip = 0.75f, s.wheels[1].smoke = 1, s.wheels[1].spin = 3;
    s.wheels[2].ground = 9, s.wheels[3].ground = 9;
    race::two_wheeler_slots(s.wheels);
    CHECK(s.wheels[0].ground == 1 && s.wheels[1].ground == 1 && s.wheels[2].ground == 2 && s.wheels[3].ground == 2);
    CHECK(s.wheels[0].slip == 0.25f && s.wheels[2].slip == 0.75f && s.wheels[2].smoke == 1 && s.wheels[2].spin == 3);
    CHECK(s.wheels[1].slip == 0 && s.wheels[3].slip == 0 && s.wheels[1].smoke == 0 && s.wheels[3].smoke == 0);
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

namespace {

std::unique_ptr<Disc> tt_disc() {
    const char* path = std::getenv("GT4R_TT_DISC");
    return path && *path ? Disc::open(path) : nullptr;
}

db::SpecDb open_db(Disc& disc) {
    gt3r::Volume* vol = &disc.volume();
    return db::SpecDb(
        [vol](const std::string& path) -> std::optional<Bytes> {
            const gt3r::Volume::Entry* e = vol->find(path);
            return e ? std::optional<Bytes>(vol->read(*e)) : std::nullopt;
        },
        [vol](const std::string& dir) { return vol->list_dir(dir); }, "american");
}

std::optional<Bytes> read_file(Disc& disc, const std::string& path) {
    const gt3r::Volume::Entry* e = disc.volume().find(path);
    return e ? std::optional<Bytes>(disc.volume().read(*e)) : std::nullopt;
}

} // namespace

// The car rows in Gran Turismo 4's columns (the category behind the maker and the tuner), and the riders' tables.
TEST(tourist_trophy_car_rows_and_riders) {
    const std::unique_ptr<Disc> disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    db::SpecDb d = open_db(*disc);
    const db::Labels* cars = d.labels("GENERIC_CAR");
    const db::Table* rows = d.table("GENERIC_CAR");
    CHECK(cars && rows);
    const auto id = cars->id("yamaha_tz125_03");
    CHECK(id && rows->row(*id).size() == 27);
    CHECK(rows->row(*id)[0x11] == 1); // a racing bike
    size_t street = 0;
    for (size_t i = 0; i < rows->ids().size(); ++i) street += rows->row_at(i)[0x11] == 0;
    CHECK(street == 76);
    const db::Labels* sets = d.labels("RIDER_SET");
    const db::Table* set_rows = d.table("RIDER_SET");
    const db::Labels* gear = d.labels("RIDER_EQUIPMENTamerican");
    CHECK(sets && set_rows && gear && sets->entries.size() == 33);
    // Every set wears a suit or a jacket, whose standing model is on the disc.
    for (const auto& [label, row] : sets->entries) {
        const ByteSpan r = set_rows->row(row);
        CHECK(r.size() == 28);
        const u32 worn = gt3r::rd32(r, 0x08) ? gt3r::rd32(r, 0x08) : gt3r::rd32(r, 0x0C);
        const std::string* model = gear->label(worn);
        CHECK(model && disc->file("rider/menu/" + *model));
    }
}

// Every bike's wheels from its CHASSIS and tire rows (but five): a wheelbase, no width across an axle (one wheel on the middle
// line), and tires of a bike's size. The Yamaha YZF-R1 '05: 1,395 mm, 120/70 and 190/50 on 17-inch rims.
TEST(tourist_trophy_bike_wheels) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    db::SpecDb db = open_db(*disc);
    CHECK(db.tourist_trophy() && !db.prologue());
    const std::vector<db::CarEntry> bikes = db.cars();
    CHECK(bikes.size() == 132);
    int read = 0;
    for (const db::CarEntry& b : bikes) {
        db::SpecDb::WheelLayout l;
        if (!db.car_wheels(b.label, l)) continue;
        ++read;
        CHECK(l.wheelbase > 1.1f && l.wheelbase < 1.7f);
        for (int axle = 0; axle < 2; ++axle) {
            CHECK(l.outer_width[axle] == 0);
            CHECK(l.tire_diameter[axle] > 0.45f && l.tire_diameter[axle] < 0.75f);
            CHECK(l.tire_width[axle] > 0.05f && l.tire_width[axle] < 0.25f);
        }
    }
    // The five Suzuka 8 Hours team bikes' rows have no wheelbase (honda_7honda_05, moriwaki_motul_tiger_05,
    // kawasaki_trickstar_05, yoshimura_suzuki_jomo_05, yamaha_ysp_presto_05).
    CHECK(read == int(bikes.size()) - 5);
    db::SpecDb::WheelLayout r1;
    CHECK(db.car_wheels("yamaha_yzf_r1_05", r1));
    CHECK(std::abs(r1.wheelbase - 1.395f) < 1e-4f);
    CHECK(std::abs(r1.tire_diameter[0] - 0.600f) < 1e-3f && std::abs(r1.tire_diameter[1] - 0.622f) < 1e-3f);
    CHECK(std::abs(r1.tire_width[0] - 0.120f) < 1e-4f && std::abs(r1.tire_width[1] - 0.190f) < 1e-4f);
}

// Every bike file's geometry (car_model.h BikeGeometry): a steering axis leaning back 20 to 32 degrees, the rear axle
// behind the head, 17-inch rims on most, the fork's, the steering's and the swingarm's bounds about 0. The Yamaha YZF-R1 '05 (ttya0001): 25.3 degrees, the rear axle 0.580 behind
// the origin and 0.101 below it.
TEST(tourist_trophy_bike_geometry) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    int bikes = 0;
    for (const char* folder : {"car/menu", "car/open"})
        for (const std::string& name : disc->volume().list_dir(folder)) {
            if (name.empty() || name.back() == '/' || name.find('.') != std::string::npos) continue;
            const std::optional<Bytes> file = read_file(*disc, std::string(folder) + "/" + name);
            CHECK(file && car::CarFile::is_car(*file));
            if (!file) continue;
            const std::optional<car::BikeGeometry> g = car::bike_geometry(*file, car::CarFile::parse(*file));
            CHECK(g.has_value());
            if (!g) continue;
            ++bikes;
            const float rake = std::atan2(g->head[1] - g->axis[1], g->head[0] - g->axis[0]) * 57.2958f;
            CHECK(rake > 20 && rake < 32);
            CHECK(g->rear_axle[1] > 0 && g->head[1] < 0);
            // The moving parts' bounds (race/car_pose.h bike_frames): each about 0, the lock the same both ways.
            CHECK(g->fork_length > 0.6f && g->fork_length < 0.95f && g->fork_offset >= 0 && g->fork_offset < 0.1f);
            CHECK(g->travel[0] < 0 && g->travel[1] > 0 && g->swing[0] < 0 && g->swing[1] > 0);
            CHECK(g->lock[1] > 0.25f && g->lock[1] < 0.75f && g->lock[0] == -g->lock[1]);
        }
    CHECK(bikes == 2 * 132);
    const std::optional<Bytes> r1 = read_file(*disc, "car/menu/ttya0001");
    CHECK(r1.has_value());
    if (!r1) return;
    const std::optional<car::BikeGeometry> g = car::bike_geometry(*r1, car::CarFile::parse(*r1));
    CHECK(g && std::abs(g->rear_axle[1] - 0.580f) < 1e-3f && std::abs(g->rear_axle[0] + 0.101f) < 1e-3f);
    CHECK(g && std::abs(std::atan2(g->head[1] - g->axis[1], g->head[0] - g->axis[0]) * 57.2958f - 25.3f) < 0.1f);
}

// No car of Gran Turismo 4 or Prologue has a bike's geometry.
TEST(cars_have_no_bike_geometry) {
    int cars = 0;
    for (Disc* disc : test::reference_discs())
        for (const std::string& name : disc->volume().list_dir("car/lod")) {
            if (name.empty() || name.back() == '/' || name.find('.') != std::string::npos) continue;
            const std::optional<Bytes> file = read_file(*disc, "car/lod/" + name);
            if (!file || !car::CarFile::is_car(*file)) continue;
            ++cars;
            CHECK(!car::bike_geometry(*file, car::CarFile::parse(*file)));
        }
    if (!cars) SKIP("GT4R_DISC not set");
}

// A bike's moving parts' frames (race/car_pose.h bike_frames) on a made-up geometry with the Honda FTR '05's numbers: with
// the hubs where its model has its axles the front wheel is drawn at the front hub and the rear one at the rear hub; the
// steering stops at the lock, the fork at its travel and the swingarm at its bounds.
TEST(bike_part_frames) {
    namespace render = gt3r::render;
    car::BikeGeometry g;
    g.head[0] = 0.6146f, g.head[1] = -0.4384f, g.axis[0] = 0.4271f, g.axis[1] = -0.5273f;
    g.fork_offset = 0.072f, g.fork_length = 0.75f, g.travel[0] = -0.1f, g.travel[1] = 0.1f, g.lock[0] = -0.6283f, g.lock[1] = 0.6283f;
    g.rear_axle[0] = -0.0325f, g.rear_axle[1] = 0.5644f, g.swing[0] = -0.1745f, g.swing[1] = 0.1745f;
    // The front axle at rest: the fork's length down the axis from the head, the offset ahead of it.
    const float rake = g.rake();
    CHECK(std::abs(rake * 57.2958f - 25.37f) < 0.05f);
    const render::Vec3 front{0, g.head[0] - g.fork_length * std::cos(rake) + g.fork_offset * std::sin(rake),
                             g.head[1] - g.fork_length * std::sin(rake) - g.fork_offset * std::cos(rake)};
    const render::Vec3 rear{0, g.rear_axle[0], g.rear_axle[1]};
    // A bike standing on the course's axes: the model's frame is the course's with z turned round.
    race::CarState s;
    s.body_placed = true;
    s.wheels[0].center = {front.x, front.y, -front.z};
    s.wheels[2].center = {rear.x, rear.y, -rear.z};
    const race::CarSpec spec;
    const auto origin = [](const render::Mat4& m) { return render::Vec3{m.m[12], m.m[13], m.m[14]}; };
    const auto near = [](const render::Vec3& a, const render::Vec3& b) { return render::length(a - b) < 1e-4f; };
    race::BikeFrames f = race::bike_frames(s, spec, g);
    CHECK(near(origin(f.head), {0, g.head[0], g.head[1]}));
    CHECK(near(origin(f.fork), front));
    CHECK(near(origin(f.rear_wheel), rear));
    CHECK(near(origin(f.swingarm), {0, 0, 0}));
    // Steered past the lock: turned by the lock about the axis, the front axle still on the fork.
    s.wheels[0].steer = 1.0f;
    f = race::bike_frames(s, spec, g);
    const render::Mat4 locked = render::translate({0, g.head[0], g.head[1]}) * render::rotate_x(rake) * render::rotate_y(g.lock[0]);
    for (int k = 0; k < 16; ++k) CHECK(std::abs(f.head.m[size_t(k)] - locked.m[size_t(k)]) < 1e-5f);
    // A front hub far below and a rear one far above: the fork at its longest, the swingarm at its bound.
    s.wheels[0].steer = 0;
    s.wheels[0].center.y -= 1.0f, s.wheels[2].center.y += 1.0f;
    f = race::bike_frames(s, spec, g);
    CHECK(std::abs(render::inverse(f.head).transform_point(origin(f.fork)).y + g.fork_length + g.travel[1]) < 1e-4f);
    const render::Vec3 up = origin(f.rear_wheel);
    CHECK(std::abs(-std::atan(up.y / up.z) - (g.swing_rest() + g.swing[0])) < 1e-4f);
}

// A rider of made-up sizes on a made-up bike: the hands reach the grips and the feet the pegs, and a lean takes the body
// and the inner knee over to its side.
TEST(rider_on_a_bike) {
    Bytes file(0x20);
    std::memcpy(file.data(), "RPA0", 4);
    const auto put = [&](u32 id, float v) {
        const size_t at = file.size();
        file.resize(at + 8);
        std::memcpy(file.data() + at, &id, 4), std::memcpy(file.data() + at + 4, &v, 4);
    };
    const float sizes[15] = {0.2f, 0.4f, 0.48f, 0.25f, 0.02f, 0.14f, 0.23f, 0.2f, 0.04f, 0.12f, 0.1f, 0.33f, 0.29f, 0.26f, 0.1f};
    for (u32 i = 0; i < 15; ++i) put(0xE100 + i, sizes[i]);
    for (u32 form = 0; form < 4; ++form)
        for (u32 k = 0; k < 0x15; ++k) {
            const float v = k == 0x02 ? 0.15f : k == 0x05 ? 0.5f : k == 0x08 ? 0.5f : k == 0x11 ? 0.2f : k == 0x13 ? 0.15f : 0.0f;
            put(0xF000 + 0x100 * form + k, v);
        }
    const race::RiderNumbers n = race::read_rider_numbers(file);
    car::BikeRest rest;
    rest.seat = {0, 0.4f, 0.2f};
    for (size_t k = 0; k < 2; ++k) {
        const float side = k ? 1.0f : -1.0f;
        rest.grip[k] = {side * 0.3f, 0.5f, -0.45f}, rest.bar[k] = {side, 0, 0.2f}, rest.peg[k] = {side * 0.2f, 0, 0.15f};
    }
    const auto posed = [&](float roll) {
        race::RiderMotion m;
        for (int i = 0; i < 300; ++i) m.step(roll, 1.0f / 60);
        race::posture::Skeleton s = n.skeleton;
        race::pose_rider(s, n.forms[race::kFormWith], rest, gt3r::render::Mat4::identity(), m);
        return s;
    };
    const auto off = [](race::posture::V3 v, const std::array<float, 3>& at) {
        return std::hypot(v.x.host() - at[0], v.y.host() - at[1], v.z.host() - at[2]);
    };
    using namespace race::posture;
    for (const float roll : {-0.6f, 0.0f, 0.6f}) {
        const race::posture::Skeleton s = posed(roll);
        for (const Bone& b : s.bone) CHECK(std::isfinite(b.pos.x.host()) && std::isfinite(b.q.w.host()));
        for (size_t k = 0; k < 2; ++k) {
            const float hand = off(bone_end(s[k ? kRHand : kLHand]), rest.grip[k]), foot = off(s[k ? kRFoot : kLFoot].pos, rest.peg[k]);
            std::printf("  roll %.1f, side %zu: hand %.3f m, foot %.3f m off\n", double(roll), k, double(hand), double(foot));
            CHECK(hand < 0.15f);
            CHECK(foot < 0.3f);
        }
        CHECK(s[kCranium].pos.y.host() > s[kPelvis].pos.y.host() + 0.3f);
        CHECK(s[kCranium].pos.z.host() < s[kPelvis].pos.z.host()); // (leaning forward: the front is -z)
    }
    // (left is -x, and a lean to the left positive)
    CHECK(posed(0.6f)[kPelvis].pos.x.host() < -0.05f);
    CHECK(posed(-0.6f)[kPelvis].pos.x.host() > 0.05f);
    bool refused = false;
    try {
        race::read_rider_numbers(Bytes(0x20));
    } catch (const FormatError&) { refused = true; }
    CHECK(refused);
}

// A showroom bike (car/menu/<model>): the body with one wheel and tire on each axle, on the middle line, both tires
// on the ground under the rear one, the front axle the database's wheelbase ahead of the rear one.
TEST(tourist_trophy_showroom_bike) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    db::SpecDb db = open_db(*disc);
    db::SpecDb::WheelLayout l;
    CHECK(db.car_wheels("aprilia_rsv1000r_05", l));
    car::Wheels w;
    w.wheelbase = l.wheelbase;
    for (int k = 0; k < 2; ++k) w.outer_width[k] = l.outer_width[k], w.tire_diameter[k] = l.tire_diameter[k], w.tire_width[k] = l.tire_width[k];
    const std::optional<Bytes> file = read_file(*disc, "car/menu/ttap0001");
    CHECK(file && car::CarFile::is_car(*file));
    if (!file) return;
    const std::optional<car::BikeGeometry> g = car::bike_geometry(*file, car::CarFile::parse(*file));
    CHECK(g.has_value());
    if (!g) return;
    car::Options o;
    o.textures = false;
    const gt3r::scene::Model m = car::build_car(*file, {}, &w, o, "ttap0001");
    // The two tires: in front of the head's point and behind it.
    float z0 = 1e9f, z1 = -1e9f, x0 = 1e9f, x1 = -1e9f, low[2] = {1e9f, 1e9f};
    int tires = 0;
    for (const gt3r::scene::Mesh& mesh : m.meshes) {
        if (mesh.name != "tire") continue;
        ++tires;
        for (const gt3r::scene::Vertex& v : mesh.vertices) {
            z0 = std::min(z0, v.pos[2]), z1 = std::max(z1, v.pos[2]), x0 = std::min(x0, v.pos[0]), x1 = std::max(x1, v.pos[0]);
            float& lo = low[v.pos[2] < g->head[1] ? 0 : 1];
            lo = std::min(lo, v.pos[1]);
        }
    }
    CHECK(tires > 0);
    // Both tires stand on the ground.
    CHECK(std::abs(low[0] - g->ground()) < 0.01f && std::abs(low[1] - g->ground()) < 0.01f);
    // From the front tire's front to the rear tire's back: the wheelbase and the two radii.
    CHECK(std::abs((z1 - z0) - (w.wheelbase + g->tire_radius[0] + g->tire_radius[1])) < 0.01f);
    CHECK(std::abs(z1 - (g->rear_axle[1] + g->tire_radius[1])) < 0.01f);
    // Across: no wider than the wider tire, about the middle line.
    CHECK(x1 - x0 < 2 * std::max(g->half_width[0], g->half_width[1]) + 0.01f);
    CHECK(std::abs(x0 + x1) < 0.01f);
}

// Every script of Tourist Trophy's menus (bytecode version 7, presented at projects/) reads to its end, and its main
// script starts as Gran Turismo 4's does: the module, then "menu" and "gt4app" required.
TEST(tourist_trophy_scripts) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    int scripts = 0, fused = 0;
    for (const gt3r::Volume::Entry& e : disc->volume().entries()) {
        if (e.path.size() < 4 || e.path.compare(e.path.size() - 4, 4, ".adc") != 0) continue;
        CHECK(e.path.compare(0, 9, "projects/") == 0);
        const Bytes file = disc->volume().read(e);
        CHECK(script::Script::version_of(file) == 7);
        try {
            const script::Script s = script::Script::parse(file);
            ++scripts;
            for (const script::Instruction& in : s.code.instructions) fused += in.op == script::Op::VariableEval;
        } catch (const std::exception& ex) {
            std::printf("  %s: %s\n", e.path.c_str(), ex.what());
            CHECK(false);
        }
    }
    CHECK(scripts == 52);
    CHECK(fused > 0);
    const std::optional<Bytes> main = read_file(*disc, "projects/GT4Application.adc");
    CHECK(main.has_value());
    if (!main) return;
    const script::Script s = script::Script::parse(*main);
    CHECK(s.code.instructions.size() > 4 && s.code.instructions[0].op == script::Op::ModuleDefine);
    CHECK(s.code.instructions[1].op == script::Op::StringConst && s.code.instructions[1].text == "menu");
    CHECK(s.code.instructions[2].op == script::Op::Require);
}

// A widget whose type is a component's path is that component's widget: the arcade's mode list is a scroll box with
// the component's script as its class, its children and actor taken from the component, its own place kept.
TEST(tourist_trophy_layout_components) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    const std::optional<Bytes> file = read_file(*disc, "projects/arcade/arcade.mproject");
    CHECK(file.has_value());
    if (!file) return;
    const menu::Widget layout = menu::parse_layout(*file);
    const menu::Widget* box = layout.child("GameRoot/HScrollBox");
    CHECK(box != nullptr);
    if (!box) return;
    CHECK(box->type == "ScrollBox");
    CHECK(box->text("component") == "SelectPanel::HScrollBox");
    CHECK(box->rect("geometry") && box->rect("geometry")->y == 272);
    const menu::Widget* list = box->child("SelectBox");
    CHECK(list && list->type == "SelectBox" && list->number("magnify_ratio") > 1.1f && list->number("spacing") == 8);
    const menu::Property* actors = box->find("actor_list");
    CHECK(actors && actors->widgets.size() == 1 && actors->widgets[0].type == "FadeActor" && actors->widgets[0].number("velocity") == 4);
    // No widget is left typed by a path.
    std::function<bool(const menu::Widget&)> resolved = [&](const menu::Widget& w) {
        if (!w.type.empty() && w.type.front() == '\'') return false;
        for (const menu::Property& p : w.properties)
            if (p.name != "project_component")
                for (const menu::Widget& c : p.widgets)
                    if (!resolved(c)) return false;
        return true;
    };
    CHECK(resolved(layout));
}

// The bike row (tt_bike_row.h) from Tourist Trophy's program: tires about a bike's, the derived wheelbase a bike's; none
// from Gran Turismo 4's or Prologue's.
TEST(tourist_trophy_bike_row) {
    for (Disc* disc : test::reference_discs()) CHECK(!sim::tt_bike_row(sim::Program::load(*disc)));
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    const std::optional<sim::TtBikeRow> r = sim::tt_bike_row(sim::Program::load(*disc));
    CHECK(r.has_value());
    if (!r) return;
    CHECK(r->front_radius().host() > 0.25f && r->front_radius().host() < 0.35f);
    CHECK(r->rear_radius().host() > 0.25f && r->rear_radius().host() < 0.35f);
    CHECK(r->rear_rim().host() > 0 && r->rear_rim().host() < r->rear_radius().host());
    CHECK(r->wheelbase90.host() > 1.2f && r->wheelbase90.host() < 1.6f);
    // The steering head between 10 and 40 degrees, a trail of a few centimeters; the settings block's switches bytes.
    const float head = sim::tt_head_angle(*r, 0).host();
    CHECK(head > 0.17f && head < 0.7f);
    const float trail = sim::tt_trail(*r, sim::tt_head_angle(*r, 0), r->front_radius()).host();
    CHECK(trail > 0.02f && trail < 0.2f);
    const std::optional<sim::TtBikeSettings> set = sim::tt_bike_settings(sim::Program::load(*disc));
    CHECK(set.has_value());
    if (set) CHECK(set->steer_mode < 256 && set->trail_on < 256 && set->lean_radius_on < 256);
    for (Disc* gt4 : test::reference_discs()) CHECK(!sim::tt_bike_settings(sim::Program::load(*gt4)));
    // The rider's steering: a band of a few degrees around the aim, a spring toward it, a positive weight and inertia.
    const std::optional<sim::TtRider> rider = sim::tt_rider(sim::Program::load(*disc), 0);
    CHECK(rider.has_value());
    if (rider) {
        CHECK(rider->band.host() > 0.0f && rider->band.host() < 0.5f);
        CHECK(rider->toward.host() > 0.0f && rider->away.host() > 0.0f);
        CHECK(rider->weight.host() > 0.0f && rider->inv_inertia.host() > 0.0f);
        CHECK(rider->rate_max.host() > 0.0f);
    }
    for (Disc* gt4 : test::reference_discs()) CHECK(!sim::tt_rider(sim::Program::load(*gt4), 0));
    // The rider's balance: a torque of some hundreds of newton meters, an aim within 90 degrees, positive gains.
    const std::optional<sim::TtBalance> bal = sim::tt_balance(sim::Program::load(*disc));
    CHECK(bal.has_value());
    if (bal) {
        CHECK(bal->torque_max.host() > 100.0f);
        CHECK(bal->aim_limit.host() > 0.0f && bal->aim_limit.host() < 1.58f);
        CHECK(bal->spring.host() > 0.0f && bal->damp.host() > 0.0f);
    }
    for (Disc* gt4 : test::reference_discs()) CHECK(!sim::tt_balance(sim::Program::load(*gt4)));
}

// Each bike's own row: its CHASSIS geometry over the program's, a wheelbase about the one its columns give, the tires' radii
// a bike's; the lean limit between 30 degrees and the settings' 46, lower on the bikes whose parts touch the road first.
TEST(tourist_trophy_bike_rows_differ) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    const sim::Program program = sim::Program::load(*disc);
    db::SpecDb db([&](const std::string& path) { return read_file(*disc, path); },
                  [&](const std::string& dir) { return disc->volume().list_dir(dir); });
    int bikes = 0, limited = 0;
    std::vector<float> bases;
    for (const db::CarEntry& e : db.cars()) {
        sim::Equipment eq;
        if (!sim::stock_car(db, program, e.label, eq)) continue;
        sim::Spec spec;
        sim::build_spec(db, program, eq, 0, spec);
        if (spec.b(0x02) != 1) continue;
        const auto row = sim::tt_bike_row(program, spec);
        CHECK(row.has_value());
        if (!row) continue;
        ++bikes;
        CHECK(row->front_radius().host() > 0.2f && row->front_radius().host() < 0.4f);
        CHECK(row->rear_radius().host() > 0.2f && row->rear_radius().host() < 0.4f);
        CHECK(row->wheelbase90.host() > 1.1f && row->wheelbase90.host() < 1.8f);
        bases.push_back(row->wheelbase90.host());
        const std::optional<Bytes> file = read_file(*disc, "car/open/" + e.model);
        if (!file) continue;
        const auto points = car::contact_points(*file, car::CarFile::parse(*file));
        const auto free = sim::tt_lean_limit(program, row->rear_radius() - row->at(0x18), row->f[0x08 / 4], {});
        const auto most = sim::tt_lean_limit(program, row->rear_radius() - row->at(0x18), row->f[0x08 / 4], points);
        CHECK(free && most);
        if (!free || !most) continue;
        CHECK(std::abs(free->angle.host() * 57.2958f - 46.0f) < 0.01f);
        CHECK(most->angle.host() > 0.52f && most->angle.host() <= free->angle.host());
        CHECK(std::abs(most->tangent.host() - std::tan(most->angle.host())) < 1e-4f);
        limited += most->angle.host() < free->angle.host();
    }
    CHECK(bikes >= 132);
    CHECK(limited > 10 && limited < bikes / 2);
    std::sort(bases.begin(), bases.end());
    CHECK(std::unique(bases.begin(), bases.end()) - bases.begin() > 50);
}

// The converter on the Honda FTR 223 '05, against the original's parameter block in a race on Laguna Seca (rounded).
TEST(tourist_trophy_converted_bike) {
    const auto disc = tt_disc();
    if (!disc) SKIP("GT4R_TT_DISC not set");
    const sim::Program program = sim::Program::load(*disc);
    db::SpecDb db = open_db(*disc);
    const sim::Showroom showroom(db, program);
    sim::Equipment eq;
    CHECK(sim::stock_car(db, program, "honda_ftr223_tri_05", eq));
    sim::Spec spec;
    sim::Record r;
    const bool made = showroom.record(eq, spec, r);
    CHECK(made);
    if (!made) return;
    const auto& p = r.car.p;
    auto near = [](gt3r::ee::F v, float want, float within) { return std::abs(v.host() - want) <= within; };
    CHECK(near(p.wheelbase, 1.3891f, 1e-3f) && near(p.cog_height, 0.4021f, 1e-3f) && near(p.max_lock, 0.6283f, 1e-3f));
    CHECK(near(p.tire_radius[0], 0.3346f, 1e-3f) && near(p.tire_radius[1], 0.3346f, 1e-3f));
    CHECK(near(p.susp[0].k, 28809.0f, 5.0f) && near(p.susp[1].k, 12985.0f, 5.0f));
    CHECK(near(p.susp[0].bump_limit, -0.2257f, 1e-3f) && near(p.susp[0].knee, -0.2057f, 1e-3f));
    CHECK(near(p.susp[1].bump_limit, -0.2570f, 1e-3f) && near(p.susp[1].knee, -0.2370f, 1e-3f));
    CHECK(near(p.long_transfer, 0.0194f, 1e-3f));
    CHECK(near(p.steer_ratio[0], 1.0f, 1e-4f) && near(p.steer_ratio[1], 1.0f, 1e-4f));
}

// The rider's foot: down under 1 km/h, up over 2 km/h, not down in a slide or rolling back fast.
TEST(tourist_trophy_foot_down) {
    using gt3r::ee::F;
    gt3r::sim::exact::Car c{};
    auto at = [&](float speed, float lateral, bool down) {
        c.speed = F(speed / 3.6f), c.lat_speed = F(lateral / 3.6f);
        return sim::rules::foot_down(c, down);
    };
    CHECK(at(0, 0, false) && at(0.9f, 0, false) && at(-4, 0, false));
    CHECK(!at(1.1f, 0, false) && !at(-6, 0, false) && !at(0, 3, false) && !at(0, -3, false));
    CHECK(at(1.9f, 0, true) && at(-20, 0, true) && !at(2.1f, 0, true));
}
