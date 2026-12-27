#pragma once
#include "game/screens.h"
#include "game/visual.h"
#include "game/ghost.h"
#include "game/race_effects.h"
#include "tt/race_session.h"
#include "tt/replay_camera.h"
#include "tt/course_camera.h"
#include "tt/title_replay.h"
#include "gt4r/app/race_hud.h"
#include "gt4r/race/replay_view.h"
#include "gt4r/race/replay_script.h"
#include "app/replay_scrubber.h"
#include <functional>

namespace tt::game {
// Mode 4 previews and recorded races feed the same camera manager.
// A live preview has no input log, keyframes or timeline.
class ReplayShots {
protected:
    using Rows=std::vector<std::unique_ptr<BikeVisual>>;
    Rows& riders;
    tt::race::Session& race;
    tt::view::OnBoard& mounted;
    tt::view::OnBoard before_cut{};
    gt4r::race::ReplayView view;
    tt::view::CourseCamera tv;
    std::string message;
    float age=0,mention=0;
    bool muted=false,camera_valid=false,zoom_held=false;
    using Director=gt4r::race::DiveDirector;
    Director director;
    gt4r::race::DiveClock clock;
    tt::replay::Music music;
    bool dive_active=false,requested_cut=false,back=false;
    int mount=-1,mode=3;
    float look=0;
    void dive(const gt4r::race::ReplayScript&);
    int subject=0;
    std::optional<tt::replay::TitleFocus> title_focus;
    ViewPose shot{};
    void say(const char*);
public:
    ReplayShots(tt::race::Session&,const Ride&,Rows&,tt::view::OnBoard&);
    bool begin_view_step(const gt4r::race::ReplayScript&,bool reset,bool opening);
    u32 frame()const{return race.field.steps;}
    int target()const{return subject;}
    bool silent()const{return muted;}
    bool is_dive()const{return view.style()==gt4r::race::ReplayStyle::Dive;}
    bool shows_instruments()const{return view.display();}
    void look_around(App&,bool preview,bool allow_speed);
    int camera()const{return view.ride_on()?view.mount():1;}
    bool rear()const{return view.ride_on() && view.look_back();}
    int crossings()const;
    float distance(const gt4r::race::ReplayScript&)const;
    void title_camera_step();
    void position(const gt4r::race::ReplayScript&);
    bool pose(ViewPose&)const;
    void music_step(gt3r::Vfs&,const std::string&,bool quiet);
    void effects(render::DrawOptions&,bool trail)const;
    bool cut_shot()const{return camera_valid && (dive_active?director.is_cut():tv.cut());}
    int shot_camera()const{return mount;}
    int sound_mode()const{return mode;}
    float sound_look()const{return look;}
    bool shot_rear()const{return back;}
    int shot_kind()const{return dive_active?int(director.kind())+1:1;}
};

// ReplayScrubber drives the same timeline, pointer gestures and step
// budget as the other R-Spec games.
class Playback final:public ReplayShots {
    struct Snapshot {
        tt::race::Session::Snapshot session;
        std::vector<BikeVisual::Snapshot> riders;
        RaceEffects::Snapshot effects;
        tt::view::OnBoard mounted,before_cut;
        tt::view::CourseCamera tv;
        int subject=0;
        std::unique_ptr<Ghost::Snapshot> ghost;
    };
    void advance(bool reset=false);
    const RideLog& log;
    RaceEffects& effects;
    const std::unique_ptr<Ghost>& ghost;
    std::function<void(bool)> update_views;
    bool held=false;
    gt4r::menu::GameState::Unit power_unit=gt4r::menu::power_unit_of("HP");
    gt3r::ReplayScrubber scrub;
    gt3r::race::KeyframeStore<Snapshot> keys;
    void seek(App&,double);
public:
    Playback(tt::race::Session&,const Ride&,Rows&,RaceEffects&,tt::view::OnBoard&,
             const std::unique_ptr<Ghost>&,std::function<void(bool)>);
    // KeyframeSeekHost callbacks, all in recorded simulation ticks.
    u32 end()const{return u32(log.steps.size());}
    bool step();
    bool restore(const Snapshot& saved);
    void restart();
    void capture();
    bool tick();
    bool over()const{return frame()>=end() || race.done;}
    void controls(App&,double);
    void pause(bool on);
    bool paused()const{return held || scrub.seek().active();}
    bool quiet()const{return paused() || speed()!=1;}
    double speed()const{return scrub.transport().normal_speed()?view.speed():scrub.transport().speed();}
    void display(RaceHud&,HudState&,const Bike& entry,const Bike& player) const;
    void overlay(Ui&);
};
} // namespace tt::game
