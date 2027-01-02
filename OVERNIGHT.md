# Version 1.1: the balancing, morning of 2027-01-02

**Where:** on `main`, in `Dist/Windows`, and as a download on GitHub (Releases).

## What changed for players

- Levels 2 to 5 are harder. Level 1 is as it was.
- Eight weak picks got better: Parking Brake, First Aid Magnet, Letter Opener, Spare Tank Barrel, Pocket Sun, Portable Anvil, Union Contract and Royal Flush.
- The expert bot looks two seconds ahead and no longer dies mostly along walls.
- The strategy guide, the Help pages and the marks in the stats panel come from games of 1.1.

## What the games showed

- **Expert**, all clankers: 21 of 21, 25 of 30, 19 of 30, 14 of 30 and 9 of 30 wins on levels 1 to 5 (100, 83, 63, 47 and 30%).
- **Explorers** (192 games with Pip, Dukes, Tinker and Bulwark, with different plans, tastes and fighting styles): 77, 52, 23 and 8% on levels 2 to 5.
- Tank went best for the explorers: 11 of 16 games. Speed went worst: 4 of 22. That is few games a plan.
- Reactor Nine is the hardest map: 46 of 120 games, against 63 and 62 on the other two. Forkliftoff does the most damage there.

## To be picked up

- **Levels 4 and 5 are still easier for the expert than planned**: 47 and 30% instead of 25 and 10%. Settings that fit are found but not in the game: health 3.3 and damage 1.08 for level 4 (won 12 of 63), 4.4 and 1.2 for level 5 (7 of 63), against 2.8 and 0.97, and 3.5 and 1.06 in 1.1. `python Tools/Levels.py set 1.28 0.6 2.1 0.78 3.3 1.08 4.4 1.2` puts them in. Ask the owner first how 1.1 feels, as a person dodges worse than this bot. The guide then needs new numbers for both levels.
- Level 3 is a little easy too: 19 of 30. With health 2.35 and damage 0.84 it was won 22 of 33 times, so that step was too small to show. Level 2 with 1.36 and 0.63: 28 of 33.
- The short fights behind the item grades stopped at 5,384 of 7,752, as the hour was over. Every item and weapon has about 70% of its fights, so grades are a little less exact than in 0.2.
- Only a few full runs for each clanker, so nothing was changed about single clankers. Soldier, Magma Carter, Tallow and Fuse looked weak, Big Chungus, Dukes and Hoarder strong.
- Plan tips for each clanker still lean on games of 0.2.
- Turrets and mines only grow with Engineering, so without it they fall behind late. The gadget plan did a little worse than usual.
- Bots hardly ever buy Friend Upstairs (0 of 148 offers), Knitting Needles, Savings Jar, Twin Turrets, Backyard Rocketry, Short Fuse and Campfire Stories. Some do well in short fights, so the bot may value them wrong.
- The Dentist, Spent Fuel Rod and Jumper Cables are good in short fights but weak in long runs.

---

# Version 1.0: the night of 2027-01-02

**Where:** on `main`, in `Dist/Windows`, and as a download on GitHub (Releases). The balance is the one of 0.2.3, which is untested since 0.2.2: that is version 1.1.

## What changed for players

- A setup file: icons on the desktop and in the Start menu, no administrator and nothing else to install. It can be removed like any other program.
- The main menu says when a newer version is out, with a button to the download.
- The shop names the boss or mini boss of the next round, with its picture.
- Items that count a stat always show what they would change, also at +0.
- Explosions do the damage their card says. Explosive Damage and items for bigger explosions were counted twice for weapons that explode, so explosive builds are weaker than before.
- Leaving Never Ending from a level up or a mystery box saves the record.
- There is a second copy of the save file, made at every start, in case a crash breaks the first.

## What changed in the code

- Folders by topic, long files and functions split into named parts, one layout for all code (`Tools/Format.ps1`), headers grouped and explained.
- `ARCHITECTURE.md` explains everything for people and AI agents: where things are, how a fight and a menu work, how to add weapons, items, clankers and maps, and how to test. `AGENTS.md` says where to start.
- None of it changed how the game plays: bot games with the same seeds were identical before and after.
- The Windows user name of this PC is taken out of the finished game (`Tools/CleanPaths.py`, run by `Package.ps1`).

## Left over from the review

- Long functions: `TickRules`, `PlayPauseMenu`, `DrawMachine`, `AScrapBot::Play`, `BuildHelpCards`, `TickScreens`, `ThinkMiniBoss`, `ChooseDirection`, `DoTrick`, `TickEnd`, `BuildGuns`.
- Nearly the same code more than once: the screens where you pick one of three, the slam attacks, and the formula of `WantsLoot` in `TickLoot`.
- Sometimes a check with the made-up controller fails ("the D-pad moves") when several copies run. Run it again before looking for a cause.

---

# Version 0.2: the night of 2026-12-31

**Where:** on `main` and in `Dist/Windows`. Version 0.1 is kept in `Dist/Windows-0.1`.

## What changed

**Fights**
- Every hit counts: there is no safe moment after one. Single hits are smaller, so crowds kill you and not one big blow. An ordinary bite takes about 5 to 15% of a normal build's health, a big one up to about 25%.
- Rounds climb steadily, with calm ones at 4, 8, 12 and 16. Round 17 is no longer a wall, and 18 and 19 are harder than it.
- The boss of round 20 is the hardest fight: on level 2 about 3 times the health of 0.1 and 1.5 times the damage, and it attacks more often. Fewer jump rings, far enough apart to jump.
- Mini bosses have nearly twice the health in round 9 and about a quarter more in round 14.
- Specials come once or twice a round and do not charge while they work. All five now help about equally.
- Very strong builds are toned down: items that turn one stat into another have a limit, dodge stops at 50% (65% for Zipper), and regen, armor and less enemy damage no longer add up to standing still.

**Shop and items**
- The shop sells weapons and items only. 223 items, and 73% have a drawback.
- Four new kinds of damage points, as in Brotato: Melee, Ranged, Fire and Engineering.
- Engineering works for Tinker now: turrets that shoot, burn, laser, fire rockets or repair you. Two new weapons: Some Assembly builds a turret, Royal Flush leaves mines.
- Thorns, Short Temper and Lucky Cat are gone. The other lucky items are weaker.
- High level weapons turn up more often late in a run.
- Some weapon sets cost a little of another stat.
- Hold to reroll and to sell, half a second between purchases, and a popup with all the numbers of a weapon.

**Everything else** from your notes, one by one with its status: `PLAYER_FEEDBACK.md`.

## Bot results

| Level | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Target | 90% | 60% | 30% | 10% | 5% |
| Bot wins, 126 games each | 85% | 57% | 32% | 11% | 5% |

- Wins by plan on levels 2 and 3, 42 games each: tank 55, melee 52, ranged 52, money 48, sets 40, no plan 38, damage 33, speed 33, gadgets 33%. The best plan differs by clanker.
- All of these were played with the final numbers, except the games by plan: after those, the boss of round 20 lost 13% of its health.
- The boss on level 2: 78 of 126 runs reached it. 20 destroyed it, 52 outlasted the clock and 6 died there.
- Big Chungus won 6, 4, 3, 2 and 0 of 6 on levels 1 to 5, so he is strong on level 1 and about average above it. Cooper won 5, 2, 1, 0 and 0.
- Two runs with the same clanker share 42% of their weapons and 51% of their items. In 0.1 that was 35% and 42%, so this got a little worse, although the bot now has a taste of its own in every run.

## Small decisions made along the way
- Plain guns go through one enemy. Without it ranged weapons fell far behind melee in late rounds.
- Life steal really was weaker than HP regen for the same bolts. It now heals up to 7 HP a second instead of 4, and a level up gives 2 instead of 1.
- Turrets and mines are 12 to 15% stronger, because gadget builds did worst.
- Cooper: buying for the chicken is a plan that can win, but not better than others. He got more health and damage himself.
- Money items cost more and give a little less, as buying money first was the best plan for a while.
- Iron Bubble lasts 6 seconds, as it charges slowest and was no longer better than the others.

## Still off
- Soldier is the weakest for the bot: 3 of 6 on level 1 and 1 of 24 above that in the last games. The bot is bad at standing still at the right moment, so play him before changing him again.
- Gadgets, speed and pure damage are the weakest plans, though each still wins a third of the time.
- The bot mostly outlasts the boss instead of destroying it. People can build stronger than the bot, so this needs your verdict.
- Dinner Gong is now very strong when you hold five of them early on. In full runs it is only a little better than others.
- Levels 4 and 5 rest on few wins (14 and 6), so their numbers can be a few points off.

## Tested and not tested
All checks pass: every screen, a run on every map, bosses, endless, Never Ending, the new rules, saves and the play logs. The screenshots were looked at. About 5,200 full bot games and 17,900 short fights were played during the night.

Speed in the busiest rounds, on average: round 13 at 59 to 63 frames a second, round 19 at 56 to 63, and 2x and 4x about the same. Hellforge in round 19 is the slowest. There are single short hitches, as before.

**Not tested:** a real controller, how anything sounds, and whether it is fun. Bots dodge better than people and never get careless. First person was only checked for errors, not balanced.

## Try first
1. A run on level 2 in the overhead view: do crowds feel deadly but fair, and does a death feel like your own mistake?
2. The boss of round 20: is it the hardest fight, and can you jump its rings?
3. Your special after round 10: does once or twice a round feel right?
4. With the controller: hold Y to reroll, hold A on Sell, and buy two cards quickly one after the other (half a second has to pass).
5. Stand next to a data center: your weapons should break it at once (within about 2.5 m).
6. Zipper, whose dodge now stops at 65%, and Tinker with his turrets.

To decide some day, before a public release: the names Gonorrhea and Big Chungus.

---

# Report for version 0.1 (2026-12-30)

**Where:** on `main` since 2026-12-30, and the playable copy is `Dist/Windows`. All checks passed before the last small easing of rounds 18 and 19; after that only the logic check was run.

**Done**
- Everything on the list except item 6, which the owner skipped (ability recharge).
- Asked for along the way: map row on the clanker screen, dodge cap 70, new level up screen, all stats at once on the mystery box screen, choosing 1 of 3 specials after round 10 (no longer in the shop), a picture of its own for every item, richer looks on all maps.
- 11 near-identical items removed, 190 left. The list is under "Visuals" below.
- Speed in one busy round 13: Hellforge 42 -> about 61 to 63 fps, Reactor and Yard 59.

**Failed:** nothing was reverted.

**Update, later on 2026-12-30: harder end and calm rounds.** Rounds now climb steadily up to a tougher boss, with calm rounds at 4, 8, 12 and 16 that pay more bolts. Last bot run, 315 games: 79 / 68 / 36 / 11 / 3% on levels 1 to 5. After it, round 19 was made a little easier, as it ended 10% of the level 1 runs that reached it; that last step only had the quick check. Details under "Later". The balance table and the first point of "Still off" below are from before this.

**Balance** (bot wins, averaged over all clankers)

| Level | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Target | 90% | 60% | 30% | 10% | 5% |
| The full 1,575 games | 89% | 64% | 31% | 20% | 11% |
| After the last changes | 89% | 67% | 32% | 8% | 4% |

The last row is smaller runs: 63 games a level for levels 1 to 3, 126 each for 4 and 5. The full 1,575 were not played again. Every old and new number is in the "Balance log" below.

**Still off**
- The danger is all in rounds 5 to 13. After round 13 hardly any run is lost, on any level: whoever gets that far usually wins. Not changed, because it needs a decision on how hard the end should be.
- Soldier is last: 6 of 15 on level 1, 3 of 15 on level 2, and 1 win in 57 above that. He got a lot more than a slight buff. The bot may be bad at him, so play him before changing him again.
- Big Chungus: 12 of 15 on level 1, 4 of 15 on level 2, 2 of 15 on level 3, none in 6 on each of levels 4 and 5. Good on level 1, still below normal above it.
- Hand weapons beat guns for the bot, which likes to stand close. The weakest guns got a small boost.
- Overflow Valve + Heart-Shaped Engine were weakened a little, but the pair was not tested again by itself.
- The chicken items are hardly ever picked by the bot, so there is no verdict on them.
- The win rates in the strategy guide are from before these changes.

**Not tested:** a real controller, how anything sounds, how the red flash and the Kick Me Sign pulse feel in motion, and whether it is fun. Bots do not play like a person.

**Decisions made:** a controller selects the whole shop card; M changes the map on the keyboard; Never Ending offers the special before its one shop; the achievement Nothing Special is now "win without using your special".

**Playtest first**
1. Soldier on level 1.
2. A run past round 10: the special choice, then whether rounds 14 to 20 feel too easy.
3. With the controller: X on a shop card, Y on the mystery box, X for the map.
4. Sound settings, and the red flash when hit.
5. Big Chungus on levels 1 and 2.

---

# Night of 2026-12-31: menus, Big Chungus, variety and a new guide

- Menus no longer shake, and the weapon box in the shop keeps one size.
- Big Chungus is only offered what helps him. More explosions from Attack Speed was tried (capped at 25% faster) and dropped: 49 of 96 games won with it, 52 without.
- Stronger guns: High Noon, Rail Spike, Loud Neighbour, Boom Kettle, Barcode Zapper, Gamma Gun, The Eruptor. Guns only went from 61 to 64 wins in 120 games on levels 2 and 3, so guns still trail hand weapons.
- Stronger build items: Shared Ammo Belt, Short Fuse, Overflow Valve, A Very Long Story, Dented Lunch Tray.
- Level 5 harder: enemy HP 3.75 -> 4.0, damage 4.25 -> 4.7. Before that it had come out as easy as level 4.
- No new content, on purpose. The one gap found is a clanker built around guns.

| Level | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Target | 90% | 60% | 30% | 10% | 5% |
| Bot wins, 126 games each | 90% | 72% | 40% | 14% | 10% |

Variety: two runs with the same clanker share 37% of weapons and 43% of items. Wins by plan on levels 2 to 4: tank 56, money 52, hand weapons 51, sets 48, no plan 44, damage 42, guns 40, gadgets 35, speed 32%. The best plan differs by clanker.

Still off: Soldier won 5 of 30, none above level 2. Big Chungus won 9 of 30, weak on level 2 in these games (2 of 6) but 20 of 24 in his own test. Levels 2 and 3 are a little easier than the targets.

---

# Balance pass 2 (2026-12-31)

About 1,870 full bot games and 3,930 short trials. The aim: more plans that can win, and clankers and items that differ.

| Level | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Target | 90% | 60% | 30% | 10% | 5% |
| Bot wins | 87% | 65% | 33% | 13% | 8% |

Levels 1, 2 and 5: 63, 185 and 126 games. Levels 3 and 4: 126 games each, after they were made harder once more. Level 2 comes from runs that mostly follow a plan.

Wins by plan on levels 2 and 3, about 40 games each before and 80 after (before -> after, before levels 3 and 4 got their last increase): tank 67 -> 67, money 71 -> 62, hand weapons 60 -> 60, sets 52 -> 56, no plan 40 -> 51, guns 45 -> 47, damage 45 -> 46, gadgets 36 -> 45, speed 45 -> 33 (38 after its boost).

Changes (old -> new)
- Guns, damage: Flame Vent 1.95 -> 2.3 (burn 4 -> 5), Saw Slinger 12.5 -> 14, Scatterpipe 6.2 -> 6.8, Barcode Zapper 5.6 -> 6.1, Curtain Rod Bow 30 -> 32.5, Arc Welder 8.2 -> 8.9, Rivet Gun 12 -> 12.8.
- Gadgets: turret damage 11 -> 13, per round 3.6 -> 4.6; mines per round 7 -> 8.5; orbiting blades per round 5.5 -> 6.5.
- Items: Shared Ammo Belt 4 -> 6, A Very Long Story 1 -> 2, Bottled Tailwind 4 -> 5, Empty Holster 15 -> 25, Kick Me Sign 10 -> 15, Dented Lunch Tray armor 2 -> 3, Jet Kettle armor -2 -> -1, Loose Matches 13 -> 16, Greased Joints dodge 5 -> 6 and speed 3 -> 4, Rocket Skates dodge 5 -> 8 and damage -5 -> -3, Traffic Cone dodge 8 -> 10.
- Level ups: Loose Bearings (dodge) 4 -> 5, Tuned Servos (speed) 5 -> 6, Salvage Permit 4 -> 3.
- Bolts: Piggy Tank 7 -> 6, Scrap Contract 13 -> 11, Tax Refund 6 -> 5.
- Tinker: Max HP 7 -> 4, Armor 2 -> 1 (won 83% after the gadget boost).
- Enemy HP and damage: level 2 1.36/1.45 -> 1.4/1.52, level 3 2.25/2.65 -> 2.5/3.1, level 4 3.1/3.5 -> 3.4/3.95, level 5 3.55/3.95 -> 3.75/4.25.

Still off: Soldier (28%) and Big Chungus (33%) are last on levels 2 and 3. Speed and dodge is the weakest plan for the bot. Guns still trail hand weapons.

---

# Overnight work

Branch: `overnight`, merged into `main`. Started 2026-12-30.
To resume: read this file, then `git log --oneline main..overnight`, and go on with the first unticked item.

## Rules (from the owner's prompt)

- Work through the whole list without stopping to ask: make the sensible choice and log it here.
- Finish and commit current work, then use a new branch. Do not push or merge to main.
- Items in order. After each one: build, test, fix, commit.
- An item that still fails after 3 real attempts: revert it, log why, move on.
- Support controller and keyboard/mouse. Do not break top-down or first person.
- Mark an item done only if it was tested. Say clearly what could not be tested.
- Usage limits may pause the session: keep this file current.
- Save tokens: search instead of reading whole files, do not re-read unchanged files, only errors and short summaries from builds and tests, screenshots only to verify UI changes (several items per picture), test only what a change affects, full regression only at the end, no parallel subagents, no unrelated refactors, no long progress updates.

## Checklist

### Phase 1: controls
- [x] 1. Clanker select screen: X cycles the map. Game mode has no shortcut and must be selected and clicked.
- [x] 2. Shop: on a weapon tile, X locks/unlocks and A buys. Remove the separate hover on the lock button.
- [x] 3. Mystery box: Y recycles the item you receive.

### Phase 2: stats and ability
- [x] 4. Show clearly when a stat is capped (e.g. Harvest at 100%) and warn on shop items that would add more of it.
- [x] 5. Make the stats list scrollable, with a Brotato-style tooltip explaining each stat.
- [-] 6. SKIPPED, the owner said so on 2026-12-30: leave the charge from damage as it is. (Was: Abilities charge over 50 seconds of round time, not from damage. Limit: one use per round. Charge carries over between rounds, so short rounds don't make abilities unusable.)

- [x] 5b. (asked while working) Clanker screen: the map is a row with all 3 maps as buttons, like the other settings.

### Phase 3: UI
- [x] 7. Salvage shop: show the Kick Me Sign "start next round with 1 HP" warning as white text on bright red with a light pulse.
- [x] 8. The round 20 start button after the round 19 shop overflows the screen. Replace the word "Timeout" with the Xbox View button icon (two stacked squares). Keep its current function.
- [x] 9. Win screen: enlarge the items box and fill it with a detailed, scrollable table.
- [x] 10. Red damage effect: subtler overall, brighter as health drops. Flash on hit, with only a faint steady glow at low health.
- [x] 11. Fix Cooper's card, where text overlaps his weapon. Check every character card.
- [x] 12. Make all character and item text fit its container. Check the longest names and descriptions.

### Phase 4: extras
- [x] 13. Add the achievement "My Cock Is Best", unlocked by buying the Golden Cock. (The owner confirmed: exactly My Cock Is Best, no comma in the name.)
- [x] 14. Add audio settings: separate volume and on/off for music and sound effects, saved between sessions.

### Phase 5: balance (only after everything above)
- [x] Check past balance results first. Prioritize new, changed and lightly tested content, especially Soldier and the new ability charge. Only spot-check what is already well tested.
- [x] Run automated games as scripts that write results to a file, and read only the summary. Cover a range of characters, weapons, items and difficulties. Compare win rate, death round, damage and economy.
- [x] Test stacked items and combos. Overflow Valve + Heart-Shaped Engine is known to be too strong.
- [x] For fun: look for dead rounds, unavoidable deaths, useless items and one build always being best.
- [x] Small number changes only; log old value, new value and reason. No item redesigns, no change to overall difficulty targets.
- [x] The owner changed this while the work was going on: do MORE than 3 rounds of tuning, with a few deep runs, as the later rounds matter most. Do not go crazy or waste tokens. Past results still count, so skip what they cover. My limit: 5 or 6 rounds. List anything still off in the report.

### Finish
- [x] Full regression test.
- [x] Short morning report at the top of this file: done, failed, untested, decisions made, balance changes, what to playtest first.

## Log

- The owner agreed to: most bot games on Soldier, abilities as they are and Big Chungus; limit the Overflow Valve + Heart-Shaped Engine combo but keep both items worth buying alone; a check that measures text, shrink or wrap before rewording; M on the keyboard changes the map, like X.
- Phase 1 done and tested in the tour (all checks pass). Choices: a controller now outlines the whole shop card; a card you cannot afford can also be selected, so X can lock it. The mouse still clicks the lock. M on the keyboard changes the map. Take it and Recycle show (A) and (Y).
- Items 4, 5 and 5b were built together, as they share the stats panel and screen code. Tested with the short tour and the rule checks. Caps shown: Harvest, Life Steal, Crit Chance and Enemies explode at 100, Dodge at 60, Speed at +90, Enemy Damage at -75. The list shows the part that counts with a MAX badge; the explanation shows the full number. Warnings are on shop cards, level ups and mystery boxes, also when only a part would count ("Only +5% Dodge would count"). With a controller, go to the stats with the d-pad; the right stick scrolls them while you are on one, otherwise it scrolls the items as before.
- New: `Tools/Test.ps1 -Only quick` is the tour up to the end of the first shop (1 minute instead of 3).
- The owner asked for a dodge cap of about 70 while this was going on. There was one already, at 60, so `MaxDodge` went from 60 to 70. This makes dodge stronger: check it in the balance pass.
- Items 7 to 12 were built together, because one new check covers them all: `Tools/Test.ps1 -Only screens` opens every clanker, item, weapon, special, boss button, mystery box, the last screens and the help, and reports text that is cut off, sticks out, overlaps or is shrunk below 60%.
- Cooper: text that shrinks to fit kept the line spacing of its full size and ran into the weapon. Fixed in `SFit`, so it is fixed everywhere.
- The last screen has the big table after a win and also after a loss. Upgrades are left out, as before.
- Red damage: a hit at full health flashes a third as strong as one near zero; below 30% health a faint, steady glow stays. Checked in pictures, not in motion.
- Sound: On/Off next to each volume. Switching off keeps the volume; pressing - or + switches it back on. Checked that it is saved to disk; I cannot hear it.

Phase 5 log (resume here)
- Targets, from 209 past bot games in the Yard: 95% wins on level 1, 68% on 2, 63% on 3, 24% on 4, 11% on 5.
- Bot round 1 (232 games, `Saved/Playtest/r1.json`, lines in `r1_lines.txt`): Soldier and Big Chungus on levels 1 to 4, and the Valve + Engine combo against each alone. Read it with `python Tools/Playtest.py show Saved/Playtest/r1.json`. Dodge cap is 70 in these.
- Added by the owner during phase 5: the level up screen laid out like Brotato's (wide cards, large Choose buttons, reroll bar below, stats down the right). Written, not built yet: wait until the bot games are done.
- The owner wants to SEE the level up screen once it is built: send the picture with SendUserFile.
- Owner: on the mystery box screen, no scrolling for the stats; spread them out so all show at once.
- Owner, added during phase 5: after beating round 10 a screen opens to pick your special out of 3 random ones. No reroll. Send pictures of the level up AND mystery box screens once built (and this one too).
- And (owner): remove the specials from the shop altogether; the pick screen is the only way to get one.
- Decisions on the special pick: it opens before the level ups and the shop of round 10; Never Ending (no round 10) opens it before its one shop; the achievement Nothing Special was "win without owning a special", which nobody could do any more, so it is now "win without using your special". Level up, mystery box and special screens are WRITTEN, not built, until bot round 1 is done. A copy of the code before the special pick is in Saved/Temp/before_spec.
- OWNER'S NEW BALANCE JOB (replaces "do not change difficulty targets"): after everything else, 5 bot games with each clanker on each difficulty on each map (21 x 5 x 3 x 5 = 1575 games). Win rates averaged over all clankers should be: level 1 90%, level 2 60%, level 3 30%, level 4 10%, level 5 5%. Clankers must NOT all be equally good, and items should be a mix of good, ok and not good. Command: `python Tools/Playtest.py full --plays 5 --maps Yard,Hellforge,Reactor --copies 8 --minutes 200 --out Saved/Playtest/full1.json`. Tune the levels, then repeat (smaller passes in between).
- Owner: Soldier is too weak, give him a SLIGHT buff. Big Chungus should stay slightly overpowered, arguably the best with a good strategy. Clankers should stay uneven.
- Bot round 1 (specials still from the shop, dodge cap 70). Soldier: level 1 1/14, levels 2 to 4 0/14, a third of the average damage. Chungus: 11/14, 5/14, 2/14, 0/14. Gifts on level 3, both/heart/valve/none/other pair: Pip 8 7 8 5 6 of 8, Bulwark 2 2 1 1 1, Chungus 1 1 2 3 1. So the combo helps Pip, not everyone.
- Owner (latest, replaces the earlier line on Chungus): Big Chungus should do really well on level 1 and be about normal on the other levels.
- DONE and checked (screens, quick, ten, never, logic): level up screen, mystery box with all 20 stats, special pick after round 10, specials out of the shop. Pictures sent to the owner. New check `ten` plays through round 10 and picks.
- Balance change 1, Soldier: Max HP 0 -> +8, Armor 0 -> +3, Attack Speed 50 -> 60. Reason: 1 win in 14 on level 1, a third of the usual damage.
- Next: calibration pass, 1 game per clanker, level and map (315 games): Saved/Playtest/cal1.json. Tune the levels to 90/60/30/10/5, repeat, then the full 1575.
- OWNER'S NEW JOB (visuals): give every item a cool picture of its own; remake those too similar or identical. Then review other models and looks for more ways to make the game look better. Keep the PC in mind: goal at least 50 fps on this system (measure with Tools/Speed.ps1 before and after). Do this next to the balance job.
- Owner: if Hellforge runs badly, tone it down very slightly. Under 50 fps is ok there, but never under 40.
- Owner: items that share a picture AND do nearly the same thing: consider removing one of them.

### Visuals (done 2026-12-30)
- Every one of the 190 items has a picture no other item uses. 127 new models in Art/items.py.
- Removed 11 items that shared a picture and did nearly the same as another (the one kept is in brackets): Manhole Cover (Welded Shut), Tea Cosy (Old Blanket), Leaky Fireworks (Gremlin Oil), Cactus Vest (Porcupine Plate), Jitter Juice (Loose Wire), Spring Heels (Oil Can), Brass Knees (Rusty Medal), Alarm Clock (Hot Capacitor), Coffee Can Engine (Adrenaline Pump), Chipped Lens (Second-Hand Eye), Fridge Magnet (Ferrous Heart).
- Larger item pictures with a glow in the color of the rarity in the shop, mystery box and level ups. Small pictures in the items list.
- Game: richer color, shadows tinted per map, a thin light edge on all machines, shiny oil and puddles on the floors.
- Hellforge at round 13: 24.1 ms a frame before (42 fps), 15.8 ms after (63 fps). The floor worked out its cracks 5 times over. Reactor 59 fps, Yard 57 fps (Yard measured before the change).

### Balance log
Round A (cal1, 315 bot games, 1 per clanker/level/map): wins 78 / 63 / 49 / 21 / 13 % on levels 1 to 5. Target 90 / 60 / 30 / 10 / 5. Soldier 0 of 15, Big Chungus 2 of 15, Bulwark 2 of 15.
Tuning 1 (old -> new, why):
- Soldier: Max HP 8->15, Armor 3->5, Life Steal 0->3, Damage 50->60 (never won). Big Chungus: explosion per 1% Damage 3->4 (0 of 12 above level 1).
- Bulwark: Max HP 18->22, Speed -7->-5. Leo: Damage -50->-42 (both near the bottom).
- Glowspitter: damage 2.9->2.4, shoots every 3.02->3.3 s (killed runs in rounds 3 to 5 on the Reactor).
- Level 1 enemies: HP x0.96, damage x0.92. Level 3: HP 1.85->2.0, damage 2.0->2.25. Level 4: 2.4->2.65, 2.7->3.0. Level 5: 2.85->3.15, 3.15->3.5.
- Overflow Valve: +2 Damage per 2 -> per 3 HP regen. Heart-Shaped Engine: +2 Damage per 5 -> per 6 Max HP (strong together, both still worth buying).
Round B (cal2, 315 games): 86 / 68 / 44 / 14 / 3 %. Soldier 2 of 3 on level 1, Big Chungus 3 of 3 on level 1 and one win each on levels 2 and 3.
Tuning 2: level 1 enemies HP 0.96->0.94, damage 0.92->0.90. Level 2: 1.3->1.36, 1.36->1.45. Level 3: 2.0->2.15, 2.25->2.5. Level 4: 2.65->2.7, 3.0->3.05. Level 5: 3.15->3.05, 3.5->3.4. Soldier: Max HP 15->18, Armor 5->6, Life Steal 3->4. Bulwark: Armor 5->7. Dukes: Max HP 13->9 (won over 80% of his games).
Round C: the full 1,575 games the owner asked for (Saved/Playtest/full1.json, seed 9000).
- Now running: full1.json. Next: python Saved/Temp/cal.py and items.py on it, final small tuning, a short check run, all checks, morning report.
Round C result (1,575 games): 89 / 64 / 31 / 20 / 11 %. Best Dukes 76%, Hoarder 73%; worst Big Chungus 24% (11 of 15 on level 1), Soldier 7% (4 of 15 on level 1).
Tuning 3 (old -> new, why):
- Soldier: Max HP 18->25, Armor 6->8, Life Steal 4->5, Damage 60->80 (far last). Big Chungus: explosion 45->50 (stronger on level 1, matters less later).
- Hoarder: Salvage 9->7. Dukes: Damage +3->-3 (both far ahead of the rest).
- Weakest guns up, for every clanker: Rivet Gun damage 10.5->12, Staple Sprayer 3.4->3.8, Arc Welder 7->8.2, Curtain Rod Bow 27->30, Rail Spike 32->35. Strongest hand weapon down: Lava Ladle 24->22.
- Level 4: enemy HP 2.7->2.95, damage 3.05->3.35. Level 5: 3.05->3.35, 3.4->3.75 (twice as many wins as the target).
Round D: a check of tuning 3 (Saved/Playtest/chk1.json, plus Soldier and Big Chungus alone in chk2.json).
Round D (315 + 120 games): 89 / 67 / 32 / 17 / 8 %. Over both runs Soldier won 6 of 15 on level 1, 3 of 15 on level 2, 1 of 15 on level 3; Big Chungus 12, 4 and 0 of 15.
Tuning 4: Big Chungus explosion per 1% Damage 4->5 (0 of 30 on levels 3 to 5). Level 4: HP 2.95->3.1, damage 3.35->3.5. Level 5: 3.35->3.45, 3.75->3.85. Soldier left alone: he is already far above his Brotato numbers, and the bot is not a fair judge of when to stand still.
Round E: levels 4 and 5 again (chk3.json) and Big Chungus on levels 1 to 3 (chk4.json), then the full regression (Saved/test_out.txt).
Round E: level 4 8% and level 5 4% (126 games each). Big Chungus 12, 4 and 2 of 15 on levels 1 to 3. No more tuning.
Full regression after the last number change: ALL CHECKS PASSED.
- Owner: do NOT call the easier rounds 'break rounds' in the game. The label is removed; nothing on screen marks them.

### Later: harder end, calm rounds (owner's request after the report)
- The owner wants rounds to get steadily harder up to 20, with a few calm ones to catch your breath and save up. Win rates are a rough guide only; clankers should differ.
- Calm rounds are 4, 8, 12 and 16: fewer and weaker evil clankers, no elites, mini bosses, rush or falling junk, and each kill pays 1.8x as often. Nothing on screen marks them.
- Moved out of calm rounds: Towmaster (level 2: 8->9, level 4: 8->7), Foreman (level 4: 12->13), the elite of 12 to 11. Round 14 now has an elite.
- Enemy HP x damage per round (1.0 before): 1: 1 x 1, 2: 1 x 1, 3: 1 x 1, 4: 0.85 x 0.8, 5: 0.95 x 0.9, 6: 1 x 1, 7: 0.92 x 0.8, 8: 0.85 x 0.75, 9: 0.9 x 0.73, 10: 0.93 x 0.8, 11: 0.88 x 0.73, 12: 0.85 x 0.75, 13: 1.05 x 1.0, 14: 1.25 x 1.3, 15: 1.45 x 1.55, 16: 1.05 x 0.95, 17: 2.2 x 2.1, 18: 2.6 x 2.4, 19: 3.1 x 2.8, 20: 1.6 x 2.0. The boss is scaled by round 20.
- Curve 1 (252 games, levels 1, 2, 3, 5): 90 / 66 / 31 / 3 %. Curve 2: 88 / 61 / 44 / 11 %. Then rounds 17 to 20 a little harder, level 3 HP 2.15->2.25 and damage 2.5->2.65, level 5 3.45->3.55 and 3.85->3.95.
- Curve 3 (315 games): 79 / 68 / 36 / 11 / 3 %. Full regression: ALL CHECKS PASSED. After it, only numbers changed: round 18 2.6 x 2.4 -> 2.55 x 2.35, round 19 3.1 x 2.8 -> 2.85 x 2.55. Not played again by the bots.
