// R-Spec's catalog reads the same motorcycle specs, finishes and power
// units as Quick race. Inspect loads the showroom model only on request.
#include "game/activity.h"
#include "game/screens.h"
#include "game/ride_controls.h"
#include "tt/ride_options.h"
#include "app/vehicle_catalog.h"
#include "gt4r/app/car_picker.h"
#include "game/showroom.h"
#include "rspec/rspec_face.h"

#include <algorithm>
#include <cmath>
#include <numeric>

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

    // ---- On the game's own pages (rspec/rspec_face.h): the list, the bike turning beside it, then a page for one bike ----

    enum class Order { Maker, Name, Power, Weight, Count };
    NativePage native_;
    PageRows rows_;
    Showroom scene_;
    gt3r::UiRect preview_{};
    Order order_ = Order::Maker;
    std::vector<size_t> sorted_;
    std::optional<size_t> open_; // the bike whose page it is
    size_t at_ = 0;              // the bike the list is on
    int part_ = 0;               // its page: the bike, its engine's curve
    bool find_ = true;           // the list's row for at_, once

    static const char* order_name(Order o) {
        static const char* const names[] = {"maker", "name", "power", "weight"};
        return names[int(o)];
    }
    void sort_bikes() {
        sorted_.resize(db->bikes.size());
        std::iota(sorted_.begin(), sorted_.end(), size_t(0));
        std::stable_sort(sorted_.begin(), sorted_.end(), [&](size_t a, size_t b) {
            const Bike& x = db->bikes[a];
            const Bike& y = db->bikes[b];
            if (order_ == Order::Maker && makers[a] != makers[b]) return makers[a] < makers[b];
            if (order_ == Order::Power && x.display_power(unit) != y.display_power(unit)) return x.display_power(unit) > y.display_power(unit);
            if (order_ == Order::Weight && x.weight != y.weight) return x.weight < y.weight;
            return x.short_name < y.short_name;
        });
        find_ = true;
    }
    NativePage::Look look(size_t i) {
        const Bike& b = db->bikes.at(i);
        NativePage::Look l;
        l.title = "Bike Database", l.side = std::to_string(db->bikes.size()) + " bikes";
        l.aside.name = b.short_name;
        l.aside.lines = {makers[i], std::string(b.racing ? "Racing" : "Street") + "   " + std::to_string(b.cc) + " cc   " + b.gearbox(),
                         b.power_label(unit) + "   " + std::to_string(b.weight) + " kg", colors->paints(b.label).at(size_t(paint[i])).name};
        l.paint = [this, i](App& app, Ui& ui, const std::string& place, const gt3r::UiRect& at) {
            if (place == "aside") preview_ = at, scene_.draw(app, ui, db->bikes.at(i), paint[i], {at.x, at.y, at.w, at.h});
            if (place == "graph") draw_curve(ui, at, db->bikes.at(i));
        };
        return l;
    }
    void native_list(App& app, double dt) {
        if (sorted_.empty()) sort_bikes();
        std::vector<size_t> bikes; // by row (a heading: npos)
        rows_.rows.clear();
        std::string maker;
        for (size_t i : sorted_) {
            const Bike& b = db->bikes[i];
            if (order_ == Order::Maker && (bikes.empty() || makers[i] != maker)) maker = makers[i], rows_.heading(maker), bikes.push_back(size_t(-1));
            const std::string value = order_ == Order::Weight ? std::to_string(b.weight) + " kg" : b.power_label(unit);
            PageRow& r = rows_.action(b.short_name, value, "open", [this, i] { open_ = i, part_ = 0; });
            r.other = [this] { order_ = Order((int(order_) + 1) % int(Order::Count)), sort_bikes(); };
            r.other_hint = std::string("by ") + order_name(Order((int(order_) + 1) % int(Order::Count)));
            if (find_ && i == at_) find_ = false, rows_.selected = int(bikes.size());
            bikes.push_back(i);
        }
        NativePage::Look l = look(at_);
        l.place = std::string("bikes/") + order_name(order_), l.window = std::string("Every bike of the disc, by ") + order_name(order_);
        l.aside.shown = true;
        const NativePage::Did did = native_.update(app, dt, l, rows_);
        if (rows_.selected >= 0 && rows_.selected < int(bikes.size()) && bikes[size_t(rows_.selected)] != size_t(-1)) at_ = bikes[size_t(rows_.selected)];
        rows_.rows.clear();
        if (open_) rows_.selected = 0;
        if (did.back) app.pop();
    }
    void native_bike(App& app, double dt) {
        const size_t i = *open_;
        const Bike& b = db->bikes.at(i);
        const auto& e = b.engine;
        rows_.rows.clear();
        ScreenPtr next;
        const auto figures = [&] {
            if (e.rpm.empty()) return void(rows_.info("Power and torque not listed.", ""));
            rows_.info("Power", b.power_label(unit) + " at " + std::to_string(e.power_rpm) + " rpm");
            rows_.info("Torque", b.torque_label(torque) + " at " + std::to_string(e.torque_rpm) + " rpm");
            rows_.info("Rev limit", std::to_string(e.rev_limit) + " rpm");
        };
        if (part_ == 0) {
            rows_.action("Ride it", "", "ride", [&] { next = quick_ride(app, b, paint[i]); });
            rows_.action("Look at it closely", "", "open", [&] { next = inspect(i); });
            std::vector<std::string> names;
            for (const auto& finish : colors->paints(b.label)) names.push_back(finish.name);
            if (names.size() > 1) rows_.choice("Finish", names, size_t(paint[i]), [this, i](size_t n) { paint[i] = int(n); });
            else rows_.info("Finish", names.empty() ? std::string() : names.front());
            rows_.info("Maker", makers[i]);
            rows_.info("Type", b.racing ? "Racing" : "Street");
            rows_.info("Displacement", std::to_string(b.cc) + " cc");
            rows_.info("Weight", std::to_string(b.weight) + " kg");
            rows_.info("Gearbox", b.gearbox());
            if (b.racing) rows_.info("Race number", db->events.bikes.at(b.label).variable_plate ? "Adjustable" : "Fixed");
            figures();
        } else figures();
        NativePage::Look l = look(i);
        l.place = "bikes/one", l.window = b.name.empty() ? b.short_name : b.name;
        l.tabs = {"Bike", "Power & torque"}, l.tab = part_;
        l.aside.shown = part_ == 0, l.graph = part_ == 1 && !e.rpm.empty();
        const NativePage::Did did = native_.update(app, dt, l, rows_);
        rows_.rows.clear();
        if (next) return app.push(std::move(next));
        if (did.tab >= 0 && did.tab < 2 && did.tab != part_) part_ = did.tab, rows_.selected = 0;
        if (did.back) open_.reset(), find_ = true;
    }
    // Power and torque over the engine's speed, each against its own peak.
    void draw_curve(Ui& ui, const gt3r::UiRect& at, const Bike& b) const {
        const auto& e = b.engine;
        const size_t n = std::min({e.rpm.size(), e.point_ps.size(), e.point_kgfm.size()});
        if (n < 2) return;
        const gt3r::UiRect r{at.x + at.w * .07f, at.y + at.h * .1f, at.w * .86f, at.h * .76f};
        const float em = at.h * .062f, first = float(e.rpm[0]), last = std::max(float(e.rpm[n - 1]), float(e.rev_limit));
        if (last <= first) return;
        const Color ink{34, 30, 30}, grid{120, 120, 126}, red{176, 44, 20}, blue{20, 72, 132};
        const auto px = [&](float rpm) { return r.x + r.w * (rpm - first) / (last - first); };
        ui.fill(at.x, at.y, at.w, at.h, Color{214, 214, 218});
        for (int k = 0; k <= 4; ++k) ui.fill(r.x, r.y + r.h * float(k) / 4, r.w, 1, grid);
        const float step = last - first > 9000 ? 2000.0f : 1000.0f;
        for (float rpm = std::ceil(first / step) * step; rpm <= last; rpm += step) {
            ui.fill(px(rpm), r.y, 1, r.h, grid);
            ui.label({px(rpm) - em * 2, r.bottom() + em * .2f, em * 4, em * 1.3f}, std::to_string(int(rpm)), em, ink, .5f);
        }
        const auto plot = [&](const auto& points, float factor, Color c, const std::string& name, float align) {
            float peak = 0;
            for (size_t i = 0; i < n; ++i) peak = std::max(peak, points[i].host() * factor);
            if (peak <= 0) return;
            // (drawn as thick as two of the page's units, in short upright strips)
            const float thick = std::max(at.h / 95, 1.0f);
            size_t i = 0;
            float before = -1;
            for (float x = px(float(e.rpm[0])); x <= px(float(e.rpm[n - 1])); x += 1) {
                const float rpm = first + (x - r.x) / r.w * (last - first);
                while (i + 2 < n && float(e.rpm[i + 1]) < rpm) ++i;
                const float a = float(e.rpm[i]), z = float(e.rpm[i + 1]), t = z > a ? std::clamp((rpm - a) / (z - a), 0.0f, 1.0f) : 0;
                const float v = (points[i].host() + (points[i + 1].host() - points[i].host()) * t) * factor;
                const float y = r.bottom() - r.h * .94f * std::clamp(v / peak, 0.0f, 1.0f), top = before < 0 ? y : std::min(y, before), low = before < 0 ? y : std::max(y, before);
                ui.fill(x, top - thick / 2, 1.5f, low - top + thick, c);
                before = y;
            }
            ui.label({r.x, at.y + at.h * .01f, r.w, em * 1.4f}, name, em * 1.1f, c, align);
        };
        plot(e.point_kgfm, torque.factor, blue, "Torque  " + b.torque_label(torque), 1);
        plot(e.point_ps, unit.factor, red, "Power  " + b.power_label(unit), 0);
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
        if (NativePage::on()) t.state = db->bikes.at(open_.value_or(at_)).short_name;
        else if (shown) t.state = db->bikes.at(*shown).short_name;
        return true;
    }
    void on_event(App&, const SDL_Event& e) override {
        if (NativePage::on()) {
            if (gt3r::menu_view_event(preview_, e)) scene_.event(e);
            return;
        }
        if (!finishes.active()) catalog.event(e);
    }

    void update(App& app, double dt) override {
        if (NativePage::ready(app) && !db->bikes.empty()) {
            scene_.advance(dt);
            return open_ ? native_bike(app, dt) : native_list(app, dt);
        }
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

    void render(App& app, Ui& ui) override {
        if (NativePage::ready(app) && !db->bikes.empty()) return native_.render(app, ui);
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
