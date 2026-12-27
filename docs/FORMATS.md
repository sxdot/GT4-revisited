# Tourist Trophy disc survey

## Supported releases

The [loader](../src/tt/assets.h) checks the boot executable name, version
and video mode in `SYSTEM.CNF`, then verifies the database and default
boot text in the archive. All three tested images have a single `TT.VOL`
with a directory index at byte 17,926,144 relative to the volume.

| Boot name | Version and video | Database | Files (packed) | Tables | License recordings |
| --- | --- | --- | ---: | ---: | --- |
| `SCUS_975.02` | 1.00 NTSC | `TT_US2630` | 7,088 (6,405) | 55 | `replayTT/license/uslt*` |
| `SCES_533.72` | 1.00 PAL | `TT_EU2630` | 7,862 (6,965) | 80 | `replayTT/uk/license/uklt*` |
| `SCPS_151.05` | 1.02 NTSC | `TT_JP2630` | 6,832 (6,255) | 55 | `replayTT/license/jplt*` |

Each disc has 40 recordings matching its own license IDs. The US archive
also includes 40 Japanese lessons. The [menu runtime](specs/menu-runtime.md)
uses the release's own event lists and language files.

## US reference image

The original [survey](../tools/survey.cpp) used SCUS-97502 v1.00 and the
[GT4 Online Test baseline](ENGINE_CHANGES.md#programs-and-method). [Run it locally](RESEARCH.md#run-the-survey).
Counts describe the supplied US images. Other releases and revisions can differ.

## Disc and volume

The 3,004,628,992-byte ISO identifies itself as `TOURISTTROPHY`. Its `SYSTEM.CNF` names
`SCUS_975.02`, version 1.00, NTSC. One `TT.VOL` of 2,764,576,768 bytes carries a GT4-style
paged index starting at byte 17,926,144 (0x1118800) relative to the volume. There are
7,088 distinct paths, including 6,405 packed files. The survey reads 7,085 payloads. Three
large opening and ending `.pss` movie streams exceed the 64 MiB per-file scan limit.

The survey uses the shared ISO reader and GT4's `ArchiveIndex` and `ArchiveImage` directly
on `TT.VOL`. For the separate comparison of native programs, see
[engine changes](ENGINE_CHANGES.md).

### Volume directory inventory

All 7,088 files in `TT.VOL` fall into 29 top-level directories:

| Directory | Files | Primary formats | Notes |
|---|---:|---|---|
| `wheel/` | 2,438 | `MDLS` (2,433), `CAR4` (5) | Mostly leftover GT4 car wheels (`lod`: 1,201, `menu`: 1,201, `open`: 36); 34 files have `tt*` names (17 `lod`/`menu` pairs) |
| `piece/` | 716 | `Tex1` (711), `MDLS` (5) | Menu/UI icon textures and 5 model sets; all 711 `Tex1` parse |
| `specdb/TT_US2630/` | 631 | `GTDB`/`GTID`/`GTST` (113), parts/pools (518) | 55 tables, 3 string pools, 135 `CARS/`, 382 `RACES/`, 1 `DISABLED_CAR` |
| `car/` | 528 | `CAR4` (396), `Pat0` (132) | 132 bikes across `menu/`, `open/` (+ `.pat`), and `lod/` |
| `projects-tt/` | 414 | `gpb2` (320), `ADCH` (52), `Proj` (21), `RT03` (21) | 21 UI projects; 319 of 320 `.gpb` parse (`ttmode/US/SettingPopup.gpb` is truncated) |
| `rider/` | 410 | `MDLS` (410) | 205 `lod/` + 205 `menu/` rider gear sets (helmets, suits, gloves, full sets) |
| `decken/` | 405 | `Tex1` (405) | Racing number plate decals (`s00`–`s99`, `t00`–`t99`, `u00`–`u99`, `v00`–`v99`, `w00`–`w04`); all parse |
| `crs/` | 295 | Courses (42), `.ad` (42), `MDLS` (211) | 42 `crs/tt_*` courses, 42 AI line files, and 211 `crs/bestline/` visual-line `MDLS` sets |
| `motosound/` | 294 | `ENGN` (294) | Subfolders `engine` (102), `normal0` (93), `normal1` (80), `normal2` (19) |
| `tire/` | 206 | `MDLS` (206) | 104 `lod/` + 102 `menu/`; mostly leftover GT4 car tires plus 22 `tt*` motorcycle tire files |
| `sound_tt/` | 185 | `.ads` (68), `.adm` (67), `INST` (34), `Ssqt` (10), indexes/misc (6) | Mirrors GT4 Online Test's `sound_gt/` layout (`ads/`, `sound/`, `spu/`) |
| `replayTT/` | 181 | License demos (80), `Rdemo*` bundles (100), `.DS_Store` (1) | 80 license Serialize v5 files; 25 `Rdemo` folders (payload, `icon.sys`, `.ico`, `thumbnail`) |
| `photoTT/` | 67 | JPEG (66), `Thumbs.db` (1) | Photo mode backdrops/samples |
| `config/` | 63 | `ADCH` (58), `.bin` (4), `.osk` (1) | Application and region configuration scripts |
| `script/` | 46 | `.mwidget` (40), `ADCH` (6) | Shared widget definitions and 5 legacy v1–3 primitive scripts |
| `mpeg/` | 44 | `.pss` (43), `.ipic` (1) | Cutscene and intro/outro movie streams (3 exceed 64 MiB) |
| `icon/` | 31 | `.ico` (29), `icon.sys` (1), `.tga` (1) | Memory card icons |
| `font/` | 30 | `FT01` (13), `KNJI` (16), `UTBL` (1) | All 13 `.fnt` and 16 `.kf`/`.hf`/`.tf` parse cleanly |
| `menu/` | 28 | `STRB` (15), `Mot1` (6), `.pmb` (5), `MDLS` (2) | Pause/results Flash movies, TT stage/closet/rider motions, `select_tt/` stage models |
| `description/` | 25 | `gpb2` (25) | All 25 parse cleanly |
| `race_display/` | 11 | `gpb2` (11) | Localized HUD packs (`race_display/tt/<lang>/display.gpb`); all 11 parse |
| `race/` | 9 | `MDLS` (3), `Tex1` (3), `GDGT` (1), `GTBR` (1), `flare.bin` (1) | Includes `trophy_tt.mdl`, `trophy_ttc.mdl`, `after_fire.mdl`, `gadget_can.bin` (3 kinds) |
| `pit/`, `rtext/`, `dnas/`, `printer/`, `advertise/`, `cameras/`, `character/`, `text/` | 29 | Mixed | `pit/` (6 containers with 12 `Mot1`), `rtext/` (5 `RT03` + 1 `RT01`), `cameras/` (3 `GTRC`), `character/` (`driver.bin` `RPA0`, `e3ridershadow.mdl`, `workman01.mdl`), `text/realtime.dat` (`MLTX`), `advertise/` (3 `Tex1`) |

## Roads and lines

All 42 `crs/tt_*` course files built nonempty static scenery with GT4's default course options.
All 42 runway sections parsed, totaling 708,886 triangles. All 42 courses use standard GT4
section tags (`MDLS`, `Vls0`, `Tex1`, `GTFX`, `BLBd`, `Env0`, `GTCM`, `CRSS`, `REP4`, `GDGT`,
`RNW4`) and carry `Mot1` blocks in slots 52 and 53. The 42 accompanying `.ad` files all have
ADLN lines, with 8,219 points between them. An additional 211 `MDLS` files under `crs/bestline/`
hold visual racing-line overlays.

For each TT label, remove the leading `tt_` and look for the corresponding GT4 filename.
Compare the entire file and individual sections byte for byte. Compare decoded position
triples and triangle vertex indices in stored order separately.

| Check | Retail US 1.01 | Online Test US 1.00 |
|---|---:|---:|
| Corresponding filenames out of 42 | 38 | 38 |
| Lap lengths differing by less than 1 m out of 38 | 36 | 36 |
| Identical course files out of 38 | 0 | 0 |
| Identical scenery sections (slot 1) | 0 | 0 |
| Identical runway sections (slot 55) | 0 | 0 |
| Identical ordered road vertex positions | 4 | 5 |
| Identical ordered triangle indices | 6 | 7 |
| Identical driving-line files | 1 | 1 |

The unmatched names are `tt_circle`, `tt_grandvalley_signal`, `tt_grandvalley_signal5` and
`tt_valencia`. Name matching can miss renamed layouts. The results favor using TT's own
course data with the shared parsers. They don't establish identical surface behavior.

**Grid surface check.** Searching downward from 2 m above the recorded position finds a
surface within 1 m for 201 of 228 grid entries. Searching from above (`y = 1000`) finds valid
runway triangles under **all 228 of 228** entries. The 27 misses are concentrated on 5 courses
(`tt_apricot` 4, `tt_laguna` 6, `tt_mini` 5, `tt_new_fisco` 6, `tt_newyork` 6) where the
recorded grid `y` is unsnapped (for example, `tt_laguna` stores `y = 0.00` over road triangles
at `y = -21.24` to `-23.44`).

The [original-code road test](ENGINE_CHANGES.md#a-native-gt4-component-checked-against-tt)
separates the 27 exceptions into 21 more distant hits and six misses. Across
727,549 samples GT4's native query matched TT on hit status and the 13 shared fields.

## Database and models

### SpecDB (`specdb/TT_US2630/`)

The GT4 database reader opens all 55 tables under `specdb/TT_US2630/`, totaling 5,583 rows,
plus 135 `CARS/` part files, 382 `RACES/` opponent pools, and `DISABLED_CAR`. It resolves
names for all 132 bike records and finds three model paths per record. The database course
lookup yields 42 labels and zero display names; using the `CourseNameTitle` page of
`rtext/TTcourseUS.rt2` with the stripped or original label finds titles for all 42.

Against either GT4 reference, 46 tables share a name and row width. Four tables are TT-only:

| TT-only table | Rows | Width (bytes) | Role |
|---|---:|---:|---|
| `RIDER_EQUIPMENTamerican` | 214 | 16 | Table ID 43: `{name_str, model_str, category, brand}`; 205 of 214 resolve directly to `rider/lod/<model>` and `rider/menu/<model>` |
| `RIDER_EQUIPMENTjapanese` | 214 | 16 | Japanese localized equipment names for the same 214 entries |
| `RIDER_SET` | 33 | 28 | Preset rider gear combinations referencing equipment IDs |
| `RIDER_SET_ASSIGN` | 26 | 24 | Default `RIDER_SET` assignments keyed by bike labels |

Five shared tables changed width:

| Table | GT4, bytes | TT, bytes | Measured structural difference |
|---|---:|---:|---|
| `CHASSIS` | 37 | 117 | **Prepended 80 bytes** (`+0x00`..`+0x4F`: 20 `f32` motorcycle geometry/tire values matching `CAR4 info+0x60`) before GT4's original 37-byte layout now at `+0x50`..`+0x74` (127/132 rows hold valid 1,000–2,000 mm wheelbases at `+0x54`; the remaining 5 race/special bikes store 0 at `+0x54` and carry axle positions in the float block). Because of the `+0x50` shift, GT4's `SpecDb::car_wheels()` currently fails on all 132 bikes. |
| `GEAR` | 45 | 49 | GT4's 45-byte layout intact at `+0x00`..`+0x2C`, plus 4 appended bytes (non-zero on 8/132 rows). |
| `GENERIC_CAR` | 24 | 27 | +3 appended bytes (non-zero on 47/132 rows). |
| `RACE` | 151 | 154 | +3 appended bytes (non-zero on 89/380 rows). |
| `SUSPENSION` | 111 | 115 | +4 appended bytes (non-zero on 132/132 rows). |

### Bikes (`car/menu`, `car/open`, `car/lod`)

The MDLS scanner decodes 5,154 model sets (36,944 meshes, 38,070 texture entries), including
1,452 bike sets and 410 rider sets.

| Folder | `CAR4` files | Accepted by GT4 body reader | Painted body builds | Role |
|---|---:|---:|---:|---|
| `car/menu` | 132 | 132 | 251 of 251 | Showroom/high-detail bike bodies with embedded `Pat0` paint tables |
| `car/open` | 132 | 132 | 251 of 251 | Race bike bodies with external `car/open/<model>.pat` paint tables |
| `car/lod` | 132 | 0 | Body offset `+0x18` is 0 throughout | Identical to `car/open` across all non-body sections (`info`, `collision`, `wheel`, `wheel_paint`, `tire[0]`, `tire[1]` match byte for byte on **132 of 132** bikes) |

Because every motorcycle is open-cockpit, TT places all 132 race bodies in `car/open` and leaves
`car/lod` as a body-less container. Key bike container differences from GT4 cars:

- **Two-wheel layout**: Every `CAR4` `wheel` `MDLS` still has 4 model slots, but only slot 0
  (front wheel) and slot 2 (rear wheel) carry geometry; slots 1 and 3 are empty. `tire[0]`
  (front) and `tire[1]` (rear) each hold geometry in model 0 of 2.
- **Body models and scripts**: Every `car/open` and `car/menu` body `MDLS` has 5 models
  (`model[0]` main bike on 132/132, `model[1]` on 93/132, `model[2..3]` empty, `model[4]`
  lower-poly silhouette/shadow caster on 132/132). 127 of 132 `car/open` bodies carry `MDLS`
  scripts reading `engineRPM`, `speed`, `time`, and `brake` to drive dashboard gauge registers
  (`builtin_ra0`/`rx0`/`ry0`/`rz0`, `builtin_ra1`/`rx1`/`ry1`/`rz1`).
- **Articulation callbacks**: GT4's `info+0x48` suspension-link table is empty (0 links on all
  132 bikes) and `info+0x50` (GT4's car cockpit parts block) holds uninitialized bytes. Instead,
  all 132 `car/open` and `car/menu` bodies use callbacks **20** (steering head / upper fork and
  handlebars), **21** (front lower fork slider), **22** (rear swingarm), **48** (front wheel/tire
  draw), and **49** (rear wheel/tire draw), alongside GT4's `0` (brake lamps, 76 open) and `7`
  (headlamps, 58 open). Callback **66** appears on 69 of 132 `model[0]` bodies (primarily road
  bikes; absent on `RacingModified` bikes and several under-seat-exhaust bikes, with geometry
  spanning the exhaust/rear section).
- **Bike geometry & rider anchor block (`info+0x60`)**: All 132 bikes carry a new `0x104`-byte
  block referenced at `info+0x60` (flags `info+0x00 = 0x0C`; cockpit kind `info+0x02` is `0x40`
  on 116 bikes, `0x46` on 8, `0x50` on 7, `0x00` on 1). It stores steering-head/fork geometry,
  axles, steering lock angles, [rim/tire radii and half-widths](specs/presentation.md#tire-and-rim-geometry) (matching the 20 floats prepended
  to `CHASSIS`), 3 centerline seat points, symmetric left/right handlebar grip positions and
  unit grip axis vectors, and symmetric left/right footpeg positions. `info+0x54` (GT4's wing
  list) holds 8 pairs of tire identifiers (e.g. `ttdu0009`/`ttdu0010`).

### Riders and motions (`rider/`, `character/`, `menu/`, `pit/`)

All **205 `rider/lod/`** and **205 `rider/menu/`** sets parse cleanly with GT4's existing
`race::driver_skeleton()` (extension record `0x800000`) and `race::driver_parts()` (205/205 in
both folders):

- **104 helmets**: rigid `MDLS` (`CRANIUM=0`, 0 bones).
- **66 suits/jackets**: skinned `MDLS` (`SKINNING=0`; 65 have 19 bones, `pdi_0026` has 3 bones:
  `CRANIUM`, `NECK_BONE`, `SCAPULA`).
- **17 suits with separate gloves**: `LHAND_BONE`, `RHAND_BONE`, `SKINNING` (19 bones).
- **18 complete preset rider sets**: `CRANIUM`, `LHAND_BONE`, `RHAND_BONE`, `SKINNING` (19 bones).

All 19 bone names match GT4's 20-node `pdiRiderman` skeleton (`PELVIS` root plus the 19 child
bones), whose solver in the GT4 engine already contains handlebar grip and grip-axis fields.
`character/` adds `e3ridershadow.mdl` (19-bone `SKINNING=0` rider shadow mesh), `workman01.mdl`
(20-bone crew figure), and `driver.bin` (`RPA0`, 2,336 bytes of rider posture/proportion tables).

All **6 `Mot1` files** under `menu/` (`select_tt/{camera,charLight,character,light}.mot`,
`tt/{closet,present_rider}.mot`) and all **12 `Mot1` blocks** across the 6 `pit/` containers
(`TT_license_NTSC` with 19 clips / 9 sequences / 6 camera clips, `getupTEST` crash-recovery test,
and `pit_001`/`pit_002` NTSC/PAL) parse cleanly with GT4's `menu::SkeletonMotion::parse_all`,
targeting the same 20 `pdiRiderman` nodes. No live rider pose, dynamic riding form, or frame
has yet been compared with the original.

## Menus, scripts, fonts, and textures

Mapping requests under `projects/` to `projects-tt/` lets GT4's US layout reader traverse
21 projects, 131 pages and 9,276 widgets. It resolves all 7,905 picture references and 886
of 928 text lookups (the 42 unresolved keys are mostly `Cancel`/`OK` and `RiderHeightRoot` /
`RidingFormRoot`). Four shared widget paths log missing-part warnings
(`SelectPanel::HScrollBox::FadeActor`, `PulldownDialog::Dialog::FadeActor`, and
`PulldownDialog::Dialog::Buttons::{Cancel,OK}::bgf::a`). All 26 `.rt2` text tables parse.

Additional UI and visual asset formats verified with unmodified GT4 readers:

- **Texture packs (`Tex1`)**: 1,122 of 1,122 parse (`decken/` 405, `piece/*.img` 711,
  `advertise/` 3, `race/*.img` 3).
- **Fonts**: 13 of 13 `FT01` (`font/*.fnt`) and 16 of 16 `KNJI` (`font/*.{kf,hf,tf}`) parse.
- **Race Flash UI (`STRB`)**: 15 of 15 `menu/**/*.strb` parse with `StrobeMovie::parse`.
- **Image packs (`gpb2`)**: 355 of 356 `.gpb` files parse across `projects-tt/`,
  `description/`, and `race_display/` (9,233 entries); one file
  (`projects-tt/ttmode/US/SettingPopup.gpb`) fails with an entry outside file bounds.
- **Course gadgets (`GDGT`)**: `race/gadget_can.bin` parses (3 kinds).

| Bytecode version | TT | Retail GT4 | Online Test |
|---|---:|---:|---:|
| 1 through 3, skipped | 5 | 5 | 5 |
| 5 | 46 | 488 | 50 |
| 7 | 65 | 0 | 557 |

The 5 skipped scripts are the same 5 legacy files under `script/primitive/`
(`Button`, `InputShellWindow`, `OutputShellWindow`, `RootWindow`, `hoge`). The branch's
unmodified script parser reads 111 files, 5,094 blocks and 331,211 instructions. All 21 main
project files are version 7 and use all three added operations described in
[GT4's script notes](../engine/gt4r/docs/formats/script.md#version-7).

The following counts describe the initial GT4R compatibility survey.
For the playable build, see [the TT runtime and its tests](specs/menu-runtime.md).

**Isolated top levels.** Each supported file runs in a fresh VM with a five-million-instruction
budget. Of 109 completions, 58 used no stand-ins and 51 used at least one. `GT4Application.adc`
needs a real config script filename and `ttmode.adc` expects a `Header` object.

**GT4R baseline.** Each row starts a fresh runtime with `BASCUS-97502`, card dialogs
enabled, no save directory, no program image and up to 180 frames to settle:

| Project | Pages reached | Distinct stand-in names | Logged script errors |
|---|---|---:|---:|
| Boot | Load, then check and confirmation | 24 | 2 |
| Arcade | Top | 5 | 1 |
| TT Mode | World and confirmation | 78 | 3 |

Every run hits `TTCursorProject::ConfirmDialog::onLoad:27: no "repeat" in nil`, and showing
that dialog hits `ConfirmDialog.ad:95: no "source" in nil`. TT Mode also hits
`TTmodeProject::WorldRoot::onLoad:63: no "pause" in nil`. Recorded stand-ins expose TT-specific
native methods for the rider gear closet (`MGame.addCloset`, `MGame.clearNewCloset`,
`MGame.setClosetRider`) and showroom character stages (`CarFace.setBGModelPath`,
`setCameraMotionPath`, `setCharacterMotionPath`, `setCharacterLightMotionPath`,
`setCharacterShadowModelPath`, `setLightMotionPath`).

## Sound and recorded runs

All sound container and index formats under `motosound/` and `sound_tt/` parse cleanly with
GT4's existing readers:

- **Engine banks (`ENGN`)**: 295 banks, 2,022 layers (`motosound/` 294 split across `engine/`
  102, `normal0/` 93, `normal1/` 80, `normal2/` 19, plus `sound_tt/sound/roadnoiz.es`).
- **Instrument banks (`INST`)**: 34 banks (24 under `sound_tt/sound/`, 10 under `sound_tt/spu/us/`).
- **Sound indexes & streams**: `sound_tt/sound/se.inf` (`GTSE`, 81 effects), `sdvol.dat`
  (`SDVL`, 48 mix values), `sound_tt/ads/us/ads.inf` (`MADS` v2, 29 groups / 51 records),
  `sound_tt/spu/us/mid.inf` (`MSEQ` v2, 10 groups / 28 records), 67 `.adm` (`BMRK`), 68 `.ads`
  (`SShd`), and 10 `.sqt` (`Ssqt`).

`sound_tt/` and `motosound/` mirror GT4 Online Test's `sound_gt/` and `carsound/` layout, so
[release layout](../engine/gt4r/src/gt4r/disc/release_layout.h) provides a direct pattern for
TT path mapping. Bank selection and mixing still need runtime checks.

**Recorded runs (`replayTT/`).** All 80 license recordings (40 US) have a 64-byte `Serialize`
header (`"Base"`, version 5), matching the outer header version used by GT4 Online Public Test.
There are also 25 demo bundles under `replayTT/Rdemo*` (each with a payload, `icon.sys`, icon,
and thumbnail). The disc survey checks only the outer headers. The game reads the
[loaded input streams](specs/recording.md#controller-and-storage) from a US state.
[Verification](specs/floats.md#checking-a-running-race) covers all 40 US School
rides and the 15 US title selections. The standalone v5 file is still outside the
importer's supported formats.

**PS2 player saves.** The [Save editor](SAVE_EDITOR.md#edit-a-ps2-memory-card)
reads the game data file and `garage` together from the active disc's
save folder. The [card file layout](specs/awards.md#ps2-memory-card-files) describes the
profile, per-bike sheets and checks used when exporting an edited copy.
