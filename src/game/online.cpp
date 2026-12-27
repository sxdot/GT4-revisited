// TT's side of the shared the GT4 engine lobby. The session, discovery,
// keyboards, grid, start/ready checks and code sharing belong to OnlineLobby.
#include "game/online_bikes.h"
#include "gt4r/app/presence.h"
#include "game/ride_controls.h"
#include "gt4r/app/course_picker.h"
#include "gt4r/net/course_package.h"
#include "gt4r/net/identity.h"
#include "app/online_lobby.h"
#include "rspec/rspec_face.h"
#include "rspec/rspec_page.h"
#include "tt/ride_options.h"
#include "tt/rider_edit.h"
#include "base/log.h"
#include <SDL3/SDL_clipboard.h>
#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <map>
#include <optional>

namespace tt::game {
namespace {
namespace wire = gt3r::net;
using gt3r::LobbyRow;
using gt3r::lobby_row_of;
using online::BikeChoice;
using tour::SheetControl;
using std::to_string;
using LobbyLine = gt4r::menu::LobbyRow; // a row of the game's menus (rspec/lobby_page.h)
using Lines = gt4r::menu::LobbyRows;
using View = gt4r::menu::LobbyView;

constexpr const char* kOfferedServer = "gt3r.gameversions.com";
std::string default_relay() { return std::getenv("TTR_NET_LOOPBACK") ? "" : kOfferedServer; }

const char* on(bool value) { return value ? "On" : "Off"; }
const char* const kMode[] = {"Normal", "Semi-Pro", "Professional"};
const char* const kSteer[] = {"Standard", "Professional", "Simulation"};
const char* const kCategory[] = {"Any", "Street", "Racing"};
const char* const kTire[] = {"Street", "Performance", "Hard", "Medium", "Soft"};
const char* const kBoost[] = {"Off", "Weak", "Strong"};
const char* const kWear[] = {"Off", "Normal", "Fast"};
const char* const kOffOn[] = {"Off", "On"};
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
    void update(App& app, double dt) override {
        try {
            if (face(app)) face_update(app, dt);
            else lobby_update(app.menu());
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
    void render(App& app, Ui& ui) override {
        if (face_) face_render(app, ui);
        else lobby_render(ui);
    }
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
            if (page() == Bikes && !face_) bikes_.refresh();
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
        const auto& current = cpu < 0 ? mine_ : host_.cpu.at(cpu).bike;
        if (face_) bikes_.begin(current, cpu >= 0), refused_by_.reset(), maker_.clear();
        else bikes_.open(current, cpu >= 0);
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
        if (face_) return false;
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
        // What a row's value can be: each one's name, and what its action takes to get there (0: the value now).
        using Offer = std::vector<std::pair<std::string, int>>;
        std::vector<Offer> offers;
        void offer(Offer values) { offers.back() = std::move(values); }
        template <class Names> void offer(const Names& names, int now, int count) {
            for (int i = 0; i < count; ++i) offers.back().emplace_back(names[i], i - now);
        }
        void add(std::string name, std::string value, std::string help, Action act = {}, bool arrows = true) {
            list.rows.push_back({std::move(name), std::move(value), std::move(help), {}, bool(act), bool(act) && arrows});
            actions.push_back(std::move(act));
            offers.emplace_back();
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
            for (int i = 0; i <= capacity(); ++i) f.offers.back().emplace_back(i ? to_string(i) : "None", i - int(rules.cpu.size()));
            static const char* const places[] = {"1st", "2nd", "3rd", "4th", "5th"};
            if (!rules.cpu.empty()) {
                rule("Players start", places[rules.before],
                    "The players start together in join order.", [this](int h) {
                        host_.before = change(host_.before, h, int(host_.cpu.size()) + 1);
                    });
                f.offer(places, rules.before, int(rules.cpu.size()) + 1);
                for (int i = 0; i < int(rules.cpu.size()); ++i) {
                    const auto& cpu = rules.cpu[i];
                    f.add("CPU " + to_string(i + 1), bikes_.info(cpu.bike).short_name,
                          lobby_.problem(u8(wire::kCpuId + i)), host ? Action([this,i](int) { pick(i); }) : Action{}, false);
                    rule("Rider " + to_string(i + 1) + " skill", kSkill[cpu.skill],
                         "Changes this computer rider's cornering grip.", [this,i](int h) {
                             auto& skill = host_.cpu.at(i).skill;
                             skill = change(skill, h, 3);
                         });
                    f.offer(kSkill, cpu.skill, 3);
                }
            }
        } else if (page() == Restrictions) {
            list.title = "Bike rules";
            rule("Category", kCategory[rules.category], "Limit the field to street or racing bikes.",
                 [this](int h) { host_.category = change(host_.category, h, 3); });
            f.offer(kCategory, rules.category, 3);
            rule("Power limit", rules.power ? to_string(rules.power) + " PS" : "None", "Maximum fitted engine power in PS. Zero removes the limit.",
                 [this](int h) { host_.power = std::clamp(host_.power + h, 0, 500); });
            for (int ps = 0; ps <= 500; ps += 10) {
                if (rules.power > ps - 10 && rules.power < ps) f.offers.back().emplace_back(to_string(rules.power) + " PS", 0);
                f.offers.back().emplace_back(ps ? to_string(ps) + " PS" : "None", ps - rules.power);
            }
            rule("Garage bikes", on(rules.garage), "Allow bikes from the active TT Mode garage.",
                 [this](int) { host_.garage = !host_.garage; });
            f.offer(kOffOn, rules.garage, 2);
            rule("Tuning", on(rules.tuning), "When off, only tire compounds may differ from stock.",
                 [this](int) { host_.tuning = !host_.tuning; });
            f.offer(kOffOn, rules.tuning, 2);
            f.add("Allowed tires", rules.tires == 31 ? "All" : "Custom", "Set the compounds allowed on both wheels.",
                  [this](int) { form(Tires); }, false);
        } else if (page() == Tires) {
            list.title = "Allowed tires";
            for (int i = 0; i < 5; ++i) {
                rule(kTire[i], on(rules.tires & (1 << i)), "At least one compound must be allowed.", [this,i](int) {
                    if (host_.tires != (1 << i)) host_.tires ^= u16(1 << i);
                });
                f.offer(kOffOn, (rules.tires >> i) & 1, 2);
            }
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
            const auto shown = [&item](int v) -> std::string {
                switch (item.unit) {
                case Unit::Part: return item.labels.at(size_t(v));
                case Unit::Speed: return to_string(v * 10) + " km/h";
                case Unit::Ratio: {
                    char text[24];
                    std::snprintf(text, sizeof(text), "%d.%03d", v / 1000, v % 1000);
                    return text;
                }
                default: return to_string(v);
                }
            };
            std::string help;
            Action edit;
            if (item.low != item.high && (wheels || lobby_.rules().tuning)) {
                edit = [this,item](int h) {
                    auto next = mine_;
                    next.tune = item.change(std::clamp(item.value + h, item.low, item.high));
                    lobby_.select(next);
                    mine_ = next;
                };
            } else help = (item.low == item.high) ? "Fixed on this bike." : "The host allows stock settings only.";
            const bool open = bool(edit);
            f.add(item.name, shown(item.value), help, std::move(edit));
            if (!open) continue;
            // (a gear ratio has thousands of values: about a hundred of them, and the one it has)
            const int step = std::max(1, (item.high - item.low + 99) / 100);
            for (int v = item.low; v <= item.high; v += step) {
                if (item.value > v - step && item.value < v) f.offers.back().emplace_back(shown(item.value), 0);
                f.offers.back().emplace_back(shown(v), v - item.value);
            }
        }
        f.add("Restore stock", "", "Return all settings and tire compounds to factory defaults.", [this](int) {
            mine_.tune = {};
            lobby_.select(mine_);
        }, false);
    }
    void side_page_update(gt3r::MenuInput& m) override {
        if (face_) return; // (its pages have the pad)
        if (page() == Bikes) {
            BikeChoice selected;
            const auto result = bikes_.update(selected);
            if (result == gt3r::CarPages::Result::None) return;
            return chosen(result == gt3r::CarPages::Result::Chosen ? std::optional(selected) : std::nullopt);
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
            run_field(f, row, h ? h : 1);
        });
    }
    void run_field(const Form& f, int row, int by) {
        const int previous = page();
        f.actions[size_t(row)](by);
        if (page() != previous) return;
        if (page() != Tune) settings_changed();
        remember();
    }
    // The bike page is done, with a bike or without.
    void chosen(const std::optional<BikeChoice>& bike) {
        if (bike && cpu_ >= 0) {
            host_.cpu.at(cpu_).bike = *bike;
            settings_changed();
        } else if (bike) {
            mine_ = *bike;
            lobby_.select(mine_);
        }
        remember();
        if (cpu_ >= 0) form(Computers, 2 + 2 * cpu_);
        else back_to_lobby(BikeRow);
    }
    void side_page_render(Ui& ui) override {
        if (page() == Bikes) return bikes_.render(ui);
        if (page() == Courses) return courses_page_.render(ui);
        auto f = fields();
        render_list_page(ui, f.list, side_row_, top_);
    }

    // ---- On the game's own menus (src/rspec, docs/RSPEC_MENU.md): what each page shows, and what the player did there.
    // The lobby, its rules and its pages stay the ones above; these only show them and call them.

    enum class List { None, Local, Rules, BikeSettings, Riders, Terms };
    enum Home { HCreate, HHost, HCode, HLocal, HAddress, HName, HServer, HLeave };
    enum Command { CCourse, CLaps, CRules, CBike, CColor, CSettings };
    enum RuleRow { RGhost, RBoost, RWear, RStrict, ROpponents, RLimits, RTires };
    enum SettingRow { SGear, SMode, SSteering, SActive, SSetup };
    static constexpr int kGhosts[] = {0, 80, 100, 150, 200, 300}; // (the shared lobby's steps)
    struct Question {
        std::string title, text, line1, line2, yes, no;
        std::function<void()> act;
    };
    struct Did {
        std::string list;
        int index = 0;
        std::string verb;
        int arg = 0;
    };
    std::unique_ptr<gt4r::PageHost> face_;
    bool face_tried_ = false, leaving_ = false, typed_ = false;
    std::vector<Did> did_;
    Ui* ui_ = nullptr; // while drawn
    List list_ = List::None;
    std::optional<Question> ask_;
    std::string list_key_;               // the list shown
    std::map<std::string, int> left_at_; // the row each was left on
    int list_serial_ = 0, list_focus_ = 0, list_row_ = 0;
    std::vector<int> riders_;            // the riders' rows: their ids, a CPU bike's wire::kCpuId + its number
    std::map<int, std::string> here_;    // who was here, for the log
    std::string course_was_;
    std::vector<std::pair<std::string, std::string>> log_;
    // The bike pages: a maker's ("": the makers), its rows' bikes, and why each bike of the disc may not race.
    std::string maker_;
    std::vector<std::string> makers_;
    std::vector<int> choices_of_bikes_;
    std::vector<std::string> refused_;
    std::optional<online::Rules> refused_by_;
    static constexpr const char* kGarage = "\n"; // the garage's place among the makers

    bool face(App& app) {
        if (face_ || face_tried_) return face_ != nullptr;
        face_tried_ = true;
        if (!gt4r::RspecFace::wanted(app)) return false;
        face_ = std::make_unique<gt4r::PageHost>(
            app, gt4r::menu::rspec::kLobbyProject, face_view(),
            [this](const std::string& list, int index, const std::string& verb, int arg) { did_.push_back({list, index, verb, arg}); },
            [this](const gt4r::menu::LiveWidget& widget, const SDL_FRect& at) { face_picture(widget.name, at); });
        face_check();
        return face_ != nullptr;
    }
    // Pages that cannot go on: the lobby's own drawing takes over.
    void face_check() {
        if (!face_ || face_->error().empty()) return;
        LOG_WARN("R-Spec pages: the lobby cannot be shown: %s", face_->error().c_str());
        face_.reset();
        did_.clear();
        ask_.reset(), list_ = List::None;
        if (page() >= kFirstSidePage) back_to_lobby();
    }
    void face_update(App& app, double dt) {
        if (leaving_) {
            face_->update(app, dt, face_view(), false);
            if (face_->finished() || !face_->error().empty()) app.pop();
            return;
        }
        // (a text being typed has the pad and the keys; else the pages have them, and the lobby only goes on)
        gt3r::MenuInput none;
        if (!editing_) pointer_.clear();
        lobby_update(editing_ ? app.menu() : none);
        if (in_race_) return;
        if (!editing_) pointer_.clear();
        if (!status_.empty()) {
            notice_seconds_ -= dt;
            if (notice_seconds_ <= 0) status_.clear();
        }
        if (page() == kPageStart ? list_ != List::Local : list_ == List::Local) list_ = List::None;
        if (page() == kPageStart) ask_.reset();
        keep_log();

        const bool typed = std::exchange(typed_, editing_);
        if (typed && !editing_) app.menu().suppress(); // (the press that ended it is no menu input)
        face_->update(app, dt, face_view(), !editing_ && !typed);
        for (const Did& d : std::exchange(did_, {}))
            if (!leaving_) face_act(d.list, d.index, d.verb, d.arg);
        face_check();
    }
    void face_render(App& app, Ui& ui) {
        if (editing_ && !keyboard_.is_open() && (game_keyboard() || ui.touch() || ui.menu_device() == gt3r::MenuDevice::Controller)) {
            static const char* const titles[] = {"Address", "Name", "Session code", "Relay server"};
            keyboard_.open(titles[int(edit_)], after_edit_ == After::Nothing ? "OK" : "Join", edit_ == Edit::Code);
        }
        ui_ = &ui;
        face_->render(app, ui);
        ui_ = nullptr;
        if (keyboard_.is_open()) keyboard_.draw(ui, edit_target());
    }

    // What happened in the lobby, in the room's window.
    void keep_log() {
        if (!net_.joined()) {
            here_.clear(), log_.clear(), course_was_.clear();
            return;
        }
        const bool first = here_.empty();
        std::map<int, std::string> now;
        for (const auto& p : net_.players()) now[p.id] = p.name;
        if (first) log_.emplace_back("", net_.is_host() ? "You opened the lobby" : "You joined the lobby");
        else {
            for (const auto& [id, name] : now) if (!here_.contains(id)) log_.emplace_back(name, "joined");
            for (const auto& [id, name] : here_) if (!now.contains(id)) log_.emplace_back(name, "left");
        }
        here_ = std::move(now);
        const auto course = course_text(room_course()) + ",  " + laps_text(net_.is_host() ? laps_ : shown_laps());
        if (course != course_was_) log_.emplace_back("Race", course), course_was_ = course;
        if (log_.size() > 60) log_.erase(log_.begin(), log_.end() - 60);
    }
    static std::string laps_text(int n) { return to_string(n) + (n == 1 ? " lap" : " laps"); }
    std::string room_course() const { return net_.is_host() ? course_label() : shown_course(); }
    std::string course_text(const std::string& label) const {
        const int i = find_course(label, -1);
        return i < 0 ? label : courses_[size_t(i)].name;
    }

    // ---- Rows

    static LobbyLine line(std::string label, std::string value = {}, std::string note = {}) {
        LobbyLine r;
        r.label = std::move(label), r.value = std::move(value), r.note = std::move(note);
        return r;
    }
    static LobbyLine opens(std::string label, std::string value, std::string note) {
        LobbyLine r = line(std::move(label), std::move(value), std::move(note));
        r.opens = true;
        return r;
    }
    // A value among `names`: Left / Right step it, Cross offers them.
    static LobbyLine pick_line(std::string label, std::vector<std::string> names, int now, std::string note, bool enabled) {
        LobbyLine r = line(std::move(label), now >= 0 && size_t(now) < names.size() ? names[size_t(now)] : "", std::move(note));
        r.enabled = r.arrows = enabled, r.choice = now;
        if (enabled) r.choices = std::move(names);
        return r;
    }
    template <size_t N> static std::vector<std::string> all(const char* const (&names)[N]) { return {std::begin(names), std::end(names)}; }
    static std::vector<std::string> off_on() { return {"Off", "On"}; }

    // A list page `key`: another one opens on row `focus`, or where it was left.
    void face_list(View& v, const std::string& key, std::string title, std::string subtitle, bool wide, int focus = -1) {
        if (key != list_key_) {
            list_key_ = key, ++list_serial_;
            const auto left = left_at_.find(key);
            list_focus_ = list_row_ = focus >= 0 ? focus : left != left_at_.end() ? left->second : 0;
        }
        v.text["page"] = "list", v.text["title"] = std::move(title), v.text["subtitle"] = std::move(subtitle);
        v.number["wide"] = wide, v.number["page_serial"] = list_serial_, v.number["focus"] = list_focus_;
    }

    // ---- The views

    View face_view() {
        View v;
        auto& t = v.text;
        if (leaving_) {
            t["page"] = "exit";
            return v;
        }
        t["message"] = status_, v.number["message_bad"] = status_bad_;
        const auto& mod = net_.settings().course_mod;
        if (discord_) {
            const bool leaves = net_.active(), other = discord_->link && other_server(discord_->server);
            t["ask_title"] = discord_->link ? "Join link" : "Discord";
            t["ask"] = "Join session " + wire::format_code(discord_->code) + "?";
            t["ask_line1"] = other ? "Another relay server, not yours: " + discord_->server : leaves ? "You leave the session you're in now." : "";
            t["ask_line2"] = other && leaves ? "You leave the session you're in now." : "";
            t["ask_yes"] = "Join", t["ask_no"] = leaves ? "Stay" : "Cancel";
        } else if (page() != kPageStart && course_download_.prompting() && mod) {
            const auto* host = net_.player(0);
            char size[48];
            std::snprintf(size, sizeof size, "%.1f MB from ", double(mod->size) / (1024 * 1024));
            t["ask_title"] = "Download the course?", t["ask"] = mod->name;
            t["ask_line1"] = size + (host ? host->name : std::string("the host"));
            t["ask_line2"] = "Everyone needs this course: without it you leave the lobby.";
            t["ask_yes"] = "Download", t["ask_no"] = "Leave";
        } else if (ask_) {
            t["ask_title"] = ask_->title, t["ask"] = ask_->text, t["ask_line1"] = ask_->line1, t["ask_line2"] = ask_->line2;
            t["ask_yes"] = ask_->yes, t["ask_no"] = ask_->no;
        }
        if (editing_ && !keyboard_.is_open()) {
            static const char* const titles[] = {"Address", "Your name", "Session code", "Relay server"};
            t["typing"] = std::string(titles[int(edit_)]) + ":  Enter to finish, Esc to cancel";
            t["typed"] = edit_target() + "_";
        }
        if (page() == kPageStart) {
            if (list_ == List::Local) view_local(v);
            else view_home(v);
        } else if (page() == Bikes) view_bikes(v);
        else if (page() == Courses) view_courses(v);
        else if (page() != kPageLobby) view_fields(v);
        else if (list_ == List::Rules) view_rules(v);
        else if (list_ == List::BikeSettings) view_settings(v);
        else if (list_ == List::Riders) view_riders(v);
        else if (list_ == List::Terms) view_terms(v);
        else view_room(v);
        return v;
    }

    void view_home(View& v) {
        list_key_.clear(), left_at_.clear();
        v.text["page"] = "home";
        const int near = int(lan_found_.size());
        v.list("home", {
            line("Create a Session", server_.empty() ? "Needs a relay server" : "Get a code to share", "Open a lobby and share its code. Codes need no port forwarding."),
            line("Host by Address", "UDP port " + to_string(port_), "Open a lobby that others join by your address or on your network."),
            line("Join with a Code", code_.empty() ? "Enter a code" : wire::format_code(wire::normalize_code(code_)), "Enter a session's code to join it.   Square: only edit it."),
            line("Local Network", near == 0 ? "No lobby found" : near == 1 ? "1 lobby found" : to_string(near) + " lobbies found", "The lobbies open on your network."),
            line("Join by Address", address_.empty() ? "Enter an address" : address_, "Enter a host's address to join it.   Square: only edit it."),
            line("Name", name_, "Your name as the others see it."),
            line("Relay", server_.empty() ? "None" : server_, "The relay server. Riders connect directly when they can, or through it."),
            line("Exit", "", "Back to the menus.")});
    }
    void view_local(View& v) {
        face_list(v, "local", "Local Network", "Lobbies on your network", true);
        Lines rows;
        for (const auto& f : lan_found_) rows.push_back(line(f.name + "'s lobby", to_string(f.players) + " of " + to_string(f.limit) + (f.open ? "" : ", racing"), "Join this lobby."));
        if (rows.empty()) rows.push_back(line("No lobby found on your network yet")), rows.back().enabled = false;
        v.list("rows", std::move(rows));
    }

    std::string tires_text(int mask) const {
        if (mask == 31) return "All";
        std::string s;
        for (int i = 0; i < 5; ++i) if (mask & (1 << i)) s += (s.empty() ? "" : ", ") + std::string(kTire[i]);
        return s;
    }
    std::string limits_text() const {
        const auto& rules = lobby_.rules();
        std::string s = rules.category ? std::string(kCategory[rules.category]) + " bikes" : "Every bike";
        if (rules.power) s += ", " + to_string(rules.power) + " PS";
        if (!rules.tuning) s += ", stock";
        return s;
    }
    void view_room(View& v) {
        list_key_.clear();
        auto& t = v.text;
        const bool host = net_.is_host(), ready = my_ready(), edit = net_.in_lobby() && !ready;
        const auto* owner = net_.player(0);
        t["page"] = "room", t["title"] = host || !owner ? std::string("Your Lobby") : owner->name + "'s Lobby";
        std::string head = host ? "Hosting" : "Joined";
        if (!host && net_.rtt_ms() > 0) head += "   ping " + to_string(int(net_.rtt_ms())) + " ms";
        head += "   " + to_string(net_.players().size()) + " of " + to_string(online::kRiders) + " riders";
        if (roster_extra_count()) head += "   +   " + to_string(roster_extra_count()) + " CPU";
        t["subtitle"] = head;
        if (net_.via_server()) {
            const auto code = wire::format_code(net_.session_code());
            t["code_label"] = "SESSION CODE", t["code"] = code.empty() ? "Getting a code..." : code;
        } else if (host && !lan_addresses_.empty()) t["code_label"] = "YOUR ADDRESS", t["code"] = lan_addresses_.front();

        Lines players;
        riders_.clear();
        for (const auto& p : net_.players()) {
            const bool me = int(p.id) == net_.my_id(), good = p.id == 0 || player_ready(p);
            const auto bike = roster_car(p);
            auto r = line(p.name, bike.text, "See everyone's bike.");
            r.mark = me, r.state = good, r.detail = p.id == 0 ? "HOST" : good ? "Ready" : "Waiting", r.color = bike.rgb ? int(*bike.rgb & 0xFFFFFF) : -1;
            r.warn = bike.blocked;
            if (const auto why = lobby_.problem(p.id); !why.empty()) r.note = why;
            if (!me)
                if (const auto link = net_.link(p.id); link.known) {
                    r.extra = std::string(link.direct ? "P2P " : link.relay ? "Relay " : "Host ") + to_string(int(link.rtt_ms + 0.5));
                    if (shown_ghost_ms() && link.rtt_ms > shown_ghost_ms() && !r.warn) r.note = "A ghost in the race: its ping is above the host's limit.";
                }
            if (host && p.id != 0) r.choices = {"See the bikes", "Remove " + p.name};
            players.push_back(std::move(r)), riders_.push_back(p.id);
        }
        int n = 0;
        for (const auto& c : roster_extras(0, roster_extra_count())) {
            auto r = line(c.name, c.car, host ? "A CPU bike: see the bikes, or choose this one." : "A CPU bike.");
            r.detail = c.status, r.state = 2, r.color = c.rgb ? int(*c.rgb & 0xFFFFFF) : -1, r.warn = c.blocked;
            if (host) r.choices = {"See the bikes", "Choose its bike"};
            players.push_back(std::move(r)), riders_.push_back(wire::kCpuId + n++);
        }
        v.list("players", std::move(players));

        const std::string problem = net_.joined() ? ready_problem() : "", others = net_.joined() ? remote_problem() : "";
        Lines commands;
        commands.push_back(line("Course", course_text(room_course()), host ? "Choose the course." : "See the host's course and the race's terms."));
        {
            auto r = line("Laps", to_string(host ? laps_ : shown_laps()), host ? "How long the race is." : "The host chooses the laps.");
            r.enabled = host && net_.in_lobby(), r.choice = laps_ - 1;
            if (r.enabled) for (int k = 1; k <= 99; ++k) r.choices.push_back(laps_text(k));
            commands.push_back(std::move(r));
        }
        commands.push_back(line("Race Rules", limits_text(), host ? "The race's rules, the CPU bikes and which bikes may race." : "The host's rules."));
        {
            auto r = line("Bike", "", ready ? "Say you are not ready to change your bike." : !problem.empty() ? "Your bike: " + problem : "Choose your bike:  " + bikes_.info(mine_).short_name);
            r.enabled = edit, r.warn = !problem.empty();
            commands.push_back(std::move(r));
        }
        {
            const auto colors = bikes_.colors(mine_);
            const int now = mine_.garage ? 0 : mine_.paint;
            auto r = line("Color", now < int(colors.size()) ? colors[size_t(now)].name : "", mine_.garage ? "A garage bike keeps its color." : ready ? "Say you are not ready to change the color." : "Choose your bike's color.");
            r.enabled = edit && !mine_.garage && colors.size() > 1, r.choice = now;
            if (r.enabled) for (const auto& c : colors) r.choices.push_back(c.name);
            if (r.choices.size() == 2) r.arrows = false;
            commands.push_back(std::move(r));
        }
        commands.push_back(line("Bike Settings", std::string(mine_.manual ? "MT" : "AT") + ", " + kMode[mine_.control], "Your transmission, riding mode, aids, tires and setup."));
        v.list("commands", std::move(commands));

        Lines log;
        for (const auto& [who, what] : log_) log.push_back(line(who, what));
        v.list("chat", std::move(log));
        v.list("quick", {});

        const std::string wait = wire::relay_wait_text(net_.relay_wait()), course = course_problem();
        std::string note;
        if (!net_.joined()) note = "Connecting...";
        else if (const auto& mod = net_.settings().course_mod; mod && !host && net_.download(mod->hash)) {
            const auto* d = net_.download(mod->hash);
            note = "Downloading " + mod->name + "   " + to_string(mod->size ? int(100.0 * d->received / mod->size) : 0) + "%";
        } else if (host && !course.empty()) note = course;
        else if (!problem.empty()) note = "Your bike: " + problem;
        else if (!others.empty()) note = others;
        else if (!wait.empty()) note = wait;
        else if (host) note = everyone_ready() ? "Everyone is ready" : "Waiting for riders";
        else if (ready) note = "Waiting for the host to start";
        const bool go = net_.joined() && everyone_ready() && course.empty() && start_problem().empty();
        v.number["host"] = host, v.number["ready"] = ready, v.number["start"] = !wait.empty() || go;
        t["ready_label"] = ready ? "Ready!" : "Ready";
        t["ready_tip"] = ready ? "Not ready after all." : "Say you are ready to race.   Start does it from anywhere here.";
        t["start_label"] = wait.empty() ? "Start" : "Cancel";
        t["start_tip"] = !wait.empty() ? wait + ": it starts by itself." : go ? "Everyone is ready: start the race." : note.empty() ? "Waiting for riders." : note;
        t["note"] = note;
    }

    void view_rules(View& v) {
        const auto& rules = lobby_.rules();
        const bool host = net_.is_host() && net_.in_lobby();
        const auto note = [&](const char* text) { return std::string(host ? text : "The host sets it."); };
        face_list(v, "rules", "Race Rules", host ? "Your lobby's race" : "The host sets them", true);
        std::vector<std::string> ghosts;
        int ghost = -1;
        for (int ms : kGhosts) {
            if (ms == shown_ghost_ms()) ghost = int(ghosts.size());
            ghosts.push_back(ms ? "Above " + to_string(ms) + " ms ping" : "Never");
        }
        Lines rows;
        rows.push_back(pick_line("Ghost bikes", std::move(ghosts), ghost, note("Riders with a slow connection race as ghosts: nobody hits them."), host));
        if (ghost < 0) rows.back().value = "Above " + to_string(shown_ghost_ms()) + " ms ping";
        rows.push_back(pick_line("Boost", all(kBoost), rules.boost, note("Helps the riders behind catch up."), host));
        rows.push_back(pick_line("Tire wear", all(kWear), rules.wear, note("How fast the tires wear."), host));
        rows.push_back(pick_line("Strict judgment", off_on(), rules.strict, note("Leaving the course costs time."), host));
        rows.push_back(opens("Opponents", rules.cpu.empty() ? "None" : to_string(rules.cpu.size()) + " CPU", "The CPU bikes and where the riders start."));
        rows.push_back(opens("Bike rules", limits_text(), "Category, power limit, garage bikes and tuning."));
        rows.push_back(opens("Allowed tires", tires_text(rules.tires), "Which tires the bikes may race on."));
        v.list("rows", std::move(rows));
    }
    void view_settings(View& v) {
        const bool edit = net_.in_lobby() && !my_ready();
        const auto note = [&](const char* text) { return std::string(edit ? text : "Say you are not ready to change it."); };
        face_list(v, "settings", "Bike Settings", bikes_.info(mine_).short_name, true);
        v.list("rows", {pick_line("Transmission", {"Automatic", "Manual"}, mine_.manual, note("Who shifts the gears."), edit),
                        pick_line("Riding mode", all(kMode), mine_.control, note("How much of the rider you control."), edit),
                        pick_line("Steering assist", all(kSteer), mine_.steering, note("How the steering helps you."), edit),
                        pick_line("Active steering", off_on(), mine_.active, note("Steers against slides."), edit),
                        opens("Bike setup", "", "Front and rear tires, parts and adjustments for this bike.")});
    }
    void view_riders(View& v) {
        face_list(v, "riders", "Everyone's Bikes", to_string(riders_.size()) + (riders_.size() == 1 ? " bike" : " bikes"), false);
        riders_.clear();
        Lines rows;
        const auto add = [&](int id, const std::string& name) {
            const auto* b = lobby_.bike(u8(id));
            rows.push_back(line(name, b ? bikes_.info(b->choice).short_name : "Choosing a bike", lobby_.problem(u8(id))));
            rows.back().mark = id == net_.my_id(), rows.back().warn = !lobby_.problem(u8(id)).empty();
            if (b) rows.back().color = int(bikes_.color(b->choice) & 0xFFFFFF);
            riders_.push_back(id);
        };
        for (const auto& p : net_.players()) add(p.id, p.name);
        for (int i = 0; i < roster_extra_count(); ++i) add(wire::kCpuId + i, "CPU " + to_string(i + 1));
        v.list("rows", std::move(rows));
        if (list_row_ < 0 || list_row_ >= int(riders_.size())) return;
        const auto* b = lobby_.bike(u8(riders_[size_t(list_row_)]));
        if (!b) return;
        const auto& info = bikes_.info(b->choice);
        pane_bike(v, info.short_name, {info.gearbox(), to_string(int(b->ps + .5f)) + " PS   " + to_string(info.weight) + " kg",
                                       std::string(kTire[b->front]) + " / " + kTire[b->rear], b->choice.garage ? "From a garage" : ""});
    }
    static void pane_bike(View& v, const std::string& name, const std::vector<std::string>& lines) {
        v.number["pane"] = 2, v.number["bars"] = 0;
        v.text["pane_name"] = name;
        for (size_t i = 0; i < lines.size() && i < 4; ++i) v.text["pane_line" + to_string(i)] = lines[i];
    }
    void view_terms(View& v) {
        const auto& rules = lobby_.rules();
        face_list(v, "terms", "Course and Terms", "The host's race", false, 0);
        Lines rows;
        const auto add = [&](const char* name, std::string value) { rows.push_back(line(name, std::move(value))); };
        add("Course", course_text(room_course()));
        add("Laps", to_string(shown_laps()));
        add("Boost", kBoost[rules.boost]);
        add("Tire wear", kWear[rules.wear]);
        add("Strict judgment", on(rules.strict));
        add("Bikes", limits_text());
        add("Garage bikes", rules.garage ? "Allowed" : "Not allowed");
        add("Tires", tires_text(rules.tires));
        add("Riders", to_string(net_.players().size()) + " of " + to_string(online::kRiders));
        add("CPU bikes", rules.cpu.empty() ? "None" : to_string(rules.cpu.size()));
        const auto why = ready_problem();
        add("Your bike", why.empty() ? "Allowed" : why);
        rows.back().warn = !why.empty(), rows.back().note = bikes_.info(mine_).short_name;
        v.list("rows", std::move(rows));
        pane_course(v, room_course());
    }
    void pane_course(View& v, const std::string& label) {
        v.number["pane"] = 1;
        v.text["pane_name"] = course_text(label);
    }
    std::string pane_label() const {
        if (page() == Courses && list_row_ >= 0 && list_row_ < int(courses_.size())) return courses_[size_t(list_row_)].label;
        return room_course();
    }
    void view_courses(View& v) {
        face_list(v, "courses", "Course Selection", to_string(courses_.size()) + " courses", false, course_sel_);
        Lines rows;
        for (int i = 0; i < int(courses_.size()); ++i) {
            rows.push_back(line(courses_[size_t(i)].name, i == course_sel_ ? "Chosen" : "", "Race here."));
            rows.back().mark = i == course_sel_;
        }
        v.list("rows", std::move(rows));
        pane_course(v, pane_label());
    }

    // The app's rows of a page (fields), but its way back, which is the page's own.
    void view_fields(View& v) {
        Form f = fields();
        std::string side = f.list.hint;
        if (!f.list.text.empty()) side += "   " + f.list.text;
        if (!f.list.warning.empty()) side = f.list.warning;
        face_list(v, "fields" + to_string(page()), f.list.title, side, true, side_row_ > 0 && list_key_ != "fields" + to_string(page()) ? side_row_ : -1);
        Lines rows;
        for (size_t i = 0; i + 1 < f.actions.size(); ++i) {
            const auto& r = f.list.rows[i];
            auto l = line(r.label, r.value, r.help);
            l.enabled = r.enabled, l.arrows = r.enabled && r.arrows, l.opens = r.enabled && !r.arrows;
            if (l.arrows)
                for (const auto& [name, by] : f.offers[i]) {
                    if (by == 0) l.choice = int(l.choices.size());
                    l.choices.push_back(name);
                }
            rows.push_back(std::move(l));
        }
        v.list("rows", std::move(rows));
    }

    // ---- The bikes: the makers, then a maker's

    void check_bikes() {
        const auto& list = bikes_.entries(cpu_ >= 0);
        if (refused_by_ == lobby_.rules() && refused_.size() == list.size()) return;
        refused_by_ = lobby_.rules(), refused_.clear();
        for (int i = 0; i < int(list.size()); ++i) {
            try { refused_.push_back(bikes_.problem(i)); }
            catch (const std::exception& e) { refused_.push_back(e.what()); }
        }
    }
    bool offered(int i) const { return !bikes_.allowed_only() || refused_[size_t(i)].empty(); }
    static std::string maker_of(const gt3r::PickerCar& b) { return b.garage >= 0 ? kGarage : b.maker; }
    BikeChoice choosing() const { return cpu_ >= 0 && cpu_ < int(host_.cpu.size()) ? host_.cpu[size_t(cpu_)].bike : mine_; }
    int current_bike() const {
        const auto now = choosing();
        const auto& list = bikes_.entries(cpu_ >= 0);
        for (int i = 0; i < int(list.size()); ++i)
            if (list[size_t(i)].model == now.model && (list[size_t(i)].garage >= 0) == now.garage && (!now.garage || list[size_t(i)].paint == now.paint)) return i;
        return 0;
    }
    void view_bikes(View& v) {
        check_bikes();
        const auto& list = bikes_.entries(cpu_ >= 0);
        const int now = current_bike();
        const std::string who = cpu_ >= 0 ? "For CPU " + to_string(cpu_ + 1) : "Yours:  " + bikes_.info(mine_).short_name;
        Lines rows;
        choices_of_bikes_.clear();
        int shown = now;
        if (maker_.empty()) {
            makers_.clear();
            std::map<std::string, int> count;
            for (int i = 0; i < int(list.size()); ++i) if (offered(i)) ++count[maker_of(list[size_t(i)])];
            int at = 1;
            for (const auto& [name, n] : count) {
                if (name == maker_of(list[size_t(now)])) at = 1 + int(makers_.size());
                makers_.push_back(name);
            }
            face_list(v, "makers", "Choose a Bike", who, false, at);
            rows.push_back(pick_line("Show", {"Bikes this lobby allows", "Every bike"}, !bikes_.allowed_only(), "Which bikes are listed.", true));
            for (const auto& name : makers_)
                rows.push_back(opens(name == kGarage ? "Your garage" : name, to_string(count[name]) + (count[name] == 1 ? " bike" : " bikes"), name == kGarage ? "Your own bikes of TT Mode, with their setup." : "See its bikes."));
        } else {
            int at = 0;
            for (int i = 0; i < int(list.size()); ++i) {
                if (maker_of(list[size_t(i)]) != maker_ || !offered(i)) continue;
                if (i == now) at = int(choices_of_bikes_.size());
                const auto& why = refused_[size_t(i)];
                const auto& info = db_->bikes[db_->bike(list[size_t(i)].model)];
                rows.push_back(line(list[size_t(i)].name, info.power_label(options_->state()->power_unit()), why.empty() ? "Ride this bike." : why));
                rows.back().mark = i == now, rows.back().warn = !why.empty();
                choices_of_bikes_.push_back(i);
            }
            face_list(v, "bikes/" + maker_, maker_ == kGarage ? "Your Garage" : maker_, who, false, at);
            if (list_row_ >= 0 && list_row_ < int(choices_of_bikes_.size())) shown = choices_of_bikes_[size_t(list_row_)];
        }
        v.list("rows", std::move(rows));
        pane_bike(v, list[size_t(shown)].name, bikes_.facts(shown));
        pane_choice_ = bikes_.make(shown, shown == now ? choosing().paint : 0);
    }
    BikeChoice pane_choice_;

    // The pictures the lobby draws in the pages' places.
    void face_picture(const std::string& name, const SDL_FRect& at) {
        if (!ui_) return;
        if (name == "PanePhoto") courses_page_.draw_preview(pane_label(), at);
        else if (name == "PaneMap") courses_page_.draw_map(pane_label(), at);
        else if (name == "PaneLogo") courses_page_.draw_logo(pane_label(), at);
        else if (name == "RoomCar") bikes_.draw_preview(*ui_, at, mine_);
        else if (name == "PaneCar") {
            if (page() == Bikes) bikes_.draw_preview(*ui_, at, pane_choice_);
            else if (list_row_ >= 0 && list_row_ < int(riders_.size()))
                if (const auto* b = lobby_.bike(u8(riders_[size_t(list_row_)]))) bikes_.draw_preview(*ui_, at, b->choice);
        }
    }

    // ---- What the player did

    static int step_to(const std::string& verb, int arg, int now, int count) {
        return verb == "choose" ? std::clamp(arg, 0, count - 1) : std::clamp(now + (arg < 0 ? -1 : 1), 0, count - 1);
    }
    void face_act(const std::string& list, int i, const std::string& verb, int arg) {
        if (verb == "refused") return;
        if (list.empty()) return face_word(verb, arg);
        if (list == "home") return act_home(i, verb == "other");
        if (list == "commands") return act_command(i, verb, arg);
        if (list == "players") return act_player(i, verb == "choose" ? arg : 0);
        if (list != "rows") return;
        if (verb == "focus") {
            list_row_ = left_at_[list_key_] = i;
            return;
        }
        if (verb == "other") return;
        if (page() == kPageStart) {
            if (list_ == List::Local && i < int(lan_found_.size())) extra_action(kLanRowId - i, 0);
        } else if (page() == Bikes) act_bikes(i, verb, arg);
        else if (page() == Courses) {
            if (verb != "press" || !net_.is_host() || i < 0 || i >= int(courses_.size())) return;
            course_sel_ = i;
            settings_changed();
            remember();
            back_to_lobby();
        } else if (page() != kPageLobby) act_field(i, verb, arg);
        else if (list_ == List::Rules) act_rules(i, verb, arg);
        else if (list_ == List::BikeSettings) act_settings(i, verb, arg);
    }
    void face_word(const std::string& verb, int arg) {
        if (verb == "answer") {
            if (discord_) {
                const auto p = *std::exchange(discord_, std::nullopt);
                if (arg == 1) join_through(p.server, p.code);
                else status(net_.active() ? "Stayed in this session" : "Did not join", false);
            } else if (page() != kPageStart && course_download_.prompting()) {
                if (arg == 1) course_download_.accept(net_);
                else leave();
            } else if (ask_) {
                const auto q = *std::exchange(ask_, std::nullopt);
                if (arg == 1) q.act();
            }
            return;
        }
        if (verb == "back") return face_back();
        if (page() != kPageLobby || list_ != List::None) return;
        if (verb == "code") {
            if (!net_.via_server()) return lan_addresses_.empty() ? void() : copy_address(0);
            copy_code();
        } else if (verb == "ready" || verb == "start") lobby_action(row_of(Slot::Go), 0, true);
    }
    void face_back() {
        if (page() == kPageStart) {
            if (list_ == List::Local) list_ = List::None;
            else leaving_ = true;
        } else if (page() == kPageLobby) {
            if (list_ != List::None) list_ = List::None;
            else ask_ = Question{"Leave", "Leave this lobby?", net_.is_host() && net_.players().size() > 1 ? "It closes for everyone in it." : "", "", "Leave", "Stay", [this] { leave(); }};
        } else if (page() == Bikes) {
            if (!maker_.empty()) maker_.clear();
            else if (cpu_ >= 0) form(Computers, cpu_row(cpu_));
            else back_to_lobby(BikeRow);
        } else if (page() == Courses) back_to_lobby();
        else {
            const Form f = fields();
            f.actions.back()(0);
        }
    }
    static int cpu_row(int cpu) { return 2 + 2 * cpu; }

    void act_home(int i, bool edit_only) {
        switch (i) {
        case HCreate: return start_action(kCreate, false);
        case HHost: return start_action(kHostIp, false);
        case HCode: return start_action(kJoinCode, edit_only);
        case HLocal: list_ = List::Local; return;
        case HAddress: return start_action(kJoinIp, edit_only);
        case HName: return start_action(kName, false);
        case HServer: return start_action(kServer, false);
        default: leaving_ = true;
        }
    }
    void act_command(int i, const std::string& verb, int arg) {
        const bool host = net_.is_host();
        switch (i) {
        case CCourse:
            if (host) open_page(Courses);
            else list_ = List::Terms;
            return;
        case CLaps:
            if (!host || verb != "choose") return;
            laps_ = std::clamp(arg + 1, 1, 99);
            settings_changed();
            return remember();
        case CRules: list_ = List::Rules; return;
        case CBike:
            if (lobby_row(BikeRow).enabled) pick(-1);
            return;
        case CColor:
            if (mine_.garage || !lobby_row(BikeRow).enabled || verb != "choose" || arg < 0 || arg >= int(bikes_.info(mine_).paints)) return;
            mine_.paint = arg;
            lobby_.select(mine_);
            return remember();
        case CSettings: list_ = List::BikeSettings; return;
        }
    }
    void act_player(int i, int choice) {
        if (i < 0 || i >= int(riders_.size())) return;
        const int who = riders_[size_t(i)];
        if (choice == 0) {
            left_at_["riders"] = i;
            list_ = List::Riders;
        } else if (!net_.is_host()) return;
        else if (who >= wire::kCpuId) {
            if (who - wire::kCpuId < int(host_.cpu.size())) pick(who - wire::kCpuId);
        } else if (const auto* p = net_.player(u8(who)); p && who != 0)
            ask_ = Question{"Remove a rider", "Remove " + p->name + " from the lobby?", "", "", "Remove", "Cancel", [this, id = p->id, name = p->name] {
                const auto* gone = net_.player(id); // (another may have the place meanwhile)
                if (!net_.is_host() || !gone || gone->name != name) return status("The rider has left", false);
                net_.kick(id);
                status("Removed " + name, false);
            }};
    }
    void act_rules(int i, const std::string& verb, int arg) {
        if (i == ROpponents) return form(Computers);
        if (i == RLimits) return form(Restrictions);
        if (i == RTires) return form(Tires);
        if (!net_.is_host() || !net_.in_lobby()) return;
        const auto set = [&](int row, int now, int count) {
            if (const int by = step_to(verb, arg, now, count) - now) row_action(row, by, false), remember();
        };
        if (i == RBoost) return set(Boost, host_.boost, 3);
        if (i == RWear) return set(Wear, host_.wear, 3);
        if (i == RStrict) return set(Strict, host_.strict, 2);
        if (i != RGhost) return;
        int now = 0;
        for (int k = 0; k < int(std::size(kGhosts)); ++k) if (kGhosts[k] == ghost_ms_) now = k;
        ghost_ms_ = u16(kGhosts[step_to(verb, arg, now, int(std::size(kGhosts)))]);
        settings_changed();
        remember();
    }
    void act_settings(int i, const std::string& verb, int arg) {
        if (i == SSetup) return lobby_row(Setup).enabled ? form(Tune) : status("Say you are not ready to change your bike", false);
        const auto set = [&](int row, int now, int count) {
            if (const int by = step_to(verb, arg, now, count) - now) row_action(row, by, false), remember();
        };
        if (i == SGear) set(Gear, mine_.manual, 2);
        else if (i == SMode) set(ModeRow, mine_.control, 3);
        else if (i == SSteering) set(Steering, mine_.steering, 3);
        else if (i == SActive) set(Active, mine_.active, 2);
    }
    void act_field(int i, const std::string& verb, int arg) {
        Form f = fields();
        if (i < 0 || size_t(i) + 1 >= f.actions.size() || !f.actions[size_t(i)]) return;
        int by = arg < 0 ? -1 : 1;
        if (verb == "choose") {
            const auto& offer = f.offers[size_t(i)];
            if (arg < 0 || size_t(arg) >= offer.size() || !offer[size_t(arg)].second) return;
            by = offer[size_t(arg)].second;
        }
        side_row_ = i;
        run_field(f, i, by);
    }
    void act_bikes(int i, const std::string& verb, int arg) {
        if (maker_.empty()) {
            if (i == 0) {
                bikes_.set_allowed_only(step_to(verb, arg, !bikes_.allowed_only(), 2) == 0);
                left_at_.erase("makers"), list_key_.clear();
                remember();
            } else if (i <= int(makers_.size())) maker_ = makers_[size_t(i) - 1];
            return;
        }
        if (verb != "press" || i < 0 || i >= int(choices_of_bikes_.size())) return;
        const int bike = choices_of_bikes_[size_t(i)];
        if (const auto& why = refused_.at(size_t(bike)); !why.empty()) return status(why, true);
        chosen(bikes_.make(bike, bike == current_bike() ? choosing().paint : 0));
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
