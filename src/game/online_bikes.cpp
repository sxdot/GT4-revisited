#include "game/online_bikes.h"
#include "game/ride_controls.h"
#include "gt4r/audio/app_sound.h"
#include "tt/ride_options.h"
#include "tt/storage.h"
#include "base/log.h"
#include <algorithm>

namespace tt::game {
namespace {
std::string sheet_key(const online::BikeChoice& b) {
    // An owned paint has its own initial setup, separate from the catalog.
    return b.garage ? b.model + "_garage_" + std::to_string(b.paint) : b.model;
}
}

OnlineBikes::OnlineBikes(App& app, const Catalog& db, const online::Lobby& lobby)
    : app_(app), db_(db), lobby_(lobby), catalog_(CarCatalog::of(app)),
      unit_(pad_options(app)->state()->power_unit()) {
    page_.set_allowed_only(app.config().get("online", "bike_filter").value_or("allowed") != "all");
    for (const auto& b : db_.bikes) {
        auto& c = bikes_.emplace_back();
        c.model = b.model;
        c.label = b.label;
        c.name = b.short_name;
        if (const auto* car = catalog_->find(b.label)) c.maker = car->maker;
    }
    stock_ = bikes_; // a CPU entry always uses a factory bike
    // Work from a copy of the active sheet. Online edits and results must
    // never change the save, the odometer or the TT Mode selection.
    try {
        tour::Saves saves(app_.games_dir(), db_.events);
        for (const auto& slot : saves.list()) if (slot.active && slot.good) {
            const auto profile = saves.load(slot.file);
            for (const auto& [label, bikes] : profile.garage) for (const auto& [paint, owned] : bikes) {
                try {
                    auto c = bikes_.at(db_.bike(label));
                    Choice b;
                    b.model = c.model;
                    b.paint = paint;
                    b.garage = true;
                    b.tune = owned.active();
                    lobby_.build(b);
                    c.paint = paint;
                    c.garage = int(garage_.size());
                    garage_.push_back(b);
                    bikes_.push_back(std::move(c));
                } catch (const std::exception& e) {
                    LOG_WARN("Online garage: %s", e.what());
                }
            }
            break;
        }
    } catch (const std::exception& e) {
        LOG_WARN("Online garage: %s", e.what());
    }
}

void OnlineBikes::apply_sheet(Choice& b) const {
    if (const auto text = app_.config().get("online_tune", sheet_key(b))) {
        try {
            auto copy = b;
            copy.tune = tour::storage::setup(*text);
            lobby_.build(copy);
            b.tune = copy.tune;
        } catch (const std::exception&) {
            // Ignore an obsolete setup without losing a valid bike.
        }
    }
}

void OnlineBikes::remember(gt3r::IniDocument& cfg, const Choice& b) const {
    cfg.set("online_tune", sheet_key(b), tour::storage::setup(b.tune));
    cfg.set("online", "bike_filter", page_.allowed_only() ? "allowed" : "all");
}

OnlineBikes::Choice OnlineBikes::restore(Choice b, bool cpu) const {
    if (b.garage) {
        for (const auto& g : garage_) if (g.model == b.model && g.paint == b.paint) {
            b.tune = g.tune;
            apply_sheet(b);
            return b;
        }
        b.garage = false;
        b.tune = {};
    }
    lobby_.build(b);
    if (!cpu) apply_sheet(b);
    return b;
}

void OnlineBikes::sound(const char* name) {
    if (auto* audio = app_.sound()) audio->menu().play(name);
}

std::vector<gt3r::PaintInfo> OnlineBikes::paints(const gt3r::PickerCar& c) {
    std::vector<gt3r::PaintInfo> result;
    const auto& list = catalog_->paints(c.label);
    for (int i = 0; i < int(list.size()); ++i) {
        if (c.garage >= 0 && i != c.paint) continue;
        const auto& p = list[i];
        result.push_back({u32(p.rgb[0]) | u32(p.rgb[1]) << 8 | u32(p.rgb[2]) << 16, p.name});
    }
    if (result.empty()) result.push_back({0, "Factory"});
    return result;
}

std::vector<gt3r::PaintInfo> OnlineBikes::colors(const Choice& b) {
    auto c = bikes_.at(db_.bike(b.model));
    if (b.garage) c.garage = 0, c.paint = b.paint;
    return paints(c);
}

u32 OnlineBikes::color(const Choice& b) {
    const auto list = colors(b);
    return list.at(b.garage ? 0 : b.paint).rgb;
}

bool OnlineBikes::draw_car(Ui& ui, const SDL_FRect& box, const gt3r::PickerCar& c, int paint) {
    if (!app_.gpu()) return false;
    showroom_.advance(menu().dt());
    showroom_.draw(app_, ui, db_.bikes[db_.bike(c.label)], c.garage >= 0 ? c.paint : paint, box, true);
    return true;
}

std::vector<std::pair<std::string, std::string>> OnlineBikes::specs(const gt3r::PickerCar& c) {
    const auto& b = db_.bikes[db_.bike(c.label)];
    const float power = cpu_ ? b.ps : lobby_.build(choice(c, 0)).ps;
    return {{"Category", b.racing ? "Racing" : "Street"}, {"Engine", std::to_string(b.cc) + " cc"},
            {"Gearbox", b.gears > 1 ? std::to_string(b.gears) + "-speed" : "Automatic"},
            {"Power", options::power(power, unit_, " ")}, {"Weight", std::to_string(b.weight) + " kg"}};
}

std::vector<std::string> OnlineBikes::facts(int i) {
    std::vector<std::string> lines;
    for (const auto& [name, value] : specs(bikes_.at(size_t(i)))) lines.push_back(name + "   " + value);
    return lines;
}

OnlineBikes::Choice OnlineBikes::choice(const gt3r::PickerCar& c, int paint) const {
    Choice b = current_;
    if (b.model != c.model || b.garage != (c.garage >= 0) || (b.garage && b.paint != c.paint)) {
        b.model = c.model;
        b.garage = c.garage >= 0;
        b.paint = b.garage ? c.paint : paint;
        b.tune = b.garage ? garage_.at(c.garage).tune : tour::Tune{};
        if (!cpu_) apply_sheet(b);
    }
    b.paint = b.garage ? c.paint : paint;
    return b;
}

void OnlineBikes::open(const Choice& current, bool cpu) {
    current_ = current;
    cpu_ = cpu;
    int selected = int(db_.bike(current.model));
    if (current.garage)
        for (int i = int(db_.bikes.size()); i < int(bikes_.size()); ++i)
            if (bikes_[i].model == current.model && bikes_[i].paint == current.paint) selected = i;
    page_.open(*this, cpu ? stock_ : bikes_, selected, current.garage ? 0 : current.paint,
        [this](int i, int paint) { return lobby_.rules().problem(lobby_.build(choice(bikes_.at(i), paint))); },
        [this](int i) { return lobby_.rules().problem(lobby_.build(choice(bikes_.at(i), 0))).empty(); },
        gt3r::CarPages::Entry::Makers);
}

gt3r::CarPages::Result OnlineBikes::update(Choice& out) {
    const auto result = page_.update();
    if (result == gt3r::CarPages::Result::Chosen) out = choice(bikes_.at(page_.car()), page_.paint());
    return result;
}
} // namespace tt::game
