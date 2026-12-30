# Overnight work

Branch: `overnight` (not pushed, not merged). Started 2026-12-30.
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
- [ ] Check past balance results first. Prioritize new, changed and lightly tested content, especially Soldier and the new ability charge. Only spot-check what is already well tested.
- [ ] Run automated games as scripts that write results to a file, and read only the summary. Cover a range of characters, weapons, items and difficulties. Compare win rate, death round, damage and economy.
- [ ] Test stacked items and combos. Overflow Valve + Heart-Shaped Engine is known to be too strong.
- [ ] For fun: look for dead rounds, unavoidable deaths, useless items and one build always being best.
- [ ] Small number changes only; log old value, new value and reason. No item redesigns, no change to overall difficulty targets.
- [ ] The owner changed this while the work was going on: do MORE than 3 rounds of tuning, with a few deep runs, as the later rounds matter most. Do not go crazy or waste tokens. Past results still count, so skip what they cover. My limit: 5 or 6 rounds. List anything still off in the report.

### Finish
- [ ] Full regression test.
- [ ] Short morning report at the top of this file: done, failed, untested, decisions made, balance changes, what to playtest first.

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
