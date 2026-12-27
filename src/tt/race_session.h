#pragma once
#include "tt/bike_session.h"
#include "tt/events.h"
#include "gt4r/race/gadgets.h"
#include "tt/course_objects.h"
#include "gt4r/race/license_rules.h"
#include "tt/race_timing.h"
#include "tt/race_judge.h"
#include "tt/rider_state.h"
#include <optional>

namespace tt::race {
using motion::PadFrame;
using motion::F;
using gt3r::u32;
using gt3r::ByteSpan;
using gt4r::course::AiData;
using gt4r::course::Runway;
using gt4r::course::Vec3;

// The traffic, contact, ranking and timing tables all have six seats.
// Disc events, recordings and split battle keep TT's four-entry limit.
constexpr int kMaxField = gt4r::sim::collide::kMaxBodies;
static_assert(kMaxField == motion::Pairs::kCars && kMaxField == 6);

// 33C240 calls 375CB8 before 33C2B0 calls the conductor. The tick
// that decrements M+BC to zero already runs with the wheels released.
constexpr int start_hold_ticks(int countdown) {return countdown>0?countdown-1:0;}

struct Rules {
    int laps=2, players=1;
    int section=-1;
    int handicap=0; // distance for split battles, independent of tire grip
    motion::Fields driver{0x1c}; // C+238E0, including the six class tables
    bool use_class_grip=true,course_experience=true,event_setup=true;
    unsigned condition_mask=0; // one bit per entry that accumulates mechanical wear
    int grip(unsigned category) const;
    int pace_mode=-1;
    timing::Pace pace{};
    motion::Fields wear{0x6c};
    motion::RaceLimits limits{};
    void competition(ByteSpan row);
    void arcade(int penalty,int damage);
    void battle(int distance,int boost,int damage);
    int speed_kmh=70; // integer passed to 30BEE0 before the EE unit conversion
    bool standing=false, disqualify=false, challenge=false, strict_judgment=false;
    unsigned active_steering=0;
    std::array<unsigned,2> steering_type{};
    // The local game has two ports. An online grid has up to six
    // independently configured human entries and one view per machine.
    bool online=false;
    std::array<unsigned,kMaxField> online_steering{};
    std::array<int,kMaxField> online_cpu_grip{};
    bool trial=false, practice=false, course_start=true, line_start=true;
    bool solo_recording=false; // Free Run with no second slot in the recorded field
    bool playback=false; // conductor +20A24 mode 2. No writes to reference laps or test grades.
    bool school_preview=false; // 114738, M+DC while the lesson runs behind Quick
    bool school_ghost_slot=false;
    bool entry_start=false; // explicit RACE positions suppress the course's rolling-start clock latch
    std::array<gt3r::u8,4> entry_kmh{};
    int practice_entries=2;
    int rolling_ticks=0;
    // Entry -> zero-based starting place. An empty grid uses the
    // standard single race order (entry zero behind the field).
    std::vector<int> places;
    float start=-1, goal=-1;
    u32 limit_minutes=0; // 305928 -> C+23918, separate from the Arcade option
    int penalty_seconds=0;
    float interval=70;
    bool signal=false, stop_box=false, slalom=false, circle=false;
    bool tandem=false;
    float guide_pace=1; // Generated License School demonstrations only.
    int signs=0, pattern=0, approach=-1, hold_steps=0;
    float box_metres=0;
    std::array<float,4> position{};
    std::array<u32,3> targets{};
    gt4r::race::LicenseRules judge{};
    // 30FEB8, used by the meter even when the rider is under AI control.
    bool show_wear() const {return wear.bytes[0x68] || wear.bytes[0x69];}
    // 2F22B0..2F22E4 caps the School field at one in Quick (M+DC).
    // Full-screen replay and Start still update an allocated ghost.
    bool ghost_wheels() const {
        return (school_ghost_slot && !school_preview) || (trial && !practice && !solo_recording);
    }
    bool pursuit() const {return judge.kind==8;}
    // Conductor +30 (vslot 6) returns 1 for FreeRun and License.
    bool rejoin_exclusion() const {return !(trial && !practice) && (!disqualify || challenge);}
    bool exercise() const {return stop_box || slalom || circle;}
    static Rules from_event(const tour::Event& event,unsigned pattern=0);
    gt4r::sim::Spec race_spec(gt4r::sim::Spec bike) const;
    bool training(const std::string& course);
private:
    void set_wear(ByteSpan row);
    void set_damage(int damage);
};
// RaceCourse+0xC0. The display latches independently of judging and rejoin.
struct SignalBoard {
    std::array<int8_t,16> lamps;
    SignalBoard(){lamps.fill(-1);}
    void update(const timing::Course&,motion::Record bike,unsigned pattern);
    int ask(u32 id,std::span<const u32> cells)const {
        if(id!=0 || cells.empty() || cells.front()>=lamps.size())return 0;
        return lamps[cells.front()];
    }
};

struct Entry {
    int laps=0, place=0, falls=0, resets=0;
    u32 best=0, last=0, stamp=0, time=0, split=0, split_at=0, previous_best=0;
    unsigned sector=0;
    std::array<timing::SectorTime,16> sectors;
    timing::LapTimes current_lap,best_lap;
    F line_fraction{}; // 3A2C30, fraction of the step at the last line
    struct GhostPoint {float x,z,station;};
    std::optional<GhostPoint> ghost;
    int lead_ticks=0,passed=0;
    int test_code=-2; // Computed finish. -2 unset, -1 disqualified, 0 miss, 2/3/4 gold/silver/bronze
    u32 handover=0;
    timing::RacePanels panels;
    timing::StatusLine status;
    timing::ChallengeBoard board;
    bool on_clock=false, cone_hit=false;
    std::string fault;
    float station=0,furthest=0,progress=0,previous=0;
    bool manual_reset=false; // R-Spec's host action excludes the lap from records
    bool finished=false, failed=false, leading=false;
    bool crashed=false, relocated=false, scored=false, improved=false;
    void next_lap(motion::Fields& state,bool free_run);
};
struct Path {
    Vec3 point;
    float heading=0;
};

// Geometry is immutable during a ride. Per-tick springs, joint frames,
// fall style, clock and RNG belong to the conductor and its checkpoints.
struct RiderSetup {
    BikeRig rig;
    posture::Skeleton skeleton;
    int height;
};

class Session {
    std::vector<RiderSetup> mounts;
    std::vector<RiderState> riders;
    fall::RecoveryClip recovery;
    void move_riders();
    AiData data;
    std::vector<Runway::Place> start_grid;
    std::vector<float> practice_distances;
    const gt4r::race::Gadgets* objects=nullptr;
    void record_split(size_t i,const timing::Gate& gate);
    std::optional<int> post_splits();
    void score(size_t i);
    void inspect();
    void finish_test(size_t slot,u32 time,Fault fault=Fault::None);
    void fail(const std::string& reason,Fault fault=Fault::Contact);
    void collide_objects();
    void pursuit();
    bool exercise_demo=false;
    void checkpoint(size_t i);
    void order();
    void adjust_pace();
    void rider(size_t i);
    void rejoin(size_t i);
    motion::Start start(size_t i,int& crossings,bool& behind) const;
public:
    // CourseScene owns the runway during a game. Tests can use RNW4 directly.
    motion::Field field;
    CourseObjects bodies;
    void obstacles(const gt4r::race::Gadgets& track){objects=&track;}
    timing::Clock clock{};
    timing::ArcadeClock timer;
    timing::Course course{};
    timing::Field rank{};
    std::array<timing::Split,16> splits;
    timing::LapTimes fastest;
    Rules rules;
    SignalBoard signals;
    std::vector<Entry> entries;
    std::vector<bool> cpu;
    bool done=false; // player classified, even while the field continues
    int winner=-1;
    // ResultArcade starts a 480-step recording countdown on the frame
    // the result opens. The live field keeps running after it expires.
    u32 result_step=0;
    // 2FBB84 -> 2F03E8 arms 181 on entry zero in mode 4. The
    // conductor consumes one immediately, then posts event 1 at zero.
    u32 preview_remaining()const {
        return result_step && field.steps-result_step<180?180-(field.steps-result_step):0;
    }
    bool preview_closed()const {return result_step && !preview_remaining();}
    bool recording_closed()const {
        if(!result_step)return false;
        const auto ticks=rules.disqualify?
            test_recording_ticks(rules.challenge,entries.size(),entries.front().test_code):479;
        return ticks && field.steps-result_step>=ticks;
    }
    Session(const Runway& runway,ByteSpan section,ByteSpan ad,Rules rules);
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    // The playable session has one primary seat per bike. Isolated
    // motorcycle comparisons can omit the entire 32EF68 stage.
    void seats(std::vector<RiderSetup> setup,fall::RecoveryClip clip);
    const RiderState& pose(size_t i)const {return riders.at(i);}
    void place_rider(size_t i);
    // The caller fills field.bikes with equipped motorcycles before starting.
    void begin(bool demo=false);
    // The exercise guide supplies an ordinary controller request.
    // Reading it never advances the field or changes driver ownership.
    PadFrame demonstrate() const;
    // Physics continues behind the stationary start. Keep these steps
    // outside the clock, sector order, ghost and replay lap indices.
    u32 held_ticks=0;
    void hold(std::span<const PadFrame> frames,int remaining);
    // In-memory playback checkpoints. Slots include driver memory and the
    // collision solver's warm state. The course and its immutable line
    // tables stay in the owning session and never enter a replay file.
    struct Snapshot {
        const Session* owner;
        CourseObjects bodies;
        timing::Clock clock;
        timing::ArcadeClock timer;
        timing::Field rank;
        std::array<timing::Split,16> splits;
        timing::LapTimes fastest;
        SignalBoard signals;
        std::vector<Entry> entries;
        std::vector<bool> cpu;
        bool done;
        int winner;
        u32 result_step;
        u32 seed,steps,held_ticks;
        motion::Pairs pairs;
        std::vector<motion::Machine> bikes;
        std::vector<gt4r::sim::collide::Body> contacts;
        motion::RaceLimits penalties;
        unsigned no_contact;
        std::vector<RiderState> riders;
        size_t size_bytes() const;
    };
    Snapshot capture() const;
    bool restore(const Snapshot& saved);
    bool restore_ghost(const Session& source,const Snapshot& saved);
    // The ghost is timed as entry 1, but never owns a player port or
    // participates in physical contacts in this field.
    int timing_order(unsigned i)const {
        if(entries.size()==1 && entries[0].ghost)return int(i)^(entries[0].place==2);
        return rank.order.at(i);
    }
    Path path(float station,int line=6) const;
    void reset(size_t i);
    void tick(std::span<const PadFrame> frames);
    u32 elapsed() const {return clock.race/3;}
    // School 114378 and Challenge 114BFC use 2FC298 after runout.
    // canReplay depends on elapsed milliseconds, even on a failed ride.
    bool can_replay() const {return !rules.disqualify || elapsed()>2000;}
    u32 lap_time(size_t i) const;
    float progress(size_t i) const;
    unsigned sign() const;
    bool right(unsigned index) const {return ((unsigned(rules.pattern)>>(index&31))&1)!=0;}
    u32 result_time() const;
    // 33B908 lists even a retired ride. 33C458 keeps the elapsed
    // time for a rider who has yet to post a lap.
    u32 recording_time() const {
        const auto ms=result_time();
        return ms?ms:elapsed();
    }
    int judge_code() const {return rules.playback?-2:entries.at(0).test_code;} // M+88
    u32 judge_time() const; // M+8C, includes the no-time sentinel
    float wrap(float station) const;
    float span(float a,float b) const;
};
} // namespace tt::race
