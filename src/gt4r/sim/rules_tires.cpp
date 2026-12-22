// Gran Turismo 4's own routines of the race step: the tires (rules_tires.h).

#include "gt4r/sim/rules_tires.h"

#include "base/ee_math.h"
#include "sim/exact/build_math.h"

namespace gt4r::sim::rules {

namespace {
const F kOne = F::raw(0x3F800000), kMinusOne = F::raw(0xBF800000);
const F kPercent = F::raw(0x3C23D70A);
const F kKmh = F::raw(0x3E8E38E3);                                      // 1 / 3.6
const F kEps = F::raw(0x3C8E38E3), kMinusEps = F::raw(0xBC8E38E3);       // 1 / 57.6 m/s
size_t axle_of(const WheelLayout& l, int w) { return w < l.count ? l.axle[size_t(w)] & 1u : 0u; }
} // namespace

const Tire& tire_record(const TireExtra& x, const WheelLayout& l, int w, u8 surface) {
    return x.tire[x.tire_index[axle_of(l, w)][surface % 24] % 6];
}

F load_per_width(const TireExtra& x, const WheelLayout& l, int w, F load) { return load / x.width[axle_of(l, w)]; }

F driver_grip(const TireExtra& x, const std::array<F, 3>* grip, u8 surface) {
    if (!grip) return F(1.0f);
    const u8 k = x.tire_index[0][surface % 24];
    return (*grip)[k < 3 ? k : 2];
}

void peak_force(ex::Car& c, TireExtra& x, const WheelLayout& l, bool wear, const std::array<F, 3>* grip) {
    const F d = c.roll - c.ground_roll;
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        const Tire& r = tire_record(x, l, i, w.surface);
        const size_t a = axle_of(l, i);
        x.wheel_xdd[size_t(i)] = r.x1da;
        F f = w.load * table(r.load_curve, load_per_width(x, l, i, w.load));
        if (wear) f = f * w.wear_grip;
        f = f * x.axle_grip[a];
        // (the roll against the ground's: minus for a left wheel, plus for a right one, none for a wheel in the middle)
        const u8 side = l.side[size_t(i)];
        const F camber = l.kind == 1 ? F() : (side == 0 ? -d : side == 1 ? d : F()) + w.camber;
        const F g = table(x.camber_grip[a], camber);
        w.peak_force = f * r.mu[w.surface % 24] * g;
        w.peak_force = w.peak_force * driver_grip(x, grip, w.surface);
    }
}

SlipBytes slip_bytes(const u8* b) {
    SlipBytes s;
    for (size_t k = 0; k < 2; ++k) s.fade[k] = b[k], s.gain_on[k] = b[2 + k], s.gain_base[k] = b[4 + k], s.gain_knee[k] = b[6 + k];
    return s;
}

F slip_gain(const SlipBytes& sb, int k, F u) {
    F g = kOne;
    if (!sb.gain_on[size_t(k)]) return g;
    const F base = gt3r::ee::int_to_f(sb.gain_base[size_t(k)]) * kPercent;
    const F knee = gt3r::ee::int_to_f(sb.gain_knee[size_t(k)]) * kKmh;
    const F room = g - base;
    if (u < F()) u = -u;
    if (u < knee) g = base + room * u / knee;
    return g;
}

void slip_ratio(ex::Car& c, const TireExtra& x, int wi, const Tire& r, F along, const SlipBytes& sb) {
    ex::Wheel& w = c.w[size_t(wi)];
    ex::Drive& t = c.t[size_t(wi)];
    const F rim = w.rim_speed;
    t.slip_state = 0;
    if (r.direct_slip) {
        F s = along - rim;
        if (F() <= rim) {
            const s8 v = rim < along ? -1 : 1;
            t.slip_state = v, t.slip_sign = v;
        } else {
            s = -s;
            if (rim <= along) t.slip_sign = -1, t.slip_state = 1;
            else t.slip_sign = 1, t.slip_state = -1;
        }
        s = s * x.direct_slip_scale;
        w.slip_gain = kOne;
        if (kOne < s) s = kOne;
        else if (s < kMinusOne) s = kMinusOne;
        w.slip_ratio = s;
        return;
    }
    F s, g;
    if (kMinusEps < rim && rim < kEps) {
        g = slip_gain(sb, 0, w.hub_vx);
        if (rim < along) s = kOne, t.slip_sign = -1;
        else if (along < rim) s = kOne, t.slip_sign = 1;
        else s = F(), t.slip_sign = 0;
        t.slip_state = -1;
    } else {
        s = F();
        if (F() < rim) {
            if (along <= rim) {
                g = slip_gain(sb, 1, w.hub_vx);
                s = (along - rim) * g / rim;
                t.slip_state = 1, t.slip_sign = 1;
            } else {
                g = slip_gain(sb, 0, w.hub_vx);
                if (!(along < kEps && kMinusEps < along)) s = (along - rim) * g / along;
                t.slip_state = -1, t.slip_sign = -1;
            }
        } else if (rim <= along) {
            g = slip_gain(sb, 1, w.hub_vx);
            s = (along - rim) * g / rim;
            t.slip_sign = -1, t.slip_state = 1;
        } else {
            g = slip_gain(sb, 0, w.hub_vx);
            if (!(along < kEps && kMinusEps < along)) s = (along - rim) * g / along;
            t.slip_sign = 1, t.slip_state = -1;
        }
    }
    w.slip_gain = g;
    if (kOne < s) s = kOne;
    else if (s < kMinusOne) s = kMinusOne;
    const s8 st = t.slip_state;
    if (st == 0) {
        w.slip_ratio = F();
        return;
    }
    // The low-speed fade by the hub's speed (braking) or the rim's (driving).
    F v = st < 0 ? along : rim;
    const u8 b = sb.fade[st < 0 ? 0 : 1];
    if (b) {
        const F v0 = gt3r::ee::int_to_f(b) * kKmh;
        if (v < F()) v = -v;
        if (v < v0) s = s * (v / v0);
    }
    w.slip_ratio = s;
}

void slip_ratios(ex::Car& c, const TireExtra& x, const WheelLayout& l, const SlipBytes& sb) {
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        const Tire& r = tire_record(x, l, i, w.surface);
        const F a = w.steer;
        const F along = gt3r::ee::cos(a) * w.hub_vx;
        slip_ratio(c, x, i, r, along - gt3r::ee::sin(a) * w.hub_vy, sb);
    }
}

namespace {
// 0x3598F8: curve C and the curve on its axis (curve D) at v.
void lookup2(const ex::Table<12>& c, const std::array<F, 12>& y2, F v, F& out_c, F& out_2) {
    const u32 last = u32(s32(c.n) - 1);
    if (v <= c.x[0]) {
        out_c = c.y[0], out_2 = y2[0];
        return;
    }
    if (c.x[last] <= v) {
        out_c = c.y[last], out_2 = y2[last];
        return;
    }
    u32 k = 1;
    while (k < last && !(v < c.x[k])) ++k;
    const F dv = v - c.x[k - 1];
    const F dx = c.x[k] - c.x[k - 1];
    out_c = c.y[k - 1] + dv * (c.y[k] - c.y[k - 1]) / dx;
    out_2 = y2[k - 1] + dv * (y2[k] - y2[k - 1]) / dx;
}
} // namespace

void tire_curves(ex::Car& c, const TireExtra& x, const WheelLayout& l) {
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        const Tire& r = tire_record(x, l, i, w.surface);
        lookup2(r.curve_c, r.curve_d, w.slip_ratio, c.t[size_t(i)].long_frac, w.circle);
    }
    // Tourist Trophy's bike (0x2F6070): curve C x cos (the lean less the ground's), by its mode (a computer's where the control
    // source is 1 or 2 or a driver kind is set): 2 always, any other above 0 where the slip ratio is below 0.
    if (l.kind != 1) return;
    const u8 mode = x.tt_lean_grip[(c.control == 1 || c.control == 2 || c.driver_kind != 0) ? 1 : 0];
    if (mode == 0) return;
    const F k = gt3r::ee::cos(c.roll - c.ground_roll);
    for (int i = 0; i < l.count && i < 4; ++i)
        if (mode == 2 || c.w[size_t(i)].slip_ratio < F()) c.t[size_t(i)].long_frac = c.t[size_t(i)].long_frac * k;
}

void tire_long_force(ex::Car& c, const WheelLayout& l, const SlipBytes& sb) {
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        ex::Drive& t = c.t[size_t(i)];
        F f = t.long_frac * w.peak_force;
        if (t.slip_sign < 0) f = -f;
        const F g = w.slip_gain * f;
        const bool drive = t.slip_state > 0;
        t.react_drive = drive ? g : F();
        t.react_brake = drive ? F() : g;
        w.fx_brake = drive ? F() : (sb.gain_on[0] != 2 ? f : g);
        w.fx_drive = drive ? (sb.gain_on[1] != 2 ? f : g) : F();
    }
}

void rolling_resistance(ex::Car& c, const WheelLayout& l, const RoadTables& road) {
    c.drive_sum = F(), c.a_x = F(), c.rolling = F();
    F load = c.drive_sum;
    for (int i = 0; i < l.count && i < 4; ++i) load = load + c.w[size_t(i)].load * road.rolling_mu[c.w[size_t(i)].surface % 24];
    const F u = c.speed;
    const F rr = F() < u ? -table(road.rolling_curve, u) : table(road.rolling_curve, -u);
    c.rolling = rr * load;
}

F slip_angle_fold(F b, F& sign) {
    const F pi = F::raw(0x40490FDA);
    sign = kOne;
    if (b < F::raw(0xBFC90FDA)) return b + pi;
    if (b < F()) {
        sign = kMinusOne;
        return -b;
    }
    if (b < F::raw(0x3FC90FDA)) return b;
    sign = kMinusOne;
    return pi - b;
}

F slip_angle(F vx, F vy, F& fade) {
    const F v = gt3r::ee::sqrt(vy * vy + vx * vx);
    const F lo = F::raw(0x3E8E38E3); // 1 km/h
    if (F::raw(0x4031C71B) <= v) fade = kOne; // 10 km/h
    else if (v <= lo) fade = F();
    else fade = (v - lo) * F::raw(0x3ECCCCCF); // 0.4
    if (fade == F()) return F();
    return ex::atan2(behaviour(), -vy, vx);
}

void tire_slip_force(ex::Car& c, TireExtra& x, const WheelLayout& l, const SlipForceGlobals& g) {
    const F kPi = F::raw(0x40490FDA), kDegree = F::raw(0x3C8EFA34);
    F sum = F();
    u32 counted = 0;
    F sign = kOne;
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        ex::Drive& t = c.t[size_t(i)];
        const Tire& r = tire_record(x, l, i, w.surface);
        t.slip_angle = F();
        if (w.slip_fade == F()) {
            w.force_a = F(), w.force_b = F();
            continue;
        }
        const F steer = w.steer;
        if (g.steer_mode == 1) w.steer = w.steer + x.steer_offset[size_t(i)];
        else if (g.steer_mode == 2) w.steer = x.steer_offset[size_t(i)];
        F a = w.steer;
        if (w.hub_vx < F()) a = a + kPi;
        const F beta = ex::angle_diff(a, w.slip_dir, gt3r::sim::Program::ConceptGenevaAsia);
        t.slip_angle = beta;
        F v;
        if (r.direct_lateral) {
            v = (gt3r::ee::cos(w.steer) * w.hub_vy + gt3r::ee::sin(w.steer) * w.hub_vx) * x.direct_lateral_scale;
            sign = kOne;
            if (v < F()) v = -v, sign = kMinusOne;
            if (!r.x1da && w.rim_speed < F()) sign = -sign;
        } else {
            v = slip_angle_fold(beta, sign);
            if (r.x1da == 1 && w.rim_speed < F()) sign = -sign;
        }
        if (i < l.count && s8(l.fore_aft[size_t(i)]) > 0) sum = sum + v, ++counted;
        const F ca = table(r.curve_a, v);
        x.curve_a[size_t(i)] = ca;
        F u1 = sign * ca;
        F cam = F();
        if (l.camber_thrust[size_t(i)] == 2 && x.tt_camber) {
            // Tourist Trophy's (0x2F6EF0): the lean less the ground's, the wheel's camber on side 1, a front wheel on the
            // middle line less the command x the steering camber x cos (the lean); whole at the reference angle, x the gain, x
            // its share at the rim's speed, and x its factor at the hub's sideways speed where that pushes the same way.
            const TtCamber& k = x.camber;
            const F d = c.roll - c.ground_roll;
            F e = d;
            const u8 side = l.side[size_t(i)];
            if (side == 1) e = d + w.camber;
            else if (side != 0 && s8(l.fore_aft[size_t(i)]) > 0) e = d - c.steer_cmd * (c.p.steer_camber * gt3r::ee::cos(d));
            e = e * (k.inv_ref * F::raw(0xC2652EE2)); // (x -180 / pi)
            if (kOne < e) e = kOne;
            else if (e < kMinusOne) e = kMinusOne;
            cam = (e * k.gain) * tt_camber_ramp(k, w.rim_speed);
            if (F() < w.hub_vy * cam) {
                const F f = tt_camber_slide(k, w.hub_vy);
                cam = cam * f;
                if (k.slide_both) u1 = u1 * f;
            }
        } else if (l.camber_thrust[size_t(i)] == 2) {
            const F d = c.roll - c.ground_roll;
            F e = l.side[size_t(i)] == 1 ? d + w.camber : d - w.camber;
            e = e / (g.camber_ref * kDegree);
            if (kOne < e) e = kOne;
            else if (e < kMinusOne) e = kMinusOne;
            cam = e * -g.camber_gain;
        }
        if (!r.direct_lateral) cam = cam * w.slip_fade, u1 = u1 * w.slip_fade;
        if (r.x1da == 1) {
            if (w.circle < u1) u1 = w.circle;
            else if (u1 < -w.circle) u1 = -w.circle;
            if (x.tt_camber && l.camber_thrust[size_t(i)] == 2) { // (Tourist Trophy's: the camber force within the circle too)
                if (x.camber.combined) {
                    F sum = u1 + cam;
                    if (w.circle < sum) sum = w.circle;
                    else if (sum < -w.circle) sum = -w.circle;
                    cam = sum - u1;
                } else if (w.circle < cam) cam = w.circle;
                else if (cam < -w.circle) cam = -w.circle;
            }
            w.force_a = u1 * w.peak_force;
            x.camber_force[size_t(i)] = cam * w.peak_force;
            w.force_b = F();
        } else {
            F u2 = table(r.curve_b, v);
            if (!r.direct_lateral) u2 = u2 * w.slip_fade;
            const F m = gt3r::ee::sqrt(u1 * u1 + u2 * u2);
            if (w.circle < m) {
                const F q = w.circle / m;
                u2 = u2 * q;
                u1 = u1 * q;
            }
            w.force_a = u1 * w.peak_force;
            x.camber_force[size_t(i)] = cam * w.peak_force;
            w.force_b = u2 * w.peak_force;
        }
        w.steer = steer;
    }
    if (g.mean_on) x.mean_slip = counted < 2 ? sum : sum / gt3r::ee::int_to_f(s32(counted));
}

void slip_angles(ex::Car& c, const WheelLayout& l) {
    for (int i = 0; i < l.count && i < 4; ++i) {
        ex::Wheel& w = c.w[size_t(i)];
        w.slip_dir = rules::slip_angle(w.hub_vx, w.hub_vy, w.slip_fade);
    }
}

} // namespace gt4r::sim::rules
