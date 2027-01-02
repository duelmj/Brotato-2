# How this game is built

A guide to the code for anyone who picks it up, whether a person or an AI agent. It explains what the game does, where everything lives, how to change it and how to check that nothing broke.

Read it together with:

| File | What it holds |
|---|---|
| `README.md` | The game for players: what is in it, controls, how to build it |
| `CLAUDE.md` | How the owner wants to work, where things stand, what is next, and **every design decision with its reason** |
| `PLAYER_FEEDBACK.md` | What the owner said after playing, and what was done about it |
| `OVERNIGHT.md` | The report on the last long stretch of work, with what is left to do |
| `Strategy Guide.html` | How strong everything is, from thousands of bot games |

The game is called **Rise of the Clankers**. Its working title, **Scrapheart**, is what the code uses. In the game, playable characters are "clankers" and enemies are "evil clankers"; the code says `Character` and `Enemy`.

## The game in one minute

You steer one clanker in a square arena, seen from above or in first person. Weapons fire by themselves from above and are aimed by you in first person. Evil clankers drop bolts. When the clock of a round runs out, you spend the bolts in a shop. Round 20 has a boss. Destroy it, or outlast the clock, and you have won; after that you can play on without end.

One run goes through these phases (`EScrapPhase`), and `AScrapGameMode` decides when to move on:

```
MainMenu -> Combat -> RoundClear -> Special -> LevelUp -> Loot -> Shop -> Combat -> ...

Special    only after round 10: choose one of three
LevelUp    once for every level gained, or not at all
Loot       once for every mystery box found, or not at all
GameOver   out of health, from Combat
Victory    round 20 is won. From there, Combat without end
```

The other mode, Never Ending, has one big shop and then a single fight that never stops.

## The five ideas behind the code

1. **All numbers are in one file.** `Config/DefaultGame.ini` has every weapon, item, enemy, clanker, map, round and difficulty. `UScrapBalance` loads it. Most new content needs no code.
2. **The rules are separate from the action.** `UScrapRun` is one run: stats, bolts, weapons, items, the shop, level ups. It knows nothing about actors, so the tests can use it by itself, and every number on a card comes from the same function as the one in the fight.
3. **The fight is arrays, not actors.** `AScrapSwarm` holds every enemy, shot, blast, pool and bolt as plain structs in arrays. It moves and draws them all itself, in a few batches. That is why 160 enemies run on a laptop without a graphics card. Never spawn an actor for something in a fight.
4. **Menus are made again, not updated.** `SScrapRoot::Rebuild()` throws the open screen away and builds it from the state of the game. Change the state, then call `Rebuild()`.
5. **Bots do the testing.** `AScrapBot` presses real keys and clicks real buttons. It tours every screen, stages small fights for single rules, and plays thousands of runs for balance.

## Where everything is

All code is in `Source/Scrapheart`. Each `.cpp` starts with a line that says what it is for.

### `Core`: the game without pictures

| File | What is in it |
|---|---|
| `ScrapTypes.h` | All enums and data structs: stats, perks, brains, tricks, and what a weapon, item, enemy, map or round consists of |
| `ScrapBalance` | `UScrapBalance`: loads the ini, finds things by id, and `Validate()`, which lists mistakes in the data |
| `ScrapRun` | `UScrapRun`: the rules of one run. Stats and how they combine, damage numbers, shop, rerolls, combining, level ups, mystery boxes, and the texts that describe items |
| `ScrapGameMode` | `AScrapGameMode`: phases, rounds, waves, spawning, bosses, cheats, endless |
| `ScrapSave` | `UScrapSave`: settings, records, win badges, lifetime stats and achievements. Keeps a backup copy |
| `ScrapJournal` | The play log of every run, saved on the player's own PC |
| `ScrapUpdate` | Asks GitHub for the number of the newest version, for the message in the main menu |

### `Player`: you

| File | What is in it |
|---|---|
| `ScrapPlayer` | `AScrapPlayer`: moving, jumping, both cameras, and when each weapon attacks |
| `ScrapController` | `AScrapController`: input, pausing, the mouse, picture settings |
| `ScrapKeys` | The list of controls, their defaults, and changing them |
| `ScrapPad` | Reads Xbox controllers that Unreal does not see over Bluetooth |

### `Enemies`: the fight

All of these are parts of one class, `AScrapSwarm`. `ScrapSwarm.h` has the structs at the top and the class below.

| File | What is in it |
|---|---|
| `ScrapSwarm` | The heart: one frame of a fight (`Tick`), enemies arriving, being hurt and scrapped, drops |
| `ScrapSwarmWeapons` | The player's shots, blows, explosions and the bomb |
| `ScrapSwarmGadgets` | What fights by itself: turrets, mines, airstrikes, blades, chickens |
| `ScrapSwarmBrains` | How ordinary enemies and mini bosses move and decide, one function for each brain |
| `ScrapSwarmBosses` | The five final bosses |
| `ScrapSwarmAttacks` | How enemies hurt you: shots, blasts, shockwaves, bites |
| `ScrapSwarmHazards` | Burning floors, traps, falling junk, weather, and the tricks (`DoTrick`) of enemies from other maps |
| `ScrapSwarmEffects` | Scraps, smoke, rings and floating numbers, which change nothing in the fight |
| `ScrapSwarmDraw`, `ScrapSwarmDrawEnemies` | Drawing everything again each frame |
| `ScrapSwarmShared.h` | Colors and limits that these files share |

### `UI`: screens

| File | What is in it |
|---|---|
| `SScrapHud` | Everything painted over a fight: health, timer, numbers, crosshair, radar |
| `SScrapRoot` | All full screens. The comment in `SScrapRoot.h` says which of its files has which screen |
| `ScrapWidgets` | The parts that screens are made of: labels, cards, text that shrinks to fit |
| `ScrapText` | Texts that are put together: how a weapon, a stat or an enemy is described |
| `ScrapStyle` | Colors, fonts, pictures |
| `ScrapGuideText.inl` | The strategy guide inside the game. `Tools/Guide.py` writes it, so never edit it by hand |

### `World`, `Bot`, `Tests`

| File | What is in it |
|---|---|
| `World/ScrapArena` | The arena, its light, sky and scenery, for each map |
| `World/ScrapModels` | Loads models by name, with the version made for a map when there is one |
| `World/ScrapAudio` | Sounds, music, and how many of a kind may play at once |
| `Bot/ScrapBot` | `AScrapBot`: starts, ends and reports test runs. Every word it knows on the command line is explained at the top of `ScrapBot.h` |
| `Bot/ScrapBotFight` | How it moves and fights |
| `Bot/ScrapShopper` | How it judges and buys things |
| `Bot/ScrapPilot` | The same bot, for players who want to watch it play |
| `Bot/ScrapBotTour`, `ScrapBotScreens` | Goes through every menu, and looks for cut off text, shaking and flashes |
| `Bot/ScrapBotRules`, `ScrapBotBites` | Staged fights that each check one rule |
| `Tests/ScrapTests` | Tests of the rules without a fight, mostly of `UScrapRun` and the data |

### Outside `Source`

| Folder | What is in it |
|---|---|
| `Art` | Python scripts that **make** all models, pictures and sounds. There are no hand-made source files: change a script and run it again |
| `Content` | The results, as Unreal stores them. `Content/Python` has the scripts that bring art in and build the materials |
| `Tools` | Building, testing, packaging, balance. The first line of each script says what it does |
| `Installer` | The recipe for the setup file |
| `Dist`, `Saved` | Packaged games, logs, screenshots. Not in Git |

## One frame of a fight

`AScrapGameMode::Tick` runs first: the clock, waves, the next phase. Then `AScrapPlayer` moves and its weapons call `AScrapSwarm::Fire` or `Strike`. Last, after everything has moved, `AScrapSwarm::Tick`:

1. New enemies that were waiting in `SpawnQueue` and `Halves` join. Nothing is added to `Enemies` while something walks through that list.
2. `TickEnemies`: each enemy bites, does its trick, or thinks with its brain.
3. Gadgets, chickens, shots, hazards, traps, pools, drops and effects follow, each with its own `Tick...`. Any of them can end the round, so the phase is checked before each.
4. `DrawEverything` fills the batches, and `FlushBatches` hands them to the engine.

At 2x and 4x speed, one frame is 2 or 4 normal steps (`GetSteps`), so everything works the same as at 1x.

Two things to know before changing this:

- **Enemies leave the list when they are scrapped**, so an index or reference is only good until the next `HurtEnemy`. Keep the `Uid` and use `FindByUid`.
- **The order of random numbers matters to the tests.** Bot games with the same seed play out exactly the same. A change that is only meant to tidy up must not change a single number in them.

## How damage is worked out

1. `UScrapRun::GetBaseHit`: the weapon's `Damage` times the factor for its tier, plus its `Shares` of your Melee, Ranged, Fire and Engineering points. The share grows with the tier (`WeaponTierShare`).
2. % Damage and bonuses that depend on the moment multiply that (`GetDamageMultiplier`).
3. Explosions are multiplied once more by Explosive Damage, in `AScrapSwarm::AddBlast`.
4. Gadgets (`IsGadget`) skip % Damage. They grow with Engineering only.

An enemy's health and damage is its own number, plus its growth for each round, times the difficulty, the map and the view (`GetThreat`, `FullHealth`). Armor lowers what you take (`GetDamageTakenMultiplier`).

## How to add things

After each of these, run `Tools/Build.ps1`, then `Tools/Test.ps1 -Only "logic,screens"`. `logic` finds mistakes in the data and missing pictures, and `screens` finds text that does not fit. Ids are saved in players' files, so **never rename an `Id`**; change `DisplayName` instead.

**An item.** Add a `+Items=` line to `Config/DefaultGame.ini`. `Mods` are stats. `Perk` and `PerkAmount` are a special effect. `ForEach` with `ForMods` counts weapons, and `FromStat` with `FromMods` turns one stat into another. Draw its picture in `Art/items.py` as `Item_<Id>`. 30 to 50% of all items should have a drawback, and a check makes sure of it.

**A new special effect (perk).** Add it to `EScrapPerk` in `ScrapTypes.h`, describe it in `UScrapRun::DescribePerk`, tell the bot what it is worth at the top of `ScrapShopper.cpp`, and use `Run->GetPerk(EScrapPerk::YourPerk)` where it should work. Add a check for it to `FScrapPerkTest`, or a staged fight to `ScrapBotRules.cpp`.

**A weapon.** Add a `+Weapons=` line. `Shape` picks the model, `Melee` makes it a hand weapon, `Shares` say which points it uses, `Sets` which sets it belongs to. The comments in `FScrapWeaponDef` explain every field. A weapon with a model of its own needs a new `EScrapGunShape`, a model in `Art/models.py` and a case in `AScrapSwarm::DrawGun`.

**A clanker.** Add a `+Characters=` line and a model named `Char_<Id>` in `Art/models.py`. Special rules are fields of `FScrapCharacterDef`, such as `bStandToAttack` or `bNoWeapons`.

**An enemy.** Add a `+Enemies=` line: `Brain` is how it moves, `Look` is its body, `Trick` is something extra. Then name it in the `+Rounds=` lines or as a newcomer of a difficulty. A new brain needs a value in `EScrapBrain`, a `Think...` function in `ScrapSwarmBrains.cpp` and a case in `Think`. A new look needs a case in `DrawMachine`.

**A boss.** An enemy with `Brain=Boss`. Its moves are a function in `ScrapSwarmBosses.cpp`, its parts are drawn in `DrawBoss`, and a `+DifficultyLevels=` line names it. Its attacks must be avoidable by moving.

**A map.** Add a `+Maps=` line. `Prefix` goes in front of model names, so any model can have its own version there. The arena is built in `ScrapArena.cpp`, its machines are in a file such as `Art/fire.py`, and its floor and sky are materials in `Content/Python/make_materials.py`. `Swaps` say which enemies take the place of which.

**A special.** Add a `+Specials=` line, a value in `EScrapSpecial`, and what it does: once, in `AScrapGameMode::UseSpecial`, or for a while, wherever you ask `Run->IsSpecialActive(...)`.

**An achievement.** Add a `+Achievements=` line. `Key` is the number it waits for, which the run adds up with `Run->Count("YourKey")` and the save file keeps.

**A screen.** Add a value to `EScrapPage`, a `Build...` function in the fitting `SScrapRoot...cpp`, and a case in `Rebuild`. Put it into `Frame(...)`, so the title and bottom buttons sit where they always do. Make buttons with `MakeButton`: then mouse, keyboard, controller and the test bot all work. Add it to the tour in `ScrapBotTour.cpp`, and to `TickScreens`, which measures whether its text fits.

**A setting.** Add a `UPROPERTY` to `UScrapSave` with its default, and a row in `BuildSettings`.

**New art.** Change a script in `Art`, then run `Tools/Art.ps1` (needs Blender), or only part of it, as explained at its top. New pictures hold the Windows user name of whoever made them; `Tools/CleanPaths.py` takes it out, and `Art.ps1` runs it.

## Building, testing, releasing

Run these from the project folder with `powershell -NoProfile -ExecutionPolicy Bypass -File <script>`.

| Script | What it does |
|---|---|
| `Tools/Build.ps1` | Compiles the game |
| `Tools/Format.ps1` | Gives all code the same layout. Run it before committing code |
| `Tools/Test.ps1` | Runs all checks, several at once. `-Only "logic,screens"` runs some |
| `Tools/Package.ps1` | Makes a copy that runs without Unreal |
| `Tools/Installer.ps1` | Makes the setup file from that copy |
| `Tools/Speed.ps1` | Measures frames per second. The goal is 60, and never under 50 |

The checks:

| Name | What it checks |
|---|---|
| `logic` | The rules and the data, without a fight. The quickest |
| `rules`, `bites` | Staged fights: single rules, and that every bite can be sidestepped |
| `screens` | That all text fits, nothing shakes, and no screen flashes |
| `tour`, `helltour`, `nuketour` | Every screen and every fifth round on each map, with screenshots in `Saved/Bot`. **Look at them** after changing a screen or a drawing |
| `play`, `top`, `lose`, `boss`, `ten`, `hell`, `nuke` | Whole stretches of real play |
| `endless`, `never`, `watch` | Endless, the Never Ending mode, and watching the bot |

**Is a tidy-up really only a tidy-up?** Play the same list of bot games before and after, with `python Tools/Playtest.py queue <list> --copies <n> --out <file>`. With the same list and the same number of copies, every number has to be identical. A line of the list reads `name clanker level[@map] view round mode seed`, for example `a Pip 3@Reactor top 1 expert 7101`.

**Balance.** `python Tools/Playtest.py` plays batches of whole runs. `Tools/Goals.py` and `Tools/Guide.py` turn them into the marks in the stats panel and the strategy guide. What a good balance is, including the share of runs that should be won on each difficulty, is under "Design decisions" in `CLAUDE.md`.

**A release.** Raise `ProjectVersion` in `Config/DefaultGame.ini`, run all checks, package, make the setup file, and publish it on GitHub with a tag like `v1.0`. The tag has to be a plain number, because the game compares it with its own version to tell players about the update.

## Habits of this code

- Comments say why something is the way it is, in plain English. Names say what it is.
- Names start with `Scrap`. Short names stand for the same thing everywhere: `B` is the balance, `Run` the run, `D` the definition of an enemy, `E` an enemy, `W` a weapon, `S` a special, shot or turret, `Dt` the seconds of this step.
- `Tick...` runs every step of the game, `Draw...` only draws, `Build...` makes a menu, `Get...` changes nothing.
- A member marked `for tests` is only read by the bot.
- Comments on fields in `ScrapTypes.h` are the manual for the ini file.
- New behavior gets a check, either in `ScrapTests.cpp` or in one of the bot's files.

## Good to know before you start

"Things that cost time before" in `CLAUDE.md` lists traps others fell into. The most important ones:

- Do not build while copies of the game are running, and do not edit code during a build.
- Run several checks in one `Test.ps1` call. Separate calls at the same time clash.
- The engine's `SScaleBox` sometimes draws nothing. Use `Fit` from `ScrapWidgets`.
- The graphics chip is the limit, not the code. Look at materials first when the game is slow.
- The repository is public. Keep names, paths and play logs out of it.
