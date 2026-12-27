# Can GT4 pose a rider on a Tourist Trophy bike?

**Yes, for a controlled static pose.** GT4's existing posture solver reached all four
limb targets within 1 mm for every combination of bike and complete race rider preset
on each supported release. The [dynamic riding path](specs/rider.md) uses TT's own controls
and solver. The static test below measures reachable targets and binding.

| Release | Bikes | Complete presets | Poses within 1 mm | Parts per detail level |
| --- | ---: | ---: | ---: | ---: |
| US 1.00 | 132 | 18 | 2,376 | 202 |
| Europe 1.00 | 135 | 18 | 2,430 | 202 |
| Japan 1.02 | 125 | 17 | 2,125 | 182 |

[ttfit](../tools/fit.cpp) reads the disc image in place. The original checks used the GT4 engine
`498ed2ff` and the GT3 engine `1226b6ae`. It uses the volume, models and database only.
[Build and run](RESEARCH.md#check-bike-and-rider-fit) the full catalog or pass one bike's
model code. A single-bike run still audits the equipment library. The detailed
measurements below use the US disc.

## Reach and orientation

The experiment places the pelvis at the middle of three candidate seat points. It treats
the two foot points as ankle targets, places the grips relative to the steering head and
rotates the grips and their axes together about the inclined steering axis. The bike faces
−Z. Negative X goes to the solver's left side. GT4's `still_posture` handles the change of
frame. Feeding the model coordinates straight into the solver with an identity rotation
can satisfy the targets while bending the knees backwards.

The pitch values below are fixed inputs to the solver in degrees forward from upright.
The elbow settings come from `still_posture`, both knee controls are 0.2, and suspension
and sideways lean are held fixed. These inputs are experimental. The test measures the
larger left/right distance from each hand bone's end to its grip and from each foot bone's
origin to its peg. A pass requires all four errors to be at most 1 mm. A separate check
requires both knees ahead of the hips and the head facing forward.

| Rider | Pitch | Steering | Within 1 mm | Largest hand error |
|---|---:|---|---:|---:|
| `pdi_0007` | 0° | straight | 8 / 132 | 369.30 mm |
| Same | 30° | straight | 109 / 132 | 75.71 mm |
| Same | 45° | straight and ±10° | 396 / 396 | 0.0014 mm |
| Same | 60° | straight and ±10° | 396 / 396 | 0.0155 mm |
| All 18 complete `rider/lod` presets | 45° | straight | 2,376 / 2,376 | 0.0014 mm |

All poses passed the direction check. The largest ankle error was 0.0058 mm. The last row
includes the straight 45° cases from the single-rider test. Each of those 2,376 solves
also drove a skinned suit through the named bones and inverse bind matrices. The presets
share limb lengths, so this checks equipment coverage at one body size.

**Joint reach alone cannot establish contact.** For the straight 45° pose with `pdi_0007`,
the median unsigned distance from a grip target to the nearest glove triangle was 3.53 mm.
From the same local target to callback 20 geometry, excluding callback 21, it was 5.35 mm
(maximum 25.12 mm on `ttho0005`). The median peg target to suit surface distance was
24.59 mm. A point can be inside a mesh. Compare the glove wrap, boot sole and peg location
in side and front views before using these anchors as contact constraints.

## Why the equipment needs a TT adapter

GT4 finds each vertex's weights by looking up the stored position and normal. Applying a
draw matrix can translate the position or normalize the normal. Either operation changes
the lookup key. Even a matching key can refer to vertices with different bone weights.
At the highest detail, the lookup misses every vertex in all five `rider/lod/xpd_*` boots.

[The TT adapter](../src/tt/rider_skin.cpp) follows the draw's shape and packet indices back
to the original skin block. It checks vertex order, blends each vertex with its own weights
using GT4's `mdls::blend`, then reapplies the draw translation. The observed draws use only
identity and translation. The placement of that translation after blending is a working
assumption. The adapter rejects other transforms.

| Detail level | Skinned parts checked | Parts with lookup misses | Missed vertices | Matched with different weights | Bound and moved by packet |
|---|---:|---:|---:|---:|---:|
| 0 | 202 | 17 | 5,860 | 0 | 158,559 |
| 1 | 202 | 8 | 2,703 | 369 | 128,787 |
| 2 | 202 | 8 | 2,703 | 122 | 111,698 |

Each level covers 101 skinned parts from each of the race and menu folders. The last
column counts drawn vertex instances. The test translates every palette slot up 250 mm
and checks every vertex for the same displacement within 0.01 mm. This detects frozen
geometry. Weight comparisons separately sum contributions by bone before comparing.

## Geometry and wheel placement

[The rig reader](../src/tt/bike_rig.cpp) follows the file-relative pointer at `CAR4 info+0x60`.
The first 0xE4 bytes match between `car/open` and `car/menu` on 132 of 132 bikes. For every
bike the default table-6 part also matches the first 20 words of its `CHASSIS` row bit
for bit, with the following reordering. Offsets are hexadecimal.

| CHASSIS offsets, consecutive 32-bit words | Corresponding rig offsets |
|---|---|
| 00–0C | 00, 04, 38, 3C |
| 10–1C | 08, 0C, 14, 18 |
| 20–2C | 1C, 20, 24, 28 |
| 30–3C | 2C, 30, 40, 44 |
| 40–4C | 4C, 50, 58, 5C |

The seat points begin at 78, 84 and 90. The positive-X grip and axis begin at 9C and
A8, the negative-X pair at B4 and C0. The foot points begin at CC and D8. These are
three-component float vectors in metres or unit directions.

For a first estimate, take the head at (0, 08, 0C), the lower point at 10 and the rear
axle at 34. Let **u** be the unit vector from the lower point to the head. The estimated
front axle is the head minus **u** times the length at 20, plus **u** × **X** times the
offset at 1C. Project the axle separation onto Z and compare it with the nominal
wheelbase at `CHASSIS+0x54`. Also subtract the respective tire radii at 4C and 58 from
the axle heights and compare those heights before any pitch or suspension correction.

- Of 127 nonzero nominal wheelbases, the median absolute difference was 6.36 mm.
  The Honda Forza S (`ttho0017`) differed by 89.97 mm. Five more bikes had a zero nominal
  wheelbase, but the rig still yielded axle positions.
- The median difference between tire bottom heights was 4.24 mm. The maximum was
  30.21 mm on a Hayabusa (`ttsu0003`).
- Start the visual comparison with the Aprilia RSV1000R (`ttap0001`). Its estimated
  spacing was 1,409.15 mm against 1,410 mm nominal, with a 1.56 mm height difference.
  Repeat on the Forza and Hayabusa before deciding how to settle the suspension.

For moving targets use the [Fuji comparisons](specs/rider.md#checks)
and [vehicle traces](specs/physics.md#9-checking-the-original-step).
The [Riding Form editor](specs/rider-editor.md) uses the showroom's
three pitch refinements, loaded radii and two-pass rider fit. It has
separate reference checks on all 132 bikes.
