// R-Spec's catalog reads the same motorcycle specs, finishes and power
// units as Quick race. Inspect loads the showroom model only on request.
#include "game/activity.h"
#include "game/screens.h"
#include "game/ride_controls.h"
#include "tt/ride_options.h"
#include "app/vehicle_catalog.h"
#include "gt4r/app/car_picker.h"

namespace tt::game {
namespace {

class BikeDatabase final : public Screen {
    using View = gt3r::VehicleCatalog;
    Library db;
    std::shared_ptr<CarCatalog> colors;
    menu::GameState::Unit unit, torque;
    View catalog;
    gt3r::MenuChoices finishes;
    std::vector<int> paint;
    std::vector<std::string> makers;

    gt3r::VehicleSheet sheet;
    std::optional<size_t> shown;
    int shown_paint = 0;

    void show(size_t i) {
        sheet = {};
        const Bike& b = db->bikes[i];
        const auto& options = colors->paints(b.label);
        sheet.origin = makers[i];
        sheet.price = b.racing ? "Racing" : "Street";
        sheet.measures = {std::to_string(b.cc) + " cc", b.power_label(unit), std::to_string(b.weight) + " kg"};
        sheet.heading("Engine");
        const auto& e = b.engine;
        if (!e.rpm.empty()) {
            auto& graph = sheet.curve.emplace();
            graph.rpm.assign(e.rpm.begin(), e.rpm.end());
            graph.limit = e.rev_limit;
            graph.power_unit = unit.name;
            graph.torque_unit = torque.name;
            for (auto v : e.point_ps) graph.power.push_back(v.host() * unit.factor);
            for (auto v : e.point_kgfm) graph.torque.push_back(v.host() * torque.factor);
            sheet.row("Power", b.power_label(unit) + " at " + std::to_string(e.power_rpm) + " rpm");
            sheet.row("Torque", b.torque_label(torque) + " at " + std::to_string(e.torque_rpm) + " rpm");
            sheet.row("Rev limit", std::to_string(e.rev_limit) + " rpm");
        } else sheet.note("Power and torque not listed.");
        sheet.heading("Equipment");
        sheet.row("Gearbox", b.gearbox());
        sheet.row("Finish", options.at(size_t(paint[i])).name);
        if (options.size() > 1) sheet.row("Colors", std::to_string(options.size()));
        if (b.racing) sheet.row("Race number", db->events.bikes.at(b.label).variable_plate ? "Adjustable" : "Fixed");
    }

    ScreenPtr inspect(size_t index) const {
        std::vector<std::string> names;
        for (const Bike& b : db->bikes) names.push_back(b.short_name);
        return make_model_viewer("Motorcycles", std::move(names),
            [db = db, paint = paint](App& app, size_t i) {
                const auto& b = db->bikes.at(i);
                auto model = motorcycle(*app.vfs(), b, paint.at(i), true, app.per_pixel_reflections()).display();
                model.name = b.name;
                return model;
            }, int(index));
    }

public:
    explicit BikeDatabase(App& app)
        : db(library(app)), colors(CarCatalog::of(app)) {
        const auto options = pad_options(app);
        unit = options->state()->power_unit();
        torque = options->state()->torque_unit();
        std::vector<gt3r::VehicleRecord> records;
        paint.resize(db->bikes.size());
        for (size_t i = 0; i < db->bikes.size(); ++i) {
            const Bike& b = db->bikes[i];
            const auto* entry = colors->find(b.label);
            makers.push_back(entry ? entry->maker : "");
            records.push_back({i, makers.back(), b.short_name, 0, b.display_power(unit), b.weight, 0, {},
                               colors->paints(b.label).size() == 1});
        }
        catalog.load(std::move(records), View::Edition::Bikes, unit.name);
    }

    bool landscape_ui() const override { return true; }
    bool presence(App&, gt4r::net::PresenceText& t) override {
        t.details = "Bike database";
        if (shown) t.state = db->bikes.at(*shown).short_name;
        return true;
    }
    void on_event(App&, const SDL_Event& e) override {
        if (!finishes.active()) catalog.event(e);
    }

    void update(App& app, double dt) override {
        if (finishes.active()) {
            const int pick = finishes.update(app.menu(), app.pointer(), dt);
            if (const auto i = catalog.source(); i && pick >= 0) paint[*i] = pick;
            return;
        }
        const auto action = catalog.update(app.window(), app.menu(), app.pointer(), dt);
        if (action == View::Result::Back) return app.pop();
        const auto index = catalog.source();
        if (!index) return;
        const size_t i = *index;
        const Bike& b = db->bikes[i];
        if (action == View::Result::Inspect) app.push(inspect(i));
        if (action == View::Result::Ride) app.push(quick_ride(app, b, paint[i]));
        if (action == View::Result::Paint) {
            std::vector<std::string> names;
            for (const auto& finish : colors->paints(b.label)) names.push_back(finish.name);
            finishes.open("Finish", std::move(names), paint[i]);
        }
    }

    void render(App&, Ui& ui) override {
        const auto index = catalog.source();
        if (index && (index != shown || paint[*index] != shown_paint)) {
            shown = index;
            shown_paint = paint[*index];
            show(*index);
        }
        catalog.draw(ui, sheet);
        finishes.draw(ui);
    }
};
} // namespace
} // namespace tt::game

namespace gt4r {
std::unique_ptr<Screen> make_database_screen(App& app) { return std::make_unique<tt::game::BikeDatabase>(app); }
} // namespace gt4r
