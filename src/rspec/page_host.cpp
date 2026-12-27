#include "rspec/page_host.h"

#include "game/screens.h"
#include "gt4r/app/menu_painter.h"
#include "gt4r/app/sixtieths.h"
#include "gt4r/audio/app_sound.h"
#include "gt4r/menu/game_settings.h"
#include "gt4r/menu/runtime_internal.h"
#include "rspec/rspec_page.h"
#include "rspec/wide_page.h"
#include "vfs/vfs.h"

#include "base/log.h"

#include <algorithm>
#include <utility>

namespace gt4r {

namespace {

// The texts' sizes for the pages' packing, by this drawer's fonts, while its menus run.
struct Measure {
    decltype(menu::text_measure().measure) before;
    explicit Measure(PageDrawer& drawer) : before(std::move(menu::text_measure().measure)) {
        menu::text_measure().measure = [&drawer](const menu::LiveWidget& w, float& x, float& y) { drawer.measure(w, x, y); };
    }
    ~Measure() { menu::text_measure().measure = std::move(before); }
};

// The menus' keys, but Square a key of its own (a row's other action) and Circle Cancel, as on the app's pages.
void send_keys(menu::Runtime& rt, const MenuInput& m) {
    static const std::pair<PadButton, menu::Key> keys[] = {
        {PadButton::Cross, menu::Key::Accept}, {PadButton::Triangle, menu::Key::Cancel}, {PadButton::Circle, menu::Key::Cancel},
        {PadButton::Start, menu::Key::Start},  {PadButton::Select, menu::Key::Select},   {PadButton::Square, menu::Key::Square},
        {PadButton::L1, menu::Key::L1},        {PadButton::R1, menu::Key::R1},           {PadButton::L2, menu::Key::L2},
        {PadButton::R2, menu::Key::R2},
    };
    send_menu_directions(rt, m, true);
    for (const auto& [button, key] : keys)
        if (m.pressed(button)) rt.key(key);
}

void put(menu::LiveWidget& w, const char* name, float v) {
    if (!w.data.has(name) || w.data.number(name) != v) w.set_property(name, script::Value::number(v));
}

void place(menu::LiveWidget& w, float x, float width) {
    put(w, "x", x), put(w, "w", width);
    for (const auto& c : w.children)
        if (c->data.has("pack_pw")) put(*c, "pack_pw", width);
}

// `beside`: a window lies over the rows' right side, and a choice's button (its layout's beside_ values) is left of it.
void settle_widget(menu::LiveWidget& w, bool beside, float side) {
    if (w.data.type == "ToolTipFace") {
        // The line of help is the script's alone: a focus entry empties an attached one.
        if (w.data.number("detached") == 0) w.set_property("detached", script::Value::integer(1));
    } else if (w.data.has("beside_x")) {
        if (const std::optional<menu::Rect> g = w.data.rect("geometry"); g && w.data.has("wide_x")) {
            // (its place by the layout, before anything moved it)
            if (!w.data.has("home_x")) {
                const float done = w.data.number("wide_done");
                put(w, "home_x", g->x - w.data.number("wide_x") * done), put(w, "home_w", g->w - w.data.number("wide_w") * done);
            }
            const float x = beside ? w.data.number("beside_x") + w.data.number("beside_moves") * side : w.data.number("home_x") + w.data.number("wide_x") * side;
            const float width = beside ? w.data.number("beside_w") + w.data.number("beside_grows") * side : w.data.number("home_w") + w.data.number("wide_w") * side;
            if (g->x != x || g->w != width) place(w, x, width);
        }
    }
    for (const auto& c : w.children) settle_widget(*c, beside, side);
    for (menu::LiveWidget::ListItem& item : w.list_items) {
        if (item.widget) settle_widget(*item.widget, beside, side);
        if (item.drawn && item.drawn != item.widget) settle_widget(*item.drawn, beside, side);
    }
}

} // namespace

std::string disc_project_path(std::string name) {
    if (!name.empty() && name[0] == '/') name.erase(0, 1);
    if (name.starts_with("projects/")) name.insert(8, "-tt");
    if (name == "font/system.fnt") return "font/TTsystem.fnt";
    if (name == "font/menu.fnt") return "font/TTmenu.fnt";
    return name;
}

PageHost::PageHost(App& app, const char* project, const menu::LobbyView& view, Act act, Picture picture)
    : drawer_(app), picture_(std::move(picture)), disc_(app.disc()) {
    const u64 start = SDL_GetTicks();
    try {
        page_.on_act = std::move(act);
        page_.show(view);
        menu::Runtime::Config config;
        // (no data folder: nothing of the player's is read or written)
        config.product = disc_->info().key, config.region = disc_->info().region;
        config.language = tt::game::library(app)->events.language;
        // (the files as the app has them now: the mods may change under it)
        config.list = [&app](const std::string& folder) { return app.vfs()->list_dir(disc_project_path(folder)); };
        menus_ = std::make_unique<menu::Runtime>(
            menu::rspec::reader([&app](const std::string& path) { return app.vfs() ? app.vfs()->read(disc_project_path(path)) : std::nullopt; }), std::move(config));
        // Only the effects: the menus under this page keep their music.
        menus_->on_sound = [&app](const menu::SoundCall& call) {
            if (call.object != "sound" || call.method != "play" || call.args.empty()) return;
            if (audio::AppSound* sound = app.sound()) sound->menu().play(call.args[0].to_string());
        };
        drawer_.draw_live = [this](const menu::LiveWidget& face, menu::Project*, const std::string&, const menu::Rect&, const SDL_FRect& at, float) {
            if (face.is("RaceCourseMapFace") && picture_) picture_(face, at);
        };
        const Measure on(drawer_);
        menus_->boot();
        menus_->game().options["wide_mode"] = gt3r::s32(0); // (the host handles the picture's shape)
        page_.install(*menus_);
        menus_->start_project(project);
        steps(app, 2, false);
    } catch (const std::exception& e) {
        error_ = e.what();
    }
    updated_ = SDL_GetTicks();
    check();
    if (error_.empty()) LOG_INFO("R-Spec pages: %s (%d ms)", project, int(updated_ - start));
}

// The pages as wide as the window, their widgets where the view has them.
void PageHost::settle() {
    const auto& numbers = page_.view().number;
    const auto aside = numbers.find("aside");
    for (const auto& page : menus_->open_pages()) {
        menu::fit_wide(*page, side());
        settle_widget(*page, aside != numbers.end() && aside->second == 1, menu::wide_side(*page));
    }
}

void PageHost::steps(App& app, int count, bool keys) {
    const menu::Runtime::Pad pad = menu_runtime_pad(keys ? app.menu_pad() : gt3r::PadState{});
    for (; count > 0 && !menus_->finished(); --count) {
        settle();
        menus_->set_pad(pad), menus_->update();
        cursor_.step(*menus_);
    }
    settle();
}

// The mouse and the fingers. One click opens, as on the app's pages: what it gives the focus is accepted at once.
void PageHost::pointer(App& app) {
    if (scale_ <= 0) return;
    using Kind = gt3r::PointerInput::Action::Kind;
    for (const gt3r::PointerInput::Action& a : app.pointer()) {
        const auto one = [&] { menu_pointer_actions({a}, *menus_, boxes_, drag_, x_, scale_, nullptr, y_); };
        if (a.kind != Kind::Click) {
            one();
            continue;
        }
        const auto at = [&]() -> std::pair<const menu::LiveWidget*, int> {
            const menu::LiveWidget* w = menus_->focused();
            return {w, w && w->data.has("focus_index") ? int(w->data.number("focus_index")) : -1};
        };
        using Hit = menu::PointerHit::Kind;
        const menu::PointerHit hit = menu::pointer_hit(*menus_, boxes_, (a.x - x_) / scale_, (a.y - y_) / scale_);
        const auto before = at();
        one();
        if ((hit.kind == Hit::Widget || hit.kind == Hit::ListRow || hit.kind == Hit::SelectRow) && at() != before) menus_->key(menu::Key::Accept);
    }
}

void PageHost::update(App& app, double dt, menu::LobbyView view, bool keys, bool mouse) {
    if (!error_.empty()) return;
    try {
        const Measure on(drawer_);
        // (something else was on the screen meanwhile, a race or the game's menus: this page at once, not after the one left here)
        const bool back = SDL_GetTicks() - updated_ > 400;
        updated_ = SDL_GetTicks();
        view.number["cut"] = back;
        page_.show(std::move(view));
        if (back) steps(app, 4, false);
        else if (keys) {
            send_keys(*menus_, app.menu());
            if (mouse) pointer(app);
        }
        time_ += dt;
        steps(app, take_sixtieths(time_), keys);
    } catch (const std::exception& e) {
        error_ = e.what();
    }
    check();
}

void PageHost::render(App&, Ui& ui) {
    ui.fill(0, 0, ui.width(), ui.height(), {0, 0, 0});
    if (!menus_) return;
    scale_ = std::min(ui.height() / 480.0f, ui.width() / 640.0f);
    x_ = (ui.width() - 640 * scale_) / 2, y_ = (ui.height() - 480 * scale_) / 2;
    const Measure on(drawer_);
    settle();
    const menu::TransitionPicture move = menu::transition_picture(menus_->vm().attribute(menus_->context(), "transition"));
    menu::Affine grown;
    grown.a = grown.d = move.page_scale, grown.e = 320 * (1 - move.page_scale), grown.f = 240 * (1 - move.page_scale);
    drawer_.menu_frame = menus_->frame();
    drawer_.tip_hold = (menus_->pad().buttons & menu::Runtime::Pad::kL3) != 0;
    drawer_.beside = side();
    boxes_.clear(), drawer_.boxes = &boxes_;
    for (const auto& page : menus_->open_pages())
        if (menu::Project* project = menus_->project_of(*page)) drawer_.draw(*project, *page, x_, y_, scale_, 0, grown, move.page_opacity);
    drawer_.boxes = nullptr;
    cursor_.draw(*menus_, drawer_, x_, scale_, y_);
    if (const float cover = menus_->fade_cover(); cover > 0) ui.fill(0, 0, ui.width(), ui.height(), {0, 0, 0, u8(std::clamp(cover, 0.0f, 1.0f) * 255.0f)});
}

// Whether the page's script says it cannot go on, or stopped at an error.
void PageHost::check() {
    if (error_.empty()) error_ = page_.failure();
    if (menus_)
        for (const std::string& line : menus_->log())
            if (error_.empty() && (line.find("script error") != std::string::npos || line.find("stopped:") != std::string::npos)) error_ = line;
}

} // namespace gt4r
