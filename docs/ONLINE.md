# Online battle

Bring two to six copies of Tourist Trophy R-Spec, one rider per copy. Use the same
build and **the same Tourist Trophy disc release** on each machine. TT uses
the GT4 engine's lobby layout and networking, with its own sessions.
The public 0.1.0 build uses protocol 8. Earlier 0.1.0 playtests cannot
join these lobbies, even though the version number matches.

From the title screen, press Select or tap **R-Spec Menu** to open the launcher.
Choose **Online battle** just below **Quick race**. You can also launch directly.

```sh
build/ttr "/path/to/Tourist Trophy.iso" --screen online
```

## Match your discs

Check the release beside **Internet & LAN** or in the **Grid** heading.
Builds with international disc support have three separate groups.

| Online group | Disc ID | Menu languages |
| --- | --- | --- |
| US 1.00 | SCUS-97502 | English |
| Europe 1.00 | SCES-53372 | English, French, German, Italian, Spanish |
| Japan 1.02 | SCPS-15105 | Japanese |

Players using the European disc can choose different languages. Your
location and relay server have no effect on your group. US-only builds
continue to use the US group.

**On this network** lists compatible lobbies. Joining by address or code
checks the release before assigning a seat. If the discs differ, load the
host's release and rejoin. Even with identical bikes, the same race can
produce different results. Tests showed this at Deep Forest on the US
and Japanese discs and at Trial Mountain on the US and European discs.

## Meet in the lobby

Choose a **Player name** before connecting. The name, bike, paint and
connection quality appear on the grid. The header keeps the session code
or address, readiness and **Start race** or **Ready** in view. A direct
host can tap the address or press Select to copy it with the port. If
there is more than one address, choose the network to share.

| Connection | Host | Other riders |
| --- | --- | --- |
| Session code | Choose **Create session**. Use **Copy** or Select to copy the code. | Choose the same **Relay server**, then **Join with code**. Enter the code and confirm. |
| Invite link | Choose **Copy link** or press Circle in a relay lobby with room. | Open the `ttr://join/` link and check the server if prompted. |
| Local network | Choose **Host a race**. | Select the host's lobby under **On this network**. |
| Direct address | Choose **Host a race**. Share the address and port shown on screen. | Choose **Join by address** and enter `host:port`. |

Session codes use the shared R-Spec relay protocol. The default server is
`gt3r.gameversions.com`. Set **Relay server** on the connection page for a
private server, or select **None** there or under **Settings → Disc & saves**.
A code works on the server that issued it. The clients try a direct path
and can use relay slots when a direct path is unavailable.

The link includes the session code and the relay address. Both hosts and
guests can copy it without enabling Discord. Share it only with people
you want in the lobby. If a chat app strips custom links, send the code
and server instead. See [opening links on desktop](#command-line-and-private-relays).

A direct host tries UDP 47654 through 47657, starting at the configured
`[online] port`. A guest can omit the port when the host uses the guest's
configured port. Discovery uses UDP 47648 through 47651. If discovery is
unavailable, try **Join by address** with the actual port shown by the host.
For players on different networks, session codes avoid the need to forward
the host's port.

## Racing on a mod course

Hosts can choose an installed course in the same list as the disc circuits.
For example, a mod can add `courses/club_ring.ini` under its folder in `mods/`.
A recipe with `base = tt_tsukuba` in its `[course]` section uses the local
disc. A custom road also needs rider lines in a matching `.ad` file.

Each guest needs the same course. A matching local copy is confirmed
automatically. If the course is missing, choose **Download** to install it
or **Leave lobby** to decline. A conflicting copy stays untouched. Disable
it before rejoining. The host can start once everyone has confirmed the
course and is ready. Changing the course clears those confirmations.

A package can be up to **128 MiB on a direct connection** or **32 MiB
through the relay**. A code can connect riders directly. If a course is
too large for the relay, install it before joining or connect directly.
Only the selected recipe and its required mod files travel. Disc references
are resolved on each player's machine.

## Set up the race

- **Host** — Choose **Course** to preview and search circuits, then confirm
  with **Use course**. Set laps, boost, tire wear and strict judgment.
  **Ghost bikes** sets the maximum round trip to the host for bike contact.
  A stalled connection also temporarily disables contact.
- **Bike rules** — Limit the field to street or racing bikes, set a power
  ceiling in PS, or restrict garage entries, tuning and tire compounds.
  With tuning off, allowed tire compounds can still be changed. The lobby
  identifies any bike that blocks the start.
- **Opponents** — Set up to four CPU bikes and choose where the players
  start together. The host can select each CPU bike, paint and skill.
  Beginner, Professional and Extreme use TT's automatic-rider grip setting.
  When a new player needs a full grid's last place, a CPU bike yields it.
- **Your bike** — Press Square or open **Change bike**. Your current bike
  stays visible above the makers and garage. Open a maker and browse its
  bikes. Left and Right change paint. Start lists finishes. A maker with
  one bike and several paints shows its finishes immediately. Square
  switches between all and eligible bikes. Triangle returns to makers,
  where you can cancel. Cross confirms and returns to the lobby.
  **Bike setup** changes tires, available parts and adjustments. Your
  controls, steering and gearbox choices stay with you. Setup changes
  are kept by bike in `[online_tune]` in `config.ini`. Online play leaves
  TT Mode garage sheets, progress and records untouched.

The course and bike previews below the grid open the corresponding
pickers when available. On touch, tap **Race rules** or **Your bike**
to switch sections and drag a list to scroll. With a controller, Up and
Down skip headings and locked rows.
Guests press **Start** to focus **Ready**, then **Cross** to confirm. The
host does the same for **Start race**. Changes to the host's race rules or
CPU field require the guests to ready up again. The host can use
**Remove player** in the lobby.

## Ride and race again

After everyone loads, the grid starts together. Labels identify riders
ahead. Match the letters on the map with the standings on the right.
Your entry is gold. Your camera, instruments and controller feedback
follow your bike regardless of starting position.

**Start** opens TT's pause window while the race continues with your
controls released. **Select** or **Race options** there opens the camera,
gearbox and **Retire to lobby** controls. Guests who retire can wait in
the lobby while the rest continue. If a guest disconnects, the other
riders can still finish. If the host closes the session, reconnect to
a new host.

The first player across the line starts a 30-second finishing window.
The results show best laps and total times. The round ends when the last
player finishes or retires, or when the window expires. Unfinished bikes
are marked DNF. Press Cross or **Back to lobby** for a rematch. When the
host returns, everyone returns. Retiring as host ends the race early
for everyone and asks for confirmation first.

## Discord Rich Presence

Run the Discord desktop app on the same computer and open **Settings →
Disc & saves → Discord** in the R-Spec launcher. **Show what you're
playing** starts off. Switch it on to share the current screen or ride,
the bike, circuit, lap and position when available, and elapsed time.
The status row shows the local connection. Switching it off or quitting
clears activity.

- **Allow Discord joins** defaults to Yes when sharing activity. In a
  relay lobby with space, this lets Discord offer Join and sends the
  relay address and session code with the invitation. Switch it off to
  share activity without offering an invitation.
- **Show the join code** defaults to No. It separately puts the code in
  the visible status text. Anyone who can see the code can use it.
- A direct connection, a full lobby and a race in progress share no join
  secret or code. Open invitations from the title or R-Spec menu.
  A pending invite waits while you ride. In a lobby, confirm before
  changing sessions.

TT uses public application ID `1585731340219711511`. No token or client
secret is needed. For a custom application set `app_id` under `[discord]`
in `config.ini` and restart the game. Use the asset key `logo` for the
[TT icon](../packaging/icon.png) in Rich Presence. For a macOS bundle built for another application,
also pass `-DTTR_DISCORD_APP_ID=YOUR_NUMERIC_ID` to `tools/configure.sh`
and rebuild `ttr_app`.

## Command line and private relays

```sh
export TTR_DISC="/path/to/Tourist Trophy.iso"
build/ttr "$TTR_DISC" --host
build/ttr "$TTR_DISC" --join ABCD-2345
build/ttr "$TTR_DISC" 'ttr://join/ABCD-2345?server=relay.example.org:47631'
```

Replace the example code and address. With a relay configured, `--host`
prints the session code. With **None**, it prints the direct host's port.
TT accepts `ttr://join/` links separately from Discord status. A link naming
a different relay asks before joining. Windows and Linux register the
scheme when you start the desktop game. On macOS, build and open
`Tourist Trophy R-Spec.app` as described in the [build instructions](BUILDING.md#macos).
The bare executable also accepts a link as a command-line argument.

To run the shared relay yourself, build it from the pinned engine.

```sh
cmake -S engine/gt3r/tools/gt3r-relay -B build/relay -DCMAKE_BUILD_TYPE=Release
cmake --build build/relay --target gt3r-relay
build/relay/gt3r-relay --port 47631
```

Use the relay machine's reachable address and UDP port on all copies.
Keep the relay running until the session ends.

## Testing

Run the following commands from the project root with your own US 1.00 ISO.
The [network test](../tests/test_online.cpp) runs independent sessions on
loopback and exercises the bundled relay with direct connections disabled.
It checks release matching by address and code, grid placement, bike
setup limits, readiness, course changes, six players, a seventh join, delayed and lost
packets, disconnections, retirement, a full lap and rematches.

```sh
./tools/configure.sh
cmake --build build --target ttr tt_online_test -j 8
export TTR_DISC="/path/to/Tourist Trophy (US 1.00).iso"
build/tt_online_test "$TTR_DISC"
TTR_GAME_UI=1 python3 tests/test_online.py -v
TTR_GAME_UI=1 python3 tests/test_discord.py -v
```

The [Discord checks](../tests/test_discord.py) use a private local IPC
socket on macOS and Linux. They exercise the app ID, privacy settings,
activity, invitations and shutdown without a Discord account. With the
local relay they also start six copies to check that a full lobby stops
offering invitations and two copies to check that a race does the same.

The [UI tests](../tests/test_online.py) require a display. They start
separate copies with temporary data folders. They check both declining a
required course and downloading it before racing on the same circuit.
In a host's `--keys` script,
`waitready` keeps the lobby running until at least one guest has joined
and all guests are ready. Start and Cross still have to confirm the race.
To include the code-join and relay invitation tests, build the relay and rerun the suites.
The tests start and stop their own relay process.

```sh
cmake -S engine/gt3r/tools/gt3r-relay -B build/relay -DCMAKE_BUILD_TYPE=Release
cmake --build build/relay --target gt3r-relay
export TTR_RELAY="$PWD/build/relay/gt3r-relay"
TTR_GAME_UI=1 python3 tests/test_online.py -v
TTR_GAME_UI=1 python3 tests/test_discord.py -v
```

For an international build, run `tt_online_test` once per disc. Set
`TTR_DISC_EU` and optionally `TTR_DISC_JP` alongside `TTR_DISC` to test
the regional UI. A French host accepts a German-language player from
the same European release after refusing other discs.

For diagnosis, `TTR_TRACE_ONLINE=1` logs the disc group, language, assigned
seat, shared start, confirmed steps and periodic state checksums. Compare the same
step on two copies. A checksum disagreement stops the affected race.
Use matching, unmodified game data if the lobby reports different bike
specifications or a race falls out of sync. No disc files or rider saves
are transferred.
