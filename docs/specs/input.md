# From the PS2 pad to a motorcycle

**TT calibrates each stick twice.** The complete axis and its two
one-sided axes have distinct curves. Computing the halves after applying
the full curve gives wrong rider requests and pressures. The program also
reuses the car frame's special byte for four simultaneous bike actions.
Use [calibrate, then read_pad](../../src/tt/race_input.cpp), then
[the controller callback](recording.md) and [the bike](controls.md).
All addresses refer to the [US program](../ENGINE_CHANGES.md#programs-and-method).
Offsets and masks are hexadecimal. Counts, values and action IDs are decimal.

## Changes relative to GT4

| GT4 US | Online | TT | Operation |
|---|---|---|---|
| `564C10` | `51A7A0` | `4CE008` | Assemble a game port. Same 1,148 bytes after normalizing nine calls in either reference. |
| `55FCB0` | `531F68` | `4CA720` | Translate axes, menu buttons and device bits. Inspect the pointed tables as well as the algorithm. |
| `560250` | `532508` | `4CACC0` | Run the configured port, with and without translation. |
| `426F00` | `30B540` | `3EB428` | Select the current view or drive mode and preserve the previous controls. |
| `43CF90` | `318328` | `402D00` | Dispatch on the plugged device. Matches Online after normalizing twenty transfers. |
| `43BBC0` | `318E38` | `403810` | 1,272 bytes here and in Online, up from 1,252 in retail. Compare assignments, including TT's extra axis cases. |
| `4386F0` | `314870` | `3FEF48` | Axis action table adds two rider commands to the retail seven. |
| `438870` | `314A30` | `3FF108` | Button action dispatch. TT adds IDs 18 and 19 and side effects for 8 and 10. |
| `43D288` | `31A1C0` | `404BA8` | Replay control flags. TT uses 660 bytes versus 664 in both references. |

The implementation calls GT4R's [pressure, digital and axis
handlers](../../engine/gt4r/src/gt4r/input/race_input.cpp) with TT's
bindings. It disables host-only high-resolution overrides, retains the
32-byte frame ABI and implements the extra TT outputs explicitly. The shared
member named `nitrous` is the byte at `+7`. Keep its four bits independent
until final cancellation. The low hardware nibble also selects the USB
wheel. A single port can present a pad and a wheel at once.

## Polling order and dead zones

Let `D = *(B+C)` be the [race controller](physics.md#2-race-step) and
`G = D+14`. `3EB428` calls `4CA220`, whose virtual call reaches `4CACC0`
on the configured port. The controller record holds the axis vector at
`G+4` (length `3A`, count 27, signed halfwords from `G+8`) followed by
the button vector at `G+3E` (64 bits from `G+43`, least significant bit
first). `G+2` has the wheel in the low nibble and the pad in the next.
Pad values 1 through 5 cover digital through pressure-capable DualShock 2.
The first four axes, all bytes widened to shorts, are right X, right Y,
left X, left Y. Right and down are positive. The next twelve are Right,
Left, Up, Down, Triangle, Circle, Cross, Square, L1, R1, L2, R2 pressures.
Axes 24–26 belong to the wheel.

1. `4CE184` splits each of the four original stick bytes `x` into
   `max(127−x,0)` and `max(x−128,0)`, in order at indices 16–23.
2. `4CA720` with configuration `598640` applies the curves at `598438`.
   Use integer division, dropping fractions. For the original axis use
   `(128x+45)/90` up to 90 inclusive, 128 through 165 inclusive, then
   `128 + (127(x−165)+45)/90`. For each raw half `h` use
   `(255 max(h−37,0)+45)/90`. The pressure bytes pass unchanged.
   For example, at raw 36 the full byte is 51, the negative half is 153
   and the positive half is zero. With a weight command on that negative
   half the rider already responds.
3. Physical pad bits 0…15 are Select, L3, R3, Start, Up, Right, Down,
   Left, L2, R2, L1, R1, Triangle, Circle, Cross, Square. The translation
   puts them at 16…31. With just the pad connected, set menu bits 0…7
   for Up, Down, Left, Right, Circle or Cross, Triangle or Square, Start,
   Select. The race reads the low 16 as menu input. Do not confuse this
   with the pages' own choice of accept and back actions.
4. Copy `24` bytes from `D+170` to `D+1A0` before replacing them.
   Call the port at `*(D+194)` through virtual `+30` with reply
   `D+170`, `G` and mode. For `D+1C4` equal to 0, use mode 0, or 2 if
   `D+1D4` is set. For value 1 use mode 1. Other values use mode 3.
   The dispatch function also handles mode 4.
5. The reply begins with a pointer to `D+150` (frame), views at `+4`,
   four floats at `+8`, menu at `+18`, replay at `+1C` and special at
   `+20`. The floats are left X, minus left Y, right X, minus right Y,
   using `(x−128+[x<128])/127` on the calibrated value. Driving uses a
   different scale.

## Port assignment and saved controls

Online's `31A0F0` corresponds to TT `404AC8`. TT's defaults include
rider actions in both the half-axis and button tables. Option lives at
`*(5857DC)+680`. Its controller at `+1238` calls `403570`, returning
`controller+4+B8×player`. `37AAC4` and `385FEC` choose port zero.
`33E9DC` chooses each player's own port in Battle. They put a pointer
at `D+194`. Starting a race does **not** write a new preset. `403810`
copies 30 bytes, disabling the D-pad in that copy in mode 2. The last
byte switches vibration at `402FF8`.

The disc's `TTOptionProject` opens `KeyconfigRoot` separately for
`DS2_port0` and `DS2_port1`. Steering uses either stick. The nine
button rows can use face buttons, L1/R1/L2/R2, Select or no button.
The D-pad, stick buttons and vertical weight actions stay fixed.
`167138` and `1677A0` reach `403D38` and `403D80` and reset the preset
to 0. `167CE0` checks whether RYF brakes. `167BB8` sets the RYF/RYL
pair to 4/3 when reversed, 3/4 otherwise. The names are at `585688`
and `5856B0`. See the [input](../../tools/input.patch) and
[menu](../../tools/menu.patch) adapters.

### R-Spec controls

The original port format above is important to [reference comparisons](race-validation.md).
The playable build follows [GT4R's settings policy](options.md). Hide both
peripheral tiles, fold Controller into Settings and direct the player to one
host binding editor. Classic uses the TT preset on top of the host menu
bindings. Old assignments stored in the native controller table cannot
remap the resulting buttons again. Its vibration byte remains active.
Normal, Semi-Pro and Professional are per-player riding options in the
same editor. Modern uses the left stick vertically and separate rider
commands. Its D-pad Up and Down already toggle the ghost and line.
The preview and race share [device_input](../../src/tt/race_device.cpp).

Left and Right on a host keyboard or D-pad are digital. Classic's pad
decoder produces ±2 for those buttons, while the motorcycle reads the
steering halfword in units of 1/4096. Both host layouts pass digital
directions through [DigitalSteering](../../src/tt/race_input.cpp) after
decoding. At 60 Hz a held direction reaches ±4096 in 12 ticks and
centers in seven ticks on release. An analog sample clears this ramp and
passes through unchanged. The original pad decoder and recorded frames
keep their own values.

The first race binding edit copies Classic's assignments into Custom.
The two paths can interpret an unchanged binding differently. Classic
decodes Cross or W as digital throttle 1. The action reader in Modern
and Custom reaches 4096 on a full press. Only 4096 can engage
[automatic tuck](controls.md#tuck-and-weight-commands) in Normal.
Classic's right stick up also reaches 4096. Classic suppresses D-pad
weight requests while a horizontal direction is held. Custom reads
steering and weight as independent actions.

The [host defaults](../../tools/input.patch) bind the two halves of the
Modern left stick to Move forward and Move back, with a threshold of 0.5
after the stick dead zone. The rider commands come only from the active
bindings. Reading the vertical axis again here would undo a clear or
replacement. Older custom profiles without `tt_rider_axes` take their
unassigned directions from LY once. A saved clear stays clear. The first
edit to Classic uses GT4R's `original_race_copy` with TT's action IDs.
It retains the two separate rider and pedal directions.

GT4R's free stick reaches [the camera](presentation.md#from-the-simulation-to-the-eye)
in Modern and Custom. On each 60 Hz tick, use the stick direction and
scale its angle from zero at 0.2 reach to full at 0.5. Approach that
angle by the shorter arc with GT4R's `1 − exp(−14/60)` response.
A rear-view button has priority. Classic and wheel input do not supply
a free stick. The shared touch overlay supplies an independent direction
for player one. The camera and audio listener turn together. Free look
is a host feature and stays out of motorcycle input recordings.

[The options test](../../tests/test_menu.cpp) checks the grid, both
answers, both host destinations and an original TT page. The [app
test](../../tests/test_game.py) changes the mode and rumble switch,
injects a legacy assignment and checks both riders at the start of
Battle. The [device test](../../tests/test_device.cpp) uses SDL virtual
controllers to exercise both inputs and outputs without touching a real
motor. It saves and reloads a Classic button change and a Modern rider
binding, distinguishes digital throttle `1` from analog `4096`, tests both
trigger callbacks, unplugs and reconnects P1 and changes from pad to
wheel and back while P2 keeps its custom controls.

### Wheel inputs and steering settings

`402D00` calls `403810` for the pad, then selects a second reader from the
wheel nibble. The default axes are steering, throttle and brake. Steering
uses `−4 × axis[24]` followed by the shared signed rounding and clamp.
The two pedals go through the unsigned travel table. Each reader cancels
opposing weight requests at `3FF370`.

| Port | Online | TT | Kind | Directions in mode 2 |
|---|---|---|---|---|
| Cougar | `319648` | `404020` | 4 | No direction buttons |
| Jaguar | `3199E8` | `4043C0` | 4 | Skip the first four assignments |
| Cheetah | `319E40` | `404818` | 6 | Skip the first four assignments |

The button readers match Online apart from their table addresses.
A wheel's reverse press after analog pad travel is an important corner
case. `3FF1C8` and Online `314AF0` clear the analog flag and **OR** a one
into the existing halfword at `+0C`. Replacing it with one loses the pad's
contribution. `404BA8` also reads wheel-specific buttons for replay views.
Modes 1 and 4 add the wheel D-pad's four high view bits and, on the
two newer wheels, the left paddle's special bit. Mode 3 skips these.

The steering preset and active steering survive entry creation. The two
players' system words `+1134/38` and `+113C/40` pass through `10A52C`,
`37B0B0` and `369704`. `10AF68` also supplies the solo player through
`3768D0` and `376930`. Entry `+1171` values 0, 1 and 2 become `F+463`
values 1, 2 and 3 at `30B234 → 2EA5F8`. Entry `+1174` adds bit 3 at
`F+505` through `30B420/30B52C`. Keep those bytes in a replay. The
motorcycle branch at `2EB834` calls `2EAFE8`. The active steering test
at `2EAB48` belongs to the other branch, `2EA658`. A saved car option
therefore does not justify an extra correction to the bike's lean.
`ttsession --boundary steering-options` on the Battle start switches
P1 to Professional with active steering and P2 to Simulation without it.
Both records match on the grid and after each of 680 ticks of wheel,
throttle and brake input.

### Motor and wheel output

Online `204FA8` calls `2311A8` for rumble, then `216A88` to write steering
force at `2175D4`. TT `2E5B50` calls `315548` at `2E5B7C` and proceeds
straight to `30F2C0`. It drops Online's 2,956-byte force routine. The
steering byte therefore stays at the `80h` centre set by `2F8670`.
The legacy power and assist fields remain saved. The bike does not
run Online's car force calculation.

`2F86A8` gets the current bike's 16-byte block through `2F8688` at
`C+208A0+16×slot`. Port slot 6 (`3EB3C8`) requires `D+1C8` zero,
`D+1CC` nonzero and a configuration pointer at `D+194`. With those
conditions met, slot 7 (`402FF8`) returns the packet at configuration
`+8` with a length of 14. `+45` enables the two motor bytes at `+A/B`.
The three wheel switches at `+62/88/B2` gate the wheel packet beginning
at `+C`. A disabled device gets zeros. A gated port leaves its packet
and output pointer untouched. Online counterparts are `217618`,
`216A58`, `30B4E0` and `318620`.

The [scheduler comparison](../../tools/standalone.cpp) checks the four
leading producer bytes on every tick. `--boundary port-output` calls the
original virtual dispatch for both Battle players across 256 levels,
16 switch combinations and four wheel IDs. All 32,768 packets checked
for motor and steering output agree, as do 14 inactive cases.

The [race](../../src/game/race.cpp) submits player-controlled steps to
GT4R's feedback mixer. Classic uses bit zero for the small motor and
the raw large motor byte. Automatic and Modern use the shared GT3R
mixer. [Bike data](../../src/tt/race_device.cpp) supplies two contact
patches, rear drive, the stronger brake request, current tire rows,
surface, speed, assist indicators and the strongest wall or vehicle
impulse for this rider. The same [GT4R trigger functions](../../tools/input.patch)
serve both vehicles. Wheel centering and Modern impact effects are host
features. Pause, loss of focus with background input disabled, replay,
demonstrations and the player's finish all stop output. A positive fall
timer mutes it. The negative rejoin exclusion does not. Hardware feel
and USB timing remain unverified.

## Driving

`PadSettings::read` takes 29 bytes at port `+28`. Read a signed preset,
12 signed axis assignments, then 16 signed buttons. The tested default
is preset 1. `−1` disables a binding. The two lists below give the order
and the IDs to install.

| Controls | Default IDs | Action in TT |
|---|---|---|
| Left X, left Y, right X, right Y | 0, −1, −1, −1 | Steer with left X |
| Left stick left, right, up, down | −1, −1, 7, 8 | Shift rider weight using the vertical halves |
| Right stick left, right, up, down | −1, −1, 3, 4 | Throttle and main brake |
| D-pad Left, Right, Up, Down | 0, 1, 18, 19 | Steer, rider weight |
| Triangle, Circle, Cross, Square | 7, 10, 4, 5 | Back, look back, throttle, main brake |
| L1, R1, L2, R2 | 2, 3, 8, 6 | Shift down, shift up, tuck, rear brake |
| L3, R3, Start, Select | −1, 16, 17, 9 | Unassigned, ghost, pause, camera |

The action order matters. `3FF2D8` scans buttons first using the list at
`5FB088`. In mode 2 make all four direction **bindings** inactive. A
physical left or right suppresses both vertical digital buttons. IDs 0/1
add +2/−2 to signed steering and clear its analog bit and kind. IDs 2/3
add −1/+1 to the signed shift. IDs 4/5/6/7 put 1 in the corresponding
pedal and clear its analog bit. IDs 8 and 10 set frame byte 7 masks
`01` and `08` and also set special `10` and views `01` respectively.
IDs 18/19 set masks `02/04` on that byte. ID 9 adds views `02`, IDs
11…14 add views `10000,20000,4000,8000`, IDs 15/16 add special `01/02`
and ID 17 adds menu `40`.

For a pressure pad use `P(x,s)=16 min(256, floor(100 min(2x,256)/s))`.
With direction pressures, kind is 3, steering analog is set and the value
is `P(left,60)−P(right,60)`. With both pressures zero, clear all three.
This pressure test survives mode 2 and remapping.

Next `403A38` visits raw indices `2,3,0,1,20,21,22,23,16,17,18,19`
(decimal) in settings order. For steering only, skip when the current
value is nonzero. The signed table at `5FB300` uses `(x−128)·256` below
128, `(x−128)·258` above, and **32767** for 255. Add 4 for nonnegative
input or subtract 4 for negative, arithmetic shift right three, clamp
to ±4096. Leave the frame alone on zero. Otherwise negate, set kind 2
and the analog steering flag. Other axes use unsigned travel
`u = floor((32767x+127)/255)` from `5FB500`. At `u≥16384`, IDs 1/2
shift down/up, 7/8 set byte 7 masks `02/04`. For IDs 3…6 take
`min(4096,(u+4)>>3)` and write nonzero values with the corresponding
analog bit, to throttle, main brake, rear brake and back respectively.

Finally nonzero pressures on buttons 0…11 bound to IDs 4/5/6/7 overwrite
their axes with `P` at shares 35/65/20/35 and set their analog bits.
`3FF370` clears masks `02` and `04` if both were requested. See
[tuck and weight commands](controls.md#tuck-and-weight-commands) for the
next set of gates. Both steering signs, two simultaneous pedals, opposite
weight, pressure after axis input and a view request while driving matter
in tests.

### Host steering

The signed steering halfword reaches `2EAFE8` on every sample, including
a return to zero. GT4R's host adapter sets the analog flag only when the
stick has travel. [DigitalSteering](../../src/tt/race_input.cpp) ramps
digital keys by 0.085 per tick and releases by 0.15. These are host
accessibility choices. Clear the key accumulator on **any** analog
sample. Otherwise full stick followed by centre leaves 3,482 units
of false steering. The [FTR pursuit](standalone.md#repeatable-checks)
exposed this difference on input tick 90, well before the first fall.
Set `TTR_TRACE_INPUT=1` to log the translated driving samples.

## Replay controls and verification

Modes 1, 3 and 4 keep menu and sticks and clear the driving frame. Views
for Up, Down, Left, Right, Triangle, Cross, Square, Circle are respectively
`04,08,80,100,20,10,2000,40`. L1/R1 add `801/1002` and L2/R2 add
`200/400`. Modes 1 and 4 also map R3, Circle and L3 to special `02,04,08`.
Mode 1 stops here. Modes 3 and 4 set the replay word as follows.

- R1 and R2 add `1` and `8000`. Triangle, Circle, Cross add
  `10000,20000,2800`.
- L1 adds `80` and changes Left/Right to `100/200`. Without L1,
  Up, Down, Left, Right add `20,40,04,08`. These are bit unions.

Run `build/tttrace --ports "$START_RAM"` on a live player snapshot
[as described here](race-validation.md). The first 65,536 cases compare
the original configuration routine with the native translation on all
pad button combinations while varying every raw axis. All 2,293,760
axis and button-byte checks agreed. A separate 86,016 cases compare
`402D00` after calibration, including every digital combination,
all 256 values on each stick and pressure, and 16,384 remap and
mode cases. The four-bike Tsukuba test included 76,188 driving and
9,828 viewing cases. All 1,376,256 frame and reply words matched.
The wheel extension adds 52,224 cases and 835,584 matching words across
three devices. Each one sweeps 16,384 steering values and 1,024 mixed
pad and wheel samples across all five modes. The wheel cases split into
50,382 driving and 1,842 viewing calls.
[Tests without captures](../../tests/test_bike_physics.cpp) exercise both
curves, button precedence, remapping effects and the replay transport.

