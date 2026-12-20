#pragma once

// Tourist Trophy's bike row: row 0 of its program's special-car table (CORE.TT, SCUS-97502 v1.00), which every bike's
// converter and race step read (docs/specs/tourist-trophy-bikes.md "The converter"). The table is Gran Turismo 4's
// special-car table grown: each row runs to +0xA8, and the fields from +0x80 on are worked out from the others the first
// time the row is asked for (+0xA4 set once they are).

#include "base/ee_float.h"
#include "gt4r/base/types.h"

#include <array>
#include <optional>

namespace gt4r::sim {

class Program;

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

} // namespace gt4r::sim
