# Tourist Trophy port assessment

This is the initial feasibility assessment. Much of the work described
below has since shipped in the local build. Use the
[implementation map](ENGINE_COVERAGE.md) for current priorities,
verification boundaries and links to native code.

**Recommendation — use the GT4 Online Test / Spec II branch as the foundation.**
TT and GT4 share the conductor's phase order and much of the asset pipeline. The
[program comparison](ENGINE_CHANGES.md) also shows why TT needs its own motorcycle
rules. Of 229 functions active in the TT dynamics region at Fuji, 114 match Online
exactly or differ only at mapped direct transfers. Retail matches 33 by that test.
This favors Online for implementation without establishing which source tree TT
branched from.

**Start with shared road queries and a TT-specific bike.** Native the GT4 engine
matched TT's [road lookup](ENGINE_CHANGES.md#a-native-gt4-component-checked-against-tt)
on 727,549 samples. A bike uses the resulting surface in its own roll, contact,
camber and recovery paths. [The physics specification](specs/physics.md) maps
the relevant program addresses, parameters and frame order.

## What the physics checks establish

The [motorcycle tests](PHYSICS.md) narrow the work on the powertrain. GT4 estimates
peak power within 1 PS for 120 of 127 bikes with published figures. The 69 fixed
gearboxes, 55 computed gearboxes and eight scooters now have a
[native setup path](specs/setup.md). It matches the original setup code in
the EE interpreter across 9,997 configurations, including all stock bikes.

The GT4 stock setup reads zero mass and wheelbase on every bike and sends both
suspension settings to their maxima. TT's converter subtracts 2 mm from the model radii. The three observed
bikes gain 70 kg and use 38 kg of unsprung mass. The Forza Z's variable ratio
changes on each of the three measured throttle steps.

With the original TT instructions and two explicit substitutions, 374 of 510
one-step field comparisons against PCSX2 agreed bit for bit. Across three steps
without resetting, positions stayed exact but some camber, load and moment errors
exceeded the one-step bounds. The independent roll equation predicts all 15
one-step angles within 0.00000003 rad. The high-cost work is reproducing those
results in native code, then keeping them aligned over a complete ride.

## What the rider test changes

**Reuse GT4's posture solver for the first viewer.** In the [headless fit test](RIDER_FIT.md),
all 18 complete rider presets reached the four limb targets on all 132 bikes at a fixed
45° forward pitch. At zero pitch the sample rider reached them on only eight bikes.
Selecting the right posture for each maneuver remains a separate TT problem.

The TT skinning adapter also fixes missing or incorrect weight lookups at three detail
levels. The next visual check should cover the boots and grips, then the front axle on
the Honda Forza S, where the model-based estimate differs from the database by 90 mm.
For motion, use the [TT target builder and solver](specs/rider.md). All 20
world-space bones match the seated TT solve in the six 600-step runs. The
earlier motion producer, detached poses and visual binding are separate checks.

## Why the branch changes the estimate

The earlier public GT4 checkout (`1fd47753`) reads version 5 scripts. That covers 46 TT files
and **zero of the 21 main project scripts**. All 21 use version 7. The Online Test / Spec II
interpreter already handles version 7, including the changed attribute encoding and three
added operations, and parses all 65 TT version 7 files without a separate TT parser.

The table records the baseline before the TT extensions. For current
coverage see the [engine map](ENGINE_COVERAGE.md) and [menu runtime](specs/menu-runtime.md).

| Headless test with the GT4 Online Test interpreter | Observed result | Work identified by the survey |
|---|---|---|
| Read TT scripts in the two supported versions | 111 of 111, including all 21 main project entry points (v7) | Five legacy `script/primitive/` files (v1–3) match GT4's skipped set. |
| Run each file's top level in isolation | 109 completed, 51 used stand-ins for native calls | `GT4Application.adc` and `ttmode.adc` need their surrounding runtime. |
| Start projects separately with GT4's menu runtime | Boot reached confirmation, Arcade reached Top, TT Mode opened World | Resolve `ConfirmDialog` (`repeat`/`source`), `WorldRoot` (`pause`), and TT-specific closet/stage natives. |
| Build static courses, grids, and course animations | 42 course scenes, 42 `RNW4` runways, 42 `Mot1` slot pairs, 211 `crs/bestline/` sets, 228/228 grids over runway geometry | 27 grid entries on 5 courses have unsnapped `y` values; verify start placement and surface friction. |
| Parse bikes, paints, articulation data, and riders | 132 `car/open` + 132 `car/menu` bodies (251/251 paints each), 132/132 `info+0x60` rig blocks, 205/205 `rider/` sets via `driver_skeleton`/`driver_parts`, 18/18 `Mot1` files/blocks | Implement bike callback transforms (20/21/22/48/49/66), two-wheel placement (slots 0/2), shifted `CHASSIS` (+0x50), and connect the riding record to the moving model. |
| Parse sound, UI packs, fonts, textures, strobe, replays | 295 `ENGN`, 34 `INST`, `se.inf`, `sdvol.dat`, `ads.inf`, `mid.inf`, 67 `.adm`, 68 `.ads`, 10 `.sqt`, 1,122 `Tex1`, 29 fonts, 15 `STRB`, 355/356 `gpb2`, 80 license demo headers + 25 `Rdemo` bundles | `ttmode/US/SettingPopup.gpb` is truncated on disc; replay record layout and playback remain open. |

The [original survey](ENGINE_CHANGES.md#programs-and-method) compared retail GT4 US v1.01
and GT4 Online Public Test US v1.00. Spec II refers to the development branch here.
No separate Spec II image was measured. For the versions used in your own build,
run `build/ttr --version`.

## Difficulty by area

| Area | Effort | Confidence and reason |
|---|---|---|
| Disc reader and asset browser | Low | High. Paged archive (`TT.VOL`), `Tex1`, `gpb2`, fonts, and `Mot1` all open directly. A TT identity and virtual path map (`projects-tt/`, `sound_tt/`, `motosound/`) are the main additions. |
| Static course viewer | Low | High. All 42 courses, 211 `bestline` overlays, and 228/228 grid-to-surface projections work. Surface parameters and start snapping need live checks. |
| Bike viewer | Low to moderate | High. `car/lod` is solved (`car/open` + `.pat` holds all 132 race bikes; `car/lod` omits only the body). Wheel slots are 0 (front) and 2 (rear), `CHASSIS` prepends 80 bytes of bike geometry before GT4's 37-byte row at `+0x50`, and `CAR4 info+0x60` supplies exact fork/swingarm/handlebar/footpeg anchors for callbacks 20/21/22/48/49/66. |
| Live menus, HUD, and sound | Moderate | Medium-high. Layouts, scripts (v7), `STRB` (15/15), `gpb2` (355/356), fonts (29/29), `ENGN`, `INST`, `GTSE`, `SDVL`, `MADS`, `MSEQ`, `.adm`, `.ads`, and `.sqt` all parse. Remaining work is TT path mapping, `ConfirmDialog`/`WorldRoot` fixes, and TT-specific closet/stage native calls. |
| Rider, controls, and cameras | Moderate to high | Medium. Every `rider/` asset (205/205) already parses into GT4's 20-node `pdiRiderman` skeleton (whose solver already includes handlebar grip fields), all 18 menu/pit `Mot1` animations parse, and `CAR4 info+0x60` provides grips and footpegs. Dynamic leaning, hang-off, weight shift, contact, crash/getup, and camera interaction still require behavioral verification. |
| Bike simulation and opponent control | Very high | Short player traces check the controller, steering projection, camber and variable ratio. The full native bike, moving rider, AI and collision response still need continuous testing. Every course has ADLN lines. |
| Progression, challenges, licenses, saves, and replays | Moderate to high | Medium. `RIDER_EQUIPMENT`/`RIDER_SET` tables are mapped and license headers match Online Test version 5. Replay record layouts and full save round-trips remain open. |

These are effort judgments for the original game's behavior. No platform packaging, network
play or added R-Spec features are in the estimate. Counting readable files would overweight
content and give a misleading percentage of the port completed.

## What changed from the asset evaluation

The asset evaluation eliminated several perceived unknowns on the rendering and data side:
`car/lod` is not missing geometry (`car/open` is the canonical race bike folder), `CHASSIS`
preserves GT4's 37-byte schema shifted to `+0x50` behind 20 bike geometry floats, and TT's
rider equipment and animations reuse GT4's `pdiRiderman` skeleton and `Mot1` format directly.

The **first continuous reference target** is the Aprilia coast-down. Two PCSX2 runs agree
on all 438 aligned speed readings from 38 to 8 mph. Reproduce this with the port,
then compare world position, heading, lean, steering and rider pose through a turn.
Use the [frame comparisons](specs/physics.md#9-checking-the-original-step)
to locate the first internal difference before it changes the display.

The **next implementation milestone** is one articulated, painted bike (`car/open` + `.pat`
with callbacks 20/21/22/48/49 and two-wheel placement), one posed `pdiRiderman` rider bound to
`info+0x60` grips/pegs/seat, and Tsukuba/Valencia, paired with a headless straight-line and
cornering test. See [the roadmap](ROADMAP.md).
