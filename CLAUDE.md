# Rise of the Clankers: notes for Claude

An arena survival roguelite in Unreal Engine 5.9 C++, inspired by Brotato's loop, with original names, characters, items and art.
README.md describes the game and its controls. This file holds decisions, how to work here, and what is next.
This repository is public: keep personal details out of it.

## Where things stand (2026-12-29)

- Everything is on `main` and there are no other working branches.
- New and not yet tried by the owner: Big Chungus and his explosion, the Explosive Damage stat with its upgrade and items (Short Fuse, Demolition Permit, Lucky Matchbox) and the Golden Cock. They are not in the strategy guide yet. Magma Carter's maroon footprints were approved from pictures.
- The owner approved Harvest, mystery boxes from evil clankers, weapon results, the chained lock and the new shop cards. The guide mentions the new Harvest items, but they have not been playtested for a grade.
- The owner tested the menus, the clanker screen and first person looking with a real Xbox controller over Bluetooth and approved them.
- `Dist/Windows/Rise of the Clankers.exe` and `Dist/Rise-of-the-Clankers-Windows.zip` are built from the code on `main`.
- The game writes a play log of every run (`ScrapJournal.cpp`). The owner is going to play with it, so that real runs can be analyzed. It is tested with bots only.
- How menus work with a controller:
  - Help: LB and RB switch tabs. Left and right switch the pages inside a tab.
  - Pause and main menu: up from the first button goes to the last, and down from the last goes to the first. Holding a direction stops at the end.
  - Left and right stay in the row you are on. Going back from a screen lands on the button it was opened with.
  - Only the main direction of a stick counts, and lists scroll smoothly.
  - The code is in `ScrapPad.cpp` and in `TickSticks`, `OnPadKey` and `MoveSelection` in `UI/SScrapRoot.cpp`.

## Next steps

- When the owner has played, run `python Tools/PlayLog.py --check` and then `python Tools/PlayLog.py`, and tell them in plain words how it went. A handful of runs is not proof of a balance problem, so say how many there were.
- Ask the owner whether the Big Chungus explosion and its cooldown feel right.
- The owner wants a proper balance pass on the new clanker and items later. A light one on Big Chungus (12 bot games a level) gave 75% wins on level 1 and 17% on level 3, close to Magma Carter.

Set aside by the owner for later:
- Buffs for first person, such as enemies about 10% slower. The owner wants to playtest that mode first.
- More work on sound.
- A public version 1.0 release. Before it, decide with the owner whether the play log is turned off or asks players first. The game is still in development, so wait until the owner brings it up.

## How to work here

**Who does what**
- The owner does not code or model, and describes what they want in chat. Do all the work: code, art, testing, Git and packaging. Never hand over code or commands for something you can do yourself.
- Ask for the owner's help only when there is no other way, such as holding a real controller or judging how something feels. Then give click-by-click steps.
- Explain things in plain words: what changes in the game, not which code changed.
- Make small choices yourself and mention them. Ask only when the answer would really change the result.
- Ask before installing software.
- Before starting a request, check which tools or connectors would help do it better or faster, and set them up first. If one needs the owner (installing, signing in or giving access), ask for everything at once, up front. If nothing is needed, just start.

**New features: estimate first, then start**
- Before building something new, give a quick estimate in a few lines, then begin in the same turn. Do not wait for a reply. The owner reads it to decide whether to stop you.
- The estimate says: the size (small, medium, large or massive), roughly how heavy the token use will be (light, moderate, heavy or very heavy), what makes it hard or risky, and anything you will not be able to test.
- Say plainly at the top when something is large or massive, and name a smaller version if there is a good one. Still begin, with a part that is useful by itself, so that stopping early wastes little.
- Look at the code briefly first if you need to, but do not turn the estimate into a research project. If the work turns out much bigger than you said, say so as soon as you know, and carry on.
- Skip the estimate for questions, small fixes and tweaks.

**Testing and honesty**
- Test when a change can affect the game. Changes to notes or other text outside the game need no game checks.
- **Match the testing to the change.** Run all 13 checks before a new copy only when the change could really affect the game: new features, balance, combat, the shop, saving, or code that many screens share. If one fails, fix it and run them again.
- For small, low-risk fixes, skip the full set. Build it, run one quick check of what changed, and package it. Say in the reply which of the two you did.
- While working, run only the checks that a change affects. Look at the screenshots after changing a screen. Package once, at the end.
- When you add or change something in the game, add a check for it where a bot can test it.
- Never say something works unless it was built and tested. If a check fails or was skipped, say so.
- End each piece of work by saying what was tested, what could not be, and what the owner should try, if anything. Be honest about limits: you cannot press a real controller, hear the sound, or tell whether the game is fun or feels right. Simulated input and bot games are not the same as a person playing.
- The owner is glad to do the tests you cannot, such as the real controller, sound and feel. Do everything you can first: fix it, run the checks and package it. Then open the packaged game and give a short list of what to press, where, and what should happen. Say clearly when there is something to test and when there is not yet.
- Open the game with `explorer.exe "<full path to the exe>"`, so that it runs as if the owner had opened it, with their own saves.
- If you are unsure or guessing, say so. If you cannot do something, say that early and offer the closest thing you can do.

**Git: straight to `main`**
- Work on `main`, commit after every working step, and push to `main` on GitHub when the work is finished and the checks it needs pass. This is standing permission: do not ask each time.
- Do not make a branch or a pull request unless the owner asks for one.
- If the owner says to hold something back or wants to test first, do not push it until they say so.
- If something could not be fully tested, it can still go to `main`, but say so in the reply.
- Never force push, and never push builds that do not compile. Check that no personal details are in what you push.

**Speed**
- Keep it quick. Small fixes have taken too long before. Do what was asked, without extra features or clean-up.

**Keeping these notes current**
- Update "Where things stand" and "Next steps" when a piece of work is finished. Add lasting decisions and costly mistakes here without being asked, and remove what is no longer true. Keep it short.

## Design decisions

- Balance for the overhead view first. First person is meant to be the harder mode. The view is chosen before a run and locked during it.
- Weapons aim themselves only in the overhead view. In first person the player aims, with an auto-fire toggle.
- Clankers and evil clankers should differ in strength. Every clanker can beat every difficulty, but level 5 should be extremely hard, and the harder levels should not fall on a first try.
- Rarer means more useful. A few rare items are worth buying every time; others only suit certain builds.
- Playable characters are "clankers" and enemies are "evil clankers". Each has its own name.
- Specials appear in the shop from round 10, one per run, and charge up from damage each round.
- Explosive Damage multiplies every explosion of the player's once more, after Damage, so the two compound (`GetExplosiveMultiplier`, applied in `AddBlast`). Enemy explosions ignore it.
- Big Chungus works like Bull in Brotato: he holds no weapons and is never offered any, and explodes when he loses health, at most every 0.8 seconds (`HurtBlastSeconds`), so in a crowd about every second hit sets him off. His explosion can crit for 1.5x and never steals life (`HurtBlast`: 45, plus 3 for every 1% Damage; Bull starts at 30, but rounds 4 to 11 were too hard). The test bot walks into crowds with him while he is above half health. HP regen gains from items and level ups count 50% more for him, losses do not. His model is his whole body (`bOwnBody`). His name and look come from a meme, so ask the owner about them before a public release.
- Cheats, continuing after a loss, and runs played by the bot do not count towards stats or achievements.
- Difficulty levels are only for the 20 round mode.
- On the clanker screen nothing is selected at first and Start run is gray. A or a click selects a clanker and never starts the run. Only Start run, Menu or Enter does. The other settings keep their defaults.
- In menus, the Xbox Menu button pauses everywhere, and View starts the next round from the shop.
- Harvest is the share of the bolts left on the floor that you get when a round ends. It starts at 40% (`BaseHarvest`) and stops at 100%. Leftover mystery boxes and repair kits are always collected.
- The Golden Cock turns one robot chicken gold, which drops 1 bolt a second. It is only sold in the shop, only to chicken owners, once a run. It drops nothing in endless, like everything else.
- Evil clankers drop mystery boxes at planned times, about 0.4 a round. Round 1 always has one, and a round without one is followed by a round with one.
- Each weapon's damage and kills are counted per round and shown in the shop. Damage from burns, blasts and pools goes to the weapon that caused it.
- Every full screen goes through `SScrapRoot::Frame`, so titles, tabs and bottom buttons never move. Use it for new screens.

## Tools

Run from the project folder in PowerShell with `powershell -NoProfile -ExecutionPolicy Bypass -File <script>`.

- `Tools/Build.ps1` builds the game.
- `Tools/Test.ps1` runs all 13 checks: tour, helltour, nuketour, play, top, lose, boss, endless, never, hell, nuke, watch, logic. `-Only "tour,logic"` runs some. The tours save screenshots in `Saved/Bot`; look at them after changing a screen.
- `Tools/Package.ps1 -Out Dist/New` makes a playable copy next to the current one. Check that it opens, then swap it into `Dist/Windows` and remake the zip.
- `Tools/Speed.ps1` measures frame rate, and `Tools/Playtest.py` runs batches of bot games for balance.
- `python Tools/PlayLog.py` reads the owner's play logs in `%LOCALAPPDATA%/Scrapheart/Saved/PlayLog`: a summary of all runs, or one run in full with `--run last`. The logs stay on the PC, are never put in Git, and are saved between fights, so a crash loses that fight.
- `python Tools/Guide.py` rebuilds `Strategy Guide.html`, `Playtest Log.csv` and the in-game guide (`Source/Scrapheart/UI/ScrapGuideText.inl`). Edit `Tools/guide_notes.json`, not the results. It needs the playtest data in `Saved/Guide`, which is not in Git.

Balance numbers are in `Config/DefaultGame.ini`. The code's working title is Scrapheart.

## Things that cost time before

- Do not build while test copies of the game run, or edit source files during a build.
- Run the checks in one `Test.ps1` call, which runs them side by side. Several calls at once clash over a network port and report false errors.
- `Package.ps1` writes its own log to `Saved/package.txt`. Sending its output to that same file makes it fail.
- Close `Dist/Windows/Rise of the Clankers.exe` before swapping it. If the owner has it open, ask; do not stop it.
- To check a packaged copy without a window appearing on the owner's screen, start it with `-RenderOffscreen`.
- The owner's Bluetooth Xbox controller shows up in Windows without the XInput route, the only one Unreal reads, so `ScrapPad.cpp` reads it directly and steps aside when XInput has a controller.
- Do not use the engine's `SScaleBox`: it sometimes draws nothing. `SFit` in `SScrapRoot.cpp` replaces it.
- The engine turns the right stick's up and down upside down before the game gets it, so `AScrapPlayer::LookStick` turns it back. The mouse is not affected.
- In menu tests, leave a few frames between button presses, as the menu has to be drawn again first.
- Give Blender's `Art/render.py` a full output path. A relative one writes to `C:\Saved`.
- Do not chase the controller checks in the bot tests. They only send fake presses, and the owner tests the real controller. "The D-pad moves" sometimes fails when several copies run at once.
- Large pushes can fail with HTTP 401. `git -c http.postBuffer=104857600 push` works.
- Never push the local branch `backup-before-github`. It holds private details.
- The PC has a Ryzen 7 6800U with built-in graphics and about 20 GB of memory: run at most 8 copies of the game at once.
