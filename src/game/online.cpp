// TT's side of the shared the GT4 engine lobby. The session, discovery,
// keyboards, grid, start/ready checks and code sharing belong to OnlineLobby.
#include "game/online_bikes.h"
#include "gt4r/app/presence.h"
#include "game/ride_controls.h"
#include "gt4r/app/course_picker.h"
#include "gt4r/net/course_package.h"
#include "gt4r/net/identity.h"
#include "app/online_lobby.h"
#include "tt/ride_options.h"
#include "tt/rider_edit.h"
#include "base/log.h"
#include <SDL3/SDL_clipboard.h>
#include <algorithm>
#include <charconv>
#include <cstdlib>

namespace tt::game {
namespace {
namespace wire = gt3r::net;
using gt3r::LobbyRow;
using gt3r::lobby_row_of;
using online::BikeChoice;
using tour::SheetControl;
using std::to_string;

constexpr const char* kOfferedServer = "gt3r.gameversions.com";
std::string default_relay() { return std::getenv("TTR_NET_LOOPBACK") ? "" : kOfferedServer; }

const char* on(bool value) { return value ? "On" : "Off"; }
const char* const kMode[] = {"Normal", "Semi-Pro", "Professional"};
const char* const kSteer[] = {"Standard", "Professional", "Simulation"};
const char* const kCategory[] = {"Any", "Street", "Racing"};
const char* const kTire[] = {"Street", "Performance", "Hard", "Medium", "Soft"};
const char* const kBoost[] = {"Off", "Weak", "Strong"};
const char* const kWear[] = {"Off", "Normal", "Fast"};
const char* const kSkill[] = {"Beginner", "Professional", "Extreme"};

int change(int v, int by, int count) {
    return (v + (by ? by : 1) % count + count) % count;
}

class OnlineScreen final : public Screen, private gt3r::OnlineLobby {
    enum Row { Opponents, Boost, Wear, Strict, Limits, BikeRow, Paint, Setup, Gear, ModeRow, Steering, Active };
    enum Page { Bikes = kFirstSidePage, Courses, Computers, Restrictions, Tires, Tune };
    App& app_;
    Library db_;
    std::shared_ptr<GameOptions> options_;
    wire::Session& net_ = wire::online();
    online::Lobby lobby_;
    OnlineBikes bikes_;
    CoursePicker courses_page_;
    BikeChoice mine_;
    online::Rules host_;
    int side_row_ = 0, top_ = 0, cpu_ = -1;
    bool loopback_ = std::getenv("TTR_NET_LOOPBACK") != nullptr;
    std::string race_error_;

public:
    explicit OnlineScreen(App& app)
        : app_(app), db_(library(app)), options_(pad_options(app)),
          lobby_(net_, *app.db(), *db_, app.disc()->info()), bikes_(app, *db_, lobby_), courses_page_(app) {
        wire::Session::set_advertise_lan(!loopback_);
        if (std::getenv("TTR_TRACE_ONLINE"))
            LOG_INFO("TT online disc=%s group=%s language=%s", app.disc()->info().key.c_str(),
                     lobby_.disc().id.c_str(), app.db()->language().c_str());
        read_courses();
        load_lobby_config(host_.course);
        read_config();
    }
    void read_courses() {
        std::vector<gt3r::LobbyCourse> tracks;
        for (auto i : db_->circuits) {
            const auto& t = db_->tracks[i];
            tracks.push_back({t.label, t.name, online::kRiders});
        }
        set_courses(std::move(tracks));
    }
    void update(App& app, double) override {
        try {
            lobby_update(app.menu());
        } catch (const std::exception& e) {
            LOG_WARN("TT online: %s", e.what());
            status(e.what(), true);
            if (page() >= kFirstSidePage) back_to_lobby();
        }
    }
    bool presence(App&, gt4r::net::PresenceText& t) override {
        t.details = "Online battle";
        t.state = !net_.joined() ? "Finding a lobby" : net_.is_host() ? "Hosting" : "Waiting for the race";
        if (net_.joined()) {
            t.party_size = int(net_.players().size());
            t.party_max = online::kRiders;
        }
        return true;
    }
    std::optional<std::string> take_discord_join() override { return discord_status().take_join(); }
    void render(App&, Ui& ui) override { lobby_render(ui); }
    void on_event(App& app, const SDL_Event& e) override { lobby_event(app.menu(), e); }
    bool landscape_ui() const override { return true; }

private:
    gt3r::IniDocument& config() override { return app_.config(); }
    void save_config() override { app_.save_config(); }
    SDL_Window* window() const override { return SDL_GetRenderWindow(app_.renderer()); }
    bool game_keyboard() const override { return app_.touch_ui(); }
    void leave_screen() override { app_.pop(); }
    std::string start_hint() const override { return "Internet & LAN  /  " + lobby_.disc().name; }
    u16 default_port() const override { return online::kPort; }
    std::string suggested_server() const override { return kOfferedServer; }
    std::string default_server() const override { return default_relay(); }
    bool can_invite() const override { return online::can_invite(net_); }
    bool copy_session_text(const std::string& text) override {
        if (!app_.scripted()) return SDL_SetClipboardText(text.c_str());
        // Automated lobbies have separate profiles but share the user's clipboard.
        if (std::getenv("TTR_TRACE_ONLINE")) LOG_INFO("TT lobby copy %s", text.c_str());
        return true;
    }
    std::string default_name() const override { return "Rider"; }
    void clean_name(std::string& name) const override { name = gt4r::net::online_name(name); }
    std::string join_address(const std::string& address) const override {
        return address.find(':') == std::string::npos ? address + ":" + to_string(port_) : address;
    }
    std::optional<Lan> lan() const override {
        return Lan{{{'T','T','R','L'}, 47648}, lobby_.disc().id, online::kRiders, loopback_};
    }
    bool open_host(u16 port, std::string* error) override {
        for (int i = 0; i < 4 && port + i <= 65535; ++i)
            if (OnlineLobby::open_host(u16(port + i), error)) return true;
        return false;
    }
    std::string roster_label() const override { return mine_.model; }
    u8 roster_paint() const override { return u8(mine_.paint); }

    void read_config() {
        auto number = [&](const std::string& key, int fallback, int max) {
            const auto s = config().get("online", key);
            if (!s) return fallback;
            int n = 0;
            const auto end = s->data() + s->size();
            auto [p, err] = std::from_chars(s->data(), end, n);
            return err == std::errc{} && p == end && n >= 0 && n <= max ? n : fallback;
        };
        Ride prefs;
        restore_selection(app_, *db_, prefs);
        race_options(prefs, *options_->state());
        mine_.model = config().get("online", "bike").value_or(prefs.model);
        mine_.paint = number("paint", mine_.model == prefs.model ? prefs.paint : 0, 255);
        mine_.manual = number("manual", !prefs.settings->automatic, 1);
        mine_.active = number("active_steering", prefs.active_steering & 1, 1);
        mine_.control = number("controls", prefs.separate ? 2 : prefs.auto_tuck ? 0 : 1, 2);
        mine_.steering = number("steering", prefs.steering_type[0], 2);
        mine_.garage = number("garage_bike", 0, 1);
        try {
            mine_ = bikes_.restore(mine_);
        } catch (const std::exception&) {
            mine_ = {};
        }
        host_.category = number("category", 0, 2);
        host_.power = number("power_ps", 0, 500);
        host_.boost = number("boost", 0, 2);
        host_.wear = number("wear", 0, 2);
        host_.garage = number("allow_garage", 1, 1);
        host_.tuning = number("tuning", 1, 1);
        host_.strict = number("strict", 0, 1);
        host_.tires = u16(number("tires", 31, 31));
        if (!host_.tires) host_.tires = 31;
        const int count = number("opponents", 0, online::kRiders - 2);
        for (int i = 0; i < count; ++i) {
            const auto key = "cpu" + to_string(i + 1);
            BikeChoice b;
            b.model = config().get("online", key).value_or("");
            b.paint = number(key + "_paint", 0, 255);
            try { host_.cpu.push_back({bikes_.restore(b, true), number(key + "_skill", 1, 2)}); }
            catch (const std::exception&) { break; }
        }
        host_.before = number("cpu_ahead", 0, int(host_.cpu.size()));
    }
    void remember_side(gt3r::IniDocument& cfg) override {
        auto put = [&](const std::string& key, int n) { cfg.set("online", key, to_string(n)); };
        cfg.set("online", "bike", mine_.model);
        bikes_.remember(cfg, mine_);
        put("paint", mine_.paint);
        put("manual", mine_.manual);
        put("active_steering", mine_.active);
        put("controls", mine_.control);
        put("steering", mine_.steering);
        put("garage_bike", mine_.garage);
        put("category", host_.category);
        put("power_ps", host_.power);
        put("boost", host_.boost);
        put("wear", host_.wear);
        put("allow_garage", host_.garage);
        put("tuning", host_.tuning);
        put("strict", host_.strict);
        put("tires", host_.tires);
        put("opponents", int(host_.cpu.size()));
        put("cpu_ahead", host_.before);
        for (size_t i = 0; i < host_.cpu.size(); ++i) {
            const auto key = "cpu" + to_string(i + 1);
            cfg.set("online", key, host_.cpu[i].bike.model);
            put(key + "_paint", host_.cpu[i].bike.paint);
            put(key + "_skill", host_.cpu[i].skill);
        }
    }

    int capacity() const { return std::max(0, online::kRiders - std::max(2, int(net_.players().size()))); }
    void session_opened(bool host) override {
        lobby_.select(mine_);
        if (host) publish_rules(true);
    }
    void side_frame() override {
        if (!net_.joined()) return;
        if (net_.is_host()) {
            if (net_.in_lobby() && int(host_.cpu.size()) > capacity()) {
                host_.cpu.resize(capacity());
                host_.before = std::min(host_.before, capacity());
                settings_changed();
                status("A rider joined and replaced a CPU bike", false);
            }
            if (page() == Bikes && cpu_ >= int(host_.cpu.size())) back_to_lobby(Opponents);
        } else lobby_.refresh();
    }
    void on_session_event(const wire::Event& event) override {
        using K = wire::Event::Kind;
        if (event.kind == K::Rejected && !net_.update_required()) status(lobby_.refusal_text(event.text), true);
        if (event.kind == K::Settings || event.kind == K::CarInfo) {
            lobby_.refresh();
            if (page() == Bikes) bikes_.refresh();
        }
        if (event.kind == K::Lobby) status("Back in the lobby", false);
    }
    std::optional<gt3r::game::CourseLibrary> course_library() override {
        using Library = gt3r::game::CourseLibrary;
        return Library{*app_.vfs(), gt4r::net::gt4_course_format(), app_.mods_dir(),
                       [this](const std::string& label) {
                           const auto kind = gt4r::net::course_kind(*app_.db(), *app_.vfs(), label);
                           if (kind == Library::Kind::Mod) {
                               // TT opens the rider lines even in a race without CPU bikes.
                               auto lines = app_.vfs()->read("crs/" + label + ".ad");
                               if (!lines || lines->empty()) throw FormatError("missing rider lines for " + label);
                           }
                           return kind;
                       },
                       [this] {
                           courses_page_.reset_pictures();
                           rescan_courses(app_);
                           read_courses();
                       }};
    }
    void settings_changed() override { publish_rules(false); }
    void publish_rules(bool new_round) {
        wire::Settings settings;
        prepare_course(settings);
        if (settings.course.empty()) {
            net_.cancel_start();
            return;
        }
        host_.course = settings.course;
        host_.laps = laps_;
        host_.ghost_ms = ghost_ms_;
        lobby_.publish(host_, new_round, std::move(settings.course_mod));
    }
    u16 shown_ghost_ms() const override { return net_.is_host() ? ghost_ms_ : net_.settings().ghost_ping_ms; }
    std::string start_problem() override { return lobby_.grid_problem(); }
    std::string ready_problem() const override {
        if (!net_.in_lobby()) return "Waiting for the host to return to the lobby";
        return net_.joined() ? lobby_.problem(u8(net_.my_id())) : "Connecting...";
    }
    std::string remote_problem() const override { return lobby_.grid_problem(false); }
    bool my_ready() const override {
        const auto* p = net_.joined() ? net_.player(u8(net_.my_id())) : nullptr;
        return p && !net_.is_host() && lobby_.ready(*p);
    }
    void set_my_ready(bool ready) override { lobby_.ready(ready); }
    bool player_ready(const wire::Player& p) const override { return lobby_.ready(p); }
    bool everyone_ready() const override { return lobby_.all_ready(); }
    std::string car_warning() override { return net_.joined() ? ready_problem() : ""; }

    bool start_race(const wire::Event& event) override {
        try {
            const auto round = std::make_shared<online::Round>(lobby_.load(event));
            Ride run;
            race_options(run, *options_->state());
            run.online = round;
            run.online_exit = [this](std::string message) { race_error_ = std::move(message); };
            run.track = round->rules.course;
            run.standing = true;
            run.event_rules = false;
            run.arcade_penalty = 0;
            run.laps = round->rules.laps;
            run.opponents = int(round->seats.size()) - 1;
            run.model = round->seats.front().bike.choice.model;
            run.paint = round->seats.front().bike.choice.paint;
            run.manual = mine_.manual;
            run.separate = mine_.control == 2;
            run.auto_tuck = mine_.control == 0;
            race_error_.clear();
            app_.push(ride(app_, std::move(run)));
            return true;
        } catch (const std::exception& e) {
            if (net_.is_host()) net_.lobby();
            else net_.retire();
            status(e.what(), true);
            return false;
        }
    }
    void back_from_race() override {
        OnlineLobby::back_from_race();
        if (net_.is_host() && net_.joined()) publish_rules(true);
        if (!race_error_.empty()) status(std::exchange(race_error_, {}), true);
        else if (net_.in_lobby()) status("Back in the lobby", false);
        if (std::getenv("TTR_TRACE_ONLINE")) LOG_INFO("TT online returned to lobby");
    }

    gt3r::RosterCar roster_car(const wire::Player& p) override {
        const auto* b = lobby_.bike(p.id);
        if (!b) return {"Choosing a bike", {}, true};
        return {bikes_.info(b->choice).short_name, bikes_.color(b->choice), !lobby_.problem(p.id).empty()};
    }
    int roster_extra_count() const override { return int(lobby_.rules().cpu.size()); }
    std::string roster_extra_title() const override {
        const auto cpu = roster_extra_count() ? "   +   " + to_string(roster_extra_count()) + " CPU" : "";
        return cpu + "   /   " + lobby_.disc().name;
    }
    std::vector<gt3r::RosterExtra> roster_extras(int first, int end) override {
        std::vector<gt3r::RosterExtra> rows;
        for (int i = first; i < std::min(end, roster_extra_count()); ++i) {
            const auto& rider = lobby_.rules().cpu.at(i);
            const bool blocked = !lobby_.problem(u8(wire::kCpuId + i)).empty();
            rows.push_back({"CPU " + to_string(i + 1), bikes_.info(rider.bike).short_name,
                            blocked ? "Blocked" : kSkill[rider.skill], bikes_.color(rider.bike), blocked});
        }
        return rows;
    }

    Layout lobby_layout() const override {
        return {{Opponents}, {Boost, Wear, Strict, Limits}, {BikeRow, Paint, Setup, Gear, ModeRow, Steering, Active}};
    }
    LobbyRow lobby_row(int id) override {
        const auto& rules = lobby_.rules();
        const bool host = net_.is_host() && net_.in_lobby();
        const bool edit = net_.in_lobby() && !my_ready();
        auto link = [&](std::string title, std::string value, bool enabled, std::string hint = {}) {
            auto row = lobby_row_of(id, std::move(title), std::move(value), enabled, false, std::move(hint));
            row.opens = true;
            return row;
        };
        switch (id) {
        case Opponents:
            return link("Opponents", to_string(rules.cpu.size()) + " CPU", capacity() > 0,
                        "Set the CPU bikes and the players' starting position.");
        case Boost: return lobby_row_of(id, "Boost", kBoost[rules.boost], host, host, "Help trailing riders catch up.");
        case Wear: return lobby_row_of(id, "Tire wear", kWear[rules.wear], host, host);
        case Strict: return lobby_row_of(id, "Strict judgment", on(rules.strict), host, host);
        case Limits: {
            std::string summary = kCategory[rules.category];
            if (rules.power) summary += " / " + to_string(rules.power) + " PS";
            if (!rules.tuning) summary += " / Stock";
            return link("Bike rules", summary, true, "Category, power limit, garage bikes, tuning and tires.");
        }
        case BikeRow: return link("Change bike", bikes_.info(mine_).short_name, edit, mine_.garage ? "From your garage" : "");
        case Paint: return gt3r::lobby_paint_row(id, bikes_.colors(mine_), mine_.paint, mine_.garage, !edit);
        case Setup: {
            const auto* bike = net_.joined() ? lobby_.bike(u8(net_.my_id())) : nullptr;
            const auto text = bike ? std::string(kTire[bike->front]) + " / " + kTire[bike->rear] : "";
            return link("Bike setup", text, edit, "Front and rear tires, parts and adjustments for this bike.");
        }
        case Gear: return lobby_row_of(id, "Transmission", mine_.manual ? "Manual" : "Automatic", edit, edit);
        case ModeRow: return lobby_row_of(id, "Riding mode", kMode[mine_.control], edit, edit);
        case Steering: return lobby_row_of(id, "Steering assist", kSteer[mine_.steering], edit, edit);
        default: return lobby_row_of(id, "Active steering", on(mine_.active), edit, edit);
        }
    }
    void draw_row_extra(Ui& ui, int id, float y, float x, bool arrows) override {
        if (id == Paint) gt3r::draw_paint_chip(ui, x + (arrows ? 12 : 0), y - 1, 18, 9, bikes_.color(mine_), false);
    }
    void pick(int cpu) {
        cpu_ = cpu;
        bikes_.open(cpu < 0 ? mine_ : host_.cpu.at(cpu).bike, cpu >= 0);
        open_page(Bikes);
    }
    void form(Page page, int row = 0) {
        side_row_ = row;
        top_ = 0;
        open_page(page);
    }
    void row_action(int id, int h, bool cross) override {
        if (!lobby_row(id).enabled || (!h && !cross)) return;
        switch (id) {
        case Opponents: if (cross) form(Computers); return;
        case Limits: if (cross) form(Restrictions); return;
        case Boost: host_.boost = change(host_.boost, h, 3); return settings_changed();
        case Wear: host_.wear = change(host_.wear, h, 3); return settings_changed();
        case Strict: host_.strict = !host_.strict; return settings_changed();
        case BikeRow: if (cross) pick(-1); return;
        case Paint: mine_.paint = change(mine_.paint, h, int(bikes_.info(mine_).paints)); break;
        case Setup: if (cross) form(Tune); return;
        case Gear: mine_.manual = !mine_.manual; break;
        case ModeRow: mine_.control = change(mine_.control, h, 3); break;
        case Steering: mine_.steering = change(mine_.steering, h, 3); break;
        case Active: mine_.active = !mine_.active; break;
        }
        lobby_.select(mine_);
    }
    void draw_course_preview(const std::string& course, const SDL_FRect& area) override {
        courses_page_.draw_preview(course, area);
    }
    void draw_vehicle_preview(Ui& ui, const SDL_FRect& area) override { bikes_.draw_preview(ui, area, mine_); }
    void open_course_page() override {
        courses_page_.open(courses_, course_sel_);
        open_page(Courses);
    }
    void close_side_page() override {
        bikes_.close();
        courses_page_.close();
        cpu_ = -1;
    }
    bool side_page_event(const SDL_Event& e) override {
        if (page() == Bikes) bikes_.event(e);
        else if (page() == Courses) courses_page_.event(e);
        else return false;
        return true;
    }
    std::optional<bool> side_page_clickable(float x, float y) const override {
        if (page() == Bikes) return bikes_.clickable(x, y);
        if (page() == Courses) return courses_page_.clickable(x, y);
        return std::nullopt;
    }

    // All secondary screens use the same scrollable two-pane table as
    // GT4. Back is the last controller row and the persistent header button.
    using Action = std::function<void(int)>;
    struct Form {
        ListPage list;
        std::vector<Action> actions;
        void add(std::string name, std::string value, std::string help, Action act = {}, bool arrows = true) {
            list.rows.push_back({std::move(name), std::move(value), std::move(help), {}, bool(act), bool(act) && arrows});
            actions.push_back(std::move(act));
        }
    };
    Form fields() {
        const auto& rules = lobby_.rules();
        Form f;
        auto& list = f.list;
        const bool host = net_.is_host() && net_.in_lobby();
        list.hint = host ? "Online battle" : "Set by host";
        auto rule = [&](std::string title, std::string value, std::string text, Action action) {
            f.add(std::move(title), std::move(value), std::move(text), host ? std::move(action) : Action{});
        };
        if (page() == Computers) {
            list.title = "Opponents";
            list.hint = host ? to_string(rules.cpu.size()) + " of " + to_string(capacity()) + " places" : list.hint;
            rule("CPU bikes", to_string(rules.cpu.size()), "A new player takes a CPU spot when the grid is full.", [this](int h) {
                const int n = std::clamp(int(host_.cpu.size()) + h, 0, capacity());
                const auto fill = db_->opponents(db_->bike(mine_.model), n);
                while (int(host_.cpu.size()) < n) {
                    BikeChoice b;
                    b.model = db_->bikes.at(fill.at(host_.cpu.size())).model;
                    host_.cpu.push_back({b});
                }
                host_.cpu.resize(n);
                host_.before = std::min(host_.before, n);
            });
            if (!rules.cpu.empty()) {
                rule("Players start", std::array{"1st","2nd","3rd","4th","5th"}.at(rules.before),
                    "The players start together in join order.", [this](int h) {
                        host_.before = change(host_.before, h, int(host_.cpu.size()) + 1);
                    });
                for (int i = 0; i < int(rules.cpu.size()); ++i) {
                    const auto& cpu = rules.cpu[i];
                    f.add("CPU " + to_string(i + 1), bikes_.info(cpu.bike).short_name,
                          lobby_.problem(u8(wire::kCpuId + i)), host ? Action([this,i](int) { pick(i); }) : Action{}, false);
                    rule("Rider " + to_string(i + 1) + " skill", kSkill[cpu.skill],
                         "Changes this computer rider's cornering grip.", [this,i](int h) {
                             auto& skill = host_.cpu.at(i).skill;
                             skill = change(skill, h, 3);
                         });
                }
            }
        } else if (page() == Restrictions) {
            list.title = "Bike rules";
            rule("Category", kCategory[rules.category], "Limit the field to street or racing bikes.",
                 [this](int h) { host_.category = change(host_.category, h, 3); });
            rule("Power limit", rules.power ? to_string(rules.power) + " PS" : "None", "Maximum fitted engine power in PS. Zero removes the limit.",
                 [this](int h) { host_.power = std::clamp(host_.power + h, 0, 500); });
            rule("Garage bikes", on(rules.garage), "Allow bikes from the active TT Mode garage.",
                 [this](int) { host_.garage = !host_.garage; });
            rule("Tuning", on(rules.tuning), "When off, only tire compounds may differ from stock.",
                 [this](int) { host_.tuning = !host_.tuning; });
            f.add("Allowed tires", rules.tires == 31 ? "All" : "Custom", "Set the compounds allowed on both wheels.",
                  [this](int) { form(Tires); }, false);
        } else if (page() == Tires) {
            list.title = "Allowed tires";
            for (int i = 0; i < 5; ++i)
                rule(kTire[i], on(rules.tires & (1 << i)), "At least one compound must be allowed.", [this,i](int) {
                    if (host_.tires != (1 << i)) host_.tires ^= u16(1 << i);
                });
        } else {
            setup_fields(f);
        }
        f.add("Back", "", "", [this](int) {
            if (page() == Tires) form(Restrictions, 4);
            else back_to_lobby();
        }, false);
        return f;
    }

    void setup_fields(Form& f) {
        const auto& b = bikes_.info(mine_);
        auto& list = f.list;
        list.title = "Bike setup";
        list.hint = b.short_name;
        list.warning = ready_problem();
        const auto fitted = lobby_.build(mine_);
        list.text = options::power(fitted.ps, options_->state()->power_unit(), " ") + "   /   " + to_string(b.weight) + " kg";
        const auto controls = tour::sheet_controls(*app_.db(), b.label, mine_.tune);
        // Put the two tire choices first, even in a stock-only room.
        for (bool wheels : {true, false}) for (const auto& item : controls) {
            using Unit = SheetControl::Unit;
            if ((item.unit == Unit::Part && item.name != "Exhaust") != wheels) continue;
            std::string value, help;
            switch (item.unit) {
            case Unit::Part: value = item.labels.at(item.value); break;
            case Unit::Speed: value = to_string(item.value * 10) + " km/h"; break;
            case Unit::Ratio: {
                char text[24];
                std::snprintf(text, sizeof(text), "%d.%03d", item.value / 1000, item.value % 1000);
                value = text;
                break;
            }
            case Unit::Level: value = to_string(item.value); break;
            }
            Action edit;
            if (item.low != item.high && (wheels || lobby_.rules().tuning)) {
                edit = [this,item](int h) {
                    auto next = mine_;
                    next.tune = item.change(std::clamp(item.value + h, item.low, item.high));
                    lobby_.select(next);
                    mine_ = next;
                };
            } else help = (item.low == item.high) ? "Fixed on this bike." : "The host allows stock settings only.";
            f.add(item.name, value, help, std::move(edit));
        }
        f.add("Restore stock", "", "Return all settings and tire compounds to factory defaults.", [this](int) {
            mine_.tune = {};
            lobby_.select(mine_);
        }, false);
    }
    void side_page_update(gt3r::MenuInput& m) override {
        if (page() == Bikes) {
            BikeChoice selected;
            const auto result = bikes_.update(selected);
            if (result == gt3r::CarPages::Result::None) return;
            if (result == gt3r::CarPages::Result::Chosen) {
                if (cpu_ >= 0) {
                    host_.cpu.at(cpu_).bike = selected;
                    settings_changed();
                } else {
                    mine_ = selected;
                    lobby_.select(mine_);
                }
            }
            remember();
            if (cpu_ >= 0) form(Computers, 2 + 2 * cpu_);
            else back_to_lobby(BikeRow);
            return;
        }
        if (page() == Courses) {
            const auto result = courses_page_.update();
            if (result == CoursePicker::Result::None) return;
            if (result == CoursePicker::Result::Chosen) {
                course_sel_ = courses_page_.course();
                settings_changed();
                remember();
            }
            return back_to_lobby();
        }
        auto f = fields();
        update_list_page(m, side_row_, top_, int(f.actions.size()), [&](int row, int h, bool cross) {
            if (!f.actions[row] || (!cross && !f.list.rows[row].arrows)) return;
            const int previous = page();
            f.actions[row](h ? h : 1);
            if (page() != previous) return;
            if (page() != Tune) settings_changed();
            remember();
        });
    }
    void side_page_render(Ui& ui) override {
        if (page() == Bikes) return bikes_.render(ui);
        if (page() == Courses) return courses_page_.render(ui);
        auto f = fields();
        render_list_page(ui, f.list, side_row_, top_);
    }
};
} // namespace

void online_settings(App& app, PageRows& rows) {
    const auto current = app.config().get("online", "server").value_or(default_relay());
    std::vector<std::pair<std::string, std::string>> servers{{"", "None"}, {kOfferedServer, kOfferedServer}};
    if (!current.empty() && current != kOfferedServer) servers.emplace_back(current, current);
    rows.heading("Online battle");
    rows.pick("Relay server", servers, current, [&app](const std::string& value) {
        app.config().set("online", "server", value);
        app.save_config();
    });
}
} // namespace tt::game

namespace gt4r {
std::unique_ptr<Screen> make_online_game_screen(App& app) { return std::make_unique<tt::game::OnlineScreen>(app); }
} // namespace gt4r
