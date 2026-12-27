#pragma once
#include <array>
#include <vector>

#include "gt4r/sim/car_spec.h"
#include "gt4r/sim/rules_drive.h"
#include "gt4r/sim/showroom.h"

namespace tt {
// Common TT converter for both P+140 in a race and the garage's 30C0C0
// graph. Keep the engine's EE rounding before the graph samples the curve.
gt4r::sim::rules::EngineBlock bike_engine(const gt4r::sim::Spec& spec);
// 2ED0B0 builds the ratios before the converter adjusts the CVT. The
// garage and track use the same routine with different wheel radii.
gt4r::sim::rules::DrivelineBlock bike_gears(const gt4r::sim::Spec&, int idle, gt3r::ee::F radius);
gt4r::sim::GearChart gear_chart(const gt4r::sim::Spec& spec);
using GearPlot=std::vector<std::array<gt3r::ee::F,2>>;
GearPlot gear_plot(gt4r::db::SpecDb&,gt4r::sim::Equipment,bool automatic);
gt4r::sim::EngineFigures bike_figures(const gt4r::sim::Spec& spec);
// The garage and R-Spec both honor the manufacturer's display flag.
bool hides_engine_figures(gt4r::db::SpecDb&, const gt4r::sim::Equipment&);
// 132BF0 returns two series and four numbers, or six nil values when
// the manufacturer withholds the figures.
struct EnginePlot {
    struct Sample {gt3r::ee::F x,power,torque;};
    std::vector<Sample> points;
    gt3r::ee::F power,torque;
    int start_rpm=0,limit=0;
};
EnginePlot engine_plot(gt4r::db::SpecDb&,const gt4r::sim::Equipment&,bool own_peaks=true,
                       float ps=1000,float kgfm=200);
// Arcade grid shows whole metric horsepower or zero for withheld data.
int arcade_power(gt4r::db::SpecDb&,const gt4r::sim::Equipment&,const gt4r::sim::Spec&);
} // namespace tt
