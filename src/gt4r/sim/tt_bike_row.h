#pragma once

// Tourist Trophy's bike row: row 0 of its program's special-car table (CORE.TT, SCUS-97502 v1.00), which a bike's converter
// reads (docs/specs/tourist-trophy-bikes.md "The bike row"). The table is Gran Turismo 4's special-car table grown: each row
// runs to +0xA8, and the fields from +0x80 on are worked out from the others the first time the row is asked for (+0xA4 set
// once they are). The spec builder writes each bike's own geometry over the row before that bike is converted.

#include "base/ee_float.h"
#include "gt4r/base/types.h"

#include <array>
#include <optional>
#include <span>

namespace gt4r::sim {

class Program;
struct Spec;

struct TtBikeRow {
    std::array<gt3r::ee::F, 0x20> f{}; // +0x00 .. +0x7C as the program holds them (+0x80 .. +0xA0: derived below)
    gt3r::ee::F at(u32 offset) const { return f[offset / 4]; }

    // +0x00 .. +0x14: the front tire's rim radius, its radius and width, then the rear's.
    gt3r::ee::F front_rim() const { return at(0x00); }
    gt3r::ee::F front_radius() const { return at(0x04); }
    gt3r::ee::F front_width() const { return at(0x08); }
    gt3r::ee::F rear_rim() const { return at(0x0C); }
    gt3r::ee::F rear_radius() const { return at(0x10); }
    gt3r::ee::F rear_width() const { return at(0x14); }

    // The derived fields (0x2FEA08): +0x84 the length of (+0x18, +0x1C); +0x80 the steering head's angle, atan2 of
    // -(+0x2C - +0x24) over -(+0x28 - +0x20); with its cosine c and sine s, +0x8C = (+0x34 - +0x38 c) - +0x3C s, +0x88 =
    // (+0x30 + +0x38 s) - +0x3C c, +0x94 = +0x74 c, +0x9C = +0x70 c, +0x90 = +0x1C - +0x8C (the wheelbase).
    gt3r::ee::F length84, angle80, at88, at8C, wheelbase90, at94, at9C;
};

// The row from the disc's program, when it is Tourist Trophy's: the table's address is the one its row routine (0x2FE978)
// loads (lui / addiu at 0x2FE97C / 0x2FE984); none for any other program.
std::optional<TtBikeRow> tt_bike_row(const Program& program);
// The row as a bike's converter finds it: the program's with the bike's own geometry over it (0x2FE840, from its CHASSIS
// row's floats, Spec::bike; 0x2FE6E8 writes the same from the bike file's block): the tires' radii less the settings block's
// byte +0x2A x 0.1 mm, the rims' the tire's radius less half its width. The program's row for a spec without one.
std::optional<TtBikeRow> tt_bike_row(const Program& program, const Spec& spec);

// The most a bike leans (0x2FEBE8, at the race's start, into P + 0x113C, its tangent into P + 0x1138: the rider's full lean):
// the settings block's byte +0x61 in degrees, or less where one of the bike's `points` (x across, y up from the model's
// origin: its pegs, its exhaust ..) would touch the ground sooner, less the byte +0x62 x 0.1 degrees. `height`: the center of
// gravity's (P + 0x3C) less what the roll center raises it by (- P + 0x54); `front_width` the front tire's.
struct TtLeanLimit {
    gt3r::ee::F angle, tangent;
};
std::optional<TtLeanLimit> tt_lean_limit(const Program& program, gt3r::ee::F height, gt3r::ee::F front_width,
                                         std::span<const std::array<float, 2>> points);

// A bike's steering-head angle (0x3089F8): the spec's byte +0x29 in degrees, or the row's +0x80 where it is 0.
gt3r::ee::F tt_head_angle(const TtBikeRow& row, u8 spec_29);
// The trail (P + 0x1134): the front tire's radius x tan (the head angle) less the row's +0x38 over its cosine.
gt3r::ee::F tt_trail(const TtBikeRow& row, gt3r::ee::F head_angle, gt3r::ee::F front_radius);

// The bike rules' switches Tourist Trophy's program copies at a race's start (0x2FF088, from DynamicsConductor::vf26) out of
// its physics settings block (0x5832A8, found through the lui / addiu at 0x2FF4B0 / 0x2FF4C0): each the block's byte.
struct TtBikeSettings {
    u32 roll_on = 0;        // +0x58 -> 0x583258: the roll rate in each hub's sideways speed (0x302EC0)
    u32 trail_on = 0;       // +0x59 -> 0x58325C: the yaw rate x the trail in a two-wheeler's front hub's sideways speed
    u32 lat_cos_on = 0;     // +0x5C -> 0x583264: a two-wheeler's sideways speed x cos (its lean) (0x303110)
    u32 lean_radius_on = 0; // +0x5E -> 0x58326C: a leaning tire's rolling radius in its hub's speed (camber kind 2)
    u32 steer_mode = 0;     // +0x66 -> 0x58327C: the steer factor's form when the command and the lean agree (0x2FEB48)
};
std::optional<TtBikeSettings> tt_bike_settings(const Program& program);

// A bike tire's camber force (0x2F6EF0, the slip-angle forces' routine, for a wheel of camber kind 2): the settings block's
// values as the race's start (0x2FF088) turns them into words.
struct TtCamber {
    gt3r::ee::F inv_ref;     // 1 / +0x20 -> 0x58321C: the lean (in degrees) at which the force is whole
    gt3r::ee::F gain;        // +0x21 x 0.01 -> 0x583220
    gt3r::ee::F ramp_lo, ramp_hi, ramp_slope; // +0x22 / +0x23 km/h -> 0x583224 / 0x583228, 0x58322C: the force fades in
                                               // with the rim's speed between them
    gt3r::ee::F slide_lo, slide_hi, slide_floor, slide_slope; // +0x26 / +0x27 km/h, 1 - (100 - +0x28) x 0.01 -> 0x7673E4 ..
                                                              // 0x7673F0: the factor of the hub's sideways speed (0x2FF020)
    u32 slide_both = 0;      // +0x29 -> 0x583350: that factor on the slip-angle force too
    u32 combined = 0;        // +0x64 -> 0x583274: the camber force held so the sum of both is within the friction circle
};
std::optional<TtCamber> tt_camber(const Program& program);
// A bike tire's longitudinal grip by the lean (0x2F6070, the tire curves' routine): the settings block's +0x2B (the player's,
// -> 0x5833B0) and +0x2C (a computer's, -> 0x5833B4): 0 none, 2 curve C x cos (the lean) always, any other while braking.
std::optional<std::array<u8, 2>> tt_lean_grip(const Program& program);
// 0x2FEFB8: the camber force's share at the rim's speed v. 0x2FF020: its factor at the hub's sideways speed v.
gt3r::ee::F tt_camber_ramp(const TtCamber& k, gt3r::ee::F v);
gt3r::ee::F tt_camber_slide(const TtCamber& k, gt3r::ee::F v);

// The rider's steering (0x2EAFE8 and 0x2EB130, the input phase's for a bike): the settings block's values as the race's
// start (0x2FF088) turns them into the words the routines read, and the converter's two (P + 0x1140 / + 0x1144).
struct TtRider {
    gt3r::ee::F lean_band;      // +0x0D degrees -> 0x58335C: the lean (less the ground's) under which the rider's lean slews
    gt3r::ee::F lean_slew;      // 100 / +0x31 -> 0x583358: the rider's lean's rate toward the stick, per second
    gt3r::ee::F gravity_gain;   // +0x00 x 0.001 -> 0x5831E8: the weight's torque on the steering (by sin (the roll))
    gt3r::ee::F force_gain;     // +0x02 x 0.001 -> 0x5831EC: the front tire's slip-angle force's torque
    gt3r::ee::F force_gain7;    // +0x04 x 0.001 -> 0x58332C: the same where P + 0x252 is 7
    gt3r::ee::F gyro_gain;      // +0x06 x 0.001 -> 0x5831F0: the front wheel's spin x the roll rate
    gt3r::ee::F rate_damp;      // +0x0C (signed) x 1e-6 per degree -> 0x5831FC: the steering rate x the front tire's peak
    gt3r::ee::F band;           // +0x0E degrees -> 0x583200: the command's band around its aim
    gt3r::ee::F drive_gain;     // +0x0F (signed) x 0.001 -> 0x583330: the longitudinal force x sin (the command)
    gt3r::ee::F away, toward;   // +0x68 / +0x69 x 0.1 -> 0x583280 / 0x583284: the spring toward the aim (moving away / toward)
    gt3r::ee::F damp_away, damp_toward; // +0x6A / +0x6B x 0.1 -> 0x583288 / 0x58328C: the rate's damping
    gt3r::ee::F cpu_away, cpu_toward;   // +0x70 / +0x71 x 0.1 -> 0x5833B8 / 0x5833BC: the spring for a computer's bike
    gt3r::ee::F yaw_gain;       // +0x6D degrees -> 0x583298: the stick less the lateral acceleration in g, in the aim
    gt3r::ee::F friction;       // +0x6E x 0.1 -> 0x583290: the rate's own decay, per second
    gt3r::ee::F rate_max;       // +0x6C degrees, or 40 pi where it is 0 -> 0x583294
    bool friction_new = false;  // +0x5A set -> 0x583260: the decay of this step's rate (else of the last step's)
    bool airborne_spring = false; // +0x6F -> 0x583317: the spring only while the front tire has no load
    gt3r::ee::F weight;         // P + 0x1140: the spec's +0x20 / 100 (1.5 where 0) x 9.8 x +0x08 x 0.1 (+0x7F set; else 9.8 x that)
    gt3r::ee::F inv_inertia;    // P + 0x1144: the spec's +0x20 / 100 (1.5 where 0) over +0x0A x 0.1 (+0x7F set; else 1 over that)
};
std::optional<TtRider> tt_rider(const Program& program, s16 spec_20);

// The rider's balance (0x2FDF60, by 0x2F8158 for a bike) and the bike's roll torque it answers (the attitude 0x3137C0's
// bike branch, into F + 0x6BC): the settings block's values as 0x2FF088 makes them.
struct TtBalance {
    gt3r::ee::F torque_max;          // +0x30 x 9.8 -> 0x583230: the rider's most torque on the roll
    gt3r::ee::F damp_peak;           // +0x3D (signed) x 0.0191 -> 0x583234: the roll rate x each tire's peak force
    gt3r::ee::F gyro_steer;          // +0x43 (signed) x 0.1 -> 0x58324C: the front wheel's spin x the steering rate
    std::array<gt3r::ee::F, 2> gyro_yaw; // +0x44 / +0x45 (signed) x 0.1 -> 0x583250 / 0x583254: each wheel's spin x the yaw
    gt3r::ee::F aim_limit, cpu_aim_limit; // +0x46 / +0x47 degrees -> 0x583384 / 0x583388: the roll's aim at most
    gt3r::ee::F spring, damp;        // the rider's gains (F + 0x6C0 / + 0x6C4): 0x583364 (+0x32 x 0.01 / (pi / 4)) and
                                     // 0x583374 (+0x36 x 0.01), the middle rows of the tables the setup blends ❓
    gt3r::ee::F cpu_spring, cpu_damp; // +0x33 x 0.01 / (pi / 4), +0x37 x 0.01 -> 0x58337C / 0x583380
    gt3r::ee::F slide, slide_cancel, slide_spring; // +0x3A degrees, +0x3B / +0x3C x 0.01 -> 0x583240 / 44 / 48
    gt3r::ee::F cpu_slide, cpu_slide_cancel, cpu_slide_spring; // +0x4F degrees, +0x50 / +0x51 x 0.01 -> 0x58338C / 90 / 94
    gt3r::ee::F mix;                 // +0x17 x 0.01 -> 0x583204: the rider's lean in the body's aim
    gt3r::ee::F body_spring, body_damp, body_rate_max; // +0x12 x 0.5, +0x13 x 0.1, +0x15 -> 0x583208 / 0C / 10
    gt3r::ee::F body_band, body_return; // +0x1A degrees, +0x1B -> 0x583214 / 0x583218
    gt3r::ee::F pitch_return;        // +0x7D x 0.1 -> 0x583354: the pitch rate's damping on its way back from one wheel
};
std::optional<TtBalance> tt_balance(const Program& program);

// Tourist Trophy's static block (Gran Turismo 4's 0x620CD8), found through the spec builder's lui / addiu at 0x3A0CBC /
// 0x3A0E78; none for any other program.
std::optional<u32> tt_static_block(const Program& program);
// A byte of Tourist Trophy's program image (Program::b serves only Gran Turismo 4's tables).
u8 tt_program_byte(const Program& program, u32 addr);

} // namespace gt4r::sim
