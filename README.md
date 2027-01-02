# Rise of the Clankers

One small clanker. One very large junkyard.

Rise of the Clankers is an arena survival roguelite made in Unreal Engine 5.9. Fight through 20 timed rounds of evil clankers, spend the bolts they drop in the shop, and destroy or outlast the final boss in round 20. Inspired by the gameplay loop of Brotato, with its own characters, items, art and sound. It is a fan-made project and is not connected to Brotato or its makers.

![The Scrapyard, Hellforge and Reactor Nine](Art/maps.jpg)

## Download and play

**[Download the game for Windows](https://github.com/duelmj/Brotato-2/releases/latest/download/Rise-of-the-Clankers-Setup.exe)** (about 280 MB, for 64-bit Windows 10 and 11)

1. Open the file you downloaded. Your browser may say that it is not often downloaded: choose to keep it.
2. Windows may show a blue window, "Windows protected your PC", because the game is free and not signed by a company. Click **More info**, then **Run anyway**.
3. Click through the setup. It needs no administrator and nothing else installed, and puts an icon on your desktop and in the Start menu.

When a newer version is out, the main menu says so, with a button to this download. Installing it over the old one keeps your progress. To remove the game, use **Installed apps** in the Windows settings.

The game keeps a log of each run, such as what you bought and what hurt you, in `%LOCALAPPDATA%\Scrapheart\Saved\PlayLog`. It stays on your PC and is never sent anywhere. The only time the game goes online is when it starts, to ask GitHub for the number of the newest version.

## Three maps

- **The Scrapyard**: where it all began to rust.
- **Hellforge**: a burning city under an erupting volcano. Fire vents burst from the floor, lava rains down, and fire weapons and items turn up a little more often.
- **Reactor Nine**: a wrecked nuclear plant. Geysers of waste break through the concrete and leave toxic ground behind. Somewhere in its shop there is a nuke launcher.

Hellforge and Reactor Nine each have their own 21 evil clankers and five final bosses, with new looks and new tricks, plus weapons and items found nowhere else. Every map keeps its own records and win badges.

## What is in it

- Play each run in first person or overhead
- 5 specials that charge as you deal damage. After round 10 you choose one of three random ones
- 21 clankers, 35 weapons with 4 tiers each, and 223 items in four rarities. Fewer than half of the items have a drawback
- Melee and ranged weapons in nine sets: hold several from one set and you get its bonus while you do
- Four kinds of damage points next to % Damage: Melee, Ranged, Fire and Engineering. Each weapon uses its own share of them, shown on its card
- Octave can carry 12 weapons, but each one costs some damage and speed
- On every map: 17 kinds of evil clanker, mini bosses and five final bosses, one for each difficulty. In The Scrapyard they are The Compactor, The Carousel, The Dredger, Reactor Rex and The Landlord. Six kinds only join from difficulty 2 on
- Robot chickens that fight by your side. Cooper brings one along, and others can find one in the shop. Items add exploding eggs, fire, laser eyes, a golden chicken that drops bolts and more
- Mini data centers to break for bolts, repair kits and mystery boxes. Evil clankers drop kits and boxes too. Keep the free item in a box, or recycle it for bolts
- Harvest: when a round ends you get this share of the bolts you did not pick up, and the rest is lost. Boxes and kits always come to you
- The shop shows how much damage and how many kills each weapon had in the last round
- Clankers that change the rules: Acres plays in a bigger yard, Sardine in a smaller one, enemies go easier on Leo, Magma Carter leaves burning footprints, Sievert hits harder in a crowd, Soldier can only attack while standing still but hits hard and fast, and Big Chungus cannot hold weapons but explodes whenever he is hurt
- Bolt Bandits: rare thieves that run away with a sack of bolts. Catch one for a big payout
- Turrets that shoot, burn, laser, fire rockets or repair you, a weapon that builds a better kind of turret at each level, and a plunger that leaves mines. They grow with Engineering
- Items that drop mines, circle you with blades, pay interest and more
- Build items that only pay off with the right weapons or stats, and turn up more often when they suit you
- Every hit counts: there is no safe moment after being hit, so one evil clanker is fair and a crowd is deadly
- Level ups from kills: pick one of three small upgrades
- Endless after round 20, and a Never Ending mode with one big shop and one fight
- Five difficulties for the 20 round mode, each with its own records. Harder ones add new enemies, four named mini bosses, falling scrap, end-of-round rushes and a furious boss
- 67 achievements, a win badge for each clanker on each difficulty and map, lifetime stats, and records for each mode and view

## Watch the bot play

On the clanker screen, set **Who plays** to **Good bot** or **Expert bot** and start the run. The bot fights, picks its level ups and shops while you watch. Press **F** (**Y** on a controller) for 1x, 2x or 4x speed, and **Esc** (**Menu**) to pause and see its stats. Runs played by a bot never count towards your records or achievements.

## Strategy guide

Open **Strategy Guide.html** for the best plans for each clanker and difficulty, and every item and weapon ranked by how much it helped in testing. **Playtest Log.csv** lists the runs behind it. Both come from test games of version 0.2, so some advice is a little out of date: weapons that explode, for example, are weaker in 1.0.

## Controls

| Keyboard and mouse | Xbox controller | Action |
|---|---|---|
| WASD | Left stick or d-pad | Move |
| Mouse | Right stick | Aim in first person (guns aim and fire themselves overhead) |
| Shift | X | Turn auto-fire on or off in first person |
| Hold left click | Hold RT | Fire when auto-fire is off |
| Q or right click | Y or RB | Use your special when it is charged |
| Space | A or LB | Jump |
| Esc | Menu | Pause |

These are the normal controls. You can change them all under Settings, Change controls.

In menus, a controller uses the left stick or d-pad to move, A to select and B to go back. On the clanker screen, select a clanker with A or a click first. X (**M** on the keyboard) switches the map. Then **Start run**, Menu or Enter starts the run. In the shop, A buys, X locks or unlocks the card you are on, holding Y (or A on the Reroll button) for a moment rerolls, holding A on a Sell button sells (with the mouse, one click is enough), B opens and closes your items, the right stick or the mouse wheel scrolls the stats and View (the button with two squares) starts the next round. Go to a stat, or point at one, to see what it does. After opening a mystery box, A takes the item and holding Y recycles it. Holding Y also rerolls a level up. On the Help screen, LB and RB switch tabs, and left and right switch the pages inside one. Menu (Esc on the keyboard) pauses everywhere, the shop and level ups included.

You choose the map first, and can still change it on the clanker screen, where you also choose the view. Both stay for the whole run. The Help page in the pause menu lists every weapon, weapon set, item, special and enemy.

The pause menu has a Cheats page: unlimited money and health, rapid fire, any level, any item, every stat and your clanker's level. Enabling cheats means that run no longer counts towards your best rounds or wins. The same goes for continuing after you lose.

## Building it yourself

You need Windows, Unreal Engine 5.9 and Visual Studio 2022 with the C++ tools. The scripts expect Unreal in `%USERPROFILE%\Epic Games\UE_5.9`.

1. `Tools\Build.ps1` compiles the game.
2. `Play Rise of the Clankers.bat` runs it.
3. `Tools\Package.ps1` makes a standalone game in `Dist\Windows`.
4. `Tools\Test.ps1` runs every check.
5. `python Tools\Playtest.py full --plays 4` lets a test player finish hundreds of runs and prints how often each clanker wins on each difficulty.

Balance numbers are in `Config\DefaultGame.ini`, including separate difficulty settings for each view. The code still uses the working title, Scrapheart. [ARCHITECTURE.md](ARCHITECTURE.md) explains how it is built, how to add weapons, items, clankers, enemies and maps, and how to test a change. Models, pictures and sounds are generated by the scripts in `Art`.
