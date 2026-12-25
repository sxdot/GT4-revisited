#include "gt4r/formats/db/specdb_tourist_trophy.h"

#include <cstring>

namespace gt4r::db::tourist_trophy {

namespace {

// Gran Turismo 4's CHASSIS row; Tourist Trophy's (117 bytes) has 0x50 bytes of the bike's
// geometry before the same columns (u8[8], f32[18]).
// (kChassisGeometryAt: where a converted row keeps them, after the columns.)
constexpr size_t kChassisColumns = 37, kChassisGeometry = 0x50;
static_assert(kChassisGeometryAt == kChassisColumns + 8);
constexpr size_t kCarRow = 27; // Tourist Trophy's GENERIC_CAR row

// The bike of a part's label ("ch_yamaha_yzf_r1_05_a": "yamaha_yzf_r1_05").
std::string bike_of(const std::string& label) {
    const size_t a = label.find('_'), b = label.rfind('_');
    return a == std::string::npos || b <= a ? std::string() : label.substr(a + 1, b - a - 1);
}

// CHASSIS +0x16 / +0x18, the tire's diameter in mm, from the bike's front and rear tires as sold
// (FRONTTIRE / REARTIRE +0x00, a TIRESIZE row). The width across the tires (+0x12 / +0x14) is 0
// on every bike: one wheel on each axle, on the middle line.
void wheel_tops(SpecDb& db, const std::string& label, Bytes& row) {
    const std::string bike = bike_of(label);
    const Table* sizes = db.table("TIRESIZE");
    if (!sizes || bike.empty()) return;
    for (int axle = 0; axle < 2; ++axle) {
        const std::optional<u32> tire = db.default_part(bike, axle == 0 ? 25 : 26);
        const Table* tt = db.table(axle == 0 ? "FRONTTIRE" : "REARTIRE");
        if (!tire || !tt) continue;
        const ByteSpan t = tt->row(*tire);
        if (t.size() < 4) continue;
        const ByteSpan s = sizes->row(rd32(t, 0));
        if (s.size() < 4) continue;
        const float rim_in = s[2] < 61 ? float(s[2]) : float(s[2]) / 10.0f;
        const float width = float(s[3]) * 5.0f, aspect = float(s[0]) * 5.0f;
        const u32 mm = u32(rim_in * 25.4f + 2.0f * width * aspect / 100.0f + 0.5f);
        row[0x16 + 2 * size_t(axle)] = u8(mm), row[0x17 + 2 * size_t(axle)] = u8(mm >> 8);
    }
}

} // namespace

bool is_tourist_trophy_folder(const std::string& folder) { return folder.compare(0, 10, "specdb/TT_") == 0; }

Table to_gt4(const std::string& name, const Table& t, SpecDb& db) {
    if (name == "GENERIC_CAR" && t.row_size() == kCarRow) {
        // The columns after the model year stand two bytes further than Gran Turismo 4's, behind the engine's displacement
        // (u16 at +0x0E, cc): it is kept at the row's end.
        std::vector<u32> ids = t.ids();
        Bytes data;
        data.reserve(ids.size() * kCarRow);
        for (size_t i = 0; i < ids.size(); ++i) {
            const ByteSpan from = t.row_at(i);
            data.insert(data.end(), from.begin(), from.begin() + 0x0E);
            data.insert(data.end(), from.begin() + 0x10, from.end());
            data.insert(data.end(), from.begin() + 0x0E, from.begin() + 0x10);
        }
        return Table::make(t.flags(), kCarRow, std::move(ids), std::move(data));
    }
    if (name != "CHASSIS" || t.row_size() != kChassisGeometry + kChassisColumns) return t;
    const Labels* labels = db.labels(name);
    std::vector<u32> ids = t.ids();
    const size_t size = kChassisColumns + kChassisGeometry;
    Bytes data(ids.size() * size);
    for (size_t i = 0; i < ids.size(); ++i) {
        const ByteSpan from = t.row_at(i);
        Bytes row(from.begin() + kChassisGeometry, from.end());
        if (labels)
            if (const std::string* label = labels->label(ids[i])) wheel_tops(db, *label, row);
        std::memcpy(data.data() + i * size, row.data(), kChassisColumns);
        std::memcpy(data.data() + i * size + kChassisColumns, from.data(), kChassisGeometry);
    }
    return Table::make(t.flags(), size, std::move(ids), std::move(data));
}

} // namespace gt4r::db::tourist_trophy
