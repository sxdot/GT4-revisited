# The R-Spec Menu and the lobby on the game's menus

The R-Spec Menu, its pages and the online lobby are drawn by the game's own menu
runtime with the pictures, fonts and sounds of the player's disc. Two menu
projects of ours describe them. No picture, script or layout of the disc is in
this repository.

| Project | Files | What it shows |
| --- | --- | --- |
| `rspec` | `src/rspec/projects/rspec/` | The menu's tiles, and any page of rows |
| `lobby` | `src/rspec/projects/lobby/` | The online start page, the room and its lists |

## Parts

| Source | Role |
| --- | --- |
| `src/rspec/lobby_page.*` | `main::lobby`, the object a script reads what to show from and reports to |
| `src/rspec/rspec_page.*` | Hands the runtime our projects' files, everything else from the disc |
| `src/rspec/page_host.*` | One project running over a screen: runtime, drawing, cursor, keys, pointer |
| `src/rspec/rspec_face.*` | The menu's rows and tiles over it (`NativePage`) |
| `src/rspec/wide_page.*` | A 640 x 480 layout on a wider window |
| `src/game/online.cpp` | The lobby's views and what the player does in them |

A screen stays what it is without the pages. It gives rows or a view, and is
told what the player did. If a project cannot be shown (a script error, a disc
without the pictures), the log has `R-Spec pages` with the reason and the app's
own drawing takes over.

## Tourist Trophy's files

The disc keeps its projects in `projects-tt/` and its fonts as `TTsystem` and
`TTmenu` (`disc_project_path`). The pages use the pictures of the disc's Options
(`image/option-tt/`, `image/DesignWork/`). The lobby's script loads four picture
packs by names this disc does not have, so `rspec_page.cpp` answers them with
the Options' packs.

## The lobby

The session, the relay, the rules and the checks before a start are the shared
lobby's and `src/online`'s. Riders on the pages and riders on the app's own
drawing meet in the same lobbies. The shared lobby has no public list of
lobbies and no chat, so the start page offers hosting by address in the list's
place, and the room's window shows who joined, who left and the race that is
set.

## Changing a page

- A layout: edit `tools/rspec-layout.py` or `tools/lobby-layout.py` and run it.
- A script (`.ad`): run `tools/build-menu-projects.sh`, which needs an Adhoc
  compiler and writes the `.adc` and its `.sha256`.
- `python3 tests/test_rspec_pages.py` checks that both were done.
- The desktop tests set `TTR_RSPEC_PAGES=0`: their key sequences are for the app's own drawing.

| Variable | Effect |
| --- | --- |
| `TTR_RSPEC_PAGES=0` | The app's own drawing everywhere |
| `TTR_MENU_PROJECTS=<folder>` | Reads `<folder>/rspec/rspec.mproject` and the like in place of the built-in files |
