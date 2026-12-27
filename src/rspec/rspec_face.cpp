#include "rspec/rspec_face.h"

#include "rspec/rspec_page.h"

#include "base/log.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace gt4r {

using menu::LobbyRow;
using menu::LobbyRows;
using menu::LobbyView;
using Pointer = gt3r::PointerInput::Action;
namespace rspec = menu::rspec;

namespace {

const Disc* failed_disc = nullptr; // the disc whose pages could not be shown (until another is opened)
bool pages_on = false;             // as ready() last found
std::weak_ptr<RspecFace> the_face;

constexpr float kSign = 15; // a button's sign (page units)

} // namespace

std::string plain_prompts(std::string text) {
    std::erase_if(text, [](char c) { return c == '{' || c == '}'; });
    return text;
}

// ---- the runtime ----

bool RspecFace::wanted(App& app) {
    const char* e = std::getenv("TTR_RSPEC_PAGES");
    return !(e && *e == '0') && app.disc() && app.vfs() && failed_disc != app.disc();
}

std::shared_ptr<RspecFace> RspecFace::running() { return the_face.lock(); }

std::shared_ptr<RspecFace> RspecFace::open(App& app, const LobbyView& view) {
    if (std::shared_ptr<RspecFace> face = the_face.lock(); face && face->host_.disc() == app.disc() && face->error().empty()) return face;
    auto face = std::make_shared<RspecFace>(app, view);
    the_face = face;
    return face;
}

RspecFace::RspecFace(App& app, const LobbyView& view)
    : host_(app, rspec::kProject, view, [this](const std::string& list, int index, const std::string& verb, int arg) { acts_.push_back({list, index, verb, arg}); },
            [this](const menu::LiveWidget& face, const SDL_FRect& at) { picture(face, at); }) {
    check(app);
}

void RspecFace::update(App& app, double dt, LobbyView view, bool keys) {
    if (!error().empty()) return;
    const bool ours = keys && own_pointer(app);
    host_.update(app, dt, std::move(view), keys, !ours);
    check(app);
}

bool RspecFace::own_pointer(App& app) {
    bool ours = false;
    const auto slide = [this](const Track& t, float x) { acts_.push_back({"rows", t.row, "slide", int(std::clamp((x - t.r.x) / t.r.w, 0.0f, 1.0f) * 1000.0f + 0.5f)}); };
    for (const Pointer& a : app.pointer()) {
        const bool drag = a.kind == Pointer::Kind::Drag || a.kind == Pointer::Kind::DragEnd;
        if (!drag && a.kind != Pointer::Kind::Click) continue;
        if (drag) {
            if (dragging_ < 0)
                for (const Track& t : tracks_)
                    if (gt3r::UiRect{t.r.x - 8, t.r.y, t.r.w + 16, t.r.h}.contains(a.sx, a.sy)) dragging_ = t.row;
            if (dragging_ < 0) continue;
            for (const Track& t : tracks_)
                if (t.row == dragging_) slide(t, a.x);
            ours = true;
            if (a.kind == Pointer::Kind::DragEnd) dragging_ = -1;
            continue;
        }
        for (const Track& t : tracks_)
            if (gt3r::UiRect{t.r.x - 8, t.r.y, t.r.w + 16, t.r.h}.contains(a.x, a.y)) acts_.push_back({"rows", t.row, "at", 0}), slide(t, a.x), ours = true;
        for (const Track& t : hints_)
            if (t.r.contains(a.x, a.y)) acts_.push_back({"hints", t.row, "press", 0}), ours = true;
    }
    return ours;
}

// The places of the page the app draws in or asks about: a slider's bar, a button's sign.
void RspecFace::picture(const menu::LiveWidget& face, const SDL_FRect& at) {
    const gt3r::UiRect r{at.x, at.y, at.w, at.h};
    const LobbyView& view = host_.view();
    if (face.name == "track") {
        tracks_.push_back({r, int(face.data.number("row_index"))});
    } else if (face.name.rfind("hint", 0) == 0 && ui_) {
        const int i = std::atoi(face.name.c_str() + 4);
        hints_.push_back({r, i});
        const auto it = view.text.find("sign" + std::to_string(i));
        if (it != view.text.end()) ui_->label(r, it->second, kSign * host_.scale(), Color{20, 20, 22});
    } else if (face.name == "swatch" && ui_) {
        const int i = int(face.data.number("row_index"));
        const auto it = view.lists.find("rows");
        if (it == view.lists.end() || i < 0 || i >= int(it->second->size())) return;
        const int c = (*it->second)[size_t(i)].color;
        ui_->fill(r.x, r.y, r.w, r.h, Color{40, 40, 44});
        ui_->fill(r.x + 1, r.y + 1, r.w - 2, r.h - 2, Color{u8(c), u8(c >> 8), u8(c >> 16)});
    } else if (paint_ && *paint_ && ui_ && app_) {
        (*paint_)(*app_, *ui_, face.name, r);
    }
}

void RspecFace::render(App& app, Ui& ui) {
    tracks_.clear(), hints_.clear(), ui_ = &ui, app_ = &app;
    host_.render(app, ui);
    ui_ = nullptr;
}

void RspecFace::check(App& app) {
    if (error().empty()) return;
    LOG_WARN("R-Spec pages cannot be shown (%s): the app's own are", error().c_str());
    failed_disc = app.disc();
    pages_on = false;
}

// ---- a screen's page ----

bool NativePage::on() { return pages_on; }
bool NativePage::ready(App& app) { return pages_on = RspecFace::wanted(app); }

std::vector<RspecFace::Act> NativePage::update(App& app, double dt, LobbyView view, bool keys) {
    // (a message lies over the line of help: for a while only)
    if (std::string& m = view.text["message"]; m != message_) message_ = m, message_at_ = SDL_GetTicks();
    else if (!m.empty() && SDL_GetTicks() - message_at_ > (view.number["message_bad"] ? 9000u : 5000u)) m.clear();
    if (!face_ || face_ != RspecFace::running() || !face_->error().empty()) face_ = RspecFace::open(app, view);
    face_->update(app, dt, std::move(view), keys);
    return face_->take_acts();
}

void NativePage::render(App& app, Ui& ui) {
    // (a screen just opened, before its first update: the page that is there)
    const std::shared_ptr<RspecFace> face = face_ ? face_ : RspecFace::running();
    if (face) face->render(app, ui, paint_);
    else ui.fill(0, 0, ui.width(), ui.height(), {0, 0, 0});
}

namespace {

// A row as the page has it.
LobbyRow native_row(const PageRow& r) {
    LobbyRow o;
    using Kind = PageRow::Kind;
    o.label = r.label, o.value = r.value, o.detail = r.tag, o.enabled = r.enabled, o.warn = r.bad;
    o.state = r.kind == Kind::Action ? rspec::kAction : r.kind == Kind::Choice ? rspec::kChoice : r.kind == Kind::Slider ? rspec::kSlider : r.kind == Kind::Heading ? rspec::kHeading : rspec::kInfo;
    o.arrows = bool(r.change), o.opens = bool(r.press), o.mark = bool(r.other);
    o.part = int(std::clamp(r.fraction, 0.0f, 1.0f) * 1000.0f + 0.5f);
    if (r.swatch.a > 0) o.color = int(r.swatch.r) | int(r.swatch.g) << 8 | int(r.swatch.b) << 16, o.extra = "swatch";
    if (r.change) o.choices = r.options, o.choice = r.options.empty() ? -1 : int(r.current);
    // The line of help: what is said of it, or all of a text its row may have cut.
    if (r.kind == Kind::Info) o.note = r.value.empty() ? r.label : r.label.empty() ? r.value : r.label + ": " + r.value;
    else if (r.kind != Kind::Heading && r.value.size() > 34) o.note = r.value;
    // (a prompt in a text is the app's font's: a word here)
    for (std::string* t : {&o.label, &o.value, &o.detail, &o.note}) *t = plain_prompts(std::move(*t));
    for (std::string& t : o.choices) t = plain_prompts(std::move(t));
    return o;
}

} // namespace

NativePage::Did NativePage::update(App& app, double dt, const Look& look, PageRows& page, bool keys) {
    Did did;
    std::vector<PageRow>& rows = page.rows;
    const int count = int(rows.size());
    const auto heading = [&](int i) { return rows[size_t(i)].kind == PageRow::Kind::Heading; };

    // The row with the cursor: on another page the first that takes something, else any that is no heading.
    const std::string key = look.place + "\n" + std::to_string(look.tab);
    const bool another = key != key_;
    if (another) key_ = key, ++page_, left_.clear();
    int& at = page.selected;
    at = std::clamp(at, count ? 0 : -1, count - 1);
    if (at >= 0 && (heading(at) || (another && !rows[size_t(at)].selectable()))) {
        const auto find = [&](auto&& good) {
            for (int i = at; i < count; ++i)
                if (good(i)) return i;
            for (int i = at - 1; i >= 0; --i)
                if (good(i)) return i;
            return -1;
        };
        int to = another ? find([&](int i) { return rows[size_t(i)].selectable(); }) : -1;
        if (to < 0) to = find([&](int i) { return !heading(i); });
        at = to;
    }
    if (another || at != focus_) focus_ = at, ++moved_;

    LobbyView v;
    v.text["page"] = "rows", v.text["place"] = look.place;
    v.text["title"] = look.title, v.text["side"] = look.side, v.text["window"] = look.window, v.text["empty"] = look.empty, v.text["back"] = look.back;
    v.text["message"] = look.message, v.number["message_bad"] = look.bad;
    v.text["typing"] = look.typing, v.text["typed"] = look.typed;
    v.text["work"] = look.work, v.text["work_title"] = look.work_title, v.text["work_hint"] = look.work_hint, v.number["work_part"] = int(std::clamp(look.work_part, 0.0f, 1.0f) * 1000.0f);
    v.number["page_serial"] = page_, v.number["focus_serial"] = moved_, v.number["focus"] = at, v.number["tab"] = look.tab;
    paint_ = look.paint;
    v.text["car"] = look.icon, v.number["graph"] = look.graph, v.number["aside"] = !look.aside.shown ? 0 : look.aside.over ? 2 : 1;
    if (look.aside.shown) {
        v.text["aside_name"] = look.aside.name;
        for (size_t i = 0; i < 4; ++i) v.text["aside_line" + std::to_string(i)] = i < look.aside.lines.size() ? look.aside.lines[i] : std::string();
        v.number["bars"] = std::any_of(look.aside.bars.begin(), look.aside.bars.end(), [](float b) { return b >= 0; });
        for (size_t i = 0; i < 4; ++i) v.number["bar" + std::to_string(i)] = int(std::clamp(look.aside.bars[i], 0.0f, 1.0f) * 100.0f + 0.5f);
    }
    LobbyRows tabs, list, hints;
    for (const std::string& name : look.tabs) tabs.emplace_back().label = name;
    list.reserve(rows.size());
    for (const PageRow& r : rows) list.push_back(native_row(r));
    if (at >= 0 && list[size_t(at)].note.empty()) list[size_t(at)].note = plain_prompts(look.help);

    // What the buttons do.
    std::vector<std::string> verbs;
    const auto hint = [&](const std::string& sign, const std::string& what, const char* verb) {
        if (hints.size() >= size_t(rspec::kHints)) return;
        v.text["sign" + std::to_string(hints.size())] = sign;
        LobbyRow& h = hints.emplace_back();
        h.label = what, h.state = int(Ui::measure(sign, kSign) + 1.5f);
        verbs.push_back(verb);
    };
    if (at >= 0 && rows[size_t(at)].enabled) {
        const PageRow& r = rows[size_t(at)];
        if (r.press && !r.press_hint.empty()) hint("{Cross}", r.press_hint, "press");
        else if (r.change && r.options.size() > 1) hint("{Cross}", "list", "press");
        if (r.change && !app.touch_ui()) hint("{Left/Right}", r.slide ? "adjust" : "change", "");
        if (r.other && !r.other_hint.empty()) hint("{Square}", r.other_hint, "other");
        if (r.clear) hint("{Select}", "clear", "select");
    }
    for (const auto& [sign, what] : look.hints) hint(sign, what, sign.rfind("{Select", 0) == 0 ? "select" : sign == "{Start}" ? "start" : "");
    if (look.tabs.size() > 1 && !app.touch_ui()) hint("{L1} {R1}", "page", "");
    v.list("tabs", std::move(tabs)), v.list("rows", std::move(list)), v.list("hints", std::move(hints));

    for (RspecFace::Act& a : update(app, dt, std::move(v), keys)) {
        // The cursor at once; anything else one a frame, for it may change the rows.
        if (a.list == "rows" && (a.verb == "focus" || a.verb == "at")) {
            if (a.index < 0 || a.index >= count) continue;
            at = a.index;
            if (a.verb == "focus") focus_ = a.index;
        } else {
            if (a.list == "hints") {
                if (a.index < 0 || a.index >= int(verbs.size()) || verbs[size_t(a.index)].empty()) continue;
                a = {"rows", at, verbs[size_t(a.index)], 0};
            }
            if (a.verb == "slide" && !left_.empty() && left_.back().verb == "slide" && left_.back().index == a.index) left_.back() = std::move(a);
            else left_.push_back(std::move(a));
        }
    }
    if (left_.empty()) return did;
    const RspecFace::Act a = std::move(left_.front());
    left_.pop_front();
    if (a.verb == "back") did.back = true;
    else if (a.list == "tabs") did.tab = a.index;
    else if (a.verb == "select") {
        did.select = true;
        if (at >= 0 && rows[size_t(at)].clear) {
            const auto clear = rows[size_t(at)].clear;
            clear(), did.changed = true;
        }
    }
    else if (a.verb == "start") did.start = true;
    else if (a.list == "rows" && a.index >= 0 && a.index < count && rows[size_t(a.index)].enabled) {
        const PageRow r = rows[size_t(a.index)]; // (a copy: what it does may build the rows anew)
        did.changed = true;
        if (a.verb == "press" && r.press) r.press();
        else if (a.verb == "press" && r.change && !r.slide) r.change(1);
        else if (a.verb == "step" && r.change) r.change(a.arg);
        else if (a.verb == "choose" && r.choose) r.choose(size_t(std::max(a.arg, 0)));
        else if (a.verb == "slide" && r.slide) r.slide(float(a.arg) / 1000.0f);
        else if (a.verb == "other" && r.other) r.other();
        else did.changed = false;
    }
    return did;
}

} // namespace gt4r
