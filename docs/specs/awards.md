# Results, prizes and the Tourist Trophy garage

## Changes from GT4 Online

TT retains the race-record word and the six-place championship points table.
The scripts use the **last session result** for the current bike's number,
the **current presentation result** for eligibility, and the **best ever
result** for the event record. Equating them loses repeat podiums and
overwrites previous wins. The menu also distinguishes each paint of a bike
and associates a race number with its garage equipment sheets.

### Record writers

US addresses below refer to SCUS-97502. `3F82E8` stores a type in bits
0–3, a best result in 4–7 and a presentation result in 8–11. The script
can separately update the spot result in 12–15. After initialization the
best improves only when the new code is smaller. The presentation result
takes the supplied code whenever a writer runs. `15` means NONE, `0–7`
correspond to places 1–8, `8` is abandonment, `9/10/11` are gold, silver
and bronze. The remaining codes represent red, failure and view.

| Writer | TT rule | Native integration |
|---|---|---|
| `10BCD8` | A license medal writes type 1. `10BD90` skips the record and time-ranking path on failure. `3F9280` inserts a passing time after ties in a list of ten. | The personal file also retains attempt counts. A miss leaves a prior medal and pending presentation intact. |
| `114BB4–114BF8` | A successful Challenge writes type 3 (mission), result 0. | Keep the winning bike label and paint until the TT project consumes the presentation. |
| `10EEB8` | A single event writes type 2 only for a better finish within the visit. `10F104` guards both `3F82E8` and `10C970`. | A slower retry cannot cancel an earned win. A new visit starts with an empty last result. |
| `112340` and `112640` | A championship stores round results separately from the final standings. | Rider files save series, [grid, paint and numbers](standalone.md#choosing-the-starting-field), round and points so that a restart can resume between rounds. |

`1497C0` exposes the separate last unit. `10C9B0` clears it when entering
a session. The staged GT4R runtime supplies the writable record accessors,
and [Card](../../src/tt/card.cpp) publishes the profile and collects the
script's changes. `PresentRoot.makeEntitledPresentListByProject` builds its
list before clearing presentation results. Its final cleanup consumes the
last result too. The rider file keeps the transient fields across a restart
between winning and entering the awards project.

### Race entry rules

The disc's `TTmodeProject::getViolatedRegulation` checks the motorcycle
against the event before a race. In the US RACE row, `+49` selects
street (1) or racing (2). The entrant must also appear in any explicit
model list. TT's `getNeedDisplacement` (`186978`) and
`getLimitDisplacement` (`1868D0`) read `+98` and `+99` in tens of cc.
Online's corresponding callbacks (`18F720`, `18F718`) are stubs.
Bounds are inclusive. A zero maximum leaves displacement unrestricted
above the minimum.

[The menu check](../../tests/test_menu.cpp) calls the disc function on
each stock garage bike, including the models outside the initial Arcade
roster. It compares the violation flag with [the race entry decision](../../src/tt/events.cpp).
All 132 bikes across 92 distinct round and championship rows agreed,
with 1,671 allowed entries in 12,144 checks and no missing callbacks.
The check compares eligibility. It does not rank error messages for
bikes violating several rules at once.

### Championship starting order

The series retains entries by rider. Their positions depend on when the
race starts. These paths survive from Online with different record offsets.

| Path | Online / TT | Result |
|---|---|---|
| New draw | `275250` / `3494A8` with TT `+180` clear | `3493E8` saves the opponents' equipment. `3760D8 → 376120` assigns the drawn order and moves the player to the back. |
| Resumed field | `1135F0` / `111DC8`, `113958` / `112130` | The saved flag at TT `+1DC78` restores the entries and points. `1115BC` sorts, even if the rider left before round one. |
| Later round | `274E70` / `3490C8` | `111B10` uses the same ordering. Divide whole kg by whole PS with integer division. Smaller quotients start ahead. Break ties by entry order and keep the player last. |
| Qualification | `274C60` / `348EB8` | `1119AC` skips the change if the player's best time is `157529FF`. Otherwise rank all bikes by unsigned best time, first free place on a tie. The qualified order at TT `+31C` travels to entry `+117C`. |

[Career entry](../../src/game/career.cpp) uses GT4R's drawn order on the
first visit. [Quick menu](../../src/game/route.cpp) sorts a retained field
only when there are no assigned places. Points then replace PS for the
display (`111F60`). The [desktop test](../../tests/test_game.py) uses
the two-stroke series at Grand Valley East. The RZ250 starts second ahead
of the NS250R on a new draw and after an incomplete qualifying run.
On resume it moves to third (120/39 gives 3, 124/47 gives 2).
Both the quick menu and physical positions are checked. The TMAX field
alone cannot expose this error because every ratio is the same.

Qualifying keeps the round's race settings and entrants. Online `112C80`
and TT `111458` dispatch the championship. At TT `111904`, the Practice
scene takes the same manager and the player enters on the active garage
sheet. The [ride plan](../../src/tt/ride_log.cpp) retains the event pool,
tire wear, penalty thresholds and driver settings. The [Practice
controller](drivers.md#profile-construction-and-planning) supplies starts,
timing and pace selection. Earlier recordings without the `event_limits`
marker retain their old Practice defaults.

TT `111954` reads the trip before `11196C` requests the player's best
lap. The [driven qualifying check](standalone.md#championship-qualifying)
compares the trip, best times and new order on actual lap crossings.
On the desktop, `test_timed_championship_grid` rides the TMAX Cup at
New York through the normal controls. A 142,604 ms best changes the
four places in entry order from 4, 1, 2, 3 to 4, 2, 3, 1. Abandoning
a second attempt before recording a time preserves the qualified
grid. The test checks both the rows seen in the quick menu and the
positions at the start of the race.

[The comparison](../../tools/tt_series_checks.cpp) executes the original
dispatch and copies. It supplies the field, garage figures, scratch
allocator and practice times. The 1,217 checks comprise a fresh field,
216 retained fields, 500 timed grids and their 500 reapplications.
A second pass tests all 24 finish orders with 81 starting points tables
and both player outcomes. All 3,888 cases agree on points, outright win,
overall place and number eligibility. The separate event-grid test
checks the draws and equipment.

### Retrying a retirement save

A confirmed Exit uses the retirement path even if writing the rider
fails. [The race](../../src/game/race.cpp) consumes the pause movie's
exit request once, holds the clock, then opens GT4R's save question.
Retry repeats the same retirement. Back reopens the pause menu.
The [championship test](../../tests/test_game.py) blocks replacement
of an isolated rider file, retries once and cancels. Both writes
observe the same tick and retirement flag. The previous file remains
byte-for-byte intact. With access restored before retry in a separate
TMAX Cup run, the next screen reported 10, 6, 4, 0 and the rider file
advanced one round. The recovery dialog is a host feature.

### Series and numbers

`186440 → 40F140` supplies 10, 6, 4, 3, 2 and 1 points. `3498F0` removes a
retiring player from classification and promotes the other finishers.
A player with no points receives no overall record update or number offer
(`112810`, `1128D4`). Otherwise two different comparisons apply.

* `3499A0` requires an outright win. `3499E0` counts rivals with at least
  as many points as the player. A 30–30–20–0 tie gives the player second.
* `349A18` counts rivals with strictly more points. In that same tie the
  last result receives first via `1128DC → 10C970`. `112908` retains the
  separate zero-based overall rank. The position in the last round alone
  determines neither award.

All eleven `decken` rows in the US catalog are championship rewards.
`PresentRoot.check_place` checks eligibility and `isDeckenVariable`,
excluding the special machines and `no_decken` list. The normal candidate
is 1–4. The special candidate is 101–104. An identical number suppresses
the prompt. A rider may decline and be offered another number later.
The script sometimes asks for a second confirmation, including when moving
from 1 to special 1. The rider file's numbers list records earlier awards.

The Online `MCarGarage.decken` functions end at `2FE990` (always −1) and
`2FE1B0` (no write). TT's `406900` reads the first sheet and maps FF to −1.
`4060E8` writes all three at Garage offsets `171,301,491`. The first sheet
starts at `+8` and subsequent sheets are `190` bytes apart. GT4R's
`CarRecord::sheet` already points at the equipment, so its field is
[`+169`](../../src/tt/bike_setup.h) on each sheet. The same byte reaches
the race renderer after `10B128` copies the active setup. The desktop
save stores the chosen number separately per bike and paint. Loading it
rebuilds the sheets. See [Free Race](setup.md#free-race-and-garage-sheets).

### Delivery

The US project supplies 195 rows. The four license classes can grant
certificates, clothing and gold bikes. Challenge uses the exact winning
color. An event award with a fixed paint converts its one-based column to
a zero-based index. For an unspecified paint the original `get_car` or
`get_special_car` script chooses the color. Each special bike also consults
its optional equipment list. Four have helmets, which brings the number of
distinct prize equipment models to 165.

The interactive path leaves additions to the original project. Adding a
bike before the script queries `pickupCar(label, color)` hides its reward
page. The same model can be in the garage in several colors with independent
tunes, plates and active sheets. Old single-color files still load. For
additional paints the saved key is `label@paint`. The script's complete-set
test also requires a writable Adhoc `array.size`. `293B90 → 294F58` (Online
`4DEC78`) grows arrays with nil elements and releases removed elements.

Row 53 names `ttc01_honda_cb1300_sf_05`, a valid RACE record absent from
the five level lists and the selectable Challenge catalog. Its bike is
available through another event. The game follows the supplied lists.

#### Reopening a prize in the save editor

[Prizes](../SAVE_EDITOR.md#collecting-prizes) uses `PresentRoot.ad` in
the US TT Mode project. Its predicates distinguish a best finish
from a request for delivery. `makeEntitledPresentListByProject` reads
the requests in disc order, then calls `clearAllPresentResult` before
showing the pages. A record edit by itself creates no pending race
finish. See [RiderEdit](../../src/tt/rider_edit.cpp).

* `license`, `all_silver` and `all_gold` (lines 387–415) combine
  the lowest medal with the per-row presentation flag. The editor
  reopens only eligible rows of the requested class.
* `challenge` (lines 329–355) needs a pending first place, the
  matching car code and an unowned color. A single pair survives
  a save and restart. The desktop regression requests the FTR,
  checks the project's prize page and verifies that precisely one
  new bike and one calendar entry survive a second restart.
* `check_place` (lines 177–324) compares a one-based finish with
  the limit. The editor sets `present_result` from the selected
  best finish, keeps `spot_result` and allows the project to resolve
  color and equipment. It leaves the last finish unset for a reopened
  championship so that another race cannot supply a number. A genuine
  outstanding championship offer must be settled first.

### Arcade availability

`Boot.initAvailable` reads the 78 `car_carlist` labels in
`boot/US_carlist.adc`. `initGarage` draws from six `garage_carlist`
labels separately. For example, the Skywave 250 Type S can be the
starter without appearing in Arcade. The 250 SS is in the initial
Arcade list. [Race selection](timing.md#selecting-single-race-and-challenge)
uses another table after these availability checks.

| Operation | Online → TT | State |
|---|---|---|
| `MGarage.addNewCar` | `14F160 → 14D8E8`, `311698 → 3FBD78` | The owned bike, paint and slot |
| `MGame.setCarAvailable` | `14B608 → 149EB8`, `30BC00 → 3F62E8` | 1,024 sorted 64-bit codes from `+8` |
| `MGame.isCarAvailable` | `14B460 → 149D10`, `30BCB0 → 3F6398` | Membership or the switch at `+2408` |
| `MGame.setCourseAvailable` | `14B8B8 → 14A168`, `30BC20 → 3F6308` | 128 sorted codes from `+2008` |
| `MGame.isCourseAvailable` | `14B760 → 14A010`, `30BCD0 → 3F63B8` | Same switch and a separate search |
| `MGame.incTotalPrizeCars` | `1488C0 → 147170` | Award counter |

The insertion code `30BB50 → 3F6238` is identical. Repeated inserts
have no effect on membership. `PresentRoot::CarPane::present_new_car`
checks `isFull` before inserting into the garage or writing a calendar
entry. It sets Arcade access and increments the prize count outside
that condition. [Card](../../src/tt/card.cpp) rebuilds access from the
boot list and `arcade_unlocks` and keeps `prize_bikes` independent of
ownership. The [reader](../../src/tt/saves.cpp) accepts older files.
Without these fields it infers additions from the garage and presented
prizes, reserving slot zero for the starter. A starter with no slot
information and only one paint needs a presented prize to establish
its unlock. An older garage cannot recover a count of prizes that
never occupied a slot.

The [Arcade comparison](../../tools/tt_unit_checks.cpp) matches all
870 access queries across empty, partial, forced, restored and complete
tables. The [menu regression](../../tests/test_menu.cpp) invokes the
disc's prize function for a normal grant and a simulated full garage,
then switches between two riders and loads a legacy file. The 1,000
occupied places in that test exercise the capacity branch. They are
not 1,000 distinct US bike and paint combinations.

### Ride history and garage order

The garage is an ordered table of up to 1,000 places. Model and paint
identify the owned bike in the [rider file](../../src/tt/saves.cpp).
Position in the live table, when the player received it, and how
recently they rode it are independent quantities.

| Operation | TT US | GT4 Online US |
|---|---|---|
| Reset the 32-byte entry | `3FB288` | `310BA8` |
| Read or set acquisition day | `3FB640 / 3FB678` | `310F60 / 310F98` |
| Set or change ridden bike | `3FB8B8 / 3FBA50` | `3111D8 / 311370` |
| Update recency | `3FBC08` | `311528` |
| Add new, or add with number | `3FBD78 / 3FBDD8` | `311698 / 3116F8` |
| Sort by ride history, build sort input | `1301E8 / 128B38` | `131BF0 / 12A6D0` |

The day field at entry `+10` holds the low 24 bits of the difference
from 2 April 2005. The low ten bits of `+18` give the ride rank.
The race number above those bits survives a change of rank. A new
entry starts at 1023. The garage list displays `---` there. Otherwise
it displays rank plus one. For a selection with old rank `r`, leave
the order unchanged if `r` is zero. Otherwise increment all ranks
strictly less than `r`, then set the new rider's place to zero.
Changing a color on a separate owned bike uses that paint's rank.

The script reads `getGarageIndex` and `rideHistory` through the
[paired members](program-map.md#script-callbacks-supply-an-independent-check).
As in Online, TT starts the sort from garage order each time. Reversing
an earlier list cannot change the tie order in the next ascending sort.

[Card](../../src/tt/card.cpp) keeps place, rank and acquisition day in
the optional `garage_order` section, using the same key as the paint's
sheets and plate. Loading an existing entry restores its fields without
recording another ride. The host file stores the day number used by
the shared GT4R garage. Older files retain the active bike and its
paint. Their previous order and dates were never stored. The loader
uses the same catalog order and day as earlier builds for those bikes,
then gives the selected bike its first rank. Newly added entries can
coexist with restored places. Files with duplicate or out-of-range
places are rejected before changing the live garage.

### Bike Details

TT World opens `DocRoot` from Home with the current garage object,
or from its second carousel with the bike under consideration.
`MSystem.GetContainmentVersion` reads the string at `5E4560`
(`172C48`, Online `16FDC8`). For the US project this yields `TT_US`
and selects `description/US/US_TT_US_description.gpb`. The version
branch is a different value. `MCarData.GetDescriptionID`
(`1769D0`, Online `173AB8`) calls `410058`, which reads the name
record at `40FFE8`. The key is the final word of the 16-byte record,
printed as eight decimal digits. `MGpb.get` (`23E208`, Online `4030F8`)
loads the text. The logo path uses the model code independently.

The [menu test](../../tests/test_menu.cpp) checks all 132 models
through the script API. The 256-entry US archive supplies 129 distinct
descriptions for these bikes. The Aprilia RSV1000R and Factory share
1447, the Suzuki Skywave 250 SS and Type S share 1474 and the two
Hayabusas share 1595. A repeated description does not imply repeated
garage ownership. The [desktop test](../../tests/test_game.py) enters
the page with the starter Forza, scrolls down and up and returns to Home.
The page measures the text with TT's font and moves its scroll target
by 24 logical pixels per press within the resulting range.

### Garage columns

The extra `GENERIC_CAR` halfword at `+0E` changes the interpretation
of the later bytes. The year stays at `+0C`. Read the country, maker,
tuner, category and flags at `+10 … +14`. `4108A0` reduces category
modulo 100 for comparison. `4108E0` also tests the raw byte against
100. The Honda RC162 has raw 101, so it groups with the racing bikes
but still triggers the script's special-bike check.

The five rows with flag 3 set have a real displacement of 998 or 999 cc.
`MachineListRoot` uses `isHideRealSpec` (`12F058 → 410930`) to show
`---` in that column. Its sort uses zero (`129EE8`). The separate
`getRegulationDisplacement` call (`12BC10 → 410940`) still returns the
unsigned halfword. Replacing the database value with zero would also
change eligibility.

| Column | Online → TT script callback | TT ordering |
|---|---|---|
| Category | `131950 → 12FF48` | `1296B0 → 513940`, category modulo 100 |
| Displacement | `131CD0 → 1302C8` | `129F38 → 514C00`, hidden value handled at `129EE8` |
| Country, tuner | `131AA0 → 130098`, `131B10 → 130108` | `514468` with `410840` or `410850` |
| Year | `1319C0 → 12FFB8` | `513CD0`, signed halfword at `410838` |
| Power, weight | `1316B0 → 12FCA8`, `131720 → 12FD18` | `128670` and `1286E8` compare hundredths of PS and whole kg |
| Weight per power | `131790 → 12FD88` | `128760` divides by `1321D0` in the selected unit before rounding |
| Date, ride history | `1318E0 → 12FED8`, `131BF0 → 1301E8` | `128830` and `1288A8` compare the stored day and rank |
| Name | `12AC90 → 1290F8` | `40CF70` takes the short name, `128AF8` converts it and `1289E0` folds ASCII capitals |
| Paint | `12B328 → 129790` | `4051B0` builds the key from the original variation, before display correction |

The first four table rows and the paint sort end at `514038` and
reverse the sorted list for descending order. Names use `512E00`.
Power through ride history use `1285F8` (Online `12A190`).
There `518598` and `518648` (Online `5F7CD8` and `5F7D88`) change the
order of comparator arguments. Equal values distinguish these paths.
The [catalog comparison](../../tools/tt_unit_checks.cpp) runs TT's
sorts including `128B38` with controlled VM storage and disc rows.
It checks 2,376 fields and 6,336 output positions across 168 sorts of
1, 2, 16, 17, 31, 65 and 132 bikes. All twelve columns run in both
directions with repeated powers, weights, power ratios, dates and ranks.

[Paint ordering](../../src/tt/paint_order.h) follows Online
`2FD278 → 2FD1D8` and TT `4051B0 → 405110`. Below a quarter saturation
the key goes from white to black. Other colors use hue plus 120 degrees,
wrapping only **above** 360. The 1979 Honda CB750F's second paint has
equal red and green with a higher blue. The sum is exactly 360, so
that paint belongs at the end of the hue range. Wrapping it to zero
reproduced a wrong order in both directions on the 31-bike list.
The distinction also affects stock paints on the tricolor FTR223,
GPZ900R and MT-01. TT adds a full range when variation flag 56 is set
and flag 26 is clear. The test compares all 251 stock keys and 10,976
channel and flag combinations with the program.

### The World Championship ending

Winning `tt_world_0700` makes three rows eligible. PresentRoot delivers
the special Honda (184) and its helmet, asks about the special number
(185), then dispatches the ending (186). The distinction between an
eligible prize and an item the rider has received also matters here.
The script `PresentRoot.get_movie` in the US project sets
`MOption.can_watch_ending` when its argument is `ending`. That setting
also selects `start_game2` and makes Ending available on the title menu.

[Card](../../src/tt/card.cpp) publishes the rider's flag through the
shared option storage. Replacing the property on the script object would
disconnect the setter and lose the unlock at the next save. The desktop
saves the delivered rewards at the transition into `demo_movie`. With
automatic saves on, closing before the number decision reopens the
pending awards. Closing during the movie keeps the delivered bike,
equipment, number decision and ending without repeating the day.
The movie returns to TT mode after the award and to Ending after a
replay from the title.

[Two desktop tests](../../tests/test_game.py) start from seven supplied
wins on the Ducati. They interrupt and reload at both prompts, accept
101 or keep 15, check the Honda and `shei0018` helmet, skip the film and
replay it after restart. They also check a stale host flag in both
directions. These runs test delivery and playback separately from the
[driven championship](#verification).

## Time Trial and Free Run

The local best shown on the quick menu belongs to one visit. The
**top ten belongs to the course** and is shared by the two modes.
TT `10D5B0` and `10FF90` follow Online `10E840` and `1117B8`.
Read the first call and the return separately.

* The constructor clears QuickWork `+49C`. Before opening the menu,
  `10DED4` and `110A04` write `157529FF` (359,999,999 ms, no time).
  The local minimum starts at the same value. Entering the page again
  after riding or changing a setting preserves that visit's minimum.
* After a driven run, `10D8A0…10D8E8` reads the lap through `305C78`
  (`B+738`). Free Run `1102BC…110314` first checks that its best-lap
  recording exists. A strictly lower unsigned time updates the visit.
  Watching a replay or demonstration does not enter this path.
* `10E328` and `110A98` resolve the course and motorcycle. `3FA810`
  finds or creates a sorted unit. `3F9E30 → 3F9D48` inserts before
  the first **slower** or vacant entry. Equal times on separate visits
  retain their order. A full table can reject the lap even when the
  quick menu shows a new best. A later visit can place a slower lap.
* [Route](../../src/game/route.cpp) owns the visit. [Card](../../src/tt/card.cpp)
  calls GT4R's `MCourseRecordUnit` in the same VM used by TT's
  `RankingRoot`. Each native [save](../../src/tt/saves.cpp) stores
  time, calendar date and GENERIC_CAR label in `course_times`. The
  older `times` section holds a single number per track. Do not invent
  bikes or dates for it. The original passcode is not generated.
  Guests use the in-memory table without creating a rider file.

## Calendar and mileage

Follow the outer mode controller after the quick menu returns. A ride, a
visit to a menu and a prize can each have different lifetimes. TT uses
`CalendarT<1>` where Online keeps a history. The [rider file](../../src/tt/saves.cpp)
stores the elapsed days and **one** latest event. Race codes pair the
event ID with the high word `23` (hex). A dash in the table means no
day is written by that mode. Times use `157529FF` for no time.

| Mode and TT / Online entry | When TT writes a day | Contents |
|---|---|---|
| Free Run `10FF90` / `1117B8` | On leaving the quick menu, including a visit with no lap | Type 8, course kind 1. Store the visit best. Tag D requires a valid best equal to first and different from second **after** any ranking deletions. Otherwise E. |
| Practice `110D50` / `112578` and Photo Drive `112CE0` / `1144D0` | Once per exit | Type 8, kind 3 or 4, tag E, no time. |
| License `113FA8` / `115798` | Exit or Next Test, even with no attempt | `10BCD8` retains the best passing grade and time within the visit. `11459C → 10BF78` records a type 4 event for a pass or an empty day for no pass. |
| Challenge `114A00` / `1161F0` | — | `114BB4` writes the victory. The separate motorcycle presentation advances the calendar when the machine is acquired. |
| Event `10E488` / `10F718` | On result, including retirement | `10EEB8` writes type 3, zero-based place, tag E and best lap. Retirement writes F for place and no time. |
| Championship `111458` / `112C80` | Per round | `112340` differs on retirement, with F for both fields. The final `112640` keeps the best lap even on retirement. Its tag is 0 for an outright series win, E otherwise. |

`110C10 → 3F6CD0` ends in the indirect calendar writer `564708`.
Returning to the quick menu after a run does not by itself close a
Free Run visit. [Card](../../src/tt/card.cpp) handles these exits and
uses GT4R's `end_race_sequence` for the course day as well as the license day. The race request already arms a course visit. Writing another event in the adapter advances the date twice. The [desktop test](../../tests/test_game.py) checks consecutive Practice, Free Run and [Photo Ride](recording.md#photo-ride) visits, including two empty visits. [Progress](../../src/tt/progress.cpp)
writes the race event and increments the rank counter (retired, then
places 1–6). License and Challenge stay outside those race counts.

`10B248 → 3035F8` returns A-Spec metres as `F+5EC − F+68C` and B-Spec
metres as `F+68C`. TT's getters at `147430` and `1475D0` read profile
totals at `+70/+78`. An event or series adds the **last** run's pair
once on exit (`10EA20`, `111D4C`). Qualifying can be that run. Free
Run and Photo Drive also add both. Practice adds A-Spec alone.
Challenge and License add neither. These counters are independent of
the [condition record](#distance-and-condition).

For a single event, the controller (Online `10F718`, TT `10E488`)
waits at `10E710` for the live race to return. `CB_RACEEXIT` (Online
`28D810`, TT `37DA68`) queues event 1 at `37DD38 → 36C908`. TT
processes the result at `10E72C → 10EEB8` and calls `435330`, then
reads mileage at `10E758 → 10B248` (Online `10C3A8`, getter
`220A40`) **before** the replay at `10E798`. The recording countdown
at `37EC70` already consumed its first tick on the finish. Expiry
closes the recording while the live bikes can still travel. In the
[Street Machine Cup check](standalone.md#starting-from-the-garage)
the profile gets the extra 290 metres traveled during results, and
zero for viewing the replay.

### Save requests

TT's `WorldRoot.checkAutoSave` asks `MGame.isNeedSave` before reading
`auto_save`. The getter at TT `14A2C8 → 401418` (Online `14BA18 →
316D40`) consumes **both** the change flag on `StatusTT + 28B8` and
the one on `CalendarT<1> + 8`. `14A368 → 4014A0` sets the former. The
profile getter at `401528` returns `StatusTT + 2B80`, and `402118`
finds the calendar at profile `+1DD08`. `564708` writes the latest
16-byte event at `+20`, advances the date at `+4` and sets `+8`.
The next query returns false until something else changes. One
pending flag in GT4R's menu state preserves this behavior. Explicit
Home → Save uses the card callback independently of the preference.

For native rider files the [menu overlay](../../tools/menu.patch) matches
GT4R's startup and storage notices against TT's localized `TTBootProject`,
`TTArcadeProject` and `MemoryCardTT` texts. New riders still confirm
their name and height. The disc scripts write the rider and report real
errors. Manual saves, overwrites and retry choices stay interactive. The
host library can grow beyond a single 8 MB card.

The [calendar comparison](../../tools/tt_unit_checks.cpp) runs 378 days
from a fresh US state with `ttsession "$TTR_DISC" "$TTR_LAPS/ts1.bin" 0 --boundary calendar`.
The native side calls the script API. The original side starts below
argument conversion at `3F6998`, `3F69D0`, `3F6AA8`, `3F6B28` or
`3F6CD0`. Dates, ring size, the fields each writer initializes and the
save queries agree for empty days, motorcycle awards, race and license
results, Free Run, Practice and Photo Drive. This comparison tests the
writers and flags. The [desktop tests](../../tests/test_game.py)
exercise the callers. With Auto Save off, canceling Home → Save leaves
the rider file byte-for-byte intact and the starter prompt returns on
restart. Confirming retains the starter and the Practice visit on day
two. Saved games → New rider uses the same `EntryRoot` and
`RiderHeightRoot` as the disc title menu. Two separate loads into
Practice restore 175 cm and 173 cm respectively.

### Interrupted saves

TT's World menu calls `MGame.abandonRace` from `sureNoSuspended`. The
callback (Online `14A6F0`, TT `148FA0`) clears the suspension byte at
profile `+1DC50+28`. It does no file I/O. The port closes the series in
memory and the next menu save persists the change. Declining the second
question keeps the original grid. Retiring a championship from its quick
page instead closes the current visit and clears the series together.

An unavailable host file is a R-Spec concern. [Card](../../src/tt/card.cpp)
restores the pending visit, date, last diary entry and save flag if the
write fails. [RaceProjects](../../src/game/route.cpp) keeps the command
and the last trip until a successful write or a decision to defer.
The shared question defaults to **Retry save**. **Keep in memory**
defers only this write. The next checkpoint uses the existing Auto Save
preference. Cancel alone never issues a disk request.

[Menu tests](../../tests/test_menu.cpp) block the temporary destination
for a Free Run, a passing license, Photo Ride and a series retirement.
They verify that failure leaves both the rider and file unchanged and
that retry or the next checkpoint advances a single visit. The
[desktop tests](../../tests/test_game.py) exercise the error dialog,
both World responses and a blocked retirement from pause.

### Rider profile fields

The [PS2 save reader](../../src/tt/rider_card.cpp) unpacks the card's
serialized fields into the layout used by the [profile reader](../../src/tt/rider_profile.cpp).
The following offsets relative to `UserProfileTT` were identified using
the US 1.00 program. The program's getter at `401528` returns
`StatusTT+2B80`. The card format stores values without runtime pointers
or virtual tables.

| US source | Data brought into [Progress](../../src/tt/progress.h) |
| --- | --- |
| `400E88 → 3FC8C8` and `161C88` | The ending unlock at `StatusTT+680+1170`. Controller, sound and display settings stay with the host. |
| `1470C0`, `147200`, `147430`, `1475D0` | Prize count at `50`, seven placement counts at `54` and two 64-bit distance totals at `70/78`. A name starts at `8`. |
| `3FB6D8` and `3FB8B8` | Garage summaries at `268`, stride `20`. Selected index `8470` and current bike at `7F68` with three `190`-byte sheets and selector `+4D8`. For other stored motorcycles the garage file holds the full sheets. |
| `3F85C0 → 3F86D8` | Up to 768 result words at `84A4`, indexed by the event row's **position**. Separate best, presentation and spot values. |
| `401530` | The 128 course rankings start at `90B8`. Each `238`-byte unit has a course code and up to ten `30`-byte timed laps. Arcade availability starts at `1B5B0`. |
| `3F7A80` and `400630` | Favorite lists at `1D9B8` and `1DAC8`. Presented prize bits at `1DBDC`. A suspended series starts at `1DC50`. See [the field layout](#suspended-championships). |
| `401FC0`, `402118` and `402138` | A one-day calendar at `1DD08`, then the four-by-ten School at `1DD40`. The first unit starts at `1DD5C`. Each `1F8`-byte unit has ten `2C`-byte rows. Read the time, date and medal in order, stopping at `157529FF`. |
| `402148–402218` | Four `54`-byte outfits at `23408`, two 320-item sets for owned and new clothing at `23558` and `23A6C`, and four `34`-byte riding forms at `23F8C`. Active indices are at `23404` and `23F88`. |

The saved rankings and race positions do not give the native attempt
history. Leave those totals at zero on import. At the editor boundary,
encode the new rider and check that decoding and encoding again gives
identical bytes. Nothing is written until the player chooses Save.

[Tests](../../tests/test_tour.cpp) construct a profile from each local
catalog and exercise nondefault slots, ties, sparse garage positions,
damage and a second paint. The completed US School card used for the
[launcher test](../../tests/test_game.py) had 40 rankings, 82 items and
41 elapsed days. The imported rider entered S-10 without repeating the
award ceremony.

### PS2 memory card files

The [save editor](../SAVE_EDITOR.md#edit-a-ps2-memory-card) opens the
game data file and adjacent `garage` in the active disc's folder. The
game data file has the same name as the folder. These sizes, offsets
and game zone values are hexadecimal.

| Release | Folder | File bytes | Status bytes | Option bytes at `23F20` | Game zone |
| --- | --- | --- | --- | --- | --- |
| US 1.00 | `BASCUS-97502GAMEDATA` | `25700` | `256E0` | `1228` | `2` at `25150` |
| Europe 1.00 | `BESCES-53372GAMEDATA` | `25700` | `256E0` | `1228` | `4` at `25150` |
| Japan 1.02 | `BISCPS-15105GAMEDATA` | `256C0` | `256A0` | `11E8` | `1` at `25110` |

The [reader](../../src/tt/rider_card.cpp) uses GT4R's card and save
libraries. It checks the file size, payload checksum, Option size and
game zone independently of the language setting. This catches a renamed
US or European save even though their sizes match. It verifies that the
garage belongs to this profile revision and reads only the slots TT
marked as stored. The [writer](../../src/tt/rider_card_write.cpp)
applies the changes to a snapshot of the source. Images and extracted saves use the same
[profile reader](../../src/tt/rider_profile.cpp) to produce a native rider.

The functions below are in the US Online Beta and TT US executables.
The base read and write routines follow the same order. The number of
records, TT-specific child writers and the equipment stride change
where the fields land. Reusing Online's file offsets would move the
calendar, equipment and result data to the wrong places.

| Online Beta | TT | Operation |
| --- | --- | --- |
| `316B78 / 316C50` | `401250 / 401328` | Write and read Status |
| `3173C8 / 317658` | `401AA0 / 401D30` | Base profile. TT adds `4022A8 / 402358` for rider data. |
| `311998 / 311AF8` | `3FC078 / 3FC1D8` | Garage summary array, identity and current machine |
| `2FD5C0 / 2FD3B8` | `4054F8 / 4052F0` | Write and read one machine |
| `310C70 / 310E20` | `3FB350 / 3FB500` | New summary and displayed figures |
| `3113E0 / 300700` | `3FBAC0 / 408750` | Restore a stock machine from its summary |
| `2FF138 / 2FE998` | `4070B8 / 406918` | Mark stock part categories owned |
| `30BD08 / 30BC00` | `3F63F0 / 3F62E8` | Store Arcade availability and insert by model code |
| `30D5F0 / 30D478` | `3F7CD0 / 3F7B58` | Store favorites and append in user order |
| `30F1E8` | `3F98C8` | School record units |
| `3135F8` | `3FDCD0` | Options, including the ending flag |

The following hexadecimal offsets within Status apply to all three
releases. Japan's shorter Option block ends after the last edited field.

| Location | Contents |
| --- | --- |
| `10`, `58`, `5C`, `78`, `80` | Name, prize count, seven placement counts and two distance totals |
| `270`, `274`, `284` | Calendar entry count, yesterday's 16-byte event and today's Julian day. A fresh save has zero entries on the first day. |
| `290`, `7F90`, `7FAC` | 1,000 summaries of `20` bytes each, current place, current `500`-byte machine |
| `84B0` | 768 race result words. Update the low 16 bits and retain the other bits. |
| `90B0` | 128 course units, stride `238`. Remove a lap by moving the complete `30`-byte rows below it. |
| `1B590` | 44 School units, stride `1F8`. Edit the active release's 40 lessons. Keep a recording reference with its original `2C`-byte row. |
| `20C30`, `22C30` | 1,024 available vehicle codes and 128 course codes |
| `23040`, `23150` | Motorcycle and course favorites. Each has capacity 30. |
| `23260`, `232E0` | Presented prizes and suspended championship. `23300` controls whether TT will offer to resume. |
| `233A0`, `23430`, `23940` | Four outfits, 320-item closet and separate new-item list |
| `23E50`, `23E80` | Four forms, with height in each `30`-byte unit |
| `25088` | Ending available. The editor leaves controller and display settings alone. |

A set prize bit means TT already showed that presentation. Seed the
native eligibility history with those same rows. A medal by itself does
not prove a prize was shown. Native-only totals for attempts and wins
cannot be reconstructed. A pending native Challenge paint choice also
has no field in this transfer. The editor requires it to be collected
before making a card copy.

#### Stored and newly awarded motorcycles

A [garage entry](../../src/tt/rider_card_garage.cpp) can be occupied
without a stored setup. Bit 0 of summary `+8` marks occupancy. Bit 1
marks a stored record. For an unselected bike with only bit 0 set,
`3FBAC0` builds all sheets from the model and paint and applies the
number in `+18` on first use. Missing or unreadable data for a *stored*
motorcycle is an error. Use the copy in the profile for the active bike.
The separate garage file begins with a `40`-byte header followed by
1,000 slots of `540` bytes. A stored bike has three sheets at stride
`190`, four wheel codes at `4B0`, selection at `4D0`, owned categories at
`4D4` and condition at `4E0`. `4087CC → 2E4588` also sets `4F4` for the
Honda RC162. The standard Online sheet stride is `178`.

Keep the acquired day and position of retained paints. Allocate the
first free place to each new one. Apply [ride order](#ride-history-and-garage-order)
once for a switch committed to the card. Copy the previous active
bike to its own slot. For an existing machine, update only the edited
settings and preserve the other sheet bytes. `40AD38` copies twelve
ratio words even on six-speed motorcycles. The unused words can vary
with prior work on the stack.

The source comparison called `401250` on a loaded TMAX profile.
The serialized fields agreed with the saved card. Three padding bytes
after the active machine and the resulting checksum differed. The
comparison of `3FB350` and `3FB500` on 132 models matched every stock
power and weight. The editor also matched stock ownership and condition
flags. The original game in stock PCSX2 2.8.2 showed 132 of 132 garage
models on an edited copy. It switched from a Yamaha TMAX RM to the
previously parked Aprilia RSV1000R Factory RM, kept number 37 and the
three edited sheets with B selected, then built a stock Suzuki GSX-R750
from its summary. Reopening TT's own subsequent save retained both
parked setups.

For the regional check, each game created a fresh save in PCSX2 2.8.2.
The editor filled all three garages on one card and selected a second
paint for the TMAX RM. The original games listed 136 bikes in Europe,
133 in the US and 126 in Japan. Each game switched to a newly added
motorcycle and saved in turn. Reopening the final image with each disc
recovered its rider name, bike selection and full garage.

The [tests](../../tests/test_tour.cpp) compare an unchanged export with
the entire source image and check unrelated files separately after
edits. They also cover folder import, damaged data, setup changes,
awards, removal, Arcade unlocks and another switch. [Card tests](../../tests/test_career.py)
include a mismatched pair of otherwise valid files, with and without
spare bytes tested on the practice image. [Desktop tests](../../tests/test_game.py)
export twice, check the source and first copy again, then compare both
riders with the native save. A cold boot of the editor's practice copy
reached the S-10 start at Suzuka with 39 medals, zero recorded times
and 67 closet items.

### Suspended championships

The Online Beta check and restore at `1135F0` and `113958` have TT
counterparts at `111DC8` and `112130`. Use profile base `P` above.
The editor reads the same saved field as the TT Mode world map.

| Offset from P | What the game saves |
| --- | --- |
| `1DC50` | Series object with US virtual table `5D8AC8`. |
| `1DC58` | A 32-byte buffer for the championship key. `3497E8` parses the length of the series and `349AC8` constructs the upcoming event key. |
| `1DC78` | Active byte. `112240(…,0)` clears this byte. The round and rider bytes may still describe the previous series. Ignore them. |
| `1DC79`, `1DC7A` | Zero-based next and last round. Verify both against the series before indexing it. |
| `1DC80 + i × 10h` | Row ID, table ID, paint and points, four little-endian words. The writer visits six slots. TT championships use the first four. |

`112240` stores the player's `GENERIC_CAR` ID and the rivals'
`ENEMY_CARS` IDs (table 38). Look up each rival in the event's pool.
The paint and points belong to the slot even when two motorcycles
are identical. `112130` calls `40BE90` to rebuild each rival and
`40D3D8` to set the color. The temporary race number is lost.
`111E50` restores the player from the garage, including the plate.
Recompute the starting order on return under `1115BC`.

The [instruction test](../../tools/tt_series_checks.cpp) supplies a
field and points, then calls the US executable to save, resume and
retire each round. Run it with `ttsession DISC STATE 0 --boundary series-save`
using a loaded US rider. Across 11 championships, 43 rounds and 172
entries, the importer and original restore agreed on the next event,
bikes, paints, points and numbers. The test also rebuilds 86 grids,
two per round. `3495C8` copies the live opponent numbers through to
the next race. `3494A8` copies `FF` for all three opponents after
`112130` rebuilds the field. Neither path advances `584580`. The
check supplies garage weight and power for sorting.

The synthetic TMAX Cup example from that writer gave the player
10 points and the rivals 6, 4 and 3. **Career → Current series** showed
Apricot Hill as round two. **Race Events** restored the rider fourth
on the grid.

An independent US save followed the [TMAX Challenge win](recording.md#personal-challenge-replays).
The player chose paint index 1, number 5, finished last in round one
and suspended before round two. Capture the world map **after exiting
the series**. The active race and Quick menu can still have the previous
value at `P+1DC50`. The map state before shutdown, the card and a state
after a cold boot yielded the same native rider. The player had zero
points and the rivals had 10, 6 and 4 in paint indices 3, 2 and 0.
Choosing Next Race on the uninterrupted visit kept rival numbers 31,
84 and 40. Suspension and a cold restart both produced three `FF`
numbers. All paths kept the player's 5.

## Verification

* `tt_tour_test` supplies results directly to the progression rules. Its
  non-interactive collector uses the first paint for unspecified awards.
  Tests cover medal boundaries, invalid entries, repeats, points, ties,
  retirement, suspension and per-paint setup round trips.
* `tt_menu_test` opens the original TT pages. It accepts and declines the
  number change from 15 to 3, resumes a pending Challenge, and wins a second
  paint of the starter Forza without overwriting its original tune.
* `tt_menu_test DISC EMPTY_DIRECTORY --awards` runs a separate career with
  supplied wins and the actual US award scripts. It visits all 40 tests,
  92 selectable Challenges, 81 rounds and 11 championship results. A
  repeated second-place series exercises a previously suppressed number.
  The run displayed 194 rows, owned all 132 models (144 individual bikes in
  this run), received 165 equipment items and reached the ending request.
  Unspecified colors can vary. This checks the handoff from scored finishes
  through the menu and save file. It does not test riding, judgment or
  playback of the ending movie.
* `tt_menu_test DISC EMPTY_DIRECTORY --cup` sets up eligibility with
  supplied results and a fixed legal NSR250R field. From there the CPU
  rides the player's bike in practice and all three five-lap `tt_2sto`
  rounds. The test uses the game's grid, judge and finish data. It
  reopens the rider file between rounds. Three first places give
  30/12/18/9 points. A separate save after round two checks a
  16/8/16/6 tie and the distinct ranking and number-plate rules.
  The original scripts award the motorcycle, gear and number.
  This isolates the entire
  qualification-to-prize path from human controls and rendering.
* `GameTest.test_scored_championship` drives three laps each at New York,
  Apricot Hill and Akasaka through the desktop controls in `tt_tmax`.
  The test relaunches after each of the first two rounds. It reads the
  actual rider file and checks all four bikes' points, paints 0/1/2/3
  and opponent numbers 31/84/40. Fourth in every round pays three points
  each time. The final totals are 30/18/12/9 in order. The completed
  record retains fourth, and the active series clears. This covers a
  scored finish without a series win. The NSR250R case checks winning.
  The regression driver builds a line from the second lap of a CPU
  sample. Changing its inputs therefore changes the time to expect
  from the desktop drive. In a controlled New York check, restoring
  stock rival tires and the old initial targets gave 25,862 ticks.
  Correcting only the tires gave 26,144 ticks. Correcting only the
  start and wear handling gave 25,846. The first control changes were
  at zero-based ticks 117 and 1,002 respectively. Both corrections
  together gave 26,029 and a clean best lap of 142,582 ms. The later
  [start pace call](controls.md#indicators-caps-and-order) changes the
  reference line again. The current guides finish in 26,116, 21,028
  and 28,049 ticks. Their best laps are 142,901, 114,715 and 153,470 ms
  under [TT's lap validity rule](timing.md).
  These are native regression times. The [equipment](setup.md#event-equipment)
  and [driver calls](drivers.md#first-targets-and-tire-condition) have
  independent checks against the executable.
* `ttsession --boundary menu-garage` compares 1,000 acquisition
  dates, all 1,000 ranks before and after each of 16 selections
  (17,000 comparisons including repeats), and 1,799 menu power
  values against the US program.
* `tt_menu_test DISC EMPTY_DIRECTORY --history` starts from a
  rider without saved garage metadata, uses the real garage calls,
  changes bikes and paints, sorts tied powers from opposite orders
  and restarts twice. It checks all four slots, dates, a never-ridden
  machine and the second paint on the original starter.
* `tt_menu_test DISC EMPTY_DIRECTORY --ranks` supplies laps to the
  ranking writer, including a tie, an eleventh-place visit and a
  subsequent improvement. It reopens both original ranking pages,
  checks the first row, accepts Free Run's deletion dialog, reloads
  the file and checks isolation from a second rider and guest laps.
  It also checks course days, distance, empty and passing license
  visits and Challenge visits across reloads.
* [The application test](../../tests/test_game.py) wins the FTR
  Challenge with generated controls on a fresh profile. It closes
  at the prize, accepts on relaunch and confirms the saved motorcycle
  on a third launch. The pending prize leaves the day at 1. Delivery
  changes it to 2, with both distance counters still zero.

## Distance and condition

US TT retains a 32-byte condition record. The post-race writer is an
important exception to the general similarity with GT4 Online. Online
`10C3A8` reads `B+6F8…717` and copies it to game data `+8450`.
TT `10B248` is 244 bytes instead of 400. It removes that copy and
returns two distance counters to its caller. The race finish and
abandonment paths leave the saved motorcycle's condition alone.

| Stage | Online | TT US | Consequence |
|---|---|---|---|
| Owned Garage record | `300700`, `3085A0` | `408750`, `4108E0` | Read the raw category at `GENERIC_CAR+13`, moved from `+11`. Write category ≥ 100 to each sheet's `+166` and the record guard. |
| Restore a purchased or awarded bike | `300840`, `300880` | `408888`, `4088C8` | Apply its paint and odometer after construction. For an ordinary new bike the transient −300,000 at condition `+4` becomes zero. |
| Configure rivals | `10D830` | `10C4E8` | Clear the guard at entry `+1214` and equipment byte `+113E` on opponents. The event preview skips this. |
| Enter the race | `10C288` | `10B128` | Copy the player's active sheet and 32 bytes from game data `+8450` into the entry at `+1200`. The quick page still has the temporary guard from `2E4550`. |
| Count distance | `220AB0`, `220990` | `303668`, `303548` | Record forward travel before taking the absolute speed for wear. |

The US catalog has 76 road bikes, 55 regular racing machines and one
category 101 bike, the Honda RC162. [Garage grouping](#garage-columns)
places it with the racers. [Ride setup](../../src/tt/ride_log.cpp)
keeps the player's guard for this bike. Event, Practice, Free Run and
Photo Ride load the owned condition. A viewing session uses fresh
entries. R-Spec recordings carry `condition = garage` to distinguish
the current rule from the earlier mode-only rule.

* `30B1F0 → 3034F0` copies the record into `F+5F4` and clears the
  partial metre at `F+5F0`. The delay slot at `30369C` writes signed
  `F+55C` to `F+5E0` before `303548` runs. Negative travel adds no
  distance. At `3036BC` the sign changes, so reverse travel **does**
  contribute to mechanical wear when `F+608` is clear. The guard
  leaves distance counting active. [The headless test](../../tests/test_bike_physics.cpp)
  checks both directions, the fractional carry and automatic distance.
* The [native race](../../src/tt/race_session.cpp) uses the event's
  entry mask. The [HUD](../../src/game/race_ui.cpp) reads the live
  distance. Do not add the trip to the [saved garage](../../src/tt/saves.cpp)
  on finish, retirement, replay, or retry. The presence of an odometer
  property on a script class alone does not imply the game uses a
  post-race setter.

`ttsession --ride-event` stages three Tsukuba events from the loaded
`ts1` scene. Use `RaceGTmode` (`36EAC8`, table `5D2098`) for a scored
event. Keeping `RaceArcadeSingle` from the capture instead applied
Arcade wear settings, changing both the sign of zero in the starting
tread and individual driver targets by one low bit. The event class
resolved both errors with the existing tire and AI code.

[The comparison](../../tests/test_session.py) checks the field from
initialization through 1,400 steps for `tt_125_comp_0301`,
`tt_ss_600_0501` and `tt_classic_0302`. All 16,812 bike states agreed.
The exit writer returned 213, 184 and 285 A-Spec metres respectively,
zero B-Spec metres and no change to the stored 32 bytes. These three
tests use neutral controls after release.

`Session.test_owned_finish` continues through three laps of the Classic
event with [generated controller packets](../../tests/test_ride.cpp).
`tt_ride_test DISC classic INPUT.pad` writes them. Run `ttsession DISC
ts1.bin 14706 --ride-event tt_classic_0302 --inputs INPUT.pad`. All four
riders finish. The player is fourth in 242,386 ms, with 6,323 A-Spec
metres and zero B-Spec metres. All 58,828 field samples agree including
the initial state. The equality is between the two independently driven
conductors and the exit distance writer. It does not test the console
menus or memory card.

### Tuned Supersport 600 race

[The tuned test](../../tests/test_session.py) uses a CBR600RR RM on
the second sheet in `tt_ss_600_0501`. On the original side, the Garage
calls install different front and rear compounds, change spring, preload,
damping and brake balance, then set Final to 2.560, Auto to 28, Final to
2.680 and fourth to 1.800. The native side reconstructs the
[edited bike](setup.md#gearbox-editor-and-chart) from saved choices.
Each side independently transfers the selected sheet and builds the field.
The byte check omits only the unused ratios after sixth, where `40AC98`
leaves scratch values. The riding test also writes and reloads the tune
in the port's replay format.

Run `tt_ride_test DISC supersport INPUT.pad` and `ttsession DISC ts1.bin
23139 --tuned-event tt_ss_600_0501 --inputs INPUT.pad`. The four bikes
agree over 92,560 states including placement, nine falls and nine
remounts. All four finish five laps. The player is fourth in 383,052 ms,
with 10,481 A-Spec metres and zero B-Spec metres. There are no inter-bike
contacts on this run.
