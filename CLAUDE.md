# Rise of the Clankers: notes for Claude

An arena survival roguelite in Unreal Engine 5.9 C++, inspired by Brotato's loop, with original names, characters, items and art.
README.md describes the game and its controls. **ARCHITECTURE.md explains the code**: where everything is, how a fight and a menu work, how to add things and how to test. Read it before changing code, and keep it true when files or rules move. This file holds decisions, how to work here, and what is next.
This repository is public: keep personal details out of it.

## What the owner is after

- A finished game of their own that is fun to play again and again: varied clankers, builds that feel different, and hard levels that have to be earned.
- Decisions come from how the game plays. The owner plays and says how it feels, and Claude does the rest and backs it up with play logs and bot games.
- Quick, plain answers. Lead with the result, keep it short, and leave out code details unless asked.

These notes come before the general habits of any skill or plugin. For example, do not wait for a design to be approved, or make a branch or worktree, because a skill says so.

## What the owner means

- **"Analyze my games"**, "review my logs", "how did I do" or "look for trends": the owner's own play logs, not bot games. Follow "Analyzing the owner's games" below.
- **A question, review or analysis**: answer it in chat and change nothing in the game. Suggest changes, and make them when the owner says so.
- **"Add", "change" or "fix"**: do it all the way, through testing, packaging and pushing.
- **"The instructions" or "the notes"**: this file.

## Where things stand (2027-01-01)

- **Version 0.2.3 is on `main`** and in `Dist/Windows`. Every note of the owner with its status is in `PLAYER_FEEDBACK.md`, and the report on 0.2 is at the top of `OVERNIGHT.md`.
- **The balance of 0.2.2 is untested**, as the owner wanted no balancing yet. Players are stronger than in 0.2: 66 items lost their drawback, and Bolt Bandits stay until they are caught, which means more bolts. Seven turret and mine items give nothing else any more. The marks in the stats panel still come from bot games of 0.2.
- While the owner plays, do not build or run checks, as that slows their game down.
- Only the newest copy of the game is kept on the PC (owner, 2027-01-01). Older versions are in Git.
- To be judged by the owner: whether crowds feel deadly but fair, whether the boss of round 20 is the hardest fight, how the specials feel now that they come once or twice a round, the Golden Cock, and items for Explosive Damage.
- Speed in 0.2: 59 to 63 fps in round 13 and 56 to 63 in round 19, on every map.
- Approved by the owner: the menus, the clanker screen and first person looking with a real Xbox controller, the shop's controller buttons, Harvest, mystery boxes from evil clankers, weapon results, the chained lock and the shop cards.
- The game writes a play log of every run (`ScrapJournal.cpp`).
- How menus work with a controller:
  - Help: LB and RB switch tabs. Left and right switch the pages inside a tab.
  - Pause and main menu: up from the first button goes to the last, and down from the last goes to the first. Holding a direction stops at the end.
  - Left and right stay in the row you are on, and a weapon you hold counts as one row with all its buttons. A wide button right above or below counts as straight ahead. Going back from a screen lands on the button it was opened with.
  - Clanker screen: X (M on the keyboard) switches the map. The game mode has no shortcut, on purpose.
  - Mystery box: A takes the item, also while you are on a stat, and holding Y recycles it. A stat's description shows above the stats, beside the item.
  - Shop: a whole card is one tile, so the lock is never selected by itself. A buys, X locks or unlocks the card you are on, holding Y, or A on the Reroll button, for 0.1 seconds rerolls (`HoldTime`; recycling and selling take 0.3; the button fills up in its own round shape; at a level up one press of Y rerolls; only the controller has to hold a button, as the mouse and R work at once, also for selling), B opens and closes the items list, the right stick or the mouse wheel scrolls the stats from anywhere, and View starts the next round. The items panel only shows pictures of the newest items and never scrolls. After buying there is a wait of a quarter of a second. Combining has no controller shortcut, only its buttons.
  - After buying with a controller, the selection goes to the closest card that can be bought, the right one when there is one on each side, and to Reroll when there is none.
  - Only the main direction of a stick counts, and lists scroll smoothly.
  - The code is in `Player/ScrapPad.cpp` and `UI/SScrapRootInput.cpp`.

## Next steps

- **The night of 2027-01-01 to 01-02: changes, then a full code review with clean-up and polish, then balancing.** Order set by the owner on 01-02, and it replaces the earlier one. **The review matters more than the balancing.** Start when the owner says they are done playing.
  - **Use as much as possible of the weekly token limit before it resets at 7:00** (owner). Do not stop early or save tokens: when a step is done, go on with the next. The owner does not expect the 5-hour limit to get in the way (it resets at 2:00). Check `get_usage` at each step anyway, so that the release still fits.
  - **Version 1.0 has to be out tonight, before 7:00** (owner, 01-02). Start the final checks and the release at 4:30 at the latest and aim to publish by 5:30, so that an hour and a half is left for problems (the owner asked for a buffer). Keep a token buffer too: start the release at once, whatever the time, when the weekly limit reaches 90% used, or when the 5-hour limit would run out before the release is done. Use up the rest only after 1.0 is out. Other times are a guide: changes until about 1:30, review and clean-up until about 3:45, balancing until 4:30. If it gets late, shorten the balancing first, then the clean-up, never the release. After 1.0, go on until 7:00 with what is left of the review list, in commits on `main` that are not part of 1.0.
  1. **Changes.** The open notes in `PLAYER_FEEDBACK.md`:
     - Items that count a stat always show what they change, also at +0: apply `Saved/later-ballet-shoes.patch` (written, never built).
     - A small line in the shop when a boss or mini boss comes in the next round, with its name and picture.
     - Anything else the owner adds before the start.
     - Build the setup file (Inno Setup 6 is installed) once with the game as it is, install it, start the game from it and remove it again, so that nothing about publishing is new at the end.
     - **Make the bot move like the owner** (note 13), as all numbers rest on it: run in big circles and lead the crowd, dive through gaps and dodge, stay out of corners and away from walls with a crowd near. Only Soldier stands still to shoot. Measure how often it dies in a corner before and after.
  2. **Full code review, clean-up and polish.** All of the game's code and the tools, file by file, with the biggest and most used first (`SScrapRoot`, `ScrapBot`, `ScrapSwarm*`, `ScrapRun`, `ScrapGameMode`).
     - First real problems: crashes, wrong numbers, saving, controller and menu states, memory and speed. Fix each one and add a check where a bot can test it.
     - Then clean up: dead code, things written twice, files and functions that are too long, unclear names, outdated comments and notes.
     - Then polish: look at every screen in the tour pictures for text, spacing and pictures that are off, and fix them.
     - Cleaning up must not change how the game plays: compare bot games with the same seeds before and after. Commit in small steps, build often, and run all checks at the end of this step. What is left goes on a list in `OVERNIGHT.md`.
     - Bot games may run meanwhile on a build that is already made, but not during a build.
  3. **Balancing**: the lowest priority of all (owner, 01-02, later the same night). Clean-up, polish and long-term preparation come first and may take their time; 1.0 goes out with the balance as it is. **The balancing is version 1.1**, done at the end, after 1.0 is out: The balance since 0.2.2 is untested and players got stronger, so look at levels 2 to 5 first. Level 1 stays as easy as it is.
     - Read the owner's play logs. Balance from games of 0.2.2 and newer only: 0.1 and older only show what to look at again. Setups the owner was asked to play, overhead: Dukes with hand weapons (Scrapyard, level 2), Pip with guns only (Scrapyard, 2), Tinker with gadgets (Reactor Nine, 3), any clanker without a plan (Hellforge, 2), their best build on level 4. Play the same with the bots and compare.
     - Bot games over every clanker, level and map, overhead first. Give the bots variety: some shop by a fixed plan, some with a random taste, some take the second or third best, and things hardly ever bought are tried on purpose. Record the kind of shopper and compare like with like. Level targets are measured with the expert alone.
     - Same goals as in "Design decisions": variety and fun, not everything equal. Confirm with new seeds.
  4. `Tools/Goals.py`, `Tools/Guide.py`, all checks, these notes and the report at the top of `OVERNIGHT.md`. The data behind the 0.2 guide is in `Saved/Guide-0.2`, as `Tools/Guide.py` reads `Saved/Guide`.
  5. Version 1.0: a setup file that puts an icon on the desktop and in the Start menu, needs nothing else installed (Visual C++ files included), and a message in the game with a download button when a newer version is out. Publish it as a release on GitHub, with a plain download link and the steps for the Windows warning in `README.md`.
  - Hold 1.0 back if a check or something important fails (owner). Try first to fix it, or to go back to the last good commit and release that. Commit every working step, so there is always a good version to go back to.
  - If time or budget runs out, write down here and tell the owner exactly what is not finished.
  - Decided by the owner for 1.0 (2027-01-01): the names Gonorrhea and Big Chungus stay, and the play log stays on for everyone. It is only saved on the player's own PC and sent nowhere; say so in `README.md`.

Set aside by the owner for later:
- New clankers: none for now, as more is harder to test and balance. New weapons and items are fine since 2026-12-31 where you see a gap or a balance problem. Add one only when it fills a real gap or makes balancing easier. The one gap found (2026-12-31) is a clanker built around guns, the opposite of Dukes (`Knuckles` in the code).
- Buffs for first person, such as enemies about 10% slower. The owner wants to playtest that mode first.
- More work on sound.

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
- **Match the testing to the change.** Run all checks before a new copy only when the change could really affect the game: new features, balance, combat, the shop, saving, or code that many screens share. If one fails, fix it and run them again.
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
- Every update of the game on `main` gets a new version: raise `ProjectVersion` in `Config/DefaultGame.ini` once per push, before packaging, and start that commit's message with it, such as "Version 0.2.1:". Small updates count up as 0.2.1, 0.2.2 and so on (the first one went out as "0.21"). Only larger changes get the next 0.x, such as 0.3. 1.0 is the launch. Changes to notes or tools alone get no new version.
- If something could not be fully tested, it can still go to `main`, but say so in the reply.
- Never force push, and never push builds that do not compile. Check that no personal details are in what you push.

**Before changing anything**
- Run `git status` first. Changes that you did not make belong to the owner or another session: leave them alone, and commit only your own files.

**Speed**
- Keep it quick. Small fixes have taken too long before. Do what was asked, without extra features or clean-up.

**The owner's feedback: `PLAYER_FEEDBACK.md`**
- Whenever the owner says something about how the game plays, add it there in the same turn, under the version they played. While they are still playing, write the change but hold the build until they ask for it. Update the status when something is done about it.
- Read it before any balancing, and check what changed since the version a note is about.

**Keeping these notes current**
- The owner wants this file kept current without asking. Update "Where things stand" and "Next steps" when a piece of work is finished. Add lasting decisions and costly mistakes here without being asked, and remove what is no longer true. Keep it short.

## Analyzing the owner's games

When the owner asks for this, do it right away, without questions or an estimate:

1. Run `python Tools/PlayLog.py --check`, then `python Tools/PlayLog.py` for all runs together. If the check finds problems, say which numbers cannot be trusted.
2. Read runs in full with `--run <part of the file name>`: all of them when there are few, otherwise the newest and any that stand out. "My last game" is `--run last`. `--since <date>` shows only newer runs.
3. Look for trends across all past runs, not only the newest:
   - Results: how far runs get by clanker, map, level and view, and whether they are getting better.
   - Deaths: what did the damage in the last rounds, and where health first got low.
   - Builds: what the longer runs have in common, what is always bought or skipped, and whether max health, armor and damage keep up with the rounds.
   - Bolts: how many are left on the floor or never spent.
   - The game: slow frames, and anything that looks like a bug or unfair.
4. Answer with a short, simple summary in chat, not a file: how many games and the overall result, the two to four clearest trends with a number each, and one to three things to try. Keep tips for the player apart from problems in the game. Go deeper only when asked.

Reading the logs correctly:
- Say how many runs a trend rests on. Something seen once is not a trend, and a handful of runs is not proof of a balance problem.
- Runs that were quit are not losses. Leave out or point out runs with cheats.
- After dying at 2x or 4x, the owner often continues and plays the round again at a lower speed, to see whether rushing was the cause. The result of the run is its first death, but use what comes after it too: `PlayLog.py` lists these under "played again after dying". Survived at a lower speed points to rushing, dying again points to the round or the build. A continue gives full health and, from version 0.2 on, a visit to the shop first, so the build may be stronger too. In version 0.1 a lost try also kept its bolts and experience, so rounds after a continue were easier than they should be. From 0.2 on it brings in nothing. It is one hint, not proof.
- Compare like with like: maps, levels and clankers differ. `PlayLog.py` shows the version of each run. Put the most weight on the newest version. Runs marked "older" still count, but less, as the balance has changed since.
- "Killed by" is only the last blow. "Hurt" shows what really did the damage.
- "Other" damage comes from things that are not weapons, such as robot chickens, items and Big Chungus's explosion.
- Clankers hold different numbers of weapons (`MaxWeapons`, normally 6), so check before calling a slot empty.
- Use the names shown in the game, not the ids: `DisplayName` in `Config/DefaultGame.ini`.
- Never put the logs or the owner's results in Git, this file included.

## Design decisions

- Balance for the overhead view first. First person is meant to be the harder mode. The view is chosen before a run and locked during it.
- Weapons aim themselves only in the overhead view. In first person the player aims, with an auto-fire toggle.
- Every hit does damage, except a dodged one. One enemy is fair, being surrounded is deadly, so the player leads the crowd around and fights it in bits.
- A death should feel fair: with a good health build, no ordinary evil clanker kills from full health in one hit. Skipping health is still punished. Losing often is fine.
- The shop sells weapons and items only, and "upgrade" means a level up. 30 to 50% of the items have a drawback (owner, 2027-01-01; a check wants the same, now 41%). It belongs on strong items and real trade-offs, not as a small tax on simple ones. Items that put a turret, mines or something like it in the game have none, and give only that. An item that turns one stat into another has a limit, and the card shows the real amount you would get.
- Four kinds of damage points, as in Brotato: Melee, Ranged, Fire and Engineering (`Shares` of a weapon). A weapon adds its share of them to its base damage, then % Damage multiplies. Points from items are worth more on weapons of a higher level (`WeaponTierShare`). Turrets, mines and other gadgets grow with Engineering only, not with % Damage.
- Life steal gives back at most 7 HP a second (`MaxLeechPerSecond`), so that it keeps up with HP regen for the same bolts.
- Plain guns go through one enemy. In late rounds ranged weapons were far behind melee without it. Going through more than that hardly helps.
- Some Assembly builds another kind of turret at each level: gun, flame, laser, rocket. The Royal Flush (a plunger) leaves mines. Tinker starts with a turret and the lucky item for Engineering, which also brings more gadgets to the shop.
- A piercing shot loses half its damage with each enemy it goes through, a quarter or nothing for weapons made for it (`PierceLoss`). The card says so.
- Weapon levels have shop odds of their own that keep rising to the last round (`WeaponTierChances`). Level I is under 10% in the last shops.
- There are no Thorns any more.
- Every hit counts: no protection after one. Pools hurt once a second and never lie on top of each other. So damage is balanced by the size of hits (`Tools/Hits.py` prints them) and by how often evil clankers attack, and crowds are what kills.
- Specials are for once or twice a round, and do not charge while they work.
- An extra life works once a run, and a run has at most one. No item makes them easier to find.
- The boss of round 20 is the hardest fight of a run. Its danger comes from attacks you can avoid by moving.
- Exploding enemies are something special: from a few rarer items and Fuse, never from a level up.
- A lost round that is played again brings in nothing from the lost try.
- Nothing pauses the fight in endless after round 20 is won: no level ups and no mystery boxes. Never Ending mode keeps both.
- Different plans (tank, money, guns, hand weapons, gadgets, sets) should all be able to win, and having a plan should beat having none. No plan should be the safe choice every time.
- Clankers and evil clankers should differ in strength. Every clanker can beat every difficulty, but level 5 should be extremely hard, and the harder levels should not fall on a first try.
- Rarer means more useful. A few rare items are worth buying every time; others only suit certain builds.
- Do not even everything out. Some weapons, items and clankers should be plainly better or worse picks, and many should be good or bad depending on the play style, the clanker, the map and what the shop happens to offer. Keep a mix: a few must buys and weapons that are always good, many that only shine in certain situations, and some that are just not very good. No whole plan may be foolproof: the best plan should differ by clanker. Step in when one plan wins almost everywhere, or when an item made for a build does not even help that build. Two runs with the same clanker should end up with different gear: in version 0.1 they shared 35% of weapons and 42% of items, in 0.2 42% and 51%.
- Playable characters are "clankers" and enemies are "evil clankers". Each has its own name.
- After round 10 is won, before level ups, boxes and the shop, you choose one of three random specials for the rest of the run, with no reroll (`SpecialRound`, `EScrapPhase::Special`). The shop never sells them. Never Ending has no round 10, so the choice comes before its one shop. They charge up from damage each round; the owner looked at charging by time instead and said not for now.
- Explosive Damage multiplies every explosion of the player's once more, after Damage, so the two compound (`GetExplosiveMultiplier`, applied in `AddBlast`). Enemy explosions ignore it.
- Exploding when hurt belongs to Big Chungus alone. No item gives it (Short Temper was removed for that, 2026-12-31).
- Big Chungus works like Bull in Brotato: he holds no weapons and is never offered any, and explodes when he loses health, at most every 0.8 seconds (`HurtBlastSeconds`), so in a crowd about every second hit sets him off. His explosion can crit for 1.5x and never steals life (`HurtBlast`: 50, plus 5 for every 1% Damage; Bull starts at 30, but rounds 4 to 11 were too hard). The test bot walks into crowds with him while he is above half health. The shop and level ups never offer him what does nothing for him, such as Range (`IsWasted`). Letting Attack Speed trigger more explosions was tested and did not help, so do not try it again. HP regen gains from items and level ups count 50% more for him, losses do not. His model is his whole body (`bOwnBody`). His name and look come from a meme, and the owner keeps them for the public release.
- Soldier works like Soldier in Brotato: his weapons only work while he stands still (`bStandToAttack`, `CanAttack`), and pushing against a wall counts as moving. They still reload while he walks, and are held low so you can see it. Specials, chickens and other gadgets are not affected. The bot holds its ground with him until something is about to touch him.
- Cheats, continuing after a loss, and runs played by the bot do not count towards stats or achievements.
- A level up can be rerolled at the shop's prices, starting at the lowest on each visit. Free rerolls only work in the shop. It counts as a paid reroll for Loaded Dice and the achievement for winning without one.
- Difficulty levels are only for the 20 round mode.
- On the clanker screen nothing is selected at first and Start run is gray. A or a click selects a clanker and never starts the run. Only Start run, Menu or Enter does. The other settings keep their defaults.
- In menus, the Xbox Menu button pauses everywhere, and View starts the next round from the shop.
- Pickup range is also the chance that a dropped bolt flies to you from anywhere, up to 100%. Kits and boxes do not.
- Harvest is the share of the bolts left on the floor that you get when a round ends. It starts at 40% (`BaseHarvest`) and stops at 100%. Leftover mystery boxes and repair kits are always collected.
- Level targets, a rough guide only, as bot wins averaged over all clankers: 90, 60, 30, 10 and 5% on levels 1 to 5. Level 1 is for newer players and is tested with the plain bot. Level 2 and up are tuned to an experienced player and tested with the expert bot. Clankers and items should not all be equally good. Big Chungus should be really strong on level 1 and normal above it.
- Evil clankers do not hurt by touching any more, they bite: rear back with red eyes, lunge, then hit or miss (`TickBite`, `EnemyBiteWindup` in the ini). Stepping aside in time has to work for every kind, and the `bites` check tests that. Bigger ones take longer to wind up and show a red ring on the floor. A strong push during the wind-up stops the bite. Bosses, mini bosses, Rollers, dashes and leaps still hurt on touch, and Bombers and Runners never bite.
- Dodge is capped at 50. Only Zipper can go higher, up to 65 (`MaxDodge` of the clanker).
- Rounds get steadily harder up to round 20, except the calm rounds 4, 8, 12 and 16 (`bBreak`), which are easier and pay more bolts, so the player can breathe and save up. No elites, mini bosses, rush or falling junk in them, and nothing on screen marks or names them. Every other round plays a little differently, with a theme of its own. The game should not be a sweaty grind the whole time.
- Every item has a picture of its own (`Art/items.py`, `Picture` in the ini). Do not add an item that does nearly the same as another.
- Speed goal on the owner's PC: 60 frames a second at 1x, never under 50. 2x and 4x may dip a little. It should still look great.
- 2x and 4x speed: F or B in a fight, for the player's own runs too. Every new run starts at 1x, and faster runs count. Each frame takes 2 or 4 normal steps (`GetSteps`), so weapons and evil clankers work the same as at 1x.
- The Golden Cock turns one robot chicken gold, which drops 1 bolt a second. It is only sold in the shop, only to chicken owners, once a run. It drops nothing in endless, like everything else.
- Evil clankers drop mystery boxes at planned times, about 0.4 a round. Round 1 always has one, and a round without one is followed by a round with one.
- Each weapon's damage and kills are counted per round and shown in the shop. Damage from burns, blasts and pools goes to the weapon that caused it.
- Every full screen goes through `SScrapRoot::Frame`, so titles, tabs and bottom buttons never move. Use it for new screens.

## Tools

Run from the project folder in PowerShell with `powershell -NoProfile -ExecutionPolicy Bypass -File <script>`.

- `Tools/Build.ps1` builds the game.
- `Tools/Format.ps1` gives all code one layout. Run it before committing code.
- `Tools/Installer.ps1` makes the setup file from the game in `Dist/Windows`.
- `Tools/Test.ps1` runs all checks: tour, helltour, nuketour, play, top, screens, lose, boss, ten, endless, never, hell, nuke, watch, bites, rules, logic. `-Only "tour,logic"` runs some. `quick` is the tour up to the first shop, `screens` checks that all text fits, `ten` plays through round 10. The tours save screenshots in `Saved/Bot`; look at them after changing a screen.
- New pictures: run `Art/render.py -- icons <full folder> none Item_Name`, then `Tools/Art.ps1 import -Kinds Pictures` with `SCRAP_NAMES` set to the `T_` names.
- `Tools/Package.ps1 -Out Dist/New` makes a playable copy next to the current one. Check that it opens, then swap it into `Dist/Windows` and remake the zip.
- `Tools/Speed.ps1` measures frame rate (`-Speed 4` for faster play, `-Try "<engine settings>"` to test what costs time), and `Tools/Playtest.py` runs batches of bot games for balance (`--port` lets two batches run side by side). The expert comes in three styles that only fight differently: `expert` (balanced, the one in the game), `aggressive` and `defensive`. A full batch shares its games out between them.
- `rules` stages small fights for rules that only show while playing, such as turrets, piercing, pickup range and the shockwaves of bosses (`ScrapBotRules.cpp`). Add a case there for a new weapon or gadget. `-ScrapBotRules -ScrapBotPictures` takes pictures of the healing turret and its ring instead.
- `python Tools/Goals.py <folder>` works out the marks in the stats panel from won bot games (`StatGoals`): green dot, red arrow down, green arrow up. Only for the eight stats every build needs, as the right amount of the others depends on the build. Run it after changing the balance.
- `python Tools/Hits.py` prints the worst single hit of each round and level as a share of a normal build's health.
- `python Tools/PlayLog.py` reads the owner's play logs in `%LOCALAPPDATA%/Scrapheart/Saved/PlayLog`: see "Analyzing the owner's games". The logs stay on the PC and are saved between fights, so a crash loses that fight.
- In the guide, half of a weapon's grade is short fights and half is long runs. Every item fight needs comparison fights with the same seeds, or all grades shift together. Items made for a build are graded inside it (`NEEDS_BUILD`). Items that are weak alone but strong in numbers, such as Loose Matches, get advice instead of a grade.
- `python Tools/Guide.py` rebuilds `Strategy Guide.html`, `Playtest Log.csv` and the in-game guide (`Source/Scrapheart/UI/ScrapGuideText.inl`). Edit `Tools/guide_notes.json`, not the results. It needs the playtest data in `Saved/Guide`, which is not in Git.

Balance numbers are in `Config/DefaultGame.ini`. The code's working title is Scrapheart.

## Things that cost time before

- Floors are worked out per pixel in `make_materials.py`. Crack patterns are costly: work them out once per material and share them between color, light and shine. Doing it five times over halved Hellforge's frame rate. Clouds and dirt look their random numbers up in a small picture (`T_Lattice`) instead of working them out.
- The graphics chip is the limit, not the code. Edge smoothing is 2x (`r.MSAACount`): 4x costs about 2 ms more a frame and hardly looks better.
- Do not build while test copies of the game run, or edit source files during a build.
- Run the checks in one `Test.ps1` call, which runs them side by side. Several calls at once clash over a network port and report false errors.
- `Package.ps1` writes its own log to `Saved/package.txt`. Sending its output to that same file makes it fail.
- Close `Dist/Windows/Rise of the Clankers.exe` before swapping it. If the owner has it open, ask; do not stop it.
- To check a packaged copy without a window appearing on the owner's screen, start it with `-RenderOffscreen`.
- The owner's Bluetooth Xbox controller shows up in Windows without the XInput route, the only one Unreal reads, so `ScrapPad.cpp` reads it directly and steps aside when XInput has a controller.
- Do not use the engine's `SScaleBox`: it sometimes draws nothing. `Fit` in `UI/ScrapWidgets.cpp` replaces it. It must measure its text once and keep that size, or menus shake. The `screens` check looks for anything that moves by itself.
- The engine turns the right stick's up and down upside down before the game gets it, so `AScrapPlayer::LookStick` turns it back. The mouse is not affected.
- After moving code around, play the same bot games before and after (`Playtest.py queue` with the same list and the same number of copies): every number has to be the same. Another number of copies, or saves left from an earlier batch, also change the games.
- `BuildItems` is for the pause menu and the last screen. The shop has its own `BuildShopItems`.
- A screen that is rebuilt inside `SScrapRoot::Tick` has no sizes for one frame, which shows as a flash. `Tick` measures it again at once, and the tour's `LookForFlash` checks it.
- A click on an empty spot gives the focus to the game's viewport. `SScrapRoot::Tick` takes it back while a menu is open.
- In menu tests, leave a few frames between button presses, as the menu has to be drawn again first.
- Give Blender's `Art/render.py` a full output path. A relative one writes to `C:\Saved`.
- Small steps with weapon numbers: bots buy whatever is a little better, so 15% more damage can move a weapon from a fifth to two thirds of all runs.
- Judge balance on full games as well as trials: hand weapons look weak in trials and strong in full games, and build items look useless without their build. Confirm with new seeds, as 40 games a plan can be 15 points off by luck.
- Do not chase the controller checks in the bot tests. They only send fake presses, and the owner tests the real controller. "The D-pad moves" sometimes fails when several copies run at once.
- Large pushes can fail with HTTP 401. `git -c http.postBuffer=104857600 push` works.
- Unreal stores the full path of every imported picture, Windows user name included. `Tools/CleanPaths.py` takes it out of new files, and `Art.ps1` runs it after an import. Pictures from version 0.1 still have it.
- Never push the local branch `backup-before-github`. It holds private details.
- The PC has a Ryzen 7 6800U with built-in graphics and about 20 GB of memory: run at most 8 copies of the game at once.
