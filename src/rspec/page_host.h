#pragma once

// A menu project of ours (rspec_page.h) run over a screen: a menu runtime of its own with the disc's pictures, fonts and sounds,
// what draws it, its keys and its pointer. The screen gives what it shows (lobby_page.h) and is told what the player did.

#include "gt4r/app/app.h"
#include "gt4r/app/menu_cursor.h"
#include "gt4r/app/menu_page_drawer.h"
#include "gt4r/app/menu_pointer.h"
#include "rspec/lobby_page.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gt4r {

class PageHost {
public:
    using Act = std::function<void(const std::string& list, int index, const std::string& verb, int arg)>;
    // A place the page leaves to the app (its RaceCourseMapFace widgets), in the app's units; called while it is drawn.
    using Picture = std::function<void(const menu::LiveWidget& face, const SDL_FRect& at)>;

    PageHost(App& app, const char* project, const menu::LobbyView& view, Act act, Picture picture);

    // `keys`: the page has the pad, the pointer and the keyboard. `pointer`: it has the mouse and the fingers.
    void update(App& app, double dt, menu::LobbyView view, bool keys, bool pointer = true);
    void render(App& app, Ui& ui);

    const Disc* disc() const { return disc_; }
    const menu::LobbyView& view() const { return page_.view(); }
    // Whether a scripted page is moving to another or has left (the view's page "exit").
    bool finished() const { return menus_ && menus_->finished(); }
    // Why the page cannot go on ("" while it can).
    const std::string& error() const { return error_; }
    float scale() const { return scale_; } // the app's units a page unit, as last drawn

private:
    void steps(App& app, int count, bool keys);
    void pointer(App& app);
    void check();
    void settle();
    float side() const { return scale_ > 0 ? std::max(x_ / scale_, 0.0f) : 0.0f; }

    menu::LobbyPage page_; // (outlives the menus)
    PageDrawer drawer_;
    std::unique_ptr<menu::Runtime> menus_;
    MenuCursor cursor_;
    std::vector<menu::DrawnBox> boxes_;
    menu::PointerDrag drag_;
    Picture picture_;
    const Disc* disc_ = nullptr;
    float x_ = 0, y_ = 0, scale_ = 0;
    double time_ = 0;
    u64 updated_ = 0; // SDL_GetTicks() of the last update
    std::string error_;
};

// The disc's own file of a menu project's path (Tourist Trophy keeps its projects and fonts under names of its own).
std::string disc_project_path(std::string name);

} // namespace gt4r
