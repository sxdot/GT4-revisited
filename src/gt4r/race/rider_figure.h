#pragma once

// The rider on a bike in a race (Tourist Trophy): what they wear is one file a part (rider/lod/<model>: a helmet drawn at the
// skeleton's CRANIUM, clothes, gloves and boots drawn by the bones), all on one skeleton whose sizes, with the riding forms'
// numbers, are the disc's character/driver.bin. The skeleton is solved by the drivers' solver (posture_solver.h) from the
// bike's seat, handlebars and pegs. docs/formats/model.md "The rider on a bike".

#include "gt4r/base/types.h"
#include "gt4r/formats/model/car_model.h"
#include "gt4r/formats/model/mdls_skin.h"
#include "gt4r/race/driver_figure.h"
#include "gt4r/race/posture_solver.h"

#include <array>
#include <vector>

namespace gt4r::race {

// A riding form's numbers (driver.bin's 0xF<form><number>): lengths in metres, angles in radians, the rest parts of 1.
struct RidingForm {
    float shift = 0;     // 02: the seat's most to the side
    float body_lean = 0; // 04: the body's, with a lean of 45 degrees
    float knee = 0;      // 05: the inner knee's opening
    float nod = 0;       // 06: the head's
    float twist = 0;     // 07: the body's, with a lean of 45 degrees
    float elbow = 0;     // 08
    float drop = 0;      // 09: the seat's, shifted all the way
    float recline_hung = 0, recline = 0; // 11, 13: the back's, shifted all the way and upright
    float head_level = 0; // 12: how far the head stays level in a lean
    float seat_back = 0;  // 14
};
enum : size_t { kFormIn, kFormWith, kFormOut, kFormDirt, kForms }; // MRidingForm's names

struct RiderNumbers {
    std::array<float, 15> sizes{}; // the tall rider's (0xE100 .. 0xE10E, build_skeleton's order; 0xE000 .. are the small one's)
    posture::Skeleton skeleton;    // of those sizes
    std::array<RidingForm, kForms> forms;
};
// character/driver.bin ("RPA0": from 0x20, {u32 number, f32 value}). Throws FormatError.
RiderNumbers read_rider_numbers(ByteSpan file);
// The skeleton at the height the clothes are made for: the sizes times the thigh's length in their bones over its size
// (every limb of the clothes has the one ratio, 0.952).
void fit_rider(RiderNumbers& n, const std::vector<mdls::Bone>& clothes);

// How the rider holds the bike in a step.
struct RiderMotion {
    float roll = 0; // the bike's lean, positive to the left
    float hang = 0; // -1 .. 1: how far the rider has moved over to a side (step())
    float rate = 0;
    void step(float roll_now, float dt); // toward the lean over 30 degrees, on a damped spring
};

// The skeleton on a bike, in the bike model's frame. `head`: the steering head's frame (BikeFrames::head).
void pose_rider(posture::Skeleton& s, const RidingForm& form, const car::BikeRest& rest, const render::Mat4& head, const RiderMotion& m);

} // namespace gt4r::race
