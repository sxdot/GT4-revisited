// A bike's motion in a race (bike.h).

#include "gt4r/sim/bike/bike.h"

#include <algorithm>
#include <cmath>

namespace gt4r::sim::bike {

namespace {

constexpr float kG = 9.8f;
constexpr float kPi = 3.14159265f;
constexpr float kGrip = 1.1f;          // the tires' grip (lateral and longitudinal), in g
constexpr float kRearShare = 0.6f;     // the rear wheel's share of the weight under power
constexpr float kBrakeG = 1.0f;        // full brakes' deceleration, in g
constexpr float kMaxLean = 0.95f;      // rad (about 55 degrees)
constexpr float kLeanStiff = 60.0f;    // the lean's spring towards the turn's balance (1/s^2)
constexpr float kLeanDamp = 14.0f;     // and its damping (1/s)
constexpr float kSteerRate = 4.0f;     // the front wheel follows the command at this rate (rad/s)
constexpr float kRolling = 0.015f;     // rolling resistance, in g
constexpr float kAirDrag = 0.25f;      // drag force per (m/s)^2 when the spec gives none (N)

float h(F f) { return f.host(); }

float wheelbase(const ex::Car& c) {
    const float wb = h(c.p.wheelbase);
    return wb > 0.5f && wb < 3.0f ? wb : 1.4f;
}

float rear_radius(const ex::Car& c) {
    const float r = h(c.p.tire_radius[1]);
    return r > 0.1f && r < 1.0f ? r : 0.3f;
}

float cog(const ex::Car& c) {
    const float z = h(c.p.cog_height);
    return z > 0.2f && z < 1.5f ? z : 0.55f;
}

// The engine's speed (rad/s) at the wheel's speed in gear g.
float engine_speed(const ex::Car& c, u8 g, float v) { return g < 8 ? std::fabs(h(c.p.d.gear_speed[g]) * v) : 0.0f; }

float rpm_of(float omega) { return omega * 60.0f / (2 * kPi); }

void wrap(F& a) {
    float x = h(a);
    if (!std::isfinite(x)) x = 0;
    x = std::fmod(x, 2 * kPi);
    a = F(x);
}

} // namespace

void start(ex::Car& c, State& s) {
    s = State{};
    c.gear = 1, c.roll = F(), c.speed = F(), c.lat_speed = F(), c.yaw_rate = F();
    c.vel = {};
    c.rpm = gt3r::s16(c.p.e.idle);
    rules::body_axes(c);
}

void step(ex::Car& c, State& s, const Ground& ground) {
    float dt = h(c.dt);
    if (!(dt > 0 && dt < 0.1f)) dt = 1.0f / 60.0f;
    const float mass = std::max(h(c.p.mass), 50.0f);
    const float wb = wheelbase(c), r = rear_radius(c);
    float heading = h(c.heading);
    const float fx = -std::sin(heading), fy = std::cos(heading);
    // The speed along the heading, as the collisions left the velocity.
    float v = h(c.vel.x) * fx + h(c.vel.y) * fy;
    const bool held = c.race_hold != 0 || c.hold != 0;
    if (held) v = 0;

    // The gearbox: the driver's shifts, else automatic by the engine's speed; reverse below walking pace.
    const u8 gears = std::clamp<u8>(c.p.d.gears, 1, 7);
    if (c.reverse_req && std::fabs(v) < 1.0f) c.gear = 0;
    else if (c.gear == 0 && !c.reverse_req) c.gear = 1;
    if (s.shift_wait) --s.shift_wait;
    if (c.gear != 0 && c.shift_req != 0) {
        c.gear = u8(std::clamp<int>(c.gear + c.shift_req, 1, gears)), s.shift_wait = 30;
        c.shift_req = 0;
    } else if (c.gear != 0 && !s.shift_wait) {
        const float up = c.p.d.up_rpm ? float(c.p.d.up_rpm) : 0.9f * float(c.p.e.rev_limit);
        const float rpm = rpm_of(engine_speed(c, c.gear, v));
        if (rpm > up && c.gear < gears) ++c.gear, s.shift_wait = 20;
        else if (c.gear > 1 && rpm_of(engine_speed(c, u8(c.gear - 1), v)) < 0.75f * up) --c.gear, s.shift_wait = 20;
    }

    // The engine: the full-throttle torque at its speed (at least idle), by the throttle; cut at the rev limit.
    const float throttle = std::clamp(std::max(h(c.throttle_pedal), h(c.throttle)), 0.0f, 1.0f);
    const float brake = std::clamp(h(c.brake_pedal), 0.0f, 1.0f);
    const float idle_omega = float(c.p.e.idle) * 2 * kPi / 60.0f;
    const float omega = std::max(engine_speed(c, c.gear, v), idle_omega);
    float torque = c.p.e.torque.n > 0 ? h(ex::lookup(c.p.e.torque, F(omega))) * throttle : 0.0f;
    if (c.p.e.rev_limit && rpm_of(omega) >= float(c.p.e.rev_limit)) torque = 0;
    const float ratio = c.gear < 8 ? std::fabs(h(c.p.d.ratio[c.gear])) : 0.0f;
    float drive = torque * ratio / r;
    drive = std::min(drive, kGrip * kRearShare * mass * kG); // (the rear tire's grip; no wheelie yet)
    if (c.gear == 0) drive = -drive;

    // The forces along the heading.
    const float dir = v > 0.05f ? 1.0f : v < -0.05f ? -1.0f : 0.0f;
    const float drag_k = h(c.p.drag_coef) > 0 ? h(c.p.drag_coef) : kAirDrag;
    float resist = brake * kBrakeG * mass * kG + kRolling * mass * kG + drag_k * v * v;
    float a = drive / mass;
    if (dir != 0) a -= dir * resist / mass;
    else if (std::fabs(drive) < resist) a = 0, v = 0; // (at rest, held by the brakes and the rolling resistance)
    if (held) a = 0;
    const float v_new = v + a * dt;
    v = dir != 0 && (v_new * dir < 0) && drive * dir <= 0 ? 0.0f : v_new;

    // The steering: the front wheel follows the command, the turn by the wheelbase held under the tires' grip, and the
    // lean that balances the turn follows it.
    const float lock = std::clamp(h(c.p.max_lock) > 0.05f ? h(c.p.max_lock) : 0.6f, 0.05f, 0.8f);
    const float want = std::clamp(h(c.steer_cmd), -lock, lock) * std::min(1.0f, 6.0f / (std::fabs(v) + 3.0f));
    s.steer += std::clamp(want - s.steer, -kSteerRate * dt, kSteerRate * dt);
    float yaw_rate = v * std::tan(s.steer) / wb;
    const float lat_max = kGrip * kG;
    if (std::fabs(yaw_rate * v) > lat_max) yaw_rate = std::copysign(lat_max / std::max(std::fabs(v), 0.1f), yaw_rate);
    const float lat_acc = yaw_rate * v;
    const float balance = std::clamp(-std::atan(lat_acc / kG), -kMaxLean, kMaxLean);
    s.lean_rate += (kLeanStiff * (balance - s.lean) - kLeanDamp * s.lean_rate) * dt;
    s.lean = std::clamp(s.lean + s.lean_rate * dt, -kMaxLean, kMaxLean);
    if (held) yaw_rate = 0;
    heading += yaw_rate * dt;

    // The move, and the road under it: the body at the center of gravity's height above the road, pitched by the
    // road's heights under the two wheels.
    const float nfx = -std::sin(heading), nfy = std::cos(heading);
    float px = h(c.pos.x) + nfx * v * dt, py = h(c.pos.y) + nfy * v * dt, pz = h(c.pos.z);
    float pitch = h(c.pitch);
    const float ground_here = pz - cog(c);
    if (const std::optional<float> g = ground(px, -py, ground_here)) {
        pz = *g + cog(c) * std::cos(s.lean);
        const std::optional<float> gf = ground(px + nfx * wb * 0.5f, -(py + nfy * wb * 0.5f), *g);
        const std::optional<float> gr = ground(px - nfx * wb * 0.5f, -(py - nfy * wb * 0.5f), *g);
        if (gf && gr) pitch = std::atan2(*gf - *gr, wb);
        c.ground_pos = {F(px), F(py), F(*g)};
    }
    c.pos = {F(px), F(py), F(pz)};
    c.heading = F(heading);
    wrap(c.heading);
    c.pitch = F(pitch), c.roll = F(s.lean);
    rules::body_axes(c);
    rules::body_axes(c.pitch, F(), c.heading, c.ground_fwd, c.ground_lat, c.ground_up);
    c.vel = {F(nfx * v), F(nfy * v), F()};
    c.speed = F(v), c.lat_speed = F(), c.speed_abs = F(std::fabs(v));
    if (c.speed_abs.host() > c.max_speed.host()) c.max_speed = c.speed_abs;
    c.yaw_rate = F(yaw_rate), c.a_x = F(a), c.a_y = F(lat_acc), c.lat_g = F(lat_acc / lat_max);
    c.omega = F(std::max(engine_speed(c, c.gear, v), idle_omega));
    c.rpm = gt3r::s16(std::clamp(rpm_of(h(c.omega)), 0.0f, 30000.0f));
    c.torque_wot = F(torque);
    c.axle_speed = {F(v / r), F(v / r)};
    c.dist_total = F(h(c.dist_total) + std::fabs(v) * dt);
}

void settle(ex::Car& c, State& s) {
    (void)s;
    const float v = h(c.speed);
    for (ex::Wheel& w : c.w) w.rim_speed = F(v);
    c.speedo = F(std::fabs(v));
}

} // namespace gt4r::sim::bike
