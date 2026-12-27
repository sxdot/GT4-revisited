#include "game/activity.h"
#include "game/suspend.h"
#include "game/replay_benchmark.h"
#include "game/online_race.h"
#include "game/race_ui.h"
#include "game/race_vr.h"
#include "base/config.h"
#include <cstdlib>
#include "game/display.h"
#include "gt4r/app/game_area.h"
#include "gt4r/race/split_battle.h"
#include "game/opening.h"
#include "game/results.h"
#include "game/visual.h"
#include "render/detail_plan.h"
#include "game/track_view.h"
#include "game/playback.h"
#include "game/ghost.h"
#include "game/photo.h"
#include "game/best_shot.h"
#include "gt4r/app/replay_picture.h"
#include "app/camera_editor.h"
#include "tt/race_device.h"
#include "tt/menu_draw.h"
#include "gt4r/race/picture_scale.h"
#include "gt4r/race/replay_script.h"
#include "game/ride_controls.h"
#include "gt4r/app/menu_loading.h"
#include "tt/ride_options.h"
#include "tt/race_audio.h"
#include "race/race_audio.h"
#include "audio/audio_engine.h"
#include "gt4r/audio/app_sound.h"
#include "tt/tuning.h"
#include "base/hitch.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tt::game {
namespace {
namespace ctl=gt4r::input;
namespace audio=gt4r::audio;
using tt::race::Session;
using tt::motion::PadFrame;
using gt3r::Color;
using Camera=gt3r::race::CustomCamera;
using Editor=gt3r::CameraEditor;

// A step can finish the race or leave early for a replay or an online ride.
struct RaceTimer {
    double& total;
    Uint64 start=SDL_GetTicksNS();
    ~RaceTimer() { total+=double(SDL_GetTicksNS()-start)/1e6; }
};

Camera new_camera(Camera::Mount mount) {
    Camera c;
    c.mount=mount;
    c.offset={};
    if(mount==Camera::Mount::Follow || mount==Camera::Mount::Body) {
        c.offset={0,.45f,3.65f};
        c.pitch=-8.f;
        c.body_roll=mount==Camera::Mount::Follow?0:1;
    }
    if(mount==Camera::Mount::Incar)c.incar_hud=true;
    return c;
}

ViewPose custom_pose(const motion::Machine& bike,const Camera& c,bool rear,float look=0) {
    using namespace render;
    const auto& s=bike.state;
    Vec3 eye{0,.93f,-.17f};
    const bool following=c.mount==Camera::Mount::Follow;
    if(c.mount==Camera::Mount::Hood)eye={0,.70f,-.72f};
    if(c.mount==Camera::Mount::Roof)eye={0,1.44f,.1f};
    auto base=rotate_y(s.get(0x590)-(following?look:0.f));
    auto lean=rotate_x(s.get(0x588))*rotate_z(-s.get(0x58c));
    if(!following)base=base*lean;
    const auto origin=Vec3{s.get(0x7f0),s.get(0x7f4),s.get(0x7f8)};
    Vec3 f,u;
    c.axes(f,u);
    const auto rotate=rotate_y(s.get(0x590)+(rear?3.14159265f:-look))*
        rotate_x(following?0:s.get(0x588))*rotate_z(-s.get(0x58c)*c.body_roll);
    ViewPose p;
    p.near=.04f;
    p.on_board=true;
    p.eye=origin+base.transform_point(eye+c.offset);
    p.view=look_at(p.eye,p.eye+rotate.transform_point(f),rotate.transform_point(u));
    p.body_hidden=c.car==Camera::OwnCar::Hidden;
    p.fov=2*std::atan(std::tan(c.fovy()*.5f)/.75f);
    return p;
}
SDL_FRect inset(const Camera& c,SDL_FRect frame) {
    const float w=std::min(frame.w*.87f,frame.h*.53f*c.mirror_size),h=w*64/240;
    return {frame.x+std::clamp(c.mirror_x*frame.w-w*.5f,0.f,frame.w-w),
        frame.y+std::clamp(c.mirror_y*frame.h-h*.5f,0.f,frame.h-h),w,h};
}

struct Controls : tt::view::Selection {
    ctl::WheelSettings wheel;
    unsigned special=0,pressed=0;
    tt::input::DigitalSteering keys;
    tt::view::FreeLook look;
    ctl::FeedbackOptions output;
    ctl::RaceFeedback feedback;
    std::vector<Camera> extra;
    std::vector<std::string> names;
    int builtins=3;
    bool shake=true;
    void load(App& app) {
        const auto custom=selected()?selected()->id:0;
        const auto& config=app.config();
        const bool all=gt3r::to_lower(config.get("cameras","race_views").value_or("original"))=="all";
        shake=gt3r::to_lower(config.get("cameras","in_car_shake").value_or("on"))!="off";
        static constexpr const char* labels[]={"Chase","Helmet","Road","Far","Close","Fork","Tail"};
        static_assert(std::size(labels)==std::size(views));
        builtins=all?std::size(views):3;
        if(camera<0 || camera>=builtins || custom)camera=0;
        names.assign(labels,labels+builtins);
        extra.clear();
        // GT4R appends enabled user cameras even with Original selected.
        for(auto& c:gt3r::race::load_custom_cameras(config))if(c.enabled) {
            if(custom && c.id==custom)camera=int(names.size());
            names.push_back(c.name);
            extra.push_back(c);
        }
    }
    const Camera* selected()const {
        const auto i=size_t(camera-builtins);
        return i<extra.size()?&extra[i]:nullptr;
    }
    static const char* last_view(int p){return p?"last_view_2p":"last_view";}
    static const char* last_base(int p){return p?"last_view_base_2p":"last_view_base";}
    void restore(const gt3r::IniDocument& config,int p,int base) {
        camera=int(std::find(views,views+3,base)-views);
        if(camera==3)camera=0;
        if(builtins==3 || config.get("cameras",last_base(p))!=std::to_string(base))return;
        const auto last=config.get("cameras",last_view(p));
        for(int i=3;i<builtins;++i)if(last==std::to_string(views[i]))camera=i;
    }
    bool remember(gt3r::IniDocument& config,int p,int base) const {
        // There is no disc enum for a host view. Keep the camera ID with
        // the corresponding native option so a later game edit wins.
        const auto last=config.get("cameras",last_view(p));
        if(selected())return false;
        if(camera<3) {
            if(!last)return false;
            config.remove("cameras",last_view(p));
            config.remove("cameras",last_base(p));
        } else {
            if(last==std::to_string(id()) && config.get("cameras",last_base(p))==std::to_string(base))return false;
            config.set("cameras",last_view(p),std::to_string(id()));
            config.set("cameras",last_base(p),std::to_string(base));
        }
        return true;
    }
    int id() const {return selected()?1:views[camera];}
    PadFrame read(App& app,int index,bool locked) {
        auto in=tt::input::device_input(app.input(),index,wheel,keys);
        if(!index) {
            if(app.touch_camera())in.views|=ctl::RaceInput::kPlayView;
            if(app.touch_action(gt3r::TouchAction::Ghost))in.special|=ctl::RaceInput::kGhost;
            if(app.touch_action(gt3r::TouchAction::Line))in.special|=ctl::RaceInput::kBestLine;
        }
        if(!index && app.touch_look())look.step((*app.touch_look())[0],(*app.touch_look())[1]);
        else if(!app.input().wheel_steering(index) && !ctl::console_layout(app.input(),index))
            look.step(in.stick[2],in.stick[3]);
        else look={};
        pressed=in.special&~special;
        special=in.special;
        if(!index && app.touch_look_back())in.views|=ctl::RaceInput::kBackView;
        select(in.views,int(names.size()),locked);
        return in.frame;
    }
};

enum class Stage { Count, Ride, Paused, Finished };
class Race final:public TrackScreen {
    gt4r::race::ReplayScript scenery,cameras;
    gt4r::race::ScenicCamera scenic;
    Opening opening;
    App& host;
    Library db;
    Ride offer;
    std::unique_ptr<CourseScene> scene;
    std::unique_ptr<Session> race;
    std::unique_ptr<OnlineRide> network;
    std::unique_ptr<audio::RaceSound> sound;
    gt3r::race::SongSkipHold song_hold_,pause_song_hold_;
    double song_shown_=0;
    static constexpr double kSongShown=4;
#include "race_songs.inc"
    tt::race::Listener listeners[2];
    std::array<tt::race::BikeSound,tt::race::kMaxField> sources{};
    gt3r::u32 last_heard=0;
    bool sound_ready=false,shutting=false;
    std::shared_ptr<RideLog> recording;
    tt::view::OnBoard mounted;
    gt3r::u32 camera_seed=0;
    std::array<tt::view::CourseCamera,2> recovery;
    std::unique_ptr<Ghost> ghost;
    std::unique_ptr<Playback> playback;
    std::optional<ReplayBenchmark> benchmark;
    std::optional<Session::Snapshot> test_section;
    std::unique_ptr<SuspendedRace> restoring;
    std::optional<gt3r::u32> resumed_file;
    int arcade_limit=0;
    std::unique_ptr<ReplayShots> preview_shots;
    bool preview_paused=false;
    ReplayShots* shots()const {
        if(playback && !offer.halves())return playback.get();
        return preview_shots.get();
    }
    bool replay_quit=false;
    std::unique_ptr<gt4r::MenuLoading> ghost_loading;
    bool ghost_pending=false;
    std::unique_ptr<Ghost::Moment> lap_start;
    std::unique_ptr<Shoot> shoot;
    ViewPose last_pose;
    std::unique_ptr<BestShots> best_page;
    size_t next_mark=0;
    bool thumbnail=false;
    void camera(const Shoot::ExposurePair* best=nullptr) {
        if(sound)sound->pause(true);
        if(trace_ui())LOG_INFO("TT viewfinder %s tick=%u",best?"best":offer.develop?"film":offer.theater?"theater":
                               offer.photo?"photo ride":"replay",race->field.steps);
        quiet();
        auto render=[this](Ui& ui,SDL_FRect dst,const Exposure& capture) {
            draw(ui,0,dst,false,&capture);
        };
        shoot=std::make_unique<Shoot>(host,hud.hud(),offer,*race,riders,*scene,playback?playback->target():0,
                                      best?best->pose:last_pose,cameras,render,best);
    }
    bool show_ghost=true;
    void set_ghost(std::shared_ptr<const RideLog> saved,const Ghost::Moment* start=nullptr) {
        ghost_loading.reset();
        ghost_pending=false;
        const bool attached=saved && offer.replay==saved && saved->replay_ghost;
        const bool enabled=(!offer.replay || attached) && !offer.demo && saved && saved->compatible(offer) &&
                           saved->same_signs(offer,race->rules.signs);
        try {
            if(!enabled) {ghost.reset();return;}
            if(!ghost || !ghost->restart(*saved))
                ghost=std::make_unique<Ghost>(host,*db,*scene,saved,*race,start);
            ghost_pending=!ghost->prepare(0);
            if(trace_ui())LOG_INFO("TT ghost approach first=%zu held=%zu ready=%d",saved->first,
                saved->countdown.size(),int(!ghost_pending));
        } catch(const std::exception& ex) {
            ghost.reset();
            LOG_WARN("Ghost playback: %s",ex.what());
        }
    }
    void prepare_ghost(gt3r::u32 budget) {
        if(!ghost_pending)return;
        try {
            ghost_pending=!ghost->prepare(budget);
            if(!ghost_pending && trace_ui())LOG_INFO("TT ghost ready before release tick=%u",race->field.steps);
        } catch(const std::exception& ex) {
            ghost.reset();
            ghost_pending=false;
            LOG_WARN("Ghost approach: %s",ex.what());
        }
    }
    gt3r::u8 rejoined=0;
    bool published=false;
    void keep(bool retry=false) {
        if(!recording || !offer.keep || recording->steps.empty() || published)return;
        offer.keep(recording,!retry && race->can_replay());
        published=true;
    }
    void after_results() {
        keep();
        if(!recording || recording->steps.empty() || race->entries[0].failed ||
              !(offer.mode==Mode::Single || offer.mode==Mode::Duel || offer.mode==Mode::Championship || offer.split() || offer.photo))return leave();
        // Playback restarts the field. Sample the finished ride before
        // the reset, just as the non-replay path does in leave().
        if(offer.measure && !offer.demo)offer.measure(RidePlan::distance(*race));
        save_preferences(true);
        offer.replay=recording;
        restart();
    }
    std::vector<std::unique_ptr<BikeVisual>> riders;
    RaceEffects effects;
    std::array<std::unique_ptr<render::View3D>,2> views;
    render::DetailPlan detail_plan;
    std::array<Controls,2> controls;
    std::shared_ptr<gt4r::GameOptions> devices;
    bool editing_controls=false,photo_pause=true;
    void refresh_controls(bool initial=false) {
        photo_pause=gt3r::to_lower(host.config().get("replays","gt4_photo_pause").value_or("on"))!="off";
        // 37AAC4 and 33E9DC select the live options port by player.
        // A preview can outlive the quick menu's visit to Options.
        if(!devices || (offer.game && devices->state()!=offer.game))
            devices=pad_options(host,offer.game);
        for(int i=0;i<players();++i) {
            const auto port=devices->port(i);
            auto& c=controls[i];
            c.wheel=ctl::WheelSettings::load(host.config());
            c.output=ctl::FeedbackOptions::from(port,c.wheel.wheel);
            c.load(host);
            // RaceBase::vf49 and RaceSplitBattleBase::vf49. Replay
            // mode has a separate director and never restores this view.
            if(initial && !offer.replay && !offer.demo) {
                const int id=tt::options::camera_id(*devices->state(),i);
                c.restore(host.config(),i,id);
            }
        }
    }
    void commit_options() {
        devices->changed();
        const auto error=devices->close();
        if(!error.empty())LOG_WARN("TT options: %s",error.c_str());
        offer.settings=menu::settings_of(*devices->state());
    }
    void save_preferences(bool leaving=false) {
        if(!devices || offer.demo || offer.develop || offer.best_shot)return;
        auto& g=*devices->state();
        bool changed=tt::options::store_picture(g,bool(offer.replay),hud.picture.v);
        // 33B260 and 33F128 skip both writes for replay modes.
        if(leaving && !offer.replay && !editor) {
            bool saved=false;
            for(int i=0;i<players();++i) {
                if(controls[i].camera<3)changed|=tt::options::store_camera(g,i,controls[i].id());
                saved|=controls[i].remember(host.config(),i,tt::options::camera_id(g,i));
            }
            if(saved)host.save_config();
        }
        if(changed)commit_options();
    }
    std::array<std::unique_ptr<render::View3D>,2> mirrors;
    std::unique_ptr<Editor> editor;
    float ui_width=640;
    bool side_by_side() const {
        return host.video().split_side_by_side && gt4r::game_area::side()>106.f;
    }
    double roll_time=0;
    Editor::Scene editor_scene() const {
        Editor::Scene s;
        s.frame={0,0,ui_width,float(Ui::kHeight)};
        auto r=inset(editor->camera(),{0,0,ui_width,float(Ui::kHeight)});
        s.mirror={r.x,r.y,r.w,r.h};
        s.pivot={0,-.58f,.17f};
        s.min_y=-1.1f;
        return s;
    }
    void edit_camera(App& app,double dt) {
        switch(editor->update(app.menu(),app.menu_pad(),editor_scene(),dt)) {
        case Editor::Result::Cancel: return app.pop();
        case Editor::Result::Save: {
            auto cams=gt3r::race::load_custom_cameras(app.config());
            const auto& c=editor->camera();
            auto i=std::find_if(cams.begin(),cams.end(),[&](const Camera& old){return old.id==c.id;});
            if(i==cams.end())cams.push_back(c);
            else *i=c;
            gt3r::race::save_custom_cameras(app.config(),cams);
            app.save_config();
            return app.pop();
        }
        case Editor::Result::None: break;
        }
        roll_time+=dt;
        auto& bike=race->field.bikes[0];
        const float bank=editor->rocking()?.13f*float(std::sin(roll_time*2.8)):0;
        if(bike.state.get(0x58c)!=bank) {
            bike.state.put(0x58c,bank);
            race->place_rider(0);
            riders[0]->update(*race,0,true);
        }
    }
    std::vector<const Bike*> list;
    std::array<gt4r::sim::Equipment,tt::race::kMaxField> equipment;
    std::vector<int> paint;
    Instruments hud;
    std::unique_ptr<Results> results;
    double end_time=0;
    gt3r::u32 test_edges=0;
    bool test_retry=false;
    render::DrawOptions light;
    Items items,environment;
    std::unique_ptr<TrackView> track_view;
    std::array<gt3r::race::SceneryFade,2> fade;
    PageRows rows;
    gt4r::PageQuestion save_retry;
    double accumulated=0;
    int count=0,frame=0;
    bool visible=true,first=true;
    Stage stage=Stage::Count,prior=Stage::Ride;
    std::string title,result_label,save_error;
    tour::Award prize;
    bool submitted=false;
    // All participants simulate the host's grid, but one local device,
    // camera and sound listener follow our own seat, even as player six.
    int players()const{return offer.online?1:race->rules.players;}
    int seat(int port)const{return offer.online?offer.online->local:port;}
    bool playing()const{return stage==Stage::Count || stage==Stage::Ride;}
    void quiet() {
        for(int i=0;i<players();++i)controls[i].feedback.stop(host.input(),i);
    }
    int ride_camera(int p) const {
        return shots()?shots()->camera():controls[p].id();
    }
    bool look_back(int p) const {
        return shots()?shots()->rear():!playback && controls[p].rear;
    }
    void update_views(bool reset) {
        auto* directed=shots();
        if(reset) {
            mounted.reset(!cameras.marks.empty(),camera_seed);
            recovery={};
        }
        // The simulation clock also runs while seeking through the start.
        // Each opening tick takes one manager draw and no mounted draws.
        const bool path=tt::view::OnBoard::opening(opening.camera_ticks,bool(playback),
                                                  race->held_ticks+race->field.steps);
        const bool course=directed && directed->begin_view_step(cameras,reset,path);
        if(path)mounted.random.step();
        if(reset) {
            // 33B0F0 attaches the port after the first update. With no
            // countdown, even a live ride first selects a course shot.
            if(!path && !directed) {
                mounted.random.step();
                for(int p=0;p<(offer.halves()?2:1);++p) {
                    const auto& b=race->field.bikes[seat(p)];
                    const auto state=b.state.read();
                    tt::view::CourseCamera initial;
                    initial.step(cameras,state,{b.points},state.half(0x4cc)+int(race->rules.practice),
                                 race->field.length,mounted.random);
                }
            }
            return;
        }
        for(int p=0;p<(offer.halves()?2:1);++p) {
            const int target=directed?directed->target():seat(p);
            const auto& b=race->field.bikes[target];
            const auto side=directed || playback?0u:controls[p].previous;
            const int id=ride_camera(p);
            const auto state=b.state.read();
            const bool fall=!path && !directed && !playback && recovery[p].recovery(mounted,p,cameras,state,
                {b.points},state.half(0x4cc)+int(race->rules.practice),race->field.length);
            if(!path && !course && !fall)
                mounted.step(p,state,b.view.read(),id,look_back(p),
                             side&ctl::RaceInput::kLeftView,side&ctl::RaceInput::kRightView,
                             !directed && !playback && controls[p].changed);
            static const bool trace=std::getenv("TTR_TRACE_CAMERA")!=nullptr;
            if(trace) {
                if(fall) {
                    const auto& q=recovery[p];
                    LOG_INFO("TT fall camera slot=%d tick=%u counter=%d cut=%d lens=%08x focus=%08x",
                             p,race->field.steps,state.half(0x69e),q.cut(),q.lens.bits,q.focus.bits);
                }
                const auto& f=mounted.filters[p];
                LOG_INFO("TT camera slot=%d view=%d tick=%u subject=%d seed=%08x steer=%08x shake=%08x tuck=%08x",
                         p,id,race->field.steps,target,mounted.random.s,f.steering.position.bits,
                         f.wobble[0].position.bits,f.tuck.position.bits);
                if(playback && race->field.steps && race->field.steps<=62)
                    LOG_INFO("TT replay opening slot=%d tick=%u active=%d clip=%d",
                             p,race->field.steps,opening.cameras[p].active(),opening.cameras[p].clip());
            }
        }
    }
    void refresh(bool all=false) {
        for(size_t i=0;i<list.size();++i)riders[i]->update(*race,i,all || race->entries[i].relocated);
        update_views(all);
        if(all)effects.reset(offer.halves());
        else effects.step(*race,riders);
    }
    void restart() {
        quiet();
        replay_quit=false;
        hud.resume();
        results.reset();
        end_time=0;
        test_edges=0;
        test_retry=false;
        sound.reset();
        sound_ready=false;
        song_hold_={};
        song_shown_=0;
        last_heard=0;
        sources={};
        for(auto& listener:listeners)listener.motion.reset();
        accumulated=0;
        first=true;
        // 4B2B38 / 5357E8. Project races use the menu's program
        // generator. A direct launcher ride has no active project.
        const auto project=offer.random.lock();
        static gt4r::ProgramRandom launcher{0x12345678,true};
        auto& random=project?*project:launcher;
        if(race->rules.signal) {
            const auto* saved=restoring?&restoring->inputs.plan:offer.replay?&offer.replay->plan:nullptr;
            offer.start_signs(random,tt::menu_draw::timer(),saved,offer.demo);
            race->rules.pattern=offer.signs;
        }
        camera_seed=tt::view::OnBoard::session_seed(random,tt::menu_draw::timer());
        // 1141A4 and 114B30 route Retry back through command 1.
        // Both copy the current controls (10AF68, 10B070) before
        // starting. Battle loops to 10A688 with the existing entries.
        auto& game=*devices->state();
        if(offer.online) {
            for(size_t i=0;i<list.size();++i)offer.online->prepare(race->field.bikes[i].start,i);
        } else {
            if(!offer.replay)attempt_controls(offer,game,offer.demo);
            race->rules.active_steering=offer.active_steering;
            race->rules.steering_type=offer.steering_type;
            race->rules.strict_judgment=offer.strict_judgment;
            for(int i=0;i<players();++i)offer.controls(race->field.bikes[i].start,i);
        }
        race->rules.playback=bool(offer.replay);
        race->rules.school_preview=offer.school_preview;
        if(offer.mode==Mode::License) {
            if(!offer.replay && (offer.ghost || (recording && recording->has_lap())))offer.school_ghost_slot=true;
            race->rules.school_ghost_slot=offer.school_ghost_slot;
        }
        if(offer.replay)offer.replay->begin_playback(*race);
        else race->begin(offer.demo);
        if(!offer.replay && !offer.photo && recording && recording->has_lap() && (offer.timed() || offer.mode==Mode::License)
           && (!offer.settings || offer.settings->ghost) && (!offer.ghost || recording->best<offer.ghost->best))
            offer.ghost=recording;
        recording.reset();
        playback.reset();
        preview_shots.reset();
        preview_paused=false;
        rejoined=0;
        published=false;
        offer.settings=menu::settings_of(game);
        hud.setup(offer);
        if(trace_ui()) {
            const auto& v=hud.picture.v;
            const char* mode=offer.demo?"demo":offer.replay?"replay":"race";
            LOG_INFO("TT picture %s %d %d %d %d",mode,v[0],v[1],v[2],v[3]);
            const auto& riding=race->pose(0).riding;
            LOG_INFO("TT form %s type=%d height=%d roll=%.1f seat=%.3f suit=%s helmet=%s plate=%d",
                     mode,riding.form.type,riding.height,riding.form.lean,riding.form.seat,
                     offer.gear.suit.c_str(),offer.gear.helmet.c_str(),offer.plates[0]);
            for(size_t i=0;i<list.size();++i) {
                const auto& eq=equipment[i];
                LOG_INFO("TT entry %s slot=%d bike=%s paint=%d preload=%d/%d tires=%u/%u number=%d",
                         mode,int(i),list[i]->model.c_str(),int(eq.b(0x18)),int(eq.b(PreloadFront)),int(eq.b(PreloadRear)),
                         unsigned(eq.part(sim::Equipment::FrontTire)),unsigned(eq.part(sim::Equipment::RearTire)),
                         int(eq.b(NumberPlate)));
                if(offer.championship)LOG_INFO("TT championship start=%d slot=%d bike=%s",
                                              race->entries.at(i).place,int(i),list[i]->label.c_str());
            }
        }
        const bool timed_arcade=!offer.online && !offer.replay && !offer.demo &&
            (offer.mode==Mode::Single || offer.mode==Mode::Duel || offer.mode==Mode::TimeTrial);
        arcade_limit=restoring?restoring->limit:timed_arcade?game.option_int("arcade_time_limit"):0;
        race->timer.arm(arcade_limit);
        if(!race->timer.enabled)arcade_limit=0;
        // 37128C hands the option at user+1780 to the license scene.
        if(offer.mode==Mode::License)offer.line=game.option_int("display_license_bestline",1)!=0;
        scene->set_driving_line(offer.line);
        if(!offer.online && !offer.replay && !offer.demo && !editor) {
            recording=std::make_shared<RideLog>();
            recording->plan=offer;
        }
        best_page.reset();
        thumbnail=false;
        next_mark=0;
        lap_start.reset();
        set_ghost(offer.replay && offer.replay->replay_ghost?offer.replay:offer.ghost);
        submitted=false;
        result_label.clear();
        save_error.clear();
        prize={};
        opening.begin(offer,db->events,*race);
        count=opening.total;
        stage=count?Stage::Count:Stage::Ride;
        frame=0;
        track_view->reset(count/60.f);
        for(auto& f:fade)f.reset();
        for(auto& c:controls) {
            c.keys={};
            c.look={};
        }
        if(offer.replay)playback=std::make_unique<Playback>(*race,offer,riders,effects,mounted,ghost,
            [this](bool reset){update_views(reset);});
        else if(offer.demo && offer.mode==Mode::Championship)
            preview_shots=std::make_unique<ReplayShots>(*race,offer,riders,mounted);
        // The transition can render frame zero before the first input tick.
        if(offer.split() && trace_ui())LOG_INFO("TT Battle replay=%d halves=%d",bool(playback),offer.halves());
        refresh(true);
        if(playback)playback->capture();
        if(offer.online)network=std::make_unique<OnlineRide>(offer,*race,count,hud);
    }
    void mount_field(App& app) {
        auto& gpu=*app.gpu();
        auto& vfs=*app.vfs();
        auto rules=offer.rules(db->events);
        if(offer.online)offer.online->prepare(rules);
        const auto base="crs/"+offer.track;
        riders.clear();
        list.clear();
        paint.clear();
        race=std::make_unique<Session>(scene->road(),scene->section(course::kSlotRunway),required(vfs,base+".ad"),rules);
        race->obstacles(scene->gadgets());
        scene->set_gadget_bodies(&race->bodies);
        light=track_lighting(*scene);
        std::vector<tt::race::RiderSetup> mounts;
        auto add=[&](const std::string& model,bool manual) {
            const auto& info=db->bikes[db->bike(model)];
            auto car=required(vfs,"car/open/"+info.model);
            auto pat=vfs.read("car/open/"+info.model+".pat");
            auto& b=race->field.bikes.emplace_back();
            auto& eq=equipment.at(list.size());
            eq=offer.online?offer.online->seats.at(list.size()).bike.equipment:
                offer.equipment(*app.db(),db->events,info.label,list.size(),offer.demo);
            b.equip(race->rules.race_spec(bike_spec(*app.db(),eq)),car);
            if(int(list.size())>=rules.players)b.start.manual=manual;
            Outfit gear=offer.gear;
            if(!list.empty()) {
                if(!offer.online && offer.rider_gear.at(list.size()-1))gear=*offer.rider_gear.at(list.size()-1);
                else {
                    gear={};
                    static constexpr const char* suits[]{"pdi_0007","pdi_0008","pdi_0009","pdi_0010","pdi_0011","pdi_0012"};
                    gear.suit=suits[list.size()];
                }
            }
            b.start.form=gear.form;
            const auto color=eq.b(0x18);
            const auto number=eq.b(NumberPlate);
            riders.emplace_back(std::make_unique<BikeVisual>(gpu,vfs,gear,car,pat?ByteSpan(*pat):ByteSpan{},color,host.per_pixel_reflections(),scene.get(),false,
                number==0xff?-1:int(number),rules.tandem));
            mounts.push_back({riders.back()->model.rig,riders.back()->human.dimensions(),gear.height});
            list.push_back(&info);
            paint.push_back(color);
        };
        add(offer.model,offer.manual);
        if(!rules.exercise()) {
            if(offer.online) {
                for(size_t i=1;i<offer.online->seats.size();++i)add(offer.online->seats[i].bike.choice.model,false);
            } else if(offer.split())add(offer.second,offer.manual2);
            else if(!offer.timed() || !offer.grid.empty()) {
                if(offer.grid.empty() && offer.opponents>0) {
                    for(auto i:db->opponents(db->bike(offer.model),offer.opponents))offer.grid.push_back(db->bikes[i].model);
                }
                for(const auto& model:offer.grid)if(list.size()<4)add(model,false);
            }
        }
        if(!offer.event.empty() && int(list.size())!=db->events.event(offer.event).data.grid)
            throw FormatError("Incorrect number of riders for this race");
        race->seats(std::move(mounts),fall::recovery_clip(required(vfs,"pit/getupTEST")));
    }
    void start(App& app) {
        app.begin_race_load(offer.track);
        auto& vfs=*app.vfs();
        auto& gpu=*app.gpu();
        gpu.set_ray_tracing(app.effect_settings().rt_mode()>0 || app.device_test_ray_tracing());
        const std::string base="crs/"+offer.track;
        const auto& track=db->tracks[db->track(offer.track)];
        title=track.name;
        auto bytes=required(vfs,base);
        const auto rules=offer.rules(db->events);
        scene=std::make_unique<CourseScene>(gpu,bytes,offer.track,rules.section);
        track_view=std::make_unique<TrackView>(app,*scene,offer.track);
        effects.load(gpu,*scene,offer.split());
        const auto shots=scene->section(48);
        if(gt4r::race::ReplayScript::is_script(shots)) {
            try {scenery=gt4r::race::ReplayScript::parse(shots);}
            catch(const std::exception& e){LOG_WARN("Scenic camera: %s",e.what());}
        }
        scenic.reset(&scenery);
        opening.load(*scene);
        const auto director=scene->section(course::kSlotReplay);
        if(gt4r::race::ReplayScript::is_script(director)) {
            try {cameras=gt4r::race::ReplayScript::parse(director);}
            catch(const std::exception& e){LOG_WARN("Replay camera: %s",e.what());}
        }
        if(!offer.event.empty()) {
            auto line=vfs.read("crs/bestline/"+offer.event);
            if(line && !line->empty())scene->load_driving_line(gpu,*line,offer.event);
        }
        mount_field(app);
        for(int i=0;i<players();++i) {
            views[i]=std::make_unique<render::View3D>(gpu);
        }
        refresh_controls(true);
        hud.prepare(app,scene->section(course::kSlotMiniMap));
        auto logo=app.vfs()->read("piece/crs_logo/"+offer.track+".img");
        if(!logo && offer.track.starts_with("tt_"))logo=app.vfs()->read("piece/crs_logo/"+offer.track.substr(3)+".img");
        if(logo)hud.hud().set_course_logo(*logo);
        restart();
    }

    void start_sound() {
        sound_ready=true;
        auto* system=host.sound();
        if(!system)return;
        try {
            auto mixer=std::make_unique<audio::RaceSound>(*host.vfs(),host.audio().voices(),system->driver(),
                system->library_ptr(),tt::race::sound_tables(),system->streams());
            // Quick Options can change after the preview was created.
            const auto& game=*devices->state();
            const auto levels=audio::race_sound_options(game.options);
            system->set_mono(levels.mode==audio::OutputMode::Mono);
            mixer->set_options(levels);
            auto& music=host.your_music();
            auto playlist=tt::race::music_playlist(game,music.list_position());
            std::vector<int> enabled;
            if(playlist)for(size_t i=0;i<playlist->rows().size();++i)
                if(playlist->rows()[i].enabled)enabled.push_back(int(i));
            mixer->set_playlist(playlist);
            mixer->set_your_music(&music,!offer.demo);
            host.measure_disc_music(enabled);
            // 36ACA8 reads the entrant's installed engine and muffler.
            for(size_t i=0;i<list.size();++i)
                mixer->add_car(*host.db(),list[i]->label,&equipment[i]);
            const auto rn=scene->section(course::kSlotRunway);
            mixer->set_course(scene->section(course::kSlotSound),std::make_shared<const course::Runway>(scene->road()),
                tt::race::wheel_sounds(gt3r::rd32(rn,0x94),gt3r::rd32(rn,0x98)));
            const auto kind=tt::race::music_kind(offer,db->events);
            system->menu().stop_music();
            mixer->begin_run(kind,int(opening.type),playback!=nullptr,offer.demo && !playback);
            sound=std::move(mixer);
        } catch(const std::exception& ex) { LOG_WARN("Race audio: %s",ex.what()); }
    }
    struct Shot {
        ViewPose pose;
        const Camera* custom=nullptr;
        int target=0,camera=0,mode=0;
        bool intro=false,course=false,cut=false,rear=false;
        float look=0;
    };
    // Use one selection path for the renderer and the sound step. The
    // latter runs at 60 Hz even when several steps precede a single draw.
    Shot view(int p,bool preview=false,bool photo=false) {
        Shot shot;
        const auto* directed=shots();
        shot.target=directed && !preview?directed->target():seat(p);
        const auto& bike=race->field.bikes[shot.target];
        if(results && results->orbit() && !preview && !photo) {
            const auto ticks=race->field.steps-race->result_step;
            shot.pose=tt::race::TestBoard::camera({bike.state.read()},ticks);
            shot.camera=-1;
            shot.mode=2;
            shot.cut=!ticks;
            return shot;
        }
        if(!preview && !editor && !directed && !playback && recovery[p].record()) {
            shot.course=true;
            shot.cut=recovery[p].cut();
            shot.camera=-1;
            shot.mode=3;
            shot.pose=recovery[p].pose();
            return shot;
        }
        shot.camera=ride_camera(p);
        shot.rear=look_back(p);
        shot.custom=editor?&editor->camera():playback || directed?nullptr:controls[p].selected();
        const float look=editor || directed || playback || shot.rear || photo || preview?0.f:controls[p].look.yaw;
        if(shot.custom) {
            const auto& c=*shot.custom;
            shot.pose=custom_pose(bike,c,shot.rear,look);
            shot.look=(c.yaw+(shot.rear?180.f:0))*std::numbers::pi_v<float>/180+look;
            shot.mode=c.mount==Camera::Mount::Follow?2:0;
            if(c.mount==Camera::Mount::Incar || c.mount==Camera::Mount::Hood)shot.camera=6;
        } else {
            auto mount=riders[shot.target]->camera(bike,race->field.ground,shot.camera,shot.rear,mounted.filters.at(p),look,
                                                  directed || playback || offer.demo || controls[p].shake);
            shot.pose=mount.pose;
            shot.look=mount.look;
            shot.mode=mount.sound_mode;
        }
        if(preview) {
            if(scenic.pose(shot.pose)){
                shot.pose.near=gt4r::race::lens_near(shot.pose.fov);
                shot.pose.fov=gt4r::race::shown_angle(shot.pose.fov);
            }
        } else {
            shot.intro=!editor && !photo && opening.pose(shot.pose,p);
            shot.course=!shot.intro && directed && directed->pose(shot.pose);
            if(shot.intro || shot.course) {
                // REP4 uses CameraDesigner (325BD8). Dive can also use
                // AutoFix or a motorcycle mount, with their own mix.
                shot.camera=shot.course?directed->shot_camera():-1;
                shot.mode=shot.course?directed->sound_mode():3;
                shot.look=shot.course?directed->sound_look():0;
                shot.rear=shot.course && directed->shot_rear();
                shot.cut=shot.course && directed->cut_shot();
            }
        }
        return shot;
    }
    void board_sounds() {
        if(!race->rules.challenge)return;
        const auto& board=race->entries.front().board;
        // 351BF8. The normal replay and demo masks omit the time
        // display. The replay with instruments uses the player's choice.
        const bool times=visible && !offer.demo && (!playback || playback->shows_instruments()) &&
                         (!offer.settings || offer.settings->display.time);
        for(auto tone:board.tones(times))if(auto name=timing::ChallengeBoard::effect(tone)) {
            if(sound)sound->board_effect(name);
            if(trace_ui())LOG_INFO("TT board tick=%u effect=%s order=[%s] value=[%s] replay=%d",
                race->field.steps,name,board.order.c_str(),board.value.c_str(),int(bool(playback)));
        }
    }
    void mix() {
        if(!sound)return;
        RaceTimer timer{gt3r::hitch::work.sound_ms};
        std::array<audio::CarSoundState,tt::race::kMaxField> states;
        const bool split=offer.halves();
        for(size_t i=0;i<list.size();++i) {
            // RacePS2Base::vf75 and 36B7F4 use the current live target.
            const bool target=!playback && !offer.demo && (i==size_t(seat(0)) || (split && i==1));
            states[i]=sources[i].step(race->field.bikes[i],race->entries[i],target,effects.heard(i));
        }
        const auto steps=race->field.steps;
        auto hear=[&](int p){
            auto shot=view(p);
            const audio::CameraVelocity::View key{shot.target,shot.mode,shot.camera,shot.rear,
                shot.course?(shots()?shots()->shot_kind():1):0,shot.intro?opening.cameras[p].clip():-1,shot.custom?shot.custom->id:0,shot.intro};
            const bool cut=shot.cut || steps>last_heard+1 || steps<last_heard || race->entries[shot.target].relocated;
            auto audible=std::span(states).first(list.size());
            if(split)audible=audible.subspan(p,1);
            return listeners[p].step(shot.pose,shot.mode,shot.look,key,cut,audible);
        };
        if(split)sound->set_more_cameras({hear(1)});
        auto receiver=hear(0);
        last_heard=steps;
        sound->set_dive(shots() && shots()->is_dive());
        sound->update(std::span(states).first(list.size()),receiver,shots()?shots()->target():seat(0));
    }

    void store_result(bool retired=false) {
        if(submitted || offer.demo || playback || !offer.record)return;
        // 1102BC tests the best-lap recording before touching Free Run's ranking.
        if(offer.mode==Mode::Free && !offer.photo && offer.grid.empty() &&
           (!recording || !recording->has_lap()))return;
        const auto result=offer.result(*race,list.front()->label,retired);
        if(!result)return;
        try {
            prize=offer.record(*result);
            submitted=true;
            save_error.clear();
        }catch(const std::exception& ex){save_error=ex.what();}
    }

    // The engine compares GPU settings over repeated passes of a five
    // second section. Capture its exact boundary, including CPU riders,
    // even on a frame which advances more than one simulation tick.
    void device_frame(App& app,double dt) {
        using Runner=gt3r::render::device_test::Runner;
        const auto begin=SDL_GetTicksNS();
        accumulated+=dt*60;
        const int steps=int(accumulated);
        accumulated-=steps;
        std::array<PadFrame,1> input{};
        input[0].flags=7;
        input[0].kind=3;
        input[0].throttle=4096;
        for(int n=0;n<steps;++n) {
            ++frame;
            track_view->advance(1.f/60);
            race->tick(input);
            refresh();
            if(!test_section && race->field.steps==Runner::kLeadSteps)test_section=race->capture();
        }
        app.device_test_race({int(race->field.steps),steps,double(SDL_GetTicksNS()-begin)/1e6});
    }

    void end_suspended_run() {
        if(resumed_file)SuspendedRace::remove_if_current(host,*resumed_file);
        resumed_file.reset();
    }
    void finish() {
        end_suspended_run();
        stage=Stage::Finished;
        rows.selected=0;
        quiet();
        store_result();
        const auto& r=race->rules;
        const auto& e=race->entries[0];
        if(save_error.empty() && !offer.demo) {
            try {results=std::make_unique<Results>(host,hud.hud(),*race,offer,list);}
            catch(const std::exception& ex){LOG_WARN("Results: %s",ex.what());}
        }
        const bool test=results && results->is_test();
        if(test) {
            if(results->test_exit(test_buttons()))race->timer.fade.start(1);
            if(trace_ui())LOG_INFO("TT test board code=%d grade=%d movie=%d orbit=%d tick=%u",e.test_code,
                results->grade(),int(results->has_movie()),int(results->orbit()),race->field.steps);
        }
        if(sound) {
            if(!test)sound->stop();
            else if(offer.mode==Mode::Challenge)sound->fade(0,1);
            // Live ResultLicense (380538/380780) owns the grade cue.
            // License replay uses 3723E0. Challenge reads R+88 directly.
            if(offer.mode==Mode::License && !offer.demo && !playback)
                sound->license_result(test?results->grade():3);
            else sound->finish(e.test_code);
        }
        if(offer.demo && offer.mode==Mode::License && trace_ui())
            LOG_INFO("TT school guide %s code=%d scored=%d failed=%d",offer.event.c_str(),e.test_code,
                     int(e.scored),int(e.failed));
        if(offer.demo)result_label="Demonstration";
        else if(e.failed)result_label=e.fault.empty()?"Failed":e.fault;
        else if(r.targets[2])result_label=std::array<std::string,4>{"Outside target","Bronze","Silver","Gold"}[
            db->events.event(offer.event).medal(race->result_time())];
        else if(r.pursuit())result_label=race->winner==0?"Challenge won":"Challenge lost";
        else if(prize.overall)result_label="Championship place "+std::to_string(prize.overall);
        else if(!prize.points.empty())result_label="Series points   "+std::to_string(prize.points[0]);
        else if(!offer.split() && e.place==1)result_label="Victory";
        if(trace_ui())LOG_INFO("TT result %s ms=%u place=%d %s saved=%d",offer.event.c_str(),
            unsigned(race->result_time()),e.place,result_label.c_str(),submitted);
    }
    gt3r::u32 test_buttons()const {
        const auto& m=host.menu();
        return ((m.pressed(PadButton::Cross) || m.pressed(PadButton::Circle))?0x10:0) |
               ((m.pressed(PadButton::Square) || m.pressed(PadButton::Triangle))?0x20:0) |
               (m.pressed(PadButton::Start)?0x40:0);
    }
    void test_runout(double dt) {
        auto& fade=race->timer.fade;
        if(!fade.active()) {
            // EXIT_MENU selects a half-second transition (37FE4C).
            const auto choice=results->step(dt);
            if(!choice.empty()) {
                test_retry=choice=="retry";
                fade.start();
            }
        }
        test_edges|=test_buttons();
        accumulated+=dt*60;
        while(accumulated>=1) {
            accumulated-=1;
            fade.step();
            if(fade.done()) {
                if(trace_ui())LOG_INFO("TT test exit retry=%d tick=%u recorded=%zu",int(test_retry),
                    race->field.steps,recording?recording->steps.size():size_t(0));
                if(test_retry) {
                    // 11434C saves the best run before 1141A4 loops to Start.
                    if(offer.mode==Mode::License)keep(true);
                    return restart();
                }
                return after_results();
            }
            ++frame;
            track_view->advance(1.f/60);
            // The conductor has already handed control to the end
            // driver. Keep recording its motion but freeze the score.
            if(recording)recording->record(*race,{});
            else race->tick({});
            if(ghost)ghost->step(*race,false,recording.get());
            refresh();
            mix();
            if(results->test_exit(std::exchange(test_edges,0u)))fade.start(1);
        }
    }
    // 10A688..10A6E8 calls vf105 in live mode, then in replay mode.
    // A Retry from either visit returns to the live starting grid.
    void retry() {
        end_suspended_run();
        save_preferences();
        if(offer.split() && playback)offer.replay.reset();
        restart();
    }
    void exit_pause() {
        // 112EE0 runs Photo Ride in mode 0. The same course then
        // receives PhotoPause and plays its recording (112F40, mode 2).
        if((offer.split() || offer.photo) && !playback && recording)return after_results();
        leave(true);
    }
    void leave(bool quit=false) {
        end_suspended_run();
        if(offer.theater && offer.game) {
            offer.game->menu_result=quit?"terminate":"";
            if(trace_ui())LOG_INFO("TT theater end=%d",quit?2:0);
        }
        save_preferences(true);
        if(offer.qualify) {
            const auto laps=RidePlan::qualifying_laps(*race);
            offer.qualify(laps);
        } else if(stage==Stage::Paused && (offer.timed() || offer.mode==Mode::Championship)) {
            // 10EF6C, 11243C and 112AB8 count a confirmed retirement.
            // Remaining bikes move up, the player receives no points.
            store_result(offer.mode==Mode::Championship);
            if(!save_error.empty()) {
                // The pause movie retains EXIT_MENU. Consume it once even
                // if the card was unavailable, or every frame will try
                // the same write. Cancel returns to a fresh pause menu.
                LOG_WARN("TT save blocked at tick=%u retired=%d: %s",race->field.steps,
                         offer.mode==Mode::Championship,save_error.c_str());
                const auto why=Ui::elide(save_error,344);
                save_error.clear();
                hud.resume();
                open_pause_menu();
                save_retry.ask("Could not save the ride",{why,"The race is still paused."},
                               "Retry save","Back to pause",[this,quit]{leave(quit);});
                return;
            }
        }
        if(!playback && !offer.demo && offer.measure)offer.measure(RidePlan::distance(*race));
        if(!playback && (stage==Stage::Finished || offer.timed() || submitted || race->rules.disqualify))keep();
        quiet();
        shutting=true;
        host.pop();
    }
    void resume(){
        for(auto& c:controls)c.load(host);
        if(sound)sound->pause(false);
        hud.resume();
        save_preferences();
        stage=prior;accumulated=0;
    }
    void pause() {
        if(!playing())return;
        quiet();
        if(sound)sound->pause(true);
        prior=stage;
        stage=Stage::Paused;
        open_pause_menu();
    }
    void open_pause_menu() {
        pause_song_hold_={};
        rows.selected=0;
        try{hud.open_pause(host,offer);}
        catch(const std::exception& ex){LOG_WARN("Pause: %s",ex.what());}
    }
    bool can_suspend() const {
        return prior==Stage::Ride && recording && !recording->steps.empty() && !race->done &&
               !offer.record && !offer.measure && !offer.qualify && !race->timer.fade.active() &&
               SuspendedRace::supports(offer) && race->field.steps==recording->steps.size();
    }
    void suspend_run() {
        const auto prompt=SuspendedRace::exists(host)?"Replace the suspended race for this disc?":
                                                       "Resume later from the R-Spec menu.";
        save_retry.ask("Suspend and exit?",{title,prompt},"Suspend","Cancel",[this]{
            try {
                recording->plan.line=offer.line;
                SuspendedRace::save(host,db->events,*recording,*race,arcade_limit,visible);
            } catch(const std::exception& e) {
                LOG_WARN("TT suspend failed: %s",e.what());
                save_retry.ask("Could not suspend",{Ui::elide(e.what(),344),"The race is still paused."},
                               "Try again","Back",[this]{suspend_run();});
                return;
            }
            if(trace_ui())LOG_INFO("TT suspended %s tick=%u",offer.track.c_str(),race->field.steps);
            // No retirement, award or result. Keep the new slot even
            // when this race was itself opened from an older save.
            save_preferences(true);
            quiet();
            shutting=true;
            host.pop();
        });
    }
    void restore_run(App& app) {
        if(app.menu().pressed(PadButton::Triangle))return app.pop();
        try {
            if(!recording || restoring->inputs.countdown.size()!=size_t(count))
                throw FormatError("Incompatible suspended race start.");
            if(!restoring->restore(*race,*recording,96))return;
            frame=int(race->field.steps)+count;
            count=0;
            opening.seek(race->field.steps);
            track_view->reset(0);
            track_view->advance(frame/60.f);
            visible=restoring->visible;
            stage=Stage::Ride;
            first=false;
            accumulated=0;
            refresh(true);
            resumed_file=restoring->file_id;
            restoring.reset();
            if(trace_ui())LOG_INFO("TT resumed %s tick=%u",offer.track.c_str(),race->field.steps);
            pause();
        } catch(const std::exception& e) {
            LOG_WARN("TT resume failed: %s",e.what());
            save_retry.ask("Cannot resume",{Ui::elide(e.what(),344),"Your save is unchanged."},
                           "Retry","Back",[this]{restart();},[this]{host.pop();});
        }
    }
    void menu() {
        rows.rows.clear();
        if(stage==Stage::Paused) {
            rows.action("Continue","","resume",[this]{resume();});
            if(!race->rules.disqualify)rows.action("Return to track","","rejoin",[this]{
                for(int i=0;i<players();++i) {
                    race->reset(i);
                    rejoined|=gt3r::u8(1<<i);
                    riders[i]->update(*race,i,true);
                }
                resume();
            });
            if(scene->has_driving_line())rows.choice("Riding line",{"Off","On"},offer.line,[this](size_t i){
                offer.line=i!=0;
                scene->set_driving_line(offer.line);
            });
            rows.choice("Race display",{"Off","On"},visible,[this](size_t i){visible=i!=0;});
            rows.choice("Speed",{"mph","km/h"},hud.metric,[this](size_t i){
                hud.metric=i!=0;
                devices->state()->options["unit_velocity"]=std::string(i?"KMPH":"MPH");
                commit_options();
            });
            for(int i=0;i<players();++i)
                rows.choice(players()==1?"Camera":i?"P2 camera":"P1 camera",
                    controls[i].names,controls[i].camera,
                    [this,i](size_t k){controls[i].camera=int(k);});
            for(int i=0;i<players();++i)
                rows.action(players()==1?"Controls":i?"P2 controls":"P1 controls","","configure",[this,i]{
                    editing_controls=true;
                    host.push(make_controls_screen(host,i,true,ControlsSection::Top,devices));
                });
            rows.action("Settings","","open",[this]{
                editing_controls=true;
                host.push(make_game_settings_screen(host,devices));
            });
        }
        if(!save_error.empty())rows.action("Retry save","","save",[this]{store_result();});
        if(stage==Stage::Finished) {
            rows.action(offer.championship?"Next round":"Continue","","return",[this]{after_results();});
        }
        if(offer.can_restart() && (stage!=Stage::Finished || !offer.championship))
            rows.action("Restart","","ride again",[this]{retry();});
        if(stage==Stage::Paused && can_suspend())
            rows.action("Suspend and exit","","save race",[this]{suspend_run();});
        if(stage==Stage::Paused)rows.action("Exit","","back",[this]{exit_pause();});
    }
    void best_shots(App& app,double dt) {
        if(!best_page) {
            best_page=std::make_unique<BestShots>(app);
            next_mark=std::lower_bound(cameras.marks.begin(),cameras.marks.end(),playback->distance(cameras))-cameras.marks.begin();
        }
        best_page->update(app,dt);
        if(best_page->done())return leave();
        if(auto* selected=best_page->selection())return camera(selected);
        if(!best_page->scanning() || thumbnail)return;
        // 183BB8 advances the replay at most ten steps per menu frame.
        // 37C6A0 compares strictly. Several marks crossed in one step
        // still make only one photo. A mark already passed is not repeated.
        for(int i=0;i<10;++i) {
            if(next_mark>=cameras.marks.size() || playback->over()) {
                best_page->complete();
                return;
            }
            // The replay opening lasts one second beyond the hold.
            // Keep its clock moving when the rider leaves the line.
            opening.step();
            track_view->advance(1.f/60);
            if(count>0){
                --count;
                if(offer.replay->play_hold(*race))refresh();
                if(!count)stage=Stage::Ride;
            } else {
                if(!playback->step())return best_page->complete();
                playback->position(cameras);
            }
            const auto d=playback->distance(cameras);
            if(d<=cameras.marks[next_mark])continue;
            while(next_mark<cameras.marks.size() && cameras.marks[next_mark]<d)++next_mark;
            if(trace_ui())LOG_INFO("TT Best Shot mark=%zu tick=%u",next_mark,playback->frame());
            thumbnail=true;
            break;
        }
    }

    void step(App& app) {
        RaceTimer timer{gt3r::hitch::work.steps_ms};
        if((playback || preview_shots) && race->timer.fade.active()) {
            race->timer.fade.step();
            if(replay_quit && race->timer.fade.done())return leave(true);
            if(playback && replay_quit && (playback->paused() || playback->over()))return;
        }
        ++frame;
        if(frame==1 && trace_ui())LOG_INFO("TT %s %s %s slots=%zu hold=%d ghost=%d",
            playback?"playback":offer.demo?"demo":"ride",offer.track.c_str(),offer.model.c_str(),list.size(),count,ghost?1:0);
        if(!sound_ready)start_sound();
        if(auto* camera=shots())camera->music_step(*host.vfs(),sound?sound->report().music:std::string{},playback && playback->quiet());
        std::array<PadFrame,2> pads{};
        if(!playback)for(int i=0;i<players();++i) {
            if(!preview_shots && !(network && network->menu()))
                pads[i]=controls[i].read(app,i,recovery[i].record()!=nullptr);
            static const bool trace_input=std::getenv("TTR_TRACE_INPUT")!=nullptr;
            if(trace_input && (!preview_shots || frame==1)) {
                if(frame==1) {
                    const auto& start=race->field.bikes[seat(i)].start;
                    if(!i && race->rules.signal)
                        LOG_INFO("TT signals count=%d pattern=%d",race->rules.signs,race->rules.pattern);
                    if(!i)LOG_INFO("TT rules laps=%d standing=%d strict=%d active=%u contact=%d paint=%d",
                                   race->rules.laps,int(race->rules.standing),int(race->rules.strict_judgment),
                                   race->rules.active_steering,race->rules.penalty_seconds,paint.at(seat(i)));
                    if(offer.quick_tune() || offer.split()) {
                        const auto& a=offer.arcade;
                        const auto& p=race->field.bikes[seat(i)].params;
                        LOG_INFO("TT setup slot=%d tires=%d/%d grid=%d power=%d weight=%d speed=%d form=%d bike_kg=%d mass=%.3f",
                                 i,i?a.other:a.front,i?a.other:a.rear,a.other,i?0:a.power,i?0:a.weight,i?0:a.speed,
                                 start.form.type,int(p.h(0x1094)),p.f(0x48).host());
                    }
                    LOG_INFO("TT display slot=%d view=%d metric=%d line=%d",i,controls[i].id(),int(hud.metric),
                             int(offer.line && scene->has_driving_line()));
                    LOG_INFO("TT controls slot=%d separate=%d auto_tuck=%d rumble=%d manual=%d steering=%d",i,int(start.separate),
                             int(start.auto_tuck),int(controls[i].output.vibration),int(start.manual),int(race->field.bikes[seat(i)].state.bytes[0x463]));
                }
                const auto& p=pads[i];
                LOG_INFO("TT input tick=%u slot=%d count=%d kind=%u flags=%u steer=%d gas=%u brake=%u "
                         "back=%u third=%u shift=%d actions=%u",race->field.steps,seat(i),count,
                         unsigned(p.kind),unsigned(p.flags),int(p.steer),unsigned(p.throttle),unsigned(p.brake),
                         unsigned(p.back),unsigned(p.third),int(p.shift),unsigned(p.nitrous));
            }
        }
        if(!playback && !preview_shots && !network) {
            if(controls[0].pressed&ctl::RaceInput::kGhost)show_ghost=!show_ghost;
            if((controls[0].pressed&ctl::RaceInput::kBestLine) && scene->has_driving_line()) {
                offer.line=!offer.line;
                scene->set_driving_line(offer.line);
            }
        }
        track_view->advance(1.f/60);
        opening.step();
        // 33C3A0. The camera advances during start hold. Scrubbing to
        // an arbitrary position must not consume a second title tick.
        if(playback)playback->title_camera_step();
        if(stage==Stage::Count) {
            if(sound)sound->count(count);
            bool advanced=true;
            if(network)network->session.step(pads[0],network->manual);
            else if(playback)advanced=offer.replay->play_hold(*race);
            else if(recording)recording->hold(*race,{pads,0},count);
            else race->hold(std::span(pads).first(players()),count);
            if(!--count)stage=Stage::Ride;
            if(advanced)refresh();
            mix();
            return;
        }
        if(sound && opening.total && frame==opening.total+1)sound->count(0);
        if(playback) {
            if(!playback->tick())return leave(replay_quit);
            if(!playback->quiet())board_sounds();
            // Replay has a display but no live result movie. Event 5
            // reaches 3555B0 once on the finish tick, even if recorded
            // steps remain. Scrubbing past it must not play a new cue.
            if(race->rules.disqualify && race->result_step==race->field.steps && !playback->quiet()) {
                const auto code=race->entries.front().test_code;
                if(tt::race::test_finish_event(race->rules.challenge,true,code)) {
                    if(sound)sound->finish(code);
                    if(trace_ui())LOG_INFO("TT replay test goal code=%d tick=%u",code,race->result_step);
                }
            }
            // 33C310 takes the remaining length from the recording
            // cursor. Photo development and Best Shot run separate loops.
            race->timer.fade.replay(playback->end()-playback->frame());
            playback->position(cameras);
            if(!playback->quiet())mix();
            return;
        }
        if(network) {
            network->session.step(pads[0],network->manual);
            refresh();
            mix();
            if(!network->menu())controls[0].feedback.step(tt::input::bike_feel(race->field,seat(0)),1.f/60);
            return;
        }
        const bool running=race->entries.front().on_clock;
        const bool warned=race->timer.warning();
        if(recording)recording->record(*race,{pads,std::exchange(rejoined,gt3r::u8(0))});
        else race->tick(std::span(pads).first(players()));
        board_sounds();
        const auto& e=race->entries.front();
        const bool crossing=!running && e.on_clock;
        const bool solo=recording && offer.timed() && race->field.ghost_slot && offer.grid.empty();
        const bool keep_ghost=solo && (!offer.settings || offer.settings->ghost);
        if(keep_ghost && e.improved && recording->has_lap() && recording->last==race->field.steps &&
           (!ghost || e.best<ghost->best()))
            set_ghost(recording,lap_start.get());
        if(ghost)ghost->step(*race,crossing,recording.get());
        refresh();
        if(solo && (crossing || e.scored)) {
            if(keep_ghost)lap_start=std::make_unique<Ghost::Moment>(Ghost::Moment{race->capture(),riders[0]->capture()});
            if(trace_ui())LOG_INFO("TT time trial line tick=%u lap=%d time=%u ghost=%u place=%d automatic=%d",
                race->field.steps,e.laps,e.last,ghost?ghost->best():0,e.place,int(keep_ghost));
        }
        if(preview_shots) {
            preview_shots->position(cameras);
            if(trace_ui() && (race->field.steps==1 || race->preview_closed()))
                LOG_INFO("TT preview race tick=%u target=%d closed=%d",race->field.steps,
                         preview_shots->target(),int(race->preview_closed()));
            mix();
            if(race->preview_closed())leave();
            return;
        }
        mix();
        if(!offer.demo)for(int i=0;i<players();++i)if(!race->entries[i].finished)
            controls[i].feedback.step(tt::input::bike_feel(race->field,i),1.f/60);
        if(!warned && race->timer.warning() && trace_ui())
            LOG_INFO("TT Arcade time limit tick=%u",race->field.steps);
        if(race->timer.ticks()==179 && trace_ui())
            LOG_INFO("TT Arcade time driver=%u tick=%u",unsigned(race->field.bikes[0].state.bytes[0x486]),race->field.steps);
        if(race->timer.expired()) {
            if(race->timer.fade.done()) {
                if(trace_ui())LOG_INFO("TT Arcade time exit tick=%u",race->field.steps);
                leave();
            }
            return;
        }
        if(!offer.demo && race->result_step && !race->rules.disqualify) {
            if(results)results->follow(*race,list);
            else {
                try {results=std::make_unique<Results>(host,hud.hud(),*race,offer,list);}
                catch(const std::exception& ex){LOG_WARN("Results: %s",ex.what());return finish();}
                if(sound)sound->finish();
                if(trace_ui())LOG_INFO("TT %s results first=%d tick=%u",offer.split()?"Battle":"Single",
                    race->winner+1,race->field.steps);
            }
        } else if(race->done)finish();
    }
    void draw_bikes(int p,const ViewPose& pose,float aspect,int target,int camera,bool split,bool full) {
        using F=BikeDetail::F;
        using Detail=gt4r::settings::CarDetail;
        // TT measures on its original image, independent of the host
        // resolution. Split uses a half-height picture and a 1.2x lens.
        BikeDetail::View view;
        view.eye=pose.eye;
        view.forward={-pose.view.at(2,0),-pose.view.at(2,1),-pose.view.at(2,2)};
        const float height=(224.f/.75f)*(split?.6f:1.f)/std::max(std::tan(pose.fov*.5f),.001f);
        view.scale=BikeDetail::scale(F(height),F(1.f)).host();
        view.limit=scene->env().car_lod_size;
        const auto policy=host.car_detail();
        view.forced=policy==Detail::Full?0:-1;
        // Use GT4R's frame budget only in a live, single-screen view.
        // A scripted recording follows the deterministic disc choices.
        const bool high=policy==Detail::High && !split && (!host.scripted() || host.device_testing());
        const bool project=!full || track_view->night(light);
        const auto projection=render::perspective(pose.fovy(aspect),aspect,.1f,100.f);
        const auto clip=projection*pose.view;
        if(high)detail_plan.begin(host.detail_budget(),{*host.gpu(),*views[p],pose.eye,pose.view,
                        projection},views[p]->stats().triangles,riders.size());
        else detail_plan.stop();
        std::array<size_t,tt::race::kMaxField+1> offsets{};
        static const bool trace=std::getenv("TTR_TRACE_VIDEO")!=nullptr;
        for(size_t i=0;i<riders.size();++i) {
            const bool own=int(i)==target;
            auto lens=view;
            lens.limit=BikeDetail::threshold(F(view.limit),own).host();
            offsets.at(i)=items.size();
            if(network && network->session.result(int(i)).out)continue;
            auto& rider=*riders[i];
            auto& previous=track_view->last_body.at(i);
            const auto chosen=rider.add(items,race->field.bikes[i],own?camera:-1,own && pose.body_hidden,
                                        frame,lens,false,{project,full && previous?&*previous:nullptr,
                                                       WheelTurn::mode(!split,own),&clip});
            if(full)previous=rider.body_matrix;
            else previous.reset();
            if(trace && chosen.triangles && frame%30==0)
                LOG_INFO("TT detail view=%d slot=%zu forced=%d limit=%.0f body=%d tires=%d,%d rims=%d,%d triangles=%zu",
                    p,i,lens.forced,lens.limit,chosen.level[Motorcycle::Chassis],chosen.level[Motorcycle::Front],
                    chosen.level[Motorcycle::Rear],chosen.level[BikeDetail::FrontRim],chosen.level[BikeDetail::RearRim],
                    chosen.triangles);
            if(high && chosen.triangles) {
                const bool near=chosen.triangles==rider.detail.nearest;
                detail_plan.car(i,chosen.size,own,near,near?0:rider.detail.nearest,near?0:chosen.triangles);
                detail_plan.add_items(i,offsets[i],items.size());
            }
        }
        if(high) {
            offsets.at(riders.size())=items.size();
            detail_plan.share_models();
            for(size_t i=0;i<riders.size();++i)if(detail_plan.nearest(i))
                for(size_t k=offsets[i];k<offsets[i+1];++k)if(items[k].lod>0)items[k].lod=0;
            detail_plan.finish(items);
        }
        if(ghost && show_ghost)ghost->draw(items,race->field.bikes[target],pose,frame,view);
    }
    void draw(Ui& ui,int p,SDL_FRect r,bool preview=false,const Exposure* photo=nullptr) {
        const Uint64 setup_start=SDL_GetTicksNS();
        auto shot=view(p,preview,photo!=nullptr);
        const int target=shot.target,camera=shot.camera;
        const auto* custom=shot.custom;
        const bool opening_shot=shot.intro;
        const auto& b=race->field.bikes[target];
        auto& pose=shot.pose;
        if(photo)pose=photo->pose;
        else if(!p && !preview)last_pose=pose;
        items.clear();
        const bool split=!photo && !preview && offer.halves();
        const auto* lens=photo?photo->lens:nullptr;
        const bool unlimited=!split && !photo && host.video().draw_distance==gt4r::settings::DrawDistance::Unlimited;
        const auto lists=lens && lens->photo_lists?CourseScene::View::Photo:
                         split?CourseScene::View::Half:CourseScene::View::Race;
        float aspect=r.w/std::max(1.f,r.h);
#if GT3R_XR
        HeadsetRide vr;
        if (!p && playing() && !split && !preview && !photo && !thumbnail && !editor && !playback &&
            !shot.intro && !shot.course && camera >= 0 && !offer.demo && !offer.school_preview &&
            !host.device_testing() && !(network && network->menu())) {
            const bool mounted = custom ? custom->mount != Camera::Mount::Follow : pose.heard_in_car;
            vr.begin(host.xr(), pose, aspect, mounted);
        }
#endif
        const float far_plane=unlimited?std::max(scene->far_clip(),15000.f):scene->far_clip()*(split?.5f:1.f);
        track_view->scenery(items,p,lists,pose,aspect,far_plane,unlimited,photo!=nullptr);
        // One readiness sample per draw. Keep the original shadow, lamp
        // sprites and Dive trail until all replacement passes are ready.
        auto settings=host.effect_settings();
        if(!photo && !split && settings.use_engine_passes())host.gpu()->prepare_cinema();
        const bool ready=host.gpu()->cinema_ready();
        if(!ready || split) {
            settings.lighting_shading=decltype(settings.lighting_shading)::Original;
            settings.tire_spray=decltype(settings.tire_spray)::Original;
        }
        if(photo)shoot->sample(items,photo->ahead);
        else if(!preview)draw_bikes(p,pose,aspect,target,camera,split,settings.use_full_lighting());
        if(!split)scene->add_after_items(items);
        light.guard_near=pose.near;
        // The stacked picture is half-height, with 60% of the single
        // view's projection distance. GT4R's split lenses give that same
        // 1.2x scale after projection into the half-height viewport.
        if(split) {
            const auto view=gt4r::race::split_view(side_by_side(),p);
            pose.fov=2*std::atan(std::tan(pose.fov*.5f)/view.lens);
        }
        auto proj=render::perspective(pose.fovy(aspect),aspect,pose.near,far_plane*100);
        auto options=light;
        options.far_clip=far_plane;
        if(!preview && !editor && !photo)opening.draw(options,p);
        // 2D2418 gives the circuit's Env0 priority over the user's
        // picture. As in Online, the replay director can override both.
        const auto& env=scene->env();
        if(!preview) {
            if(photo)options.post_grade=photo->grade;
            else if(env.has_env && env.grade) {
                options.post_grade=gt4r::race::correction_grade(env.grade_g.data(),env.grade_black,
                                                                 env.grade_white,env.saturation,235);
                options.post_grade.on=true;
            } else options.post_grade=hud.picture.grade();
        }
        if(shots() && !preview && !photo && !opening_shot)shots()->effects(options,settings.use_ps2_trail());
        if(lens) {
            proj.at(0,2)+=lens->shear_x;
            proj.at(1,2)+=lens->shear_y;
            proj=proj*lens->after;
            options.dof=lens->dof;
            options.vignette=lens->vignette;
        }
        const float scale=scene->color_scale();
        gt4r::race::draw_at_picture_scale(options,scale);
        gt4r::race::light_at_picture_scale(items,0,scale);
        constexpr float rad=.01745329252f;
        auto sky=render::rotate_x(env.sky_pitch*rad)*render::rotate_y(env.sky_yaw*rad);
        render::Vec3 at{b.state.get(0x7f0),b.state.get(0x7f4)+.8f,b.state.get(0x7f8)};
        environment.clear();
        if((photo || host.bike_reflections()) && scene->add_env_items(environment,at,sky,&fade[p],1.f/60)) {
            auto eo=light;
            gt4r::race::light_at_picture_scale(environment,0,scale);
            gt4r::race::draw_below_picture_scale(eo,scale);
            eo.draw_distance=200;eo.far_clip=0;eo.fog=false;
            eo.quantize_rgb5=false;
            if(views[p]->render_env_cube(at,environment,eo,lens && lens->photo_map?256:128,0x3f)) {
                options.env_cube=views[p]->env_cube();
                options.env_gt3_lookup=true;
            }
        }
        if(!photo) {
            const bool replay=preview || offer.replay || offer.demo;
            effects.optics(options,pose,proj,{replay,split},settings,far_plane);
            if(!ready)options.cinema={};
            auto visible_bikes=std::span(riders).first(preview?0:riders.size());
            track_view->lighting(options,pose,visible_bikes,pose.body_hidden?target:-1,at);
            static const bool trace=std::getenv("TTR_TRACE_VIDEO")!=nullptr;
            if(trace && (frame<2 || frame%60==0))
                LOG_INFO("TT optics view=%d replay=%d split=%d haze=%d vignette=%d depth=%d hdr=%d full=%d rays=%d night=%d lights=%zu",
                    p,replay,split,options.haze!=nullptr,options.vignette!=nullptr,options.dof.on,
                    options.cinema.tier1,options.cinema.tier3,options.cinema.rt_mode,options.cinema.night_course,
                    options.cinema.lights?options.cinema.lights->size():size_t(0));
            track_view->glare(options,p,r,pose,proj,visible_bikes,pose.body_hidden?target:-1,split);
        }
        if(!preview)effects.add(items,p,pose,aspect,*scene,photo!=nullptr,host.smaller_smoke(),options);
        const Uint64 draw_start=SDL_GetTicksNS();
        gt3r::hitch::work.setup_ms+=double(draw_start-setup_start)/1e6;
#if GT3R_XR
        if (vr.session) {
            // Split Battle stays on the panel, leaving view 1 free for the right eye.
            if (!views[1]) views[1]=std::make_unique<render::View3D>(*host.gpu());
            vr.draw(ui.renderer(),pose,far_plane*100,items,options,*views[0],*views[1]);
        } else
#endif
            views[p]->draw(ui.renderer(),r,pose.view,proj,pose.eye,items,options);
        gt3r::hitch::work.draw_ms+=double(SDL_GetTicksNS()-draw_start)/1e6;
        options.overlay=nullptr;
        if(preview || photo || thumbnail || offer.school_preview)return;
        if(recording && p==0 && recording->picture.empty() &&
             (stage==Stage::Finished || frame>=420 || stage==Stage::Paused))
            recording->picture=gt4r::replay_picture(ui.renderer());
        if(custom && custom->mirror && !controls[p].rear && !opening_shot) {
            if(!mirrors[p])mirrors[p]=std::make_unique<render::View3D>(*host.gpu());
            auto m=inset(*custom,r);
            Camera back;
            back.mount=Camera::Mount::Incar;
            back.offset={0,.2f,.2f};
            back.body_roll=.65f;
            auto look=custom_pose(b,back,true);
            auto projection=render::perspective(.345f,m.w/m.h,.07f,scene->far_clip()*100);
            projection.at(0,0)*=-1;
            items.clear();
            scene->add_items(items,look.eye,split?CourseScene::View::HalfMirror:CourseScene::View::Mirror);
            gt4r::race::scenery_multiply(items,0,items.size(),scene->scenery_fix());
            BikeDetail::View mirror;
            mirror.forced=host.car_detail()==gt4r::settings::CarDetail::Full?0:2;
            for(size_t i=0;i<riders.size();++i)if(i!=size_t(target) && !(network && network->session.result(int(i)).out))
                riders[i]->add(items,race->field.bikes[i],-1,false,frame,mirror);
            gt4r::race::light_at_picture_scale(items,0,scale);
            ui.fill(m.x-2,m.y-2,m.w+4,m.h+4,{12,12,12,210});
            RaceTimer mirror_draw{gt3r::hitch::work.draw_ms};
            mirrors[p]->draw(ui.renderer(),m,look.view,projection,look.eye,items,options);
        }
        if(preview_shots) {
            // SimplePause::vf5 (378078) uses the same 438/480 strip
            // and localized message as the shared replay display.
            if(preview_paused) {
                HudState h;
                h.replay=h.replay_paused=true;
                h.replay_shown=0;
                gt4r::game_area::set_width(ui.width());
                hud.hud().draw(ui,h);
            }
            return;
        }
        const bool on_course=stage!=Stage::Finished || (results && results->is_test()?!results->has_movie():end_time<1);
        if(visible && on_course && (!editor || editor->hidden())) {
            hud.draw(ui,*race,offer,target,frame,count,camera,playback.get(),*list[target],*list[0],split && side_by_side());
            if(network && !count)network->draw(ui,pose.view,proj,r);
        }
    }
    void online_update(App& app,double dt) {
        auto& session=network->session;
        auto& c=controls.front();
        network->update(app,dt,c.camera,int(c.names.size()));
        if(session.phase()==online::Race::Phase::Over) {
            if(offer.online_exit)offer.online_exit(session.message());
            app.menu().suppress();
            return leave();
        }
        if(!network->menu())song_controls(app,dt);
        // Synchronize against the session's clock (including the initial
        // wait for every rider), independent of local display refresh.
        const int n=session.due();
        for(int i=0;i<n && session.phase()==online::Race::Phase::Riding && !session.finished();++i)step(app);
        if(n)gt3r::net::online().poll();
        RaceTimer timer{gt3r::hitch::work.feedback_ms};
        if(network->menu())c.feedback.stop(app.input(),0);
        else c.feedback.frame(app.input(),0,c.output,dt);
    }
public:
    Race(App& app,Ride options,std::unique_ptr<SuspendedRace> saved={}):
        host(app),db(library(app)),offer(std::move(options)),restoring(std::move(saved)) {
        if(!app.gpu())throw FormatError("Riding requires a graphics device");
        if(!offer.game) {
            // No parent menu (direct launch, camera editor).
            if(!offer.replay && !restoring && !app.device_testing())restore_selection(app,*db,offer);
            devices=pad_options(host);
            if(restoring || app.device_testing()) {
                // The plan owns lap count, equipment, transmission and
                // riding aids. Today's input bindings still apply.
                offer.game=devices->state();
                offer.settings=menu::settings_of(*offer.game);
            } else race_options(offer,*devices->state());
        }
        start(app);
        if(app.device_testing()) {
            visible=false;
            recording.reset();
            race->timer.arm(0);
            app.device_test_ready([this]{
                if(!test_section || !race->restore(*test_section)) {
                    LOG_WARN("TT performance benchmark could not rewind");
                    host.quit();
                    return;
                }
                accumulated=0;
                frame=int(race->field.steps);
                track_view->reset(0);
                track_view->advance(frame/60.f);
                refresh(true);
            });
        }
    }
    void measure(BenchmarkSession& report) { benchmark.emplace(report); }
    void preload_ghost(std::shared_ptr<const RideLog> log) override {
        set_ghost(std::move(log));
    }
    void scenic_step() override {
        track_view->advance(1.f/60);
        if(!offer.school_preview) {
            prepare_ghost(40);
            scenic.step();
            return;
        }
        // Let the menu own the pad. The replay still moves the rider,
        // timing gates, camera and course objects at one step per tick.
        if(!count && playback->frame()==playback->end())restart();
        ++frame;
        opening.step();
        if(count) {
            if(offer.replay->play_hold(*race))refresh();
            if(!--count)stage=Stage::Ride;
        } else if(playback->step())playback->position(cameras);
        if(trace_ui() && (frame==1 || frame==120 || playback->frame()==playback->end()))
            LOG_INFO("TT school preview %s tick=%u best=%u",offer.event.c_str(),frame,race->entries[0].best);
    }
    void scenic_draw(Ui& ui,SDL_FRect rect) override {
        track_view->upload(*race);
        draw(ui,0,rect,!offer.school_preview);
    }
    void prepare_run(const Ride& next) override {
        if(offer.school_preview) {
            // 1143D8 restarts the guide in the foreground. A scored
            // start instead needs the player's own suit, form, controls
            // and dimensions. Keep the course and rebuild its entry.
            playback.reset();
            offer=next;
            mount_field(host);
            refresh_controls(true);
            return restart();
        }
        for(size_t i=0;i<list.size();++i) {
            if(next.event_setup==offer.event_setup && next.demo==offer.demo &&
               (i?next.arcade.other==offer.arcade.other:next.tune==offer.tune && next.arcade==offer.arcade))continue;
            const auto& bike=*list[i];
            auto& eq=equipment[i];
            eq=next.equipment(*host.db(),db->events,bike.label,i,next.demo);
            race->field.bikes[i].equip(race->rules.race_spec(bike_spec(*host.db(),eq)),required(*host.vfs(),"car/open/"+bike.model));
        }
        offer=next;
        refresh_controls(true);
        race->rules.places=offer.places;
        race->rules.event_setup=offer.event_setup;
        // The same loaded course can alternate between a new start
        // with changed Options and an earlier recording.
        if(offer.mode==Mode::Single || offer.mode==Mode::Duel) {
            auto settings=offer.rules(db->events);
            race->rules.laps=settings.laps;
            race->rules.limits=settings.limits;
            race->rules.wear=std::move(settings.wear);
        }
        race->field.bikes.at(0).start.form=offer.gear.form;
        restart();
    }
    void customize(Camera camera,bool fresh) {
        editor=std::make_unique<Editor>(std::move(camera),fresh,new_camera);
        editor->begin();
        stage=Stage::Ride;
    }
    ~Race() override {quiet();}
    bool presence(App&, gt4r::net::PresenceText& t) override {
        const size_t local = size_t(seat(0));
        if (!race || local >= race->entries.size() || local >= list.size()) return false;
        const auto& entry = race->entries[local];
        t = ride_activity(offer, title, list[local]->short_name, entry.laps + 1, race->rules.laps,
                          entry.place, int(race->entries.size()), entry.finished || stage == Stage::Finished,
                          stage == Stage::Paused || preview_paused);
        if (editor) t.details = "Camera editor";
        else if (shoot) t.details = "Photo mode";
        return true;
    }
    bool follows_aspect() const override {return true;}
    bool view_fills_narrow() const override {return playing();}
    bool active_race() const override {
        return playing() && !editor && !shoot && !results && !preview_paused &&
               !(playback && playback->paused()) && !(network && network->menu());
    }
    bool back_is_start() const override {return playing()&&!editor&&!shoot&&!(network && network->menu());}
    bool touch_nitrous() const override {return playing();}
    gt3r::TouchLayout touch_layout() const override {
        if(network && network->menu())return gt3r::TouchLayout::None;
        return playing()&&!editor&&!shoot?gt3r::TouchLayout::Driving:gt3r::TouchLayout::Menu;
    }
    void on_event(App&,const SDL_Event& e)override {
        if(network)return; // focus changes cannot pause a shared race
        if(editor)return editor->event(e,editor_scene());
        if(e.type==SDL_EVENT_DID_ENTER_BACKGROUND ||
           (e.type==SDL_EVENT_WINDOW_FOCUS_LOST && !host.input().reads_background())) {
            if(preview_shots) {
                if(replay_quit)return;
                preview_paused=true;
                if(sound)sound->pause(true);
            } else if(playback && !offer.split())playback->pause(true);
            else pause();
        }
    }
    void update(App& app,double dt)override {
        if(app.device_testing())return device_frame(app,dt);
        if (playing() && !editor && !shoot && !playback && !preview_shots && !restoring && !(network && network->menu()))
            app.note_driving();
        if(network)return online_update(app,dt);
        if(save_retry.open())return save_retry.update(app);
        if(restoring)return restore_run(app);
        // Best-lap files store the approach as inputs. Rebuild it before
        // the opening clock moves, even if Start followed Load immediately.
        if(ghost_pending) {
            prepare_ghost(ghost_loading?128:512);
            if(ghost_pending) {
                if(!ghost_loading) {
                    ghost_loading=std::make_unique<gt4r::MenuLoading>(app);
                    ghost_loading->set_quick(app.video().quick_loading);
                    ghost_loading->begin(0);
                }
                ghost_loading->step(float(dt));
                return;
            }
            ghost_loading.reset();
            accumulated=0;
        }
        if (benchmark) {
            // The start sequence has no recorded race tick. Keep it outside
            // the samples and leave the final picture on screen for present.
            if (count) return step(app);
            if (!benchmark->ready()) return benchmark->prepare(*race, *offer.replay);
            const auto before = race->field.steps;
            step(app);
            return benchmark->tick(*race, before);
        }
        if(editing_controls) {
            refresh_controls();
            editing_controls=false;
        }
        if(editor)return edit_camera(app,dt);
        if(offer.develop && !shoot)camera();
        if(shoot) {
            if(shoot->update(app,dt,*db)) {
                shoot.reset();
                if(offer.develop)return leave();
                if(best_page)best_page->resume();
                for(size_t i=0;i<riders.size();++i)riders[i]->show_riders(*race,i);
                if(sound)sound->pause(playback && playback->quiet());
                accumulated=0;
            }
            return;
        }
        if(playback && offer.best_shot)return best_shots(app,dt);
        // 33D870 checks a new Start (0x40). It sets the reason even
        // when the last second of playback already owns the exit.
        const auto& buttons=app.menu();
        const bool start=buttons.pressed(PadButton::Start);
        using tt::timing::PreviewAction;
        const auto preview_action=preview_shots?tt::timing::preview_action(preview_paused,start,
            buttons.pressed(PadButton::Select),buttons.pressed(PadButton::Triangle) ||
            buttons.pressed(PadButton::Square)):PreviewAction::None;
        if(((playback && start) || preview_action==PreviewAction::Exit) && !replay_quit && playing() && !first
           && (offer.attract || !offer.split())) {
            replay_quit=true;
            race->timer.fade.start();
            if(trace_ui())LOG_INFO("TT %s stop tick=%u",preview_shots?"preview":"replay",race->field.steps);
            return;
        }
        if(preview_shots && !first && !replay_quit) {
            if(preview_action==PreviewAction::Pause || preview_action==PreviewAction::Resume) {
                preview_paused=preview_action==PreviewAction::Pause;
                if(sound)sound->pause(preview_paused);
                accumulated=0;
                if(trace_ui())LOG_INFO("TT preview paused=%d tick=%u",int(preview_paused),race->field.steps);
                return;
            }
            if(preview_paused)return;
            preview_shots->look_around(app,true,false);
            if(sound)sound->set_music_muted(preview_shots->silent());
        }
        if(playing() && !first && playback && !offer.attract && !offer.halves() && !race->timer.fade.active()) {
            // 33D9D4 permits Select here only after the live ride.
            // R3 remains the host shortcut on other replays.
            const bool finder=photo_pause && (offer.photo || offer.theater) && !playback->paused();
            if((finder && buttons.pressed(PadButton::Select)) || buttons.pressed(PadButton::R3))
                return camera();
        }
        // The result movie consumes input while the field and replay
        // continue. Commit the round once its standings are fixed, or
        // in the current running order if the rider exits sooner.
        if(playing() && results) {
            auto action=results->step(dt);
            if(results->settled() || !action.empty()) {
                store_result();
                if(!save_error.empty()) {
                    stage=Stage::Finished;
                    quiet();
                    results.reset();
                    return;
                }
            }
            if(action=="retry" && !offer.championship)return restart();
            if(!action.empty())return after_results();
        }
        if(stage==Stage::Finished && results && results->is_test())return test_runout(dt);
        if(stage==Stage::Finished && (results || offer.demo)) {
            end_time+=dt;
            if(end_time<1)return;
            if(offer.demo)return leave();
            auto action=results->step(dt);
            if(action=="retry" && !offer.championship)restart();
            else if(!action.empty())after_results();
            return;
        }
        if(!preview_shots && (playing() || stage==Stage::Paused))song_controls(app,dt);
        if(stage==Stage::Paused && hud.paused()) {
            if(app.show_song()) {
                const auto& m=app.menu();
                const int pressed=m.pressed(PadButton::R1)?1:m.pressed(PadButton::L1)?-1:0;
                const int held=pressed?pressed:m.held(PadButton::R1)?1:m.held(PadButton::L1)?-1:0;
                if(int dir=pause_song_hold_.update(pressed,held,dt))skip_song(dir);
            }
            if(app.menu().pressed(PadButton::Select)){hud.resume();return;}
            auto action=hud.update_pause(app,dt);
            if(action=="retry" && offer.can_restart())retry();
            else if(action=="exit")exit_pause();
            else if(!action.empty())resume();
            return;
        }
        if(!playing()) {
            if(app.menu().pressed(PadButton::Triangle)){
                if(stage==Stage::Paused) resume();
                else leave();
                return;
            }
            if(stage==Stage::Paused && app.menu().pressed(PadButton::Start))return resume();
            menu();
            rows.update(app);
            return;
        }
        if(first) {first=false;dt=1./60;}
        else if(!replay_quit && (!results || offer.split()) && !race->timer.expired() && app.menu().pressed(PadButton::Start)) {
            if(offer.demo)return leave(true);
            return pause();
        }
        if(playback && !replay_quit) {
            if(playback->over() && !playback->paused())return leave();
            const auto before=playback->frame();
            if(!offer.halves())playback->controls(app,dt);
            if(sound) {
                sound->pause(playback->quiet());
                sound->set_music_muted(playback->silent());
            }
            if(playback->frame()!=before) {
                // A host scrub can move out of the closing second.
                race->timer.fade={};
                race->timer.fade.replay(playback->end()-playback->frame());
                stage=Stage::Ride;
                opening.seek(playback->frame());
                frame=int(playback->frame())+opening.total;
                count=0;
                track_view->reset(0);
                track_view->advance(float(frame)/60);
                for(auto& f:fade)f.reset();
                playback->position(cameras);
            }
            if(playback->paused())return;
            dt*=playback->speed();
        }
        accumulated+=dt*60;
        while(!shutting && playing() && accumulated>=1) {
            accumulated-=1;
            step(app);
        }
        RaceTimer timer{gt3r::hitch::work.feedback_ms};
        // Several ticks can contribute to one frame. Keep each rider's
        // impact peak and stop them independently in a split finish.
        for(int i=0;i<players();++i) {
            auto& c=controls[i];
            if(playing() && !shutting && !playback && !offer.demo && !preview_shots && !race->entries[i].finished)
                c.feedback.frame(app.input(),i,c.output,dt);
            else c.feedback.stop(app.input(),i);
        }
    }
    void render(App&,Ui& ui)override {
        const float w=ui.width(),h=ui.height();
        ui_width=w;
        if(restoring) {
            ui.fill(0,0,w,h,{16,21,30,255});
            const auto total=restoring->inputs.steps.size()+restoring->inputs.countdown.size();
            const float fraction=float(race->field.steps+race->held_ticks)/float(total);
            ui.text_center(h*.5f-36,"Resuming  "+title,colors::kText);
            ui.fill(w*.25f,h*.5f,w*.5f,4,colors::kDim);
            ui.fill(w*.25f,h*.5f,w*.5f*fraction,4,colors::kAccent);
            ui.text_center(h*.5f+24,"{Triangle}  Cancel",colors::kDim);
            if(save_retry.open())save_retry.render(ui);
            return;
        }
        if(ghost_loading) {
            ui.fill(0,0,w,h,{0,0,0,255});
            const auto scale=h/480.f;
            ghost_loading->draw((w-640*scale)*.5f,scale);
            return;
        }
        track_view->upload(*race);
        if(shoot)return shoot->render(ui);
        if(best_page){
            if(thumbnail){
                draw(ui,0,{0,0,w,h});
                best_page->append({Shoot::capture(offer,*race,riders),last_pose},ui.renderer());
                thumbnail=false;
            }
            ui.fill(0,0,w,h,{0,0,0,255});
            return best_page->render(host,ui);
        }
        if(offer.halves()) {
            gt4r::game_area::set_width(w);
            const float line=h*2/448;
            if(side_by_side()) {
                draw(ui,0,{0,0,w*.5f,h});
                draw(ui,1,{w*.5f,0,w*.5f,h});
                ui.fill((w-line)*.5f,0,line,h,{0,0,0,255});
            } else {
                draw(ui,0,{0,0,w,h*.5f});
                draw(ui,1,{0,h*.5f,w,h*.5f});
                ui.fill(0,(h-line)*.5f+page_top*gt4r::game_area::scale(),w,line,{0,0,0,255});
            }
            // Split Battle has no quick page to fade out. In the US
            // countdown the scene reaches 2/15 on tick 4 and 10/15
            // on tick 12, with a single fade over both camera views.
            if(playing() && opening.total && frame<17)
                ui.fill(0,0,w,h,{0,0,0,gt3r::u8(17*std::min(15,17-frame))});
        } else draw(ui,0,{0,0,w,h});
        if(save_retry.open())return save_retry.render(ui);
        if(editor)return editor->draw(ui,editor_scene());
        if(playing() && song_shown_>0)draw_song(host,ui,false);
        if(network)return network->overlay(ui,controls[0].names.at(controls[0].camera),title);
        if(playing() && playback && !offer.halves())playback->overlay(ui);
        const bool test=stage==Stage::Finished && results && results->is_test();
        if(test)results->draw(ui,riders,light);
        if(race->timer.fade.active()) {
            const int black=race->timer.fade.black();
            if(black)ui.fill(0,0,w,h,{0,0,0,gt3r::u8((255*black+64)/128)});
        }
        if(test || (playing() && playback))return;
        if(playing() && results)return results->draw(ui,riders,light);
        if(playing())return;
        if(stage==Stage::Finished && (results || offer.demo)) {
            if(results && end_time>=1)results->draw(ui,riders,light);
            return;
        }
        if(stage==Stage::Paused && hud.paused()) {
            hud.draw_pause();
            return draw_song(host,ui,true);
        }
        const bool paused=stage==Stage::Paused;
        const float x=w*.5f-158,y=h*.5f-124;
        ui.fill(0,0,w,h,{0,0,0,124});
        ui.fill_round(x,y,316,248,9,{16,21,30,235});
        ui.text_big(x+12,y+10,paused?"PAUSED":"RESULTS",2);
        ui.text_right(x+304,y+13,Ui::elide(title,180),colors::kDim);
        ui.fill(x,y+34,316,2,colors::kAccent);
        float at=y+44;
        if(!paused) {
            if(!result_label.empty()) {
                ui.text(x+14,at,result_label,race->entries[0].failed?colors::kBad:colors::kAccent);
                at+=18;
            }
            for(int j=0;j<race->rank.count;++j) {
                const auto index=race->rank.order[j];
                const auto& e=race->entries[index];
                const auto color=index<players()?colors::kAccent:colors::kText;
                ui.text(x+14,at,std::to_string(e.place),color);
                ui.text(x+34,at,Ui::elide(list[index]->short_name,186),color);
                ui.text_right(x+300,at,e.failed?"Failed":e.time?duration(index==0?race->result_time():e.time):"Racing",color);
                at+=17;
            }
            if(race->entries[0].best && !race->rules.targets[2]) {
                ui.text(x+14,at,"Best lap");
                ui.text_right(x+300,at,duration(race->entries[0].best));
                at+=18;
            }
            if(!prize.bikes.empty()) {
                ui.text(x+14,at,Ui::elide("Won  "+db->bikes[db->bike(prize.bikes[0])].short_name,282),colors::kAccent);
                at+=17;
            }
            if(!prize.gear.empty()) {
                ui.text(x+14,at,std::to_string(prize.gear.size())+" new items of gear",colors::kAccent);
                at+=17;
            }
            at+=4;
        }
        if(!save_error.empty()) {
            ui.text(x+12,at,Ui::elide("Save failed  "+save_error,294),colors::kBad);
            at+=16;
        }
        menu();
        rows.render(ui,{x+8,at,300,y+225-at});
        ui.text_center(y+232,"{Cross}  Select    {Triangle}  Back",colors::kDim);
    }
};
} // namespace

ScreenPtr resume_race(App& app) {
    auto saved=std::make_unique<SuspendedRace>(SuspendedRace::load(app,library(app)->events));
    Ride offer;
    static_cast<RidePlan&>(offer)=saved->inputs.plan;
    return std::make_unique<Race>(app,std::move(offer),std::move(saved));
}

std::unique_ptr<TrackScreen> ride(App& app,Ride offer){return std::make_unique<Race>(app,std::move(offer));}
} // namespace tt::game

namespace gt4r {
std::unique_ptr<Screen> make_camera_editor_screen(App& app,gt3r::race::CustomCamera camera,bool fresh) {
    tt::game::Ride options;
    options.mode=tt::game::Mode::TimeTrial;
    auto race=std::make_unique<tt::game::Race>(app,std::move(options));
    race->customize(std::move(camera),fresh);
    return race;
}
std::unique_ptr<Screen> make_benchmark_race_screen(App& app, BenchmarkSession* report) {
    auto db = tt::game::library(app);
    tt::game::Ride offer;
    offer.replay = std::make_shared<tt::game::RideLog>(tt::game::RideLog::load(db->events, report->config().replay_path));
    if (offer.replay->steps.empty()) throw FormatError("TT benchmark needs a replay with recorded inputs");
    static_cast<tt::game::RidePlan&>(offer) = offer.replay->plan;
    offer.theater = true;
    auto screen = std::make_unique<tt::game::Race>(app, std::move(offer));
    screen->measure(*report);
    return screen;
}
std::unique_ptr<Screen> make_race_screen(App& app) {
    return tt::game::ride(app,{});
}
} // namespace gt4r
