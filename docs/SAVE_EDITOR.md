# Save editor

Use **Select → Save editor** from the title, **Riders → [rider] → Edit**
from the launcher, or launch the game directly.

```sh
build/ttr "$TTR_DISC" --screen saveeditor
```

The editor opens native riders (`.ttr`) and [PS2 saves](#edit-a-ps2-memory-card)
for the active release. Each disc has [separate rider slots](GAME.md#progress-and-recordings).
Choose **Import rider or PS2 card**, drop a file on the editor list, or
place it under `imports` in the application data directory. Opening a
rider this way leaves the original in place. Press **Start** to save the
edited copy to a new native slot.

Save any live progress in TT Mode
before leaving for the launcher. The in-game load dialog has no Edit
action, so a live session cannot overwrite a separate edit on return.

Tab and Shift-Tab cycle through sections. Escape closes a dialog or detail page
first. From a row, Escape takes you to the section list. Return or Right restores
the row. Escape from the section list leaves the editor after you handle any
unsaved changes.

## Edit a PS2 memory card

Open the disc that created your save. If one card holds several releases,
the editor selects the active disc's folder. All five European languages
use the same save. Switching discs keeps the other careers separate.
To bring a save straight into R-Spec without editing it, choose
**Riders → Import rider or PS2 card**. This creates a new native slot.
To create an edited PS2 image, use the **Save editor** instead.

| Disc | Save folder and game data file | First copy in `exports` |
| --- | --- | --- |
| US 1.00 | `BASCUS-97502GAMEDATA` | `TT-US-1.ps2` |
| Europe 1.00 | `BESCES-53372GAMEDATA` | `TT-EU-1.ps2` |
| Japan 1.02 | `BISCPS-15105GAMEDATA` | `TT-JP-1.ps2` |

1. Let the original game finish saving. Use the **Import** row, drop
   a `.ps2` or `.mcd` image on the editor list, or place it in
   `imports` under the application data directory. The editor takes a
   copy of that image in memory when you open it. Keep the source as a backup.
2. Make the edits. For a practice save, choose **Licenses → Open all
   tests → Open now with class gear**. This leaves the S-10 test to ride
   and adds no times. You can check every saved setup in **Garage**.
3. Choose **Career → Save a PS2 copy → Create copy**. The
   confirmation names the new file under `exports` in the application
   data directory. The editor chooses an unused number each time.
   Use the new image with the matching release of the original game.
4. To play the same edits in R-Spec, press **Start** or click **Save**.
   This creates a native rider. Use **Riders → Load rider** to
   select it. Saving the PS2 copy and saving the native rider are
   independent actions.

The [card reader](specs/awards.md#ps2-memory-card-files) accepts 8, 16,
32 and 64 MiB PS2 images with or without spare bytes. To import an
extracted save, drop its folder or choose the game data file named
above with `garage` beside it. Both files must come from the same save.
**Save a PS2 copy** requires the original image. When you open an
extracted save, use **Save** to create a native rider.

The copy retains the other saves, options and replay files from the
image you opened. Changes made elsewhere after opening the image stay
on the source. Reopen that newer image before editing to include them.
The editor checks the copy by reading the rider back, then verifies
the bytes written. It never changes the source card.

### Resume a championship

Open **Career → Current series** before saving. Check the next course,
round number, motorcycles, colors and points. The list puts your rider
first. Starting positions can change when TT draws the next grid.
The original [suspended series](specs/awards.md#suspended-championships)
keeps your garage number and drops temporary opponent numbers.
If the field is incomplete or disagrees with your current bike, the
editor stops the import.

After saving, load the new rider and open **TT Mode → Race Events**.
Accept the invitation to continue. **Retire from series** in the editor
discards the field and points when you save. Past results stay on file.

## Open all 40 License School tests

1. Choose a rider or **Create a rider**. To make a practice copy of a
   career, choose **Career → Save as a new rider** first. This saves a
   separate slot and continues editing that slot.
2. Turn two pages to **Licenses** and select **Open all tests**.
   **Open now with class gear** gives the gear and settles the certificates
   for classes this operation opens. **Show awards in TT Mode** leaves
   the game to present them on entry.
3. For a PS2 image, choose **Career → Save a PS2 copy**. For a native
   rider, press **Start** or click **Save**. If you made a native copy, select it in
   **Riders → Load rider**. Enter **TT Mode → License School → Super**
   and move right to S-10 at Suzuka.

TT checks the best medal on each prerequisite. The shortcut raises
missing medals through S-9 to bronze. It leaves S-10, higher medals,
times, attempts and the calendar alone. A new rider therefore holds an
Expert license with nine Super tests passed. Earning the Super license
still takes a pass in S-10. Use **Gold on all tests** to mark all forty
gold instead. TT Mode will present any outstanding class awards.

## Controls and pages

The launcher uses GT4R's [editor controls](../engine/gt4r/docs/SAVE_EDITOR.md).
Up and Down select a row. Left and Right change a value. Cross opens a
row or the number pad. L1 and R1 turn pages. Start saves. Triangle or
Circle goes back. The mouse can click arrows, tabs and Save. Type in
a picker to find a model.

| Page | Changes |
| --- | --- |
| Career | Name, height, riding form, outfit, day and ending movie. [Current series](#resume-a-championship) shows the next race and standings. Retire ends the championship and keeps past finishes. The current license and clear count are calculated from results. A new rider uses the Honda Forza Z and TT’s four boot outfits. |
| Garage | Add a model in a particular paint, ride it, set a race number, edit or copy a setup sheet, mark a model as a favorite or remove a color. Adding all missing models keeps existing colors and tunes. A championship in progress locks bike changes. |
| Licenses | Set a single medal or raise the minimum for a class. Square edits a time. A medal edit alone never writes a time. |
| Events | Best place per round and championship. **Win all rounds** also sets the final result where applicable. The points and grid in a live series are separate. |
| Challenge | Set one or all wins. Collect an outstanding prize before clearing that result. |
| Prizes | Have TT Mode offer an earned [class, event or Challenge award](#collecting-prizes) on entry. |
| Gear | Add or remove closet items, individually or all together. Equipped items stay in the closet. Use TT Mode for fitting. |
| Records | Attempts and wins for native riders, prize-bike tally, first through sixth places, retirements and A-Spec and B-Spec distances in meters. Remove one lap or clear a course's Time Trial and Free Run rankings. A valid School time replaces the first ranking entry, sorts the list and can improve the medal. Square clears that test's times while retaining its medal. |
| Arcade | Open individual motorcycles or all available models. The original 78 stay available. TT Mode's garage is independent. |

### Collecting prizes

Editing a finish leaves attempts, inventory and any active series
alone. **Prizes** lists the awards available for the saved results.
Select a row, confirm **Offer**, save and load that rider in TT Mode.
A row marked **Waiting** will be processed on entry. Finish or retire
from an active series first.

* A School class earns a certificate and gear at bronze, more gear
  at silver and a motorcycle and gear at gold. A newly earned class
  is already waiting. **Offer** repeats that class's presentations.
* An event can offer a missing bike, riding gear or the ending movie.
  The game determines the color when the prize has no fixed paint.
  Championship number plates require a live finish. The standings
  used for a number can differ from the saved best place.
* For a Challenge, choose a color you don't own. TT can hold one
  pending Challenge bike. This request lives in the native rider. Use
  **Garage** to add the color directly on a card, or save a native rider
  and collect its pending prize in TT Mode.

The editor leaves the actual delivery to [TT Mode](specs/awards.md#delivery).
For a practice profile you can also add motorcycles in **Garage** and
unlock them independently in **Arcade**.

### Editing a motorcycle

Choose a paint in **Garage**, set **Setup sheet** to A, B or C, and
open **Edit selected sheet**. Available parts and adjustment ranges
come from that motorcycle's [equipment](specs/setup.md#free-race-and-garage-sheets).
Set the final drive before adjusting top speed if you want Auto to use
that ratio. Changing the final drive again keeps the generated gears.
Adjust individual ratios last.

**Copy to another sheet** replaces the destination and keeps the current
sheet selected. **Restore stock settings** resets only the selected sheet.
Paint, race number and the other two sheets stay intact. Both operations
ask for confirmation and stay on the working copy until you save.

## Saving and recovering a rider

Changes stay on a working copy until you save. Backing out of a changed
page group offers to save, discard or stay. When replacing a changed slot,
the editor verifies a byte-for-byte copy of the old file under
`backups/rider-<slot>-<timestamp>-<number>.ttr` beside the release's
`riders` folder and checks the source
again before replacing it. If the slot changed elsewhere, reopen it or
choose **Save as a new rider**. Saving an unchanged slot creates no backup.

Backups appear below regular riders in **Save editor**. Open one and
press **Start** to recover it as a new rider. The original slot, backup,
and current selection stay in place. Use **Riders → Load rider** to
make the recovered copy active. Both folders live under the current
data directory. Setting `TTR_DATA_DIR` changes them together.

## Implementation and checks

The [launcher overlay](../tools/app.patch) uses GT4R's page renderer,
input, popups and file picker. [TT pages](../src/game/editor_pages.inc)
call [RiderEdit](../src/tt/rider_edit.cpp) and the shared
[save library](../src/tt/saves.cpp). The [tour tests](../tests/test_tour.cpp)
check file conflicts, duplicate names, backup recovery, awards, favorites
and inventory. The [desktop tests](../tests/test_game.py) exercise both
entry points with disposable riders, restore the original, then restart
and ride S-10. They also copy a Forza setup and check the selected
preload in both the starting grid and live ride after restarting. A Challenge test queues the Honda FTR,
collects it on the next launch and checks that it is awarded only once.
See [gameplay](GAME.md#progress-and-recordings) for ordinary saves.

The [PS2 profile reader](../src/tt/rider_profile.cpp) restores the rider
and the three settings sheets for each stored motorcycle. The tests build
a profile from each regional catalog and check malformed files and
[suspended championships](specs/awards.md#suspended-championships).

For each supplied disc, set `TTR_US_CARD`, `TTR_EU_CARD` or `TTR_JP_CARD`
to a matching image. The desktop copy test expects a fresh rider on day
one or two with one bike and no School results. Set `TTR_US_SCHOOL_CARD`
to a US card with all 40 rankings and no pending awards, or `TTR_TMAX_CARD`
to a US card with the TMAX Cup suspended after round one.

The card tests compare unchanged images byte for byte, reject renamed
releases, check shared cards, open all tests, expand and shrink the garage
and verify the parked bike's three sheets. The desktop test exports twice,
compares both copies with the native rider saved from the same edits
and starts S-10 at Suzuka with that rider.
