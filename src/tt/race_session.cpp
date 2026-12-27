#include "tt/race_session.h"
#include "tt/race_judge.h"
#include "tt/rider_dimensions.h"
#include "tt/bike_events.h"
#include "tt/bike_recovery.h"
#include "gt4r/race/sections.h"
#include "gt4r/race/start_rule.h"
#include "gt4r/race/split_battle.h"
#include "gt4r/sim/program.h"
#include "gt4r/sim/rules_wear.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace tt::race {
using gt3r::FormatError;
using motion::Start;

bool Rules::training(const std::string& name) {
    if(name=="tt_fisco_slalom") {
        slalom=true;
        section=0;
    } else if(name=="tt_grandvalley_signal" || name=="tt_grandvalley_signal5") {
        signal=stop_box=true;
        signs=name.ends_with('5')?5:3;
        box_metres=signs==5?535:340;
        goal=0;
    } else if(name=="tt_testcourse_500m") {
        stop_box=true;
        section=0;
        box_metres=500;
    } else if(name=="tt_circle") {
        circle=true;
    } else return false;
    speed_kmh=0;
    standing=true;
    trial=false;
    laps=circle?3:1;
    players=1;
    return true;
}

// 3058E8 transfers the TT RACE row into the conductor. The pace
// setup consumes this layout, not the database offsets directly.
void Rules::competition(ByteSpan row) {
    if(row.size()<0x94)throw FormatError("Short TT event settings");
    limit_minutes=gt3r::rd16(row,0x18);
    entry_kmh[0]=row[0x42];
    for(size_t i=1;i<entry_kmh.size();++i)entry_kmh[i]=row[0x7f+i];
    // 305B24 truncates the player distance to a signed halfword.
    // 2E92B0 uses explicit rolling positions ahead of the course
    // settings. A zero rival speed inherits +42 at 2F1428.
    const int distance=gt3r::read_le<gt3r::s16>(row,0x14);
    if(!disqualify && distance<0 && entry_kmh[0]) {
        entry_start=true;
        approach=-distance;
        speed_kmh=entry_kmh[0];
        for(size_t i=1;i<position.size();++i)
            position[i]=float(gt3r::read_le<gt3r::s16>(row,0x2c+2*i));
    }
    // 305930..3059EC. Front, rear, throttle, brake, corner and
    // signed automatic-control grip, each indexed by P+31.
    constexpr unsigned offsets[]={0x4b,0x4f,0x5f,0x5b,0x57,0x53};
    for(unsigned i=0;i<6;++i)
        std::copy_n(row.begin()+offsets[i],4,driver.bytes.begin()+4+4*i);
    motion::Fields config(0x74);
    config.byte(0x20,row[0x63]);
    config.byte(0x22,row[0x64]);
    for(int i=0;i<3;++i) {
        config.byte(0x24+i,row[0x65+i]);
        config.byte(0x28+i,row[0x68+i]);
    }
    config.byte(0x70,row[0x93]);
    config.byte(0x72,5);
    config.byte(0x73,row[0x3f]);
    pace_mode=row[0x64];
    pace=timing::Pace::setup(config.read(),true);

    // 3058E8. Every TT entry is a two-wheel chassis, so 2F0B38
    // disables pits and 2F0F88 collapses a drive-through to zero.
    limits={row[0x8b],row[0x8a],gt3r::u8(row[0x88]==255?0:row[0x88]),0,0};
    set_wear(row);
}

void Rules::set_wear(ByteSpan row) {
    motion::Fields config(0x74);
    // 30FA90 is shared with GT4. TT has no second wear curve enabled
    // (5836F0). Supply its cap, skid gain and skid threshold at the three
    // addresses read by the existing GT4R curve builder.
    gt4r::sim::rules::event_wear_bytes(row.data(),config.bytes.data());
    static const auto constants=gt4r::sim::Program::from_image({100,0,0,0,100,0},gt4r::sim::Program::kStatic+0xbe);
    const auto block=gt4r::sim::rules::wear_rules_block(config.bytes.data(),false,constants);
    wear.bytes.assign(block.begin(),block.end());
}

// 2F8110 fills only zero entries, and only on the Single Player
// (2E9458) and Free Run (3A2948) paths through virtual slot 27.
// 2F8204 loads a signed percentage selected by the motorcycle's P+31.
int Rules::grip(unsigned category) const {
    if(!use_class_grip)return 0;
    const int value=gt3r::s8(driver.bytes.at(0x18+category));
    if(value || players!=1 || disqualify || practice)return value;
    return 20;
}

void Rules::battle(int distance,int boost,int damage) {
    handicap=distance;
    // 3A1DD0 -> 2F8AE8 shares Online's 217A30 boost table.
    // 3A1DF0 -> 2F8C28 -> 2F8B68 changes the tire wear points.
    gt3r::Bytes row(0x94);
    row[0x63]=100;
    if(boost==1 || boost==2) {
        row[0x68]=boost==1?5:10;
        row[0x69]=boost==1?100:30;
        row[0x6a]=boost==1?30:20;
    } else row[0x64]=0xff;
    competition(row);
    set_damage(damage);
}

// Arcade Single alone overrides RACE after the pace and driver setup.
// 2F0D98 / 40DA28. The bike wall threshold is 20. NONE still
// supplies ten seconds when strict judgment bypasses both thresholds.
void Rules::arcade(int penalty,int damage) {
    if(penalty==1 || penalty==2)limits={40,20,gt3r::u8(penalty==1?10:0),0,0};
    else limits={255,255,10,0,0};
    set_damage(damage);
}

void Rules::set_damage(int damage) {
    gt3r::Bytes row(0x74);
    if(damage==1 || damage==2) {
        row[0x6b]=damage==1?16:8;
        row[0x6c]=10;
        row[0x70]=damage==1?12:6;
        row[0x71]=4;
        row[0x72]=damage==1?8:4;
    }
    set_wear(row);
}

gt4r::sim::Spec Rules::race_spec(gt4r::sim::Spec bike) const {
    // 2F1D60..78 calls 3A1220 after building the ordinary Spec. The
    // passenger belongs to the event. Nothing changes on the garage sheet.
    if(tandem) {
        bike.set_b(5,85);
        bike.set_b(6,20);
        bike.set_b(9,35);
    }
    return bike;
}

Rules Rules::from_event(const tour::Event& event,unsigned flags) {
    Rules r;
    const auto& row=event.data;
    r.training(row.course);
    // 40F430 compares the label after the two-character region prefix.
    r.tandem=row.label.size()>=2 && row.label.compare(2,std::string::npos,"lt20005")==0;
    // The European disc has tighter bronze times on these lessons.
    // The local guide needs a faster line through the corners, especially
    // at Grand Valley. Leave the event, judge and player controls intact.
    if(row.label=="uklt10004" || row.label=="uklt10007")r.guide_pace=1.04f;
    if(row.label=="uklt20008" || row.label=="uklt30008")r.guide_pace=1.02f;
    if(row.label=="uklt30002")r.guide_pace=1.12f;
    if(row.label=="uklt40003")r.guide_pace=1.09f;
    r.course_experience=event.course_experience;
    r.laps=std::max(1,row.laps);
    r.judge=gt4r::race::LicenseRules::from_row(row.bytes);
    r.challenge=event.challenge();
    r.disqualify=event.test() || r.challenge;
    r.targets=row.target_ms;
    // The required license is an entry condition. TT supplies the pace
    // separately, through its race and course data.
    r.pattern=int(flags&255); // 3A4BD8 copies the low byte, even on the three-sign circuit
    // 3058E8 populates the conductor for school and challenges too.
    // Even 100 percent is observable after the EE conversion for a
    // Challenge opponent (F+464 becomes 3F7FFFFE on its first step).
    r.competition(row.bytes);
    if(!r.disqualify)return r;
    r.section=event.section;
    r.speed_kmh=event.speed;
    r.standing=event.speed==0;
    r.approach=event.approach;
    r.hold_steps=r.judge.time_limit*60;
    if(r.pursuit()) {
        for(size_t i=1;i<r.position.size();++i)
            r.position[i]=float(gt3r::read_le<gt3r::s16>(row.bytes,0x2c+2*i));
    }
    return r;
}

Session::Session(const Runway& runway,ByteSpan section,ByteSpan ad,Rules settings):
    data(AiData::parse(ad)),field(runway),rules(settings) {
    if(!(runway.length>0) || runway.checkpoints.empty()) throw FormatError("Missing circuit gates");
    field.course(data);
    if(field.lines.resolve(6)<0) throw FormatError("No riding line for this course");
    // 2F1878, 2F1658 and 3A2048 use the first driver set regardless
    // of the rider's skill. A test section supplies its own start instead.
    if(rules.course_start && !rules.standing && !rules.disqualify && rules.players==1 && rules.approach<0) {
        gt4r::race::CourseStart start;
        gt4r::race::apply_drivers_file(start,ad);
        if(rules.trial) {
            if(rules.practice) {
                const auto slots=gt4r::race::practice_starts(start,std::clamp(rules.practice_entries,2,4));
                for(auto& slot:slots)practice_distances.push_back(slot.distance_m);
                rules.approach=-int(slots[0].distance_m);
                rules.speed_kmh=int(slots[0].speed_kmh);
                rules.interval=slots[1].distance_m-slots[0].distance_m;
            } else if(start.free_distance_m>0 && start.free_speed_kmh>0) {
                rules.approach=int(start.free_distance_m);
                rules.speed_kmh=int(start.free_speed_kmh);
            } else {
                rules.standing=true;
                start_grid=runway.grid;
            }
            if(!rules.standing)rules.rolling_ticks=180; // kind 3, 30BE94
        } else {
            rules.approach=int(start.distance_m);
            rules.speed_kmh=int(start.speed_kmh);
            rules.interval=start.spacing_m;
        }
    }
    course.length=F(runway.length);
    if(rules.section>=0) {
        const auto sections=gt4r::race::road_sections(section);
        if(size_t(rules.section)>=sections.size()) throw FormatError("Missing test section");
        const auto& test=sections[rules.section];
        if(rules.start<0) rules.start=test.start;
        if(rules.goal<0) rules.goal=test.goal;
        start_grid=test.grid;
        // 34AFD0 / 34B048 select 3854A0 / 3854D0 when the course
        // holds a section. Its own list zero replaces the full lap's.
        const size_t at=gt3r::rd32(section,0x9c)+32*size_t(rules.section);
        if(gt3r::rd16(section,at+8)) {
            const size_t list=gt3r::rd32(section,at+0x14);
            if(list>section.size() || section.size()-list<8)throw FormatError("Invalid TT sector list");
            const size_t count=gt3r::rd32(section,list),base=gt3r::rd32(section,list+4);
            if(base>section.size() || count>(section.size()-base)/4)throw FormatError("Invalid TT sector positions");
            course.sectors=unsigned(std::min(count,course.sector.size()));
            for(unsigned i=0;i<course.sectors;++i)course.sector[i]=F::raw(gt3r::rd32(section,base+4*i));
        }
    } else {
        for(float v:gt4r::race::road_list(section,0))
            if(course.sectors<course.sector.size())course.sector[course.sectors++]=F(v);
    }
    if(rules.circle || (rules.standing && (rules.players==2 || rules.online))) start_grid=runway.grid;
    if(rules.signal && !runway.grid.empty()) {
        start_grid=runway.grid;
        rules.start=field.length-(runway.checkpoints.front().middle.x-start_grid.front().pos.x);
        field.ground.distance_along(start_grid.front().pos,rules.start);
    }
    if(rules.start<0) rules.start=0;
    if(rules.goal>=0) course.goal=F(rules.goal);
    course.start=F(rules.start);
    // Free Run allocates the shadow session before the first begin().
    field.ghost_slot=rules.ghost_wheels();
    field.judging=rules.disqualify;
    field.pursuit=rules.pursuit();
}

float Session::wrap(float s) const {
    s=std::fmod(s,field.length);
    return s<0?s+field.length:s;
}
float Session::span(float a,float b) const {
    const float v=a-b;
    return v>field.length*.5f?v-field.length:v< -field.length*.5f?v+field.length:v;
}
Path Session::path(float station,int line) const {
    const auto& lines=field.lines;
    const int k=lines.resolve(line);
    auto sample=[&](float s) {
        Vec3 pt,dir;
        float x,y,h;
        if(k>=0 && lines.evaluate(k,0,wrap(s),x,y,h)) pt={x,h,-y};
        else field.ground.middle_at(wrap(s),pt,dir);
        gt4r::sim::GroundHit hit;
        if(field.ground.at_place(pt,hit)) pt.y=hit.point.y;
        return pt;
    };
    const Vec3 here=sample(station),after=sample(station+2);
    return {here,std::atan2(here.x-after.x,here.z-after.z)};
}
Start Session::start(size_t i,int& crossings,bool& behind) const {
    auto result=field.bikes[i].start;
    result.slot=unsigned(i);
    const auto n=field.bikes.size();
    const bool test=rules.goal>=0;
    // The single race is a pursuit. The human crosses the line last.
    // 2E93E8 uses the difference in starting places. Two bikes
    // have their own spacing at +26 (default 30 m, 2F19F4..2F1A84).
    float spacing=rules.interval;
    if(rules.course_start && !rules.trial && !rules.disqualify && n==2 && rules.players==1) {
        const auto& set=data.sets.front();
        spacing=set && (*set)[0x26]?float((*set)[0x26]):30.f;
    } else if(!rules.course_start)spacing=std::min(field.length/(float(n)*4),spacing);
    const size_t place=rules.places.empty()?(i?i-1:n-1):size_t(rules.places.at(i));
    // 2E93E8 subtracts *this* entrant's grid number from the
    // player's. Qualifying can put bikes behind the player.
    const size_t player=rules.places.empty()?n-1:size_t(rules.places[0]);
    float offset=float(int(player)-int(place))*spacing;
    const size_t grid=rules.online?place:i;
    if(rules.players>1 || rules.standing) offset=-float(grid)*4;
    float station=rules.start+offset;
    if(rules.line_start && rules.course_start && rules.disqualify && !rules.standing && rules.approach>0) {
        const int offset=rules.pursuit() && i>0?int(rules.position[i]):-rules.approach;
        const auto grid=timing::TestGrid::from(F(field.length),rules.section>=0?F(rules.start):F{},offset);
        station=float(grid.distance);
        crossings=grid.crossings;
    } else if(i<practice_distances.size())station=rules.start+practice_distances[i];
    else if(rules.pursuit() && i>0)station=rules.position[i];
    else if(rules.entry_start && i>0 && rules.position[i])station=rules.start+rules.position[i];
    else if(!rules.standing && rules.approach>=0) station-=rules.approach;
    else if(!test && !rules.standing) station-=std::min(field.length*.08f,60.f);
    if(rules.standing && !test) station-=6;
    // 3A1D50. Both riders move onto the riding line when either
    // side has a handicap. The sign selects the leading rider.
    const auto handicap=gt4r::race::handicap_start(rules.handicap,i);
    if(handicap)station=rules.start+handicap->distance;
    // 2E9418 picks the starting driver from the signed grid
    // distance, before projecting the point onto the racing line.
    behind=station<rules.start;
    auto at=path(station);
    if(handicap || (!rules.standing && rules.course_start && rules.approach>0)) {
        // 2F0920 → 437788 uses the neighbouring line point as the
        // interpolation hint and a second sample ten metres ahead.
        gt4r::sim::ai::CourseLines::StartPlace grid;
        if(rules.line_start?motion::line_start(field.lines,F(station),grid)
                           :field.lines.start_place(6,F(station),false,grid))
            at={{grid.x.host(),grid.h.host(),-grid.y.host()},grid.heading.host()};
    }
    if(!handicap && grid<start_grid.size() && (rules.standing || rules.approach<=0)) {
        const auto& g=start_grid[grid];
        at.point=g.pos;
        // 2F1D8C, 34ADD8, 30B9CC use the same calculation for a
        // section grid and a full-course grid. The mark is the nose.
        const F angle=F(g.heading)+F::raw(0x40490fda);
        const F nose=field.bikes[i].input().params(0);
        at.heading=angle.host();
        at.point.x=(F(g.pos.x)+nose*gt3r::ee::sin(angle)).host();
        at.point.z=(F(g.pos.z)+nose*gt3r::ee::cos(angle)).host();
        at.point.y=(F(g.pos.y)+F(.5f)).host();
    } else if(!handicap && (rules.players==2 || (rules.standing && n>1))) {
        const float shift=grid%2?-.95f:.95f;
        at.point.x+=std::cos(at.heading)*shift;
        at.point.z-=std::sin(at.heading)*shift;
    }
    result.x=at.point.x;
    result.y=at.point.y;
    result.z=at.point.z;
    result.heading=at.heading;
    // 2F1428 / 3A48C0. A zero rival byte inherits the player's
    // speed. 30BEE0 converts that integer only once, after selection.
    const bool rival=i>0 && (rules.pursuit() || (rules.entry_start && rules.position[i]));
    const int kmh=rival && rules.entry_kmh[i]?rules.entry_kmh[i]:rules.speed_kmh;
    if(!rival && rules.standing)result.speed=0;
    else if(!rival && !rules.course_start)result.speed=kmh/3.6f; // legacy local files without course placement
    else result.speed=(gt3r::ee::int_to_f(kmh)*F::raw(0x3e8e38e3)).host();
    return result;
}

void Session::rider(size_t i) {
    field.bikes[i].configure(data,field.lines,cpu[i],rules.driver.read(),rules.course_experience);
}
void Session::seats(std::vector<RiderSetup> setup,fall::RecoveryClip clip) {
    if(!entries.empty() || setup.size()!=field.bikes.size())throw FormatError("Invalid TT rider setup");
    mounts=std::move(setup);
    recovery=std::move(clip);
    if(rules.tandem && mounts.size()!=1)throw FormatError("Expected one motorcycle in tandem lesson");
    riders.resize(mounts.size()+size_t(rules.tandem));
}

// 36A790..36A7F4 uses one fixed rear suit at 175 cm.
static const posture::Skeleton& passenger_rest() {
    static const auto rest=RiderDimensions(175).skeleton();
    return rest;
}

void Session::place_rider(size_t i) {
    if(mounts.empty())return;
    auto& seat=riders.at(i);
    const auto& model=mounts.at(i);
    const auto& bike=field.bikes.at(i);
    // RaceSplitBattle::vf85 returns 1 (33EF98), vs RaceBase's 0.
    // 33AB04 passes it to 36A428 -> 343D40, writing J+3B28.
    seat.reduced=(rules.players==2 && !rules.online) || rules.tandem;
    seat.riding.tandem=rules.tandem;
    seat.riding.form=bike.start.form;
    seat.riding.height=model.height;
    seat.place(bike,model.rig,model.skeleton,&field);
    if(rules.tandem) {
        auto& rear=riders.back();
        rear.reduced=rear.riding.tandem=rear.riding.passenger=true;
        rear.riding.form=bike.start.form;
        rear.riding.height=175;
        rear.place(bike,model.rig,passenger_rest(),&field);
    }
}

// 2F2960 calls 32EF68 once per rider, after motorcycle motion and before
// the race callbacks. A wall sweep may cause a fall even if both wheels
// and the bike body missed. Launch starts on the next rider tick.
void Session::move_riders() {
    if(mounts.empty())return;
    const auto edges=fall::walls::runway_edges(field.walls);
    for(size_t i=0;i<mounts.size();++i) {
        auto& bike=field.bikes[i];
        auto& seat=riders[i];
        const auto& model=mounts[i];
        seat.advance(bike,model.rig,model.skeleton,false,&field,&recovery);
        seat.check_wall(bike,model.rig,edges);
        if(rules.tandem) {
            // The second seat uses the driver's updated pose. Only seat
            // zero calls the wall sweep at 32EF68.
            const auto& r=seat.riding.pose;
            riders.back().advance(bike,model.rig,passenger_rest(),false,&field,&recovery,
                                  {r.at(0xcc),r.at(0xd0),r.at(0xd4)});
        }
    }
}

void Session::begin(bool demo) {
    const auto n=field.bikes.size();
    if(n<1 || n>size_t(rules.online?kMaxField:4) || rules.players<1 || size_t(rules.players)>n)
        throw FormatError("Invalid motorcycle field");
    if(rules.online && (!rules.standing || rules.players<2 || rules.disqualify || rules.entry_start || rules.trial))
        throw FormatError("Invalid online race rules");
    if(!mounts.empty() && mounts.size()!=n)throw FormatError("Incomplete TT rider setup");
    if(!rules.places.empty()) {
        auto order=rules.places;
        std::sort(order.begin(),order.end());
        if(order.size()!=n || rules.trial || rules.disqualify ||
           (!rules.online && (rules.standing || rules.players!=1)))
            throw FormatError("Wrong race for a starting order");
        for(size_t i=0;i<n;++i)if(order[i]!=int(i))throw FormatError("Invalid starting order");
    }
    // School reuses this session when moving between the menu and race.
    field.ghost_slot=rules.ghost_wheels();
    exercise_demo=demo && rules.exercise();
    signals={}; // RaceCourse 34A7D0
    splits={};
    fastest={};
    entries.assign(n,{});
    cpu.assign(n,false);
    done=false;
    result_step=0;
    winner=-1;
    clock={};
    timer={};
    // 2E9458 (Single Player) holds the race clock on the approach.
    // Free Run, Practice, Battle, License and Challenge have other
    // startup callbacks. Only 2E95B8 releases this latch.
    clock.await_line=rules.players==1 && !rules.trial && !rules.disqualify && !rules.entry_start &&
        !rules.standing && rules.course_start && rules.approach>0 && rules.speed_kmh>0;
    held_ticks=0;
    field.steps=0;
    field.no_contact=0;
    field.seed=1;
    field.hits.clear();
    if(objects)bodies.reset(*objects,field.ground);
    field.penalties=rules.limits;
    if(field.judging) field.penalties={gt3r::u8(rules.judge.car_limit),gt3r::u8(rules.judge.wall_limit),0,gt3r::u8(rules.judge.pylons),0};
    else if(rules.penalty_seconds>0) field.penalties={1,1,gt3r::u8(std::min(254,rules.penalty_seconds)),0,0};
    rank={};
    rank.count=int(n);
    rank.length=course.length;
    // 30DE88. At an equal crossing count, a single classified
    // rider sorts ahead only for a goal test or open course. The
    // COURSE +12 byte is zero for all 42 US TT courses.
    rank.finish_first=rules.judge.kind==2;
    rank.rolling=demo; // the guide in slot zero remains the reference even under CPU control
    for(size_t i=0;i<n;++i) {
        auto& b=field.bikes[i];
        b.event_setup=rules.event_setup;
        b.wear=rules.wear.bytes[0x68]?&rules.wear:nullptr;
        cpu[i]=(demo && !exercise_demo) || int(i)>=rules.players;
        const auto category=b.input().params.byte(0x31);
        b.driver_grip=rules.online && int(i)>=rules.players ? rules.online_cpu_grip[i] : rules.grip(category);
        const auto d=rules.driver.read();
        b.params.grid_grip(cpu[i] && rules.use_class_grip,{d.byte(4+category),d.byte(8+category)});
        b.signal_pit=!rules.disqualify || rules.challenge;
        // 3A3594 sets the school gate, 3A46D8 clears it again for Challenge.
        b.inhibit_weight_shift=rules.disqualify && !rules.challenge;
        int preset=0;
        bool behind=false;
        b.place(field.ground,start(i,preset,behind));
        // 30B234 -> 2EA5F8 copies the wheel preset into F+463.
        // 2EB834 uses the bike lean path regardless of this byte.
        if((rules.online || i<rules.steering_type.size()) && int(i)<rules.players) {
            const auto type=rules.online?rules.online_steering[i]:rules.steering_type[i];
            b.state.byte(0x463,type==1?2:type==2?3:1);
        }
        b.state.byte(0x6b9,int(i)<rules.players && rules.strict_judgment);
        rider(i);
        if(demo && i==0 && !exercise_demo && rules.guide_pace!=1)
            b.profile.put(4,b.profile(4)*F(rules.guide_pace));
        // 30B420 and 30B52C. Player option +1174 contributes bit 3
        // to the control flags. The CPU path bypasses these bits.
        if(!cpu[i] && (rules.active_steering&(1u<<i)))b.state.bytes[0x505]|=8;
        auto& e=entries[i];
        auto& s=b.state;
        // Entry +1200 -> 3034F0 copies the 32-byte condition record.
        // 109DC0 (event Preview) skips 10C4E8. Its full grid
        // retains the fresh condition from 3691FC -> 2E4550.
        if(!demo && (rules.condition_mask&(1u<<i)))s.byte(0x608,0);
        // 3A3458 clears automatic tuck for License and Training.
        if(rules.disqualify && !rules.challenge)s.byte(0x69c,0);
        e.station=s.get(0x4c4);
        e.previous=e.station;
        e.progress=span(e.station,rules.start);
        if(rules.rolling_ticks && i==0 && e.progress>0)e.progress-=field.length;
        if(rules.standing && rules.goal>=0) e.progress=0;
        e.on_clock=e.progress>=0 || rules.standing;
        // 2E9418 picks start kind 2 behind the line. 30BE84 applies
        // it after the line targets, including source 2 in a preview.
        const bool pursuit_start=rules.event_setup && rules.players==1 && !rules.trial && !rules.disqualify && rules.course_start;
        if(pursuit_start && !rules.standing && !rules.entry_start && rules.approach>0)
            e.on_clock=!behind;
        if((!cpu[i] || pursuit_start) && !e.on_clock) {
            // A lap race hands over at the line. A free run releases
            // the temporary driver on a timer, well before timing starts.
            s.byte(0x487,1);
            s.byte(0x546,12); // 30BE90 includes the untimed drive to the line
            if(rules.rolling_ticks)s.half(0x5b0,rules.rolling_ticks);
        }
        e.furthest=e.progress;
        // 30BB14..30BC60. A grid behind the line can begin in the
        // last sector even in a timed section. At the last sector TT
        // rewinds the marker to zero for the next start crossing.
        while(e.sector<course.sectors && e.station>=course.sector[e.sector].host())++e.sector;
        // 30BBC8 retains an explicit positive count even when the
        // section starts in the final sector (Junior 1 at Tsukuba).
        int crossings=preset?preset:1;
        if(!preset && e.sector==course.sectors) {
            const bool before_goal=rules.goal>=1 && rules.goal<=field.length-1 && e.station<rules.goal;
            if(!before_goal && e.station>=field.length*.5f)crossings=0;
            e.sector=0;
        }
        s.half(0x4cc,crossings);
        s.byte(0x4ce,e.sector);
        // 30B184..D0 tests the signed start before normalizing it.
        // Behind station zero the lap line owns the release (N-9).
        // A positive approach to a timed section arms its own gate.
        if(rules.line_start && rules.disqualify && !rules.standing && rules.section>=0 &&
           rules.start>=1 && rules.start<=field.length-1 && preset>0)
            s.byte(0x677,e.on_clock?2:1);
        // 2F1AEC drops the course speed for an explicit grid.
        // Free Run and License use the player's event byte. Practice
        // clears both bytes for the player after setup at 3A2274.
        const bool course_speed=!rules.trial && !rules.disqualify && !rules.entry_start;
        const int kmh=course_speed?rules.speed_kmh:rules.entry_kmh[i];
        if(rules.course_start && !(rules.practice && !i))b.start_pace(kmh,F(field.length));
        s.number(0x630,0);
        // 3A2610 seeds Free Practice from entry +117C. Its standings
        // remain in grid order until somebody sets a quicker lap.
        rank.order[i]=int(rules.practice?(i+1)%n:i);
    }
    field.rebuild();
    for(auto& rider:riders)rider.buffer=false;
    for(size_t i=0;i<mounts.size();++i)place_rider(i);
    order();
}

void Session::rejoin(size_t i) {
    auto& e=entries[i];
    auto& b=field.bikes[i];
    auto& s=b.state;
    s.byte(0x69d,s.bytes[0x69d]&~0x24);
    int line=b.driver.bytes[0x1c];
    // 305150 uses the preceding sector's signal bit, or the main
    // line before the first sign. 2F0B38 reads course type from
    // COURSE +12. Every one of the 42 US TT rows is type zero.
    if(rules.judge.kind==9) {
        const int sector=s.bytes[0x4ce];
        line=sector==0?6:right(unsigned(sector-1))?1:2;
    }
    motion::ContactPose pose{};
    motion::relocate(b,field.ground,field.lines,0,line,false,&pose);
    field.reset(i,&pose);
    gt4r::sim::collide::pair_tables(field.bodies);
    e.station=s.get(0x4c4);
    e.previous=e.station;
    e.crashed=false;
    e.relocated=true;
    ++e.resets;
    // Timed returns place the rider before this tick's first bike step.
    place_rider(i);
}
void Session::reset(size_t i) {
    if(done || entries.at(i).finished)return;
    if(i==0 && rules.disqualify) {fail("Retired");done=true;return;}
    // R-Spec's manual reset uses the same placement as a timed return.
    rejoin(i);
    entries[i].manual_reset=true;
    field.bikes[i].state.half(0x69e,rules.rejoin_exclusion() && entries.size()>=2?-180:0);
}

void Session::checkpoint(size_t i) {
    auto& e=entries[i];
    auto& b=field.bikes[i];
    e.relocated=e.scored=e.improved=false;
    e.ghost.reset();
    e.previous=e.station;
    const auto status=motion::recovery(b.input(),rules.rejoin_exclusion(),unsigned(entries.size()));
    if(status.relocate)rejoin(i);
    // 2E5670 writes the exclusion timer after 30AA90 has zeroed it.
    b.state.half(0x69e,status.ticks);
}

float Session::progress(size_t i) const {
    return entries.at(i).progress;
}
u32 Session::lap_time(size_t i) const {
    const auto& e=entries.at(i);
    if(e.finished) return e.last;
    return !e.on_clock || elapsed()<e.stamp?0:elapsed()-e.stamp;
}

void Session::order() {
    for(size_t i=0;i<entries.size();++i)rank.riders[i]=timing::Rider::read(field.bikes[i].state.read());
    if(rules.practice) {
        // 3A26F8 / 305C78. The normal lap-and-distance ordering
        // reverses two practice riders straddling a timing gate.
        auto best=[&](int i){return field.bikes[i].state.read().word(0x634);};
        for(int i=1;i<rank.count;++i) {
            int j=i;
            while(j && best(rank.order[j])<best(rank.order[j-1])) {
                std::swap(rank.order[j],rank.order[j-1]);
                --j;
            }
        }
    } else rank.rank();
    if(rules.online)std::stable_partition(rank.order.begin(),rank.order.begin()+rank.count,
        [this](int i){return !field.bikes[i].state.bytes[0x461];});
    for(int i=0;i<rank.count;++i) {
        const int index=rank.order[i];
        entries[index].place=i+1;
        field.bikes[index].state.byte(0x4cf,i+1);
    }
}

// 2F2B1C .. 2F2F00, after the insertion pass. The per-bike
// multiplier is read at the next preparation (30DBD0). Do not scale
// the session clock, the input samples or the number of field steps.
void Session::adjust_pace() {
    if(rules.pace_mode<0 || rules.pace_mode>4 || rank.count<2)return;
    const auto scales=rank.pace(rules.pace,rules.pace_mode);
    for(int i=0;i<rank.count;++i)
        field.bikes[i].state.put(0x464,scales.factor[i]);
}

// 2E9578 and 3A1E40 take the same branch into 2FB768.
// Free Run, Practice and ordinary school tests have an empty vf18.
// The last sector is recorded before the lap clock moves.
void Session::record_split(size_t i,const timing::Gate& gate) {
    if(rules.trial || (rules.disqualify && !rules.challenge))return;
    auto& e=entries[i];
    auto& row=splits.at(gate.sector);
    const int behind=row.record(int(i),gate.index-1,gate.ms,e.split_at,e.sectors[gate.sector]);
    if(!behind || field.bikes[i].state.bytes[0x64e])return;
    e.panels.difference(0,behind);
    if(e.place==2 && rank.order[0]!=int(i))entries[rank.order[0]].panels.difference(0,-behind);
}

std::optional<int> Session::post_splits() {
    std::optional<int> player_gap;
    std::array<int,kMaxField> places;
    for(size_t i=0;i<entries.size();++i)places[i]=entries[i].place;
    for(size_t s=0;s<=course.sectors;++s) {
        auto& row=splits[s];
        if(row.frozen==row.count)continue;
        const auto events=row.post(std::span(places).first(entries.size()));
        for(int k=0;k<events.count;++k) {
            const auto [rider,ms]=events.events[k];
            if(field.bikes[rider].state.bytes[0x64e])continue;
            if(rules.challenge && entries.size()>1) {
                if(!rider)player_gap=ms;
            } else entries[rider].panels.difference(ms);
        }
    }
    return player_gap;
}

// 30AA58 clears the incident flags at the line. The Free Run
// conductor calls 3A2B48 even on the initial crossing. A bike
// still down at the line cannot begin a valid flying lap.
void Entry::next_lap(motion::Fields& s,bool free_run) {
    manual_reset=false;
    s.byte(0x4d6,0);
    s.byte(0x4d3,free_run && (s.bytes[0x69d]&4)?1:0);
}

void Session::score(size_t i) {
    auto& e=entries[i];
    auto& b=field.bikes[i];
    auto& s=b.state;
    const bool fall=b.input().flag(4);
    if(fall && !e.crashed)++e.falls;
    e.crashed=fall;
    const auto r=timing::Rider::read(s.read());
    const bool test_start=rules.line_start && rules.disqualify && !rules.standing && rules.goal>=0;
    const auto z=timing::cross(course,r,r.previous,gt3r::u8(e.sector),
                               test_start?s.bytes[0x677]:e.on_clock?0:1,clock.race);
    if(test_start)s.byte(0x677,z.mark); // 2FC924 follows 3A3D30
    s.put(0x908,z.history);
    s.put(0x66c,z.speed);
    s.half(0x4cc,z.crossings);
    s.byte(0x4d0,z.back);
    s.byte(0x4ce,z.sector);
    e.sector=z.sector;
    e.station=r.station.host();
    const float advance=span(e.station,e.previous);
    if(std::abs(advance)<10) e.progress+=advance;
    e.furthest=std::max(e.furthest,e.progress);
    // 2FBAB4, 3A2584 and 3A3000 pass F+4D3 to 305DD8.
    // A timed rejoin or an active speed cap alone need not reject
    // the lap. Keep the optional host reset out of the EE flags.
    const auto rejected=[&] {return e.manual_reset || s.bytes[0x4d3];};
    const auto direction=[&] {
        const auto& contact=field.bodies[i];
        const auto d=timing::direction(s.read(),z.reverse,contact.wall_hit || contact.car_hit);
        s.half(0x6ba,d.count);
        s.byte(0x4d1,d.flags);
        s.byte(0x616,d.warning);
    };
    if(e.finished)return direction();
    auto finish=[&](u32 ms,bool failed){
        e.time=ms;
        e.finished=true;
        e.failed=failed;
        s.byte(0x4d2,1);
        s.number(0x630,ms);
        if(!failed && winner<0) winner=int(i);
    };
    for(unsigned k=0;k<z.count;++k) {
        const auto& gate=z.gates[k];
        if(gate.kind==timing::Gate::Split || gate.kind==timing::Gate::Lap)record_split(i,gate);
        if(gate.kind==timing::Gate::Split && !s.bytes[0x461] && !s.bytes[0x64e]) {
            e.split=gate.duration;
            // 305CB0 publishes the lap clock, not this sector's duration.
            // The ordinary License and Challenge displays ignore vf53.
            if(!rules.disqualify)e.panels.call(timing::RacePanels::Cue::Split,gate.sector+1);
            // 305C80 rejects every non-live conductor mode. Replays
            // and previews still post the split and lap notices.
            if(!rank.rolling && !rules.playback && !rejected()) {
                const auto previous=fastest.elapsed[gate.sector];
                if(rules.trial && previous!=timing::no_time)e.panels.difference(int(e.split)-int(previous));
                e.current_lap.elapsed[gate.sector]=e.split;
            }
        }
        const bool section_line=rules.goal>=0 && !e.on_clock && z.wrapped &&
            (test_start?!s.bytes[0x677]:(rules.start<1 || rules.start>field.length-1));
        if((gate.kind==timing::Gate::Start && rules.goal<0) || gate.kind==timing::Gate::Section || section_line) {
            e.on_clock=true;
            e.line_fraction=gate.fraction;
            clock.await_line=false;
            // 2E95B8 (Single Player) releases the rider. 2FBA60
            // (Battle) returns immediately. Neither resets the clock
            // at the line. Free Run, Practice and tests record the gate.
            // 3A3D68 clears the mark while calling 3A3A90.
            if(rules.trial || rules.practice || (rules.disqualify && !rules.standing &&
               (gate.kind==timing::Gate::Section || !s.bytes[0x677]))) {
                e.stamp=gate.ms;
                s.number(0x630,gate.ms);
            }
            if(rules.trial && !rules.practice)e.next_lap(s,true);
            else e.manual_reset=false;
            e.progress=span(e.station,rules.start);
            if(s.bytes[0x487]==1) {
                b.handover(field.lines);
                s.half(0x5b0,0);
                e.handover=field.steps;
            }
        }
        const bool section=rules.goal>=0;
        const bool complete=section ? gate.kind==timing::Gate::Goal ||
                ((rules.goal<1 || rules.goal>field.length-1) && z.wrapped) : gate.kind==timing::Gate::Lap;
        if(!complete || e.finished || !e.on_clock || rules.stop_box) continue;
        if(rules.disqualify) {
            // 3A3B50 supplies the total time since the start stamp.
            // It neither awards laps nor updates F+630 on earlier laps.
            ++e.laps;
            if(!section)e.progress=field.length*e.laps+e.station;
            if(section || e.laps==rules.laps) {
                finish_test(i,gate.ms-e.stamp);
                s.number(0x630,gate.ms); // 3A3C44 (lap) or 3A3E18 (section)
            }
            continue;
        }
        e.scored=true;
        e.line_fraction=gate.fraction;
        e.last=gate.ms-e.stamp;
        if(!s.bytes[0x461] && !s.bytes[0x64e]) {
            e.panels.call(timing::RacePanels::Cue::Lap);
            // 305E54 calls the same guard before 3767E8.
            if(!rank.rolling && !rules.playback && !rejected()) {
                e.current_lap.total=e.last;
                e.best_lap.improve(e.current_lap);
                if(rules.trial && fastest.total!=timing::no_time)
                    e.panels.difference(int(e.last)-int(fastest.total));
                fastest.improve(e.current_lap);
            }
        }
        e.stamp=gate.ms;
        ++e.laps;
        if(!section) e.progress=field.length*e.laps+e.station;
        e.previous_best=e.best;
        // 2FBA68 sees the incremented crossing count and the old order.
        // A lapped rider finishes on the next lap after the leader.
        const bool leader_done=!rules.disqualify && !rules.trial && entries[rank.order[0]].finished;
        const auto crossing=timing::Rider::read(s.read());
        const auto lap=timing::score(crossing,e.stamp,e.last,e.best?e.best:359999999u,e.laps-1,rejected(),e.laps,
                                     rules.trial?0:rules.laps,rules.trial?0:rules.limit_minutes,
                                     e.place==1,leader_done,rules.trial);
        e.improved=lap.best<359999999u && (!e.best || lap.best<e.best);
        if(e.improved) {
            e.best=lap.best;
            s.number(0x634,e.best);
            s.half(0x698,lap.number);
        }
        e.next_lap(s,rules.trial && !rules.practice);
        s.number(0x630,e.stamp);
        if(section || lap.finish) {
            finish(gate.ms,false);
            if (!rules.disqualify && !(r.driver>=2 && r.driver<=4))
                b.finish(lap.driver,rules.driver.read());
        }
    }
    direction();
}

void Session::collide_objects() {
    if(!objects || objects->placements.empty())return;
    // 2E0C60 and 2DFA28 read the committed collision bodies. The
    // wheel solution in F holds a different velocity on some frames.
    std::array<const CourseObjects::Bike*,kMaxField> boxes{};
    for(size_t i=0;i<entries.size();++i) {
        entries[i].cone_hit=false;
        if(!(rules.online && field.bikes[i].state.bytes[0x461]) && !motion::excluded(field.bikes[i].input()))
            boxes.at(i)=&field.bodies[i];
    }
    bodies.step(*objects,field.ground,field.walls,std::span(boxes).first(entries.size()));
    // 2DF9AC forwards each signed impulse, in object list order.
    for(const auto& hit:bodies.hits()) {
        entries[hit.slot].cone_hit=true;
        field.report_contact(hit.slot,2,9,hit.impulse);
    }
}

void Session::finish_test(size_t slot,u32 time,Fault fault) {
    auto& e=entries[slot];
    auto& b=field.bikes[slot];
    auto& s=b.state;
    const auto before=timing::Rider::read(s.read());
    const int driver=timing::finish_driver(end_mode(rules.judge,fault),before,false);
    s.byte(0x4d2,1);
    if(before.driver<2 || before.driver>4)b.finish(driver,rules.driver.read());
    e.finished=true;
    e.failed=fault!=Fault::None;
    e.time=time;
    // 3A50C4 branches to the return before 305DD8 in the Quick
    // background ride. The line and end driver are still updated.
    if(rules.school_preview && !e.failed)return;
    if(e.failed) {
        e.test_code=-1;
        e.best=0;
        if(winner==int(slot))winner=-1;
    } else if(!slot && rules.pursuit() && rules.hold_steps && !e.lead_ticks) {
        // 3A51D0..5218 checks the counter before this tick's judge.
        // Crossing behind the opponent gives an unclassified result,
        // not a disqualification. A partial lead at the line counts.
        e.test_code=0;
        if(winner<0 && entries.size()>1)winner=rank.order[0]==0?rank.order[1]:rank.order[0];
    } else {
        // 3A5048 -> 305DD8 -> 305C48. The stamp is owned by the
        // particular gate. A stop and a lead timeout leave it alone.
        e.scored=true;
        e.last=time;
        e.improved=time<s.read().word(0x634) && !s.bytes[0x4d3];
        if(e.improved) {
            e.best=time;
            if(!cpu[slot]) {
                s.number(0x634,time);
                s.half(0x698,s.read().half(0x4cc)-1);
            }
        }
        e.test_code=test_result(time,rules.targets);
        if(rules.challenge && !slot) {
            if(e.test_code>0)winner=0;
        } else if(winner<0)winner=int(slot);
    }
    // 3A4E80 releases the other riders when a live test ends.
    if(!cpu[slot])for(auto& other:field.bikes)if(other.state.bytes[0x486]==2)
        other.finish(5,rules.driver.read());
}

void Session::fail(const std::string& reason,Fault fault) {
    entries[0].fault=reason;
    finish_test(0,elapsed(),fault);
}

void SignalBoard::update(const timing::Course& course,motion::Record bike,unsigned pattern) {
    // 33D7A4 asks 2E5E70 for the viewed bike at fraction zero. The
    // stored substep still contributes. 34B0D8 / 5557F8 is lower_bound:
    // a position exactly on a marker has not yet passed that marker.
    const F t=F{}+bike(0x470);
    const F station=bike(0x908)*t+bike(0x4c4)*(F(1.f)-t);
    const auto begin=course.sector.begin();
    const auto n=std::lower_bound(begin,begin+course.sectors,station)-begin;
    if(n && lamps[n-1]<0)lamps[n-1]=(pattern>>(n-1))&1;
}

unsigned Session::sign() const {
    const auto sector=entries.at(0).sector;
    return sector?sector-1:0;
}

u32 Session::result_time() const {
    const auto& e=entries.at(0);
    if(rules.disqualify && !rules.pursuit() && e.finished && !e.failed) {
        if(rules.goal>=0 || rules.laps==1)return e.last;
    }
    return e.time;
}

u32 Session::judge_time() const {
    // 3A5274 skips both writes in playback. Keep the predicted
    // finish for the movie's sounds and for validation.
    if(rules.playback)return timing::no_time;
    const auto& e=entries.at(0);
    // 3A4F18 and 3A5208 discard the record for a foul or a failed
    // pursuit. A missed timed target still records the actual time.
    if(e.failed || (rules.pursuit() && e.test_code==0))return 359999999;
    return result_time();
}

void Session::inspect() {
    auto& e=entries[0];
    auto& b=field.bikes[0];
    auto& s=b.state;
    if(s.bytes[0x486]==0 && (s.bytes[0x69d]&4))s.half(0x69e,0x7fff);
    if(e.failed || e.finished)return;
    if(rules.disqualify) {
        switch(violation(s.read())) {
            case Fault::WrongWay:return fail("Wrong way",Fault::WrongWay);
            case Fault::OffCourse:return fail(rules.stop_box && b.patch.pit==2?"Beyond the stop area":"Off course",Fault::OffCourse);
            case Fault::PitLane:return fail("Entered pit lane",Fault::PitLane);
            case Fault::Contact:
                if(e.crashed)return fail("Rider fell");
                if(e.cone_hit)return fail("Hit a cone");
                // 2E57F0 can report the fall of a CPU that touched only
                // another CPU. The result identifies the fault, not the rider.
                return fail("Contact");
            default:break;
        }
    }
    // 3A5624. With a nonzero target the last hit completes the
    // exercise on the next conductor call, relative to the start.
    if(field.penalties.max_objects && field.penalties.objects==field.penalties.max_objects)
        return finish_test(0,(clock.race+50)/3-e.stamp);
    if(!rules.stop_box)return;
    const auto both=s.bytes[0x753]&s.bytes[0x787];
    // 003A54E4 indexes the current sign by (sector ? sector - 1 : 0).
    // Two wheels have to agree on the flagged lane before it counts.
    if(rules.signal && (both&0xc0)) {
        if(right(sign())==bool(both&0x40))return fail("Wrong side of the sign",Fault::OffCourse);
        e.passed=std::max(e.passed,int(sign()+1));
    }
    if(!(both&4))return;
    // 003A5910 uses the 3-D speed, even if the bike is sliding sideways.
    const F x=s(0x564),y=s(0x568),z=s(0x56c),limit=F::raw(0x3e8e38e3);
    const F speed=gt3r::ee::sqrt((x*x+y*y)+z*z);
    if(speed>limit) return;
    const u32 ticks=clock.race+gt3r::ee::to_int((speed/limit*F(50)).bits);
    e.laps=1;
    finish_test(0,ticks/3-e.stamp);
}

void Session::pursuit() {
    auto& player=entries[0];
    // 3A5048 changes a CPU finisher's driver, then returns before
    // publishing a result. 3A567C checks slot zero's previous place
    // independently of whether its opponents have crossed the line.
    if(player.finished || !rules.hold_steps)return;
    player.leading=player.place==1 && !player.crashed;
    player.lead_ticks=player.leading?std::min(player.lead_ticks+1,rules.hold_steps):0;
    // 3A5A78 counts fixed 60 Hz ticks, independently of the host
    // simulation rate. Keep one counter for the judge, HUD and replay.
    if(player.lead_ticks==rules.hold_steps) {
        finish_test(0,(clock.race+50)/3-player.stamp);
    }
}

// Native demonstrations use the player's controls. The circuit's ordinary
// racing line runs straight into the central wall and the alternate cones.
PadFrame Session::demonstrate() const {
    PadFrame pad{};
    pad.flags=7;
    pad.kind=3;
    const auto& b=field.bikes[0];
    const auto& s=b.state;
    const float d=entries[0].progress,v=s.get(0x55c);
    // These are practice guides, not the disc's recorded rides. They
    // may only submit a pad packet. Keep the same physics and judge
    // used for an ordinary attempt.
    if(rules.circle) {
        // The circle's station follows the runway timing gates at a
        // much greater radius than the motorcycle path. Follow the
        // entry radius of AD line 6 in course space instead.
        const auto& line=field.lines.line(6);
        if(line.empty())return pad;
        const float radius=std::hypot(line.front().x,line.front().y);
        const float x=s.get(0),y=s.get(4),h=s.get(0x590);
        const float distance=std::hypot(x,y);
        if(distance<1 || radius<1)return pad;
        const float outward=v*(y*std::cos(h)-x*std::sin(h))/distance;
        const float acceleration=v*v/radius+2*(distance-radius)+2*outward;
        const float stick=-acceleration/9.8f*std::clamp(v*.2f,0.f,1.f);
        const float pace=std::sqrt(9.8f*radius*5/6)*rules.guide_pace;
        pad.steer=std::lround(std::clamp(stick,-1.f,1.f)*4096);
        pad.throttle=std::lround(std::clamp(pace-v,0.f,1.f)*4096);
        return pad;
    }
    const float remaining=rules.box_metres+12-d;
    const float cap=rules.signal?(rules.signs==5?24.f:23.f):rules.slalom?31.f:75.f;
    if(rules.stop_box && (v*v>16.f*remaining || remaining<9))pad.brake=4096;
    else pad.throttle=std::lround(std::clamp(cap-v,0.f,1.f)*4096.f);
    if(!rules.signal && !rules.slalom)return pad;
    // The exercises share a +X straight. Aim between the flagged sides
    // of Grand Valley's walls, or weave through Fuji's 38.725 m spacing.
    auto offset=[&](float pos){
        if(rules.slalom) {
            const float wave=pos/38.725f;
            // Ten staggered gates, then two banks of cones at the
            // finish. Return to the center with zero lateral velocity
            // instead of crossing to the opposite side an eleventh time.
            if(wave>=10)return -.925f*(1+std::cos(std::min(1.f,wave-10)*3.141593f));
            return -1.85f*std::cos(wave*3.141593f)*std::clamp((wave-.1f)/.58f,0.f,1.f);
        }
        float target=0;
        for(int i=0;i<rules.signs;++i) {
            const bool last=i==rules.signs-1;
            // The last 4 m corridor ends 35 m (three signs) or 30 m
            // (five) before the box. Keep the same approach as the
            // earlier gates and hold the chosen lane inside the box.
            // A wider last turn puts the leaning rider into the wall.
            const float center=last?rules.box_metres+4:123.f+100*i;
            const float u=std::clamp((pos-center)/43.f,-1.f,last?0.f:1.f);
            target+=4.6f*(right(i)?1:-1)*.5f*(1+std::cos(u*3.141593f));
        }
        return target;
    };
    // Account for the time the rider needs to change the lean angle.
    const float tau=rules.slalom?.25f:.33f;
    // The nose is on the grid mark. A controller using distance since
    // spawn is early by a different amount on every motorcycle.
    const float along=rules.slalom && !start_grid.empty()?s.get(0)-start_grid[0].pos.x:d;
    const float x=along+tau*v,accel=s.get(0x58c)*9.8f;
    const float sideways=-s.get(0x568),velocity=sideways+tau*accel;
    const float pos=-s.get(4)-b.start.z+sideways*tau+.5f*accel*tau*tau;
    const float a=offset(x-1),m=offset(x),c=offset(x+1);
    const float kp=rules.slalom?1:4;
    const float kd=rules.slalom?2.f:2.8f;
    const float steering=kp*(m-pos)+kd*(.5f*(c-a)*v-velocity)+(c+a-2*m)*v*v;
    pad.steer=std::lround(std::clamp(-steering/(rules.slalom?8.f:10.f),-1.f,1.f)*4096);
    return pad;
}

size_t Session::Snapshot::size_bytes() const {
    size_t n=sizeof(*this)+bodies.bodies().size()*(sizeof(CourseObjects::Body)+sizeof(int))
        +bodies.hits().size()*sizeof(CourseObjects::Hit)+bodies.contacts().size()*(sizeof(int)+sizeof(float))
        +contacts.size()*sizeof(gt4r::sim::collide::Body)+entries.size()*sizeof(Entry)+riders.size()*sizeof(RiderState);
    for(const auto& bike:bikes) n+=sizeof(bike)+bike.points.size()+bike.state.bytes.size()+
        bike.driver.bytes.size()+bike.view.bytes.size()+bike.feedback.bytes.size()+bike.profile.bytes.size()+
        bike.hull.bytes.size();
    return n;
}
Session::Snapshot Session::capture() const {
    return {this,bodies,clock,timer,rank,splits,fastest,signals,entries,cpu,done,winner,result_step,field.seed,field.steps,held_ticks,field.pairs,
            field.bikes,field.bodies,field.penalties,field.no_contact,riders};
}
// The live lap's starting moment can be given directly to a second
// solo session. Keep the two sessions' ownership and wear data local.
bool Session::restore_ghost(const Session& source,const Snapshot& saved) {
    if(saved.owner!=&source || !source.field.ghost_slot || !field.ghost_slot ||
       &field.ground.road()!=&source.field.ground.road() || saved.bikes.size()!=1 ||
       field.bikes.size()!=1 || saved.bikes[0].params.bytes!=field.bikes[0].params.bytes)return false;
    auto copy=saved;
    copy.owner=this;
    copy.timer={}; // the live Arcade timeout never drives a ghost
    copy.bikes[0].wear=field.bikes[0].wear;
    return restore(copy);
}
bool Session::restore(const Snapshot& s) {
    if(s.owner!=this || s.bikes.size()!=field.bikes.size() || s.riders.size()!=riders.size())return false;
    riders=s.riders;
    bodies=s.bodies;
    clock=s.clock;
    timer=s.timer;
    rank=s.rank;
    splits=s.splits;
    fastest=s.fastest;
    signals=s.signals;
    entries=s.entries;
    cpu=s.cpu;
    done=s.done;
    winner=s.winner;
    result_step=s.result_step;
    field.seed=s.seed;
    field.steps=s.steps;
    held_ticks=s.held_ticks;
    field.pairs=s.pairs;
    field.bikes=s.bikes;
    field.bodies=s.contacts;
    field.penalties=s.penalties;
    field.no_contact=s.no_contact;
    field.hits.clear();
    return true;
}

void Session::hold(std::span<const PadFrame> frames,int remaining) {
    if(!rules.standing || done || field.steps || remaining<0)throw FormatError("Invalid start countdown");
    std::array<PadFrame,kMaxField> in{};
    for(size_t i=0;i<field.bikes.size();++i) {
        // 2F2324..2F2338 runs 2E5670 during the hold as well. An
        // exclusion or recovery already in progress keeps counting down.
        checkpoint(i);
        auto& bike=field.bikes[i];
        bike.state.byte(0x4dc,1);
        if(cpu[i]) {
            const auto launch=motion::launch_throttle(bike.input(),remaining);
            bike.driver.put(0x34,launch.throttle);
            bike.driver.byte(0x3f,launch.rising);
        } else if(i<frames.size() && !exercise_demo)in[i]=frames[i];
    }
    field.tick(std::span(in).first(field.bikes.size()));
    move_riders();
    if(rules.pace_mode>=0 && rules.pace_mode<=4) {
        order();
        adjust_pace();
    }
    field.steps=0;
    ++held_ticks;
}

void Session::tick(std::span<const PadFrame> frames) {
    if(done && !result_step)return;
    // 33C0DC updates the race clock before vf75 runs 2F2140.
    timer.step(field.bikes.front().state.read());
    // 2F2208..2F2298 (Online 2107C0). Each recorded physics tick
    // advances the display accumulator by one. The player is due even
    // if a ghost still has at least half a tick to spend. Live Free Run
    // skips this pass and keeps its crossing fraction until the line.
    if(rules.playback)for(auto& bike:field.bikes) {
        const F remaining=bike.state(0x470)-F(1.f);
        bike.state.put(0x470,remaining<F(-.5f)?F{}:remaining);
    }
    if(held_ticks && !field.steps)for(auto& bike:field.bikes)bike.state.byte(0x4dc,0);
    std::array<PadFrame,kMaxField> in{};
    for(size_t i=0;i<entries.size();++i) {
        checkpoint(i);
        // 4364B4 returns before Online's passing-line selector for
        // layout 1. Traffic still feeds 4313B8 through the driver record.
        const auto& e=entries[i];
        // 2EC4BC samples the human throttle even on a finish driver.
        // The driver takes over later, after 2EA2D8 has written F+481.
        if(i<frames.size() && !e.crashed && !cpu[i]) in[i]=frames[i];
    }
    if(exercise_demo)in[0]=demonstrate();
    field.tick(std::span(in).first(entries.size()));
    move_riders();
    // 2F298C, between the step and the mode's +70 callback.
    if(timer.ticks()==179)for(auto& bike:field.bikes)bike.time_limit(field.lines);
    if(rules.disqualify)track_limits(field.bikes.front().state,rules.challenge);
    else for(int i=0;i<rules.players;++i)
        race_track_limits(field.bikes[i].state,field.penalties.seconds,rules.trial && !rules.practice);
    for(size_t i=0;i<entries.size();++i) {
        // 2F29AC calls virtual +70 before 30DC08 processes crossings.
        // DynamicsConductorFreePractice and FreeRun call 2E6A00
        // once per simulation step, then 2E6C08 and the Start event.
        auto& s=field.bikes[i].state;
        const int left=s.read().half(0x5b0);
        if(left>0) {
            s.half(0x5b0,left-1);
            if(left==1) {
                field.bikes[i].handover(field.lines);
                entries[i].handover=field.steps;
            }
        }
    }
    for(size_t i=0;i<entries.size();++i) {
        const auto slot=size_t(rank.order[i]);
        if(!rules.online || !field.bikes[slot].state.bytes[0x461])score(slot);
    }
    const auto player_gap=post_splits(); // vf1 precedes the new ranks and next clock tick
    for(size_t i=0;i<entries.size();++i) {
        auto& entry=entries[i];
        // 3530A8 gates vf29, but 353108 always advances the line.
        entry.status.step(field.bikes[i].state.read(),!timer.enabled || timer.ticks()>=60,
                          rules.disqualify && !rules.challenge && rules.judge.pylons>0);
        if((rules.standing && field.steps==1) || (entry.handover && entry.handover==field.steps))
            entry.panels.call(timing::RacePanels::Cue::Start);
        entry.panels.step();
    }
    if(rules.disqualify || rules.stop_box) inspect();
    // 3A3E50 visits 3A5358 before 2FBCD8 and 30DEF0. The hold
    // clock uses the previous order and credits the tick just run.
    if(rules.pursuit())pursuit();
    clock.advance(false,clock.await_line);
    order();
    adjust_pace();
    if(rules.challenge && entries.size()>1) {
        auto& e=entries.front();
        const auto crossing=field.bikes.front().state.read().half(0x4cc);
        e.board.step(rules.laps,gt3r::s16(crossing),e.place,rules.hold_steps/60,e.lead_ticks,player_gap);
    }
    // 3A1E78 switches each finisher to the runout driver. Battle
    // continues behind ResultArcade until CB_RACEEXIT posts event 1.
    done=rules.players==1 && entries.front().finished;
    if(rules.players==2 && entries[rank.order[0]].finished)winner=rank.order[0];
    // 37D868 / 37E4E8. Slot zero opens Single. Either slot opens Battle.
    if(!result_step && !rules.trial && (!rules.disqualify || !exercise_demo) &&
       (rules.players==2?winner>=0:done))result_step=field.steps;
    // 2CEE58 runs 2E0B98 after 33C050's conductor steps. A contact
    // changes this frame's state and is judged on the next tick.
    collide_objects();
    if(rules.signal)signals.update(course,field.bikes.front().state.read(),rules.pattern);
}

} // namespace tt::race
