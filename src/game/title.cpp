#include "game/screens.h"
#include "game/activity.h"
#include "game/route.h"
#include "gt4r/app/menu_advertise.h"
#include "base/log.h"

namespace tt::game {
namespace {
enum class Entry { PowerOn, Top, Rider, NewRider };
class Title final:public RaceProjects {
    std::unique_ptr<MenuAdvertise> advertise;
    const bool new_from_library;
    gt3r::UiRect shortcut{};

    // Share Select's exact eligibility. In particular Triangle belongs to
    // the name keyboard and a nested confirmation must keep the whole tap.
    bool menu_available() {
        if(!page_accepts_input() || runtime.open_pages().size()!=1 || !runtime.project())return false;
        const auto& page=runtime.open_pages().front()->name;
        const auto& project=runtime.project()->name();
        return (project=="arcade" && page=="TopRoot") ||
               (new_from_library && !card.active() && project=="boot" && page=="EntryRoot");
    }
    // An invitation can leave the title, never an active rider, a dialog,
    // a name being entered, or a save in progress.
    bool update_prompts() const override {
        return !new_from_library && (!advertise || !advertise->active()) && page_accepts_input() &&
               runtime.project() && runtime.project()->name()=="arcade" && runtime.open_pages().size()==1 &&
               runtime.open_pages().front()->name=="TopRoot";
    }
    bool key(menu::Key key)override {
        if(key!=menu::Key::Select || !menu_available())return false;
        host.pop();
        return true;
    }
    void draw_shortcut(App& app, Ui& ui) {
        if(!menu_available() || runtime.fade_cover()>0) return;
        const SDL_FRect safe=app.safe_area_window();
        float x=0,y=0;
        SDL_RenderCoordinatesFromWindow(app.renderer(),safe.x,safe.y,&x,&y);
        const float left=std::max(5.f,x+4);
        const float band=ui.picture43().x-left-4;
        // A phone can be driven by a controller. Allow space for the mapped
        // button, including names such as Share and Create.
        const char* label=ui.touch()?"R-Spec Menu":"{Select} R-Spec Menu";
        const float needed=Ui::measure(label,14)+14;
        const float w=std::max(needed,band>=70?std::min(105.f,band):90.f);
        // Prefer the unused bar beside the 4:3 picture. On narrower
        // screens reserve the upper corner, clear of the title choices.
        shortcut={left,std::max(4.f,y+3),w,app.touch_ui()?45.f:32.f};
        ui.touch_first(shortcut);
        const auto face=gt3r::inset(shortcut,1,(shortcut.h-28)/2);
        ui.fill(face.x,face.y,face.w,face.h,{31,33,36,224});
        ui.fill(face.x,face.y,3,face.h,{214,43,45});
        ui.label(face,label,14,ui.palette().ink,0.5f);
    }
public:
    explicit Title(App& app,Entry entry=Entry::PowerOn)
        :RaceProjects(app),new_from_library(entry==Entry::NewRider) {
        start("boot");
        runtime.update();
        if(entry==Entry::NewRider) {
            // Use the same boot page as TopRoot.startCreateGameData.
            // The first boot initialized the starter garage and rider.
            // Leave the current slot untouched until the script saves.
            auto& game=runtime.game();
            game.major_menu_project="ttmode";
            game.next_menu_arg="EntryRoot";
            start("boot");
            return;
        }
        bool has=false;
        try {has=card.resume();}
        catch(const std::exception& e){LOG_WARN("TT rider: %s",e.what());}
        // The boot script initializes the starter garage on frame one.
        // Give its card check a chance to load the native rider before
        // proceeding with CheckRoot, EntryRoot and MovieRoot.
        if(entry==Entry::PowerOn) {
            advertise=std::make_unique<MenuAdvertise>(app);
            return;
        }
        if(entry==Entry::Rider && has) {
            runtime.game().major_menu_project="ttmode";
            runtime.game().next_menu_arg="FROM_TITLE_MENU";
            start("ttmode");
        }else start("arcade");
    }
    void update(App& app,double dt) override {
        if (advertise && advertise->active()) {
            if (app.menu().pressed(PadButton::Start) || app.menu().pressed(PadButton::Cross))
                advertise->skip();
            else advertise->step(float(dt));
            return;
        }
        advertise.reset();
        for(const auto& a:app.pointer())
            if(a.kind==gt3r::MenuAction::Kind::Click && shortcut.contains(a.x,a.y) && key(menu::Key::Select))return;
        RaceProjects::update(app,dt);
    }
    void render(App& app, Ui& ui) override {
        shortcut={};
        if (advertise && advertise->active()) {
            ui.fill(0,0,ui.width(),ui.height(),{0,0,0,255});
            const float scale=ui.height()/480.f;
            advertise->draw((ui.width()-640*scale)/2,scale);
        } else {
            RaceProjects::render(app,ui);
            draw_shortcut(app,ui);
        }
    }
};
class Theater final:public RaceProjects {
public:
    bool presence(App&, gt4r::net::PresenceText& t) override {
        t.details = "Replay Theater";
        return true;
    }
    explicit Theater(App& app):RaceProjects(app) {
        theater_only=true;
        start("boot");
        runtime.update();
        // Use the same load_replay sequence as the title. Runtime::finish
        // resolves a PlayList selection only while that sequence is live.
        runtime.finish();
        runtime.game().major_menu_project="arcade";
        runtime.game().next_sequence="load_replay";
        if(!runtime.advance())throw gt4r::FormatError("Cannot start TT Replay Theater");
    }
};
} // namespace
ScreenPtr theater(App& app) { return std::make_unique<Theater>(app); }
ScreenPtr new_rider(App& app) {return std::make_unique<Title>(app,Entry::NewRider);}
ScreenPtr career(App& app) {return std::make_unique<Title>(app,Entry::Rider);}
ScreenPtr top(App& app) {return std::make_unique<Title>(app,Entry::Top);}
ScreenPtr title(App& app) { return std::make_unique<Title>(app); }
} // namespace tt::game

namespace gt4r {
std::unique_ptr<Screen> make_game_screen(App& app, const std::string&) { return tt::game::title(app); }
} // namespace gt4r
