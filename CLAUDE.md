# Rise of the Clankers: notes for Claude

An arena survival roguelite in Unreal Engine 5.9 C++, inspired by Brotato's loop, with original names, characters, items and art.
README.md describes the game and its controls. This file holds decisions, how to work here, and what is next.
This repository is public: keep personal details out of it.

## Where things stand (2026-12-29)

- `main` on GitHub is at `a830fd9`: Bluetooth controller support, the Clankers and Strategy guide tabs in Help, pausing in the shop and level up screens, and one layout for every screen.
- The local branch `guide-buttons` is ahead of `main` and **not pushed**. Jon said "Let me test first" when asked about adding it to `main`. It contains:
  - Help: LB and RB switch tabs. Left and right switch the pages inside a tab (guide pages, rarities, maps).
  - Pause and main menu: up from the first button goes to the last, and down from the last goes to the first. Holding a direction stops at the end.
  - Going back from a screen lands on the button it was opened with.
  - Sticks in menus: only the main direction counts, and lists scroll smoothly. Before this, a slanted push scrolled and flipped pages at the same time.
- `Dist/Windows/Rise of the Clankers.exe` and `Dist/Rise-of-the-Clankers-Windows.zip` are built from the code on `guide-buttons`. All 13 checks passed on it.

## Next steps

1. Get Jon's verdict on the controller in the packaged game. The stick fix was only tested with simulated input. Jon had reported that scrolling with the real Xbox controller "did not look right at all"; the slanted push was the likely cause, but Jon has not confirmed that it is fixed.
2. If something is still off, find out the screen and the button, and look in `ScrapPad.cpp` and in `TickSticks`, `OnPadKey` and `MoveSelection` in `UI/SScrapRoot.cpp`.
3. When Jon is happy, merge `guide-buttons` into `main` and push.

Set aside by Jon for later:
- Buffs for first person, such as enemies about 10% slower. Jon wants to playtest that mode first.
- More work on sound.
- A public version 1.0 release. The game is still in development, so wait until Jon brings it up.

## How Jon wants to work

- Jon does not code or model. Do all the work, and give click-by-click steps only when Jon is truly needed. Explain things in plain words.
- Never say something works unless it was built and tested. Say plainly what could not be tested, such as real controller presses.
- Keep it quick. Jon has said several times that small fixes take too long. Run the checks that a change affects while working, and the full set once before packaging. Package once, at the end, and only after the checks pass.
- Commit after every working step. New work has gone to `main` when Jon says so, and to a pull request when Jon asks for one.
- Ask before installing software.

## Design decisions

- Balance for the overhead view first. First person is meant to be the harder mode. The view is chosen before a run and locked during it.
- Weapons aim themselves only in the overhead view. In first person the player aims, with an auto-fire toggle.
- Clankers and evil clankers should differ in strength. Every clanker can beat every difficulty, but level 5 should be extremely hard, and the harder levels should not fall on a first try.
- Rarer means more useful. A few rare items are worth buying every time; others only suit certain builds.
- Playable characters are "clankers" and enemies are "evil clankers". Each has its own name.
- Specials appear in the shop from round 10, one per run, and charge up from damage each round.
- Cheats, continuing after a loss, and runs played by the bot do not count towards stats or achievements.
- Difficulty levels are only for the 20 round mode.
- In menus, the Xbox Menu button pauses everywhere, and View starts the next round from the shop.
- Every full screen goes through `SScrapRoot::Frame`, so titles, tabs and bottom buttons never move. Use it for new screens.

## Tools

Run from the project folder in PowerShell with `powershell -NoProfile -ExecutionPolicy Bypass -File <script>`.

- `Tools/Build.ps1` builds the game.
- `Tools/Test.ps1` runs all 13 checks: tour, helltour, nuketour, play, top, lose, boss, endless, never, hell, nuke, watch, logic. `-Only "tour,logic"` runs some. The tours save screenshots in `Saved/Bot`; look at them after changing a screen.
- `Tools/Package.ps1 -Out Dist/New` makes a playable copy next to the current one. Check that it opens, then swap it into `Dist/Windows` and remake the zip.
- `Tools/Speed.ps1` measures frame rate, and `Tools/Playtest.py` runs batches of bot games for balance.
- `python Tools/Guide.py` rebuilds `Strategy Guide.html`, `Playtest Log.csv` and the in-game guide (`Source/Scrapheart/UI/ScrapGuideText.inl`). Edit `Tools/guide_notes.json`, not the results. It needs the playtest data in `Saved/Guide`, which is not in Git.

Balance numbers are in `Config/DefaultGame.ini`. The code's working title is Scrapheart.

## Things that cost time before

- Do not build while test copies of the game run, or edit source files during a build.
- Run the checks in one `Test.ps1` call, which runs them side by side. Several calls at once clash over a network port and report false errors.
- `Package.ps1` writes its own log to `Saved/package.txt`. Sending its output to that same file makes it fail.
- Close `Dist/Windows/Rise of the Clankers.exe` before swapping it. If Jon has it open, ask; do not stop it.
- To check a packaged copy without a window appearing on Jon's screen, start it with `-RenderOffscreen`.
- Jon's Bluetooth Xbox controller shows up in Windows without the XInput route, the only one Unreal reads, so `ScrapPad.cpp` reads it directly and steps aside when XInput has a controller.
- Do not use the engine's `SScaleBox`: it sometimes draws nothing. `SFit` in `SScrapRoot.cpp` replaces it.
- In menu tests, leave a few frames between button presses, as the menu has to be drawn again first.
- Large pushes can fail with HTTP 401. `git -c http.postBuffer=104857600 push` works.
- Never push the local branch `backup-before-github`. It holds private details.
- The PC has a Ryzen 7 6800U with built-in graphics and about 20 GB of memory: run at most 8 copies of the game at once.
