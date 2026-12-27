#include "game/route.h"
#include "gt4r/menu/race_natives.h"
#include "gt4r/menu/game_internal.h"
#include "base/log.h"
#include <algorithm>
#include <filesystem>

namespace tt::game {
void RaceProjects::preferences(Ride& ride) {
    race_options(ride,runtime.game());
    if(auto n=menu::natives_of(runtime))
        ride.random=std::shared_ptr<gt4r::ProgramRandom>(n,&n->random);
}
void RaceProjects::replay_flags() {
    auto& w=menu::quick_work(runtime.game());
    bool laps=offer.allows_lap_ghost();
    if(offer.mode==Mode::License) {
        const auto& row=db->events.event(offer.event).data.bytes;
        laps=row.size()>0x75 && !row[0x75];
    }
    w.set("canReplay",latest?1:0);
    w.set("canSaveGhost",laps && best?1:0);
    w.set("canLoadGhost",laps?1:0);
}

void RaceProjects::replay_file(bool lap) {
    auto& g=runtime.game();
    auto log=lap?best:latest;
    if(!log)return present();
    auto file=std::make_shared<RideLog::File>(log->file(db->events,lap));
    auto page=std::make_shared<menu::GameState::PendingReplay>();
    page->mode=file->mode;
    page->submode=file->submode;
    page->course=file->course;
    page->car=file->cars.at(0).label;
    page->time_ms=file->time_ms;
    page->best_lap=lap;
    page->picture=file->picture;
    page->kb=int((file->encode().size()+1023)/1024);
    page->save=[file,dir=runtime.data_dir()](const std::string& title,const std::string& path) {
        try {
            RideLog::save(*file,dir,path,title);
            return true;
        }catch(const std::exception& ex) {
            LOG_WARN("Saving TT replay: %s",ex.what());
            return false;
        }
    };
    g.pending_replay=std::move(page);
    g.next_menu_arg=lap?"MODE_SAVE_BESTLAP_REPLAY":"MODE_SAVE_FULL_REPLAY";
    options=true;
    start("labomode");
}

void RaceProjects::load_recording(const std::string& path) {
    try {
        auto log=std::make_shared<RideLog>(RideLog::load(db->events,path));
        if(!log->compatible(offer)) throw FormatError("This replay is from a different event or motorcycle");
        offer.ghost=std::move(log);
        if(track)track->preload_ghost(offer.ghost);
    }catch(const std::exception& e){LOG_WARN("TT ghost: %s",e.what());}
}

// Demonstrations are optional native files, separate from Replay Theater,
// the current rider's best lap and the latest replay.
std::shared_ptr<const RideLog> RaceProjects::demo_recording(const std::string& slot,bool school) const {
    if(school) {
        if(std::find(db->events.licenses.begin(),db->events.licenses.end(),slot)==db->events.licenses.end())return {};
    } else if(slot.size()!=8 || !slot.starts_with("Rdemo0") || slot>"Rdemo014" ||
              slot[6]<'0' || slot[6]>'1' || slot[7]<'0' || slot[7]>'9')return {};
    // Preserve the original US folder. Other releases have separate
    // profiles because the title uses the same slot names on each disc.
    const auto& root=db->events.release.region=="us"?host.data_dir():runtime.data_dir();
    const auto path=std::filesystem::path(root)/"demonstrations"/(slot+".ttrp");
    try {
        if(!std::filesystem::is_regular_file(path))return {};
        auto log=std::make_shared<RideLog>(RideLog::load(db->events,path.string()));
        const auto& p=log->plan;
        if(school) {
            if(p.mode!=Mode::License || p.event!=offer.event || p.track!=offer.track ||
               p.model!=offer.model || !p.grid.empty())throw FormatError("Wrong School recording");
        } else if(p.mode==Mode::License || p.mode==Mode::Challenge || p.split() || p.photo)
            throw FormatError("Wrong title recording");
        if(trace_ui())LOG_INFO("TT recorded demonstration %s frames=%zu",slot.c_str(),
                               log->steps.size()+log->countdown.size());
        return log;
    } catch(const std::exception& ex) {
        LOG_WARN("TT demonstration %s rejected: %s",slot.c_str(),ex.what());
        return {};
    }
}

bool RaceProjects::saved_replay(const std::string& path,gt3r::ByteSpan disc_data) {
    try {
        // A volume path can be supplied by a mod, and must never fall
        // through to a relative path on the host. R-Spec recordings
        // and the disc's original files have different containers.
        Ride r;
        if(!disc_data.empty() && !RideLog::File::is_replay(disc_data)) {
            const auto name=std::filesystem::path(path).filename().string();
            if(attracting && path=="replayTT/"+name+"/"+name)r.replay=demo_recording(name,false);
            if(!r.replay) {
                if(trace_ui())LOG_INFO("TT attract unsupported recording %s",path.c_str());
                return false;
            }
        } else {
            r.replay=std::make_shared<RideLog>(disc_data.empty()?RideLog::load(db->events,path):
                                             RideLog::decode(db->events,disc_data));
        }
        static_cast<RidePlan&>(r)=r.replay->plan;
        r.theater=true;
        r.attract=attracting;
        r.attract_dive=attracting && runtime.game().demonstration.title_phase==2;
        r.best_shot=!attracting && runtime.game().menu_result=="best";
        if(trace_ui())LOG_INFO("TT theater %s %s",attracting?"attract":runtime.game().replay_list?"playlist":"single",
                              std::filesystem::path(path).filename().string().c_str());
        preferences(r);
        auto next=ride(host,std::move(r));
        push(std::move(next));
        watching=true;
        return true;
    } catch(const std::exception& ex) {
        LOG_WARN("TT theater: %s",ex.what());
        if(attracting)return false;
        menu::play_list_next(runtime,false,true);
        runtime.game().next_sequence="load_replay";
        return runtime.advance();
    }
}
} // namespace tt::game
