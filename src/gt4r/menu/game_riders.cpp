// Tourist Trophy's riders as the scripts see them: MRider (what a rider wears), MGame's two riders
// and the closet of Tourist Trophy mode. The tables are the disc's RIDER_EQUIPMENT, RIDER_SET and
// RIDER_SET_ASSIGN (docs/formats/database.md "Riders").

#include "gt4r/menu/game_internal.h"

namespace gt4r::menu {

using script::Args;
using script::Kind;
using script::Value;
using script::Vm;

namespace {

struct RiderObject : Object {
    RiderGear gear;
    RiderObject() : Object("MRider") {}
};

// RIDER_EQUIPMENT's kinds, by its +0x08.
constexpr s32 RiderGear::*kParts[7] = {nullptr, &RiderGear::helmet, &RiderGear::suit, &RiderGear::jacket, &RiderGear::pants, &RiderGear::gloves, &RiderGear::boots};
constexpr const char* kPartIds[7] = {"", "helmetID", "suitID", "jacketID", "pantsID", "glovesID", "bootsID"};

std::string equipment_table(Database& d) {
    const std::string own = "RIDER_EQUIPMENT" + d.language;
    return d.db && d.db->table(own) ? own : "RIDER_EQUIPMENTamerican";
}

ByteSpan equipment(Database& d, s32 id) {
    const std::string name = equipment_table(d);
    const db::Table* t = d.db && id >= 0 ? d.db->table(name) : nullptr;
    return t ? t->row(u32(id)) : ByteSpan{};
}

std::string equipment_model(Database& d, s32 id) {
    const std::string name = equipment_table(d);
    const db::Labels* l = d.db && id >= 0 ? d.db->labels(name) : nullptr;
    const std::string* label = l ? l->label(u32(id)) : nullptr;
    return label ? *label : std::string();
}

Value make_rider(GameNatives& n, const RiderGear& gear) {
    auto o = std::make_shared<RiderObject>();
    o->gear = gear;
    RiderObject* self = o.get();
    GameNatives* np = &n;
    for (int k = 1; k <= 6; ++k) {
        s32 RiderGear::*part = kParts[k];
        // (A part not worn is -1, as the closet's page writes it.)
        o->property(kPartIds[k], [self, part] { return number(self->gear.*part); },
                    [self, part](const Value& v) { self->gear.*part = v.is_number() ? s32(v.as_float()) : -1; });
    }
    o->method("getRiderSet", [self, np](Vm&, const Value&, Args a) {
        const std::optional<RiderGear> set = a.empty() ? std::nullopt : rider_set(np->db(), a[0].to_string());
        if (set) self->gear = *set;
        return number(set ? 1 : 0);
    });
    // (The set's own number is not kept here: its parts say everything the pages and the race use.)
    o->method("clearRiderSetID", [](Vm&, const Value&, Args) { return Value{}; });
    return object_value(o);
}

RiderGear gear_of(const Value& v) {
    const auto o = std::dynamic_pointer_cast<RiderObject>(v.p);
    return o ? o->gear : RiderGear{};
}

} // namespace

std::optional<RiderGear> rider_set(Database& d, const std::string& label) {
    const ByteSpan r = d.row("RIDER_SET", label);
    if (r.size() < 0x1C) return std::nullopt;
    // u32 rows of RIDER_EQUIPMENT from +0x04, 0 none.
    const auto part = [&](size_t at) {
        const u32 v = rd32(r, at);
        return v && v != 0xFFFFFFFFu ? s32(v) : -1;
    };
    return RiderGear{part(0x04), part(0x08), part(0x0C), part(0x10), part(0x14), part(0x18)};
}

void install_rider_class(GameNatives& n, script::Module& menu) {
    GameNatives* np = &n;
    auto cls = make_class(menu, "MRider");
    cls->construct = [np](Vm&, Args) { return make_rider(*np, {}); };
    static_fn(*cls, "getRiderSetList", [np](Vm&, const Value&, Args) {
        std::vector<Value> out;
        Database& d = np->db();
        if (const db::Labels* l = d.db ? d.db->labels("RIDER_SET") : nullptr)
            for (const auto& [label, id] : l->entries) out.push_back(text(label));
        return Value::array(std::move(out));
    });
    // The sets that go with a bike (RIDER_SET_ASSIGN: up to six rows of RIDER_SET).
    static_fn(*cls, "getRiderSetListByCar", [np](Vm&, const Value&, Args a) {
        std::vector<Value> out;
        Database& d = np->db();
        const db::Labels* l = d.db ? d.db->labels("RIDER_SET") : nullptr;
        const ByteSpan r = a.empty() ? ByteSpan{} : d.row("RIDER_SET_ASSIGN", a[0].to_string());
        for (size_t at = 0; l && at + 4 <= r.size(); at += 4)
            if (const std::string* label = rd32(r, at) ? l->label(rd32(r, at)) : nullptr) out.push_back(text(*label));
        return Value::array(std::move(out));
    });
    static_fn(*cls, "getEquipmentIDList", [np](Vm&, const Value&, Args) {
        std::vector<Value> out;
        Database& d = np->db();
        const std::string name = equipment_table(d);
        if (const db::Table* t = d.db ? d.db->table(name) : nullptr)
            for (const u32 id : t->ids()) out.push_back(number(s32(id)));
        return Value::array(std::move(out));
    });
    static_fn(*cls, "getEquipmentModelCode", [np](Vm&, const Value&, Args a) {
        const std::string model = equipment_model(np->db(), arg_int(a, 0, -1));
        return model.empty() ? Value{} : text(model);
    });
    static_fn(*cls, "getEquipmentName", [np](Vm&, const Value&, Args a) {
        Database& d = np->db();
        const ByteSpan r = equipment(d, arg_int(a, 0, -1));
        const db::Strings* s = d.db ? d.db->strings(d.language + "_StrDB") : nullptr;
        if (!s && d.db) s = d.db->strings("american_StrDB");
        return r.size() >= 4 && s ? text(s->at(rd32(r, 0))) : Value{};
    });
    static_fn(*cls, "getEquipmentTypeID", [np](Vm&, const Value&, Args a) {
        const ByteSpan r = equipment(np->db(), arg_int(a, 0, -1));
        return r.size() >= 0x0C ? number(s32(rd32(r, 0x08))) : Value{};
    });
    static_fn(*cls, "getEquipmentMfgID", [np](Vm&, const Value&, Args a) {
        const ByteSpan r = equipment(np->db(), arg_int(a, 0, -1));
        return r.size() >= 0x10 ? number(s32(rd32(r, 0x0C))) : Value{};
    });
    static_fn(*cls, "getEquipmentIDByModelCode", [np](Vm&, const Value&, Args a) {
        Database& d = np->db();
        const std::string name = equipment_table(d);
        const db::Labels* l = d.db && !a.empty() ? d.db->labels(name) : nullptr;
        const std::optional<u32> id = l ? l->id(a[0].to_string()) : std::nullopt;
        return id ? number(s32(*id)) : Value{};
    });
}

void install_riders(GameNatives& n, Object& g) {
    GameNatives* np = &n;
    g.method("getRider", [np](Vm&, const Value&, Args a) {
        const s32 i = arg_int(a, 0);
        return make_rider(*np, i >= 0 && i < 2 ? np->state().race.riders[size_t(i)] : RiderGear{});
    });
    g.method("setRider", [np](Vm&, const Value&, Args a) {
        const s32 i = arg_int(a, 0);
        if (i >= 0 && i < 2 && a.size() > 1) np->state().race.riders[size_t(i)] = gear_of(a[1]);
        return Value{};
    });
    // Tourist Trophy mode's closet: what each profile wears, and the equipment owned (1 owned, 2 owned and not looked at yet).
    GameState* s = &np->state();
    g.property("current_rider", [s] { return number(s->rider_profile); }, [s](const Value& v) {
        if (v.is_number()) s->rider_profile = s32(v.as_float());
    });
    g.method("getClosetRider", [np, s](Vm&, const Value&, Args a) {
        const auto it = s->closet_riders.find(arg_int(a, 0));
        if (it != s->closet_riders.end()) return make_rider(*np, it->second);
        const std::optional<RiderGear> first = rider_set(np->db(), "default_racing_a"); // ❓ what a new game's profiles wear
        return make_rider(*np, first.value_or(RiderGear{}));
    });
    g.method("setClosetRider", [s](Vm&, const Value&, Args a) {
        if (a.size() > 1) s->closet_riders[arg_int(a, 0)] = gear_of(a[1]);
        return Value{};
    });
    g.method("findCloset", [s](Vm&, const Value&, Args a) {
        const auto it = s->closet.find(arg_int(a, 0, -1));
        return number(it == s->closet.end() ? 0 : it->second);
    });
    g.method("addCloset", [s](Vm&, const Value&, Args a) {
        if (const s32 id = arg_int(a, 0, -1); id >= 0) s->closet.emplace(id, 2);
        return Value{};
    });
    g.method("clearNewCloset", [s](Vm&, const Value&, Args) {
        for (auto& [id, how] : s->closet) how = 1;
        return Value{};
    });
    g.method("listCloset", [np, s](Vm&, const Value&, Args a) {
        const s32 kind = arg_int(a, 0, 0);
        std::vector<Value> out;
        for (const auto& [id, how] : s->closet) {
            const ByteSpan r = equipment(np->db(), id);
            if (kind <= 0 || (r.size() >= 0x0C && s32(rd32(r, 0x08)) == kind)) out.push_back(number(id));
        }
        return Value::array(std::move(out));
    });
}

} // namespace gt4r::menu
