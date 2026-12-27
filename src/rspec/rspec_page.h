#pragma once

// The R-Spec Menu, its pages and the online lobby as pages of the game's own menus: two menu projects of ours (projects/rspec and
// projects/lobby) that a menu::Runtime runs with the disc's pictures, fonts and sounds. What they show and what the player does go
// through main::lobby (lobby_page.h).

#include "gt4r/menu/runtime.h"

namespace gt4r::menu::rspec {

inline constexpr const char* kProject = "rspec";
inline constexpr const char* kLobbyProject = "lobby";

// A row's kind (LobbyRow::state), as the script has them.
enum RowKind { kInfo, kAction, kChoice, kSlider, kHeading };

// The most the menu shows: groups of tiles, tiles a group; tabs over the rows, hints under them.
inline constexpr int kGroups = 3, kTiles = 5, kTabs = 10, kHints = 6;

// The disc's files, and the two projects' (from the folder $TTR_MENU_PROJECTS when it has them: a page tried without a build).
FileReader reader(FileReader disc);

} // namespace gt4r::menu::rspec
