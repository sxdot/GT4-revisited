# First milestones

This is the original research plan. See the [implementation map](ENGINE_COVERAGE.md)
for current coverage, the [native game notes](GAME.md) for playable modes and the
[recording checks](specs/floats.md) for the US demonstration results.

The initial sequence follows the GT4 engine's disc browser, model and course viewer, scripted
pages and separation of simulation from display. Start measuring motion as soon as possible.
A convincing still image is a poor predictor of the cost of getting the ride right.

## 1. Establish the reference run

- Reproduce the [Fuji coast-down and third-gear measurements](REFERENCE.md) in the
  port. The Aprilia Factory and Honda CB750F time trials used Neutral form. The TT
  Mode license setup requests the `WITH` preset even with a different profile selected.
- Pick a short US license demonstration. Record how it starts, the bike and settings, course,
  visible control indicators, elapsed time and finish result across repeat runs.
- Use the [original step](specs/physics.md#9-checking-the-original-step) as the
  reference for 34 player fields. The short tests cover coast, left and right turns,
  braking and a scooter under throttle. Extend them to launch, corner entry, steady
  lean, exit and a continuous fall and recovery. Keep captures outside version control.
- **Exit check** — the same input sequence can be replayed twice and the first differing
  sample can be identified. Record timing resolution and distinguish measurements from
  estimates made from video. Revisit the effort estimate here.

## 2. Show the bike on the road

The [headless rider test](RIDER_FIT.md) covers static limb reach and equipment binding.
Use the Aprilia RSV1000R as the first visual reference, then check wheel placement on
the Forza S and Hayabusa. Compare the bike at rest before testing suspension travel.

- Give TT its own disc identity, data directory and virtual paths. Read through GT4's archive
  adapter and GT3's VFS. Keep the engines pinned. Place TT-specific code in this repository.
- Open Tsukuba, then Valencia to test a course with no GT4 filename match. Verify start
  location, heading and ground contact. Show one bike in two paints. Identify how TT selects
  the body, wheels and tires across its three folders.
- Bind a rider and equipment. Compare side and front views at rest and in a turn. Check the
  hands, feet and seat against the bike while the steering and suspension move.
- **Exit check** — one assembled bike and rider line up with reference frames, with measured
  wheel contacts and a camera that follows a supplied pose.

## 3. Reproduce one license test

- Keep the simulation independent of the renderer. Give it explicit front and rear contact
  state, lean, steering, rider position and control inputs. Determine from measurements which
  state drives the physics and which only affects what the player sees.
- Start from the [verified stock setup](specs/setup.md) on the Factory,
  CB750F and Forza Z. Use GT4's [verified road query](ENGINE_CHANGES.md#roads-collisions-and-opponents).
  Compare controls, bank, tire forces and wheel loads at the original phase boundaries
  before testing accumulated position, loss of grip, recovery and finish time.
- **Exit check** — reproduce the chosen demonstration, then a second bike or course without
  retuning the first. Record remaining errors and the exact conditions tested.

## 4. Connect the game loop

- Resolve the shared confirmation dialog and TT Mode initialization. Trace the first TT-specific
  native calls. Check boot, Arcade, bike selection and return from results without stand-ins
  on the tested route.
- Add one opponent using TT's line data. Verify passing, collisions, race starts and finishes.
  Add challenges, licenses, equipment and progression with isolated saves. Verify save and
  replay round trips before testing interoperability.
- **Exit check** — start fresh, complete a challenge, restart and recover the earned bike.
  [GameTest.test_challenge_and_prize](../tests/test_game.py) passes this check
  with an FTR223 win, a restart at the prize ceremony and a second restart
  into the garage. See [current coverage](ENGINE_COVERAGE.md) for the limits.
