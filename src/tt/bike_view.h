#pragma once

#include "tt/bike_rules.h"
#include "gt4r/base/program_random.h"
#include "gt4r/race/drive_camera.h"
#include <array>
#include "gt4r/sim/ground.h"
#include "sim/exact/sparks.h"

namespace tt::view {
using gt3r::ee::F;
using gt3r::sim::exact::Vu0Matrix;
using gt3r::sim::exact::Vec3;
using motion::Record;

// CameraOnBoard and CameraRideOn supply the eye. Other cameras only
// compare the interpolated anchors. Mode 3 is a recovering rider.
bool ghost_visible(int mode,const motion::Input& bike,Record player,const Vec3* eye,F offset={});

struct Selection {
    static constexpr int views[]={1,6,0,20,7,14,18};
    int camera=0;
    gt3r::u32 previous=0;
    bool rear=false,changed=false;
    void select(gt3r::u32 buttons,int count,bool locked=false);
};
struct Mount {
    Vec3 offset; // unmodified file signs
    F pitch,yaw,roll,zoom;
    gt3r::u32 flags;
    static Mount read(Record mounts, unsigned index);
};
struct Tuck {
    F position,target,rate,blend;
    void update(bool down);
};

// CameraOnBoard +194..25C, once per camera tick. Keep the history in
// simulation time so repeated draws and sound queries use the same eye.
struct Filters {
    struct Axis { F position{},rate{},input{}; };
    Axis steering{};
    Tuck tuck{};
    std::array<Axis,2> wobble{},shake{},offset{};
    std::array<Axis,6> impact{};
    F speed{},hit{},look{};
    bool rear=false;
    void advance(Record state,Record follower,Vec3 movement,int mount,bool back,
                 bool left,bool right,gt4r::ProgramRandom& random);
    void write(motion::Fields& q) const;
    void configure(motion::Fields& q,int mount,bool back,bool vibrate=true) const;
};
// The timeline and random stream belong to the camera manager. Two
// screens keep their own springs while sharing draws in display order.
struct OnBoard {
    std::array<Filters,2> filters{};
    Tuck zoom{};
    F magnification(bool held);
    gt4r::ProgramRandom random{0x12345678,true};
    void reset(bool has_marks,gt3r::u32 seed=0x12345678);
    static gt3r::u32 session_seed(gt4r::ProgramRandom& global,gt3r::u32 timer);
    static bool opening(int hold,bool replay,gt3r::u32 tick);
    void step(unsigned player,Record state,Record follower,int mount,bool back,
              bool left=false,bool right=false,bool changed=false);
};
// The R-Spec look-around control is independent of the original
// button filter. It never changes bike input or the replay stream.
struct FreeLook {
    float yaw=0;
    void step(float right,float ahead);
};

struct Camera {
    Vu0Matrix matrix;
    F lens; // degrees in the game's convention, before screen projection
    F look;
    Vec3 body_translation,body_angles,mount_offset,mount_angles;
    Tuck tuck;
    int sound_mode=0; // CameraOnBoard vf21, 324C80
    bool clamped=false,scaled=false;
    gt4r::race::ViewPose pose(bool boarded) const;
    F zoom() const;
    F vertical_scale() const;
    float horizontal_angle() const;
};

// These are the interpolation records at the render boundary, not the
// state at the start of the physics step. Camera filters have advanced.
Camera place(Record bike,Record follower,Record camera,Record mounts,const gt4r::sim::RoadGround& road,
             float free_look=0);
} // namespace tt::view
