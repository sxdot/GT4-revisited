#pragma once

// Tourist Trophy's bikes in a race: a stand-in model of a motorcycle's motion (GT4R_TT_BIKES=standin), for a car whose
// spec has no track (one wheel on each axle). The bikes otherwise run on Gran Turismo 4's own two-wheeler (wheel layout 1). Gran Turismo 4's car rules (rules.h) cannot carry a two-wheeler: they divide by the half
// tracks and balance the body on four contact patches.
//
// This is not Tourist Trophy's own routine. It is a plain bicycle model written from physics, not from the game's
// program: speed along the heading from the engine's torque curve through the gearbox, the tire's grip, the brakes,
// drag and rolling resistance; the turn from the steering angle by the wheelbase, held under the tire's grip; the lean
// that balances the turn. Its parts are to be replaced one by one with the game's routines as they are written up from
// tt-decomp (docs/specs/tourist-trophy-bikes.md).

#include "gt4r/sim/rules.h"

#include <functional>
#include <optional>

namespace gt4r::sim::bike {

namespace ex = gt3r::sim::exact;
using gt3r::ee::F;
using gt3r::u8;
using gt3r::s16;

// The bike's own state between steps (beside the car record the rest of the race reads).
struct State {
    float lean = 0;      // rad, + to the right (the body's roll)
    float lean_rate = 0; // rad/s
    float steer = 0;     // the front wheel's angle (rad), following the command
    u8 shift_wait = 0;   // steps before the automatic gearbox may shift again
};

// The road's height (course frame: x, height, z) at a point, or none off the road.
using Ground = std::function<std::optional<float>(float x, float z, float near_height)>;

// A bike's start: at rest, upright, first gear.
void start(ex::Car& c, State& s);

// One step of the bike's motion (in place of Gran Turismo 4's steering, slip, aids and dynamics phases): the controls
// (c.throttle_pedal, c.brake_pedal, c.steer_cmd, c.shift_req, c.reverse_req) move the car record's speed, heading,
// position, attitude and engine (c.speed, c.vel, c.heading, c.pos, c.pitch, c.roll, c.rpm, c.omega, c.gear).
void step(ex::Car& c, State& s, const Ground& ground);

// The chassis phase's part (after the collisions): the wheels' spin and the drawn points, from the step's motion.
void settle(ex::Car& c, State& s);

// Whether a spec's car is a bike: no track on either axle (spec +0x1C / +0x1E, mm).
inline bool is_bike(s16 front_track, s16 rear_track) { return front_track == 0 && rear_track == 0; }

} // namespace gt4r::sim::bike
