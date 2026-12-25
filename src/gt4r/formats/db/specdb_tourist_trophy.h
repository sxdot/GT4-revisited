#pragma once

// Tourist Trophy's bike database (specdb/TT_US2630/): Gran Turismo 4's files (tables .dbt,
// labels .idi, string pools .sdb), the same table numbers, and most rows in Gran Turismo 4's
// columns. The rows that differ are presented here in Gran Turismo 4's layout, so everything that
// reads a SpecDb reads a bike as it reads a car; docs/formats/database.md "Tourist Trophy's set".

#include "gt4r/formats/db/specdb.h"

#include <string>

namespace gt4r::db::tourist_trophy {

// A folder of Tourist Trophy's set ("specdb/TT_US2630/").
bool is_tourist_trophy_folder(const std::string& folder);
constexpr size_t kChassisGeometryAt = 37 + 8;
// A table's rows in Gran Turismo 4's columns: GENERIC_CAR with the displacement moved after them; CHASSIS with the bike's geometry moved after them
// (its 18 floats from kChassisGeometryAt), its wheel tops made from the bike's tires. `tables` gives the tables those are made from. A
// table this does not change is returned as it is.
Table to_gt4(const std::string& name, const Table& t, SpecDb& tables);

} // namespace gt4r::db::tourist_trophy
