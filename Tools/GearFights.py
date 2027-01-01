"""Writes the lists of short fights that grade every item and weapon for the guide. Equal starting kits, the same seeds for all.

    python Tools/GearFights.py Saved/gear.txt Saved/mapgear.txt [fights per clanker, normally 3]
    python Tools/Playtest.py queue Saved/gear.txt --out Saved/Guide/gear.json      (the same for mapgear)

An item made for a build is tried in that build too (ctx_...), next to the same build without it.
"""
import os, random, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = open(os.path.join(ROOT, "Config", "DefaultGame.ini"), encoding="utf-8").read()
rows = lambda k: {re.search(r'Id="(\w+)"', l)[1]: l for l in re.findall(rf"^\+{k}=.*$", T, re.M)}
ITEMS, GUNS = rows("Items"), rows("Weapons")
where = lambda l: (re.search(r'[(,]Map="?(\w+)', l) or [0, ""])[1]
WHO = "Pip Bulwark Zipper Hoarder Magpie Gambit Matchbox Acres Leo Tallow Fuse Sardine".split()
EACH = int(sys.argv[3]) if len(sys.argv) > 3 else 3
START, LEVEL = 7, 2
plain = {k: l for k, l in GUNS.items() if not where(l) and k != "NukeLauncher" and "MaxShopTier=0" not in l}
def of(stat): return [k for k, l in plain.items() if f"Stat={stat}," in (re.search(r"Shares=\((.*?\))\)", l) or [0, ""])[1] + ","]
KINDS = {s: of(s) for s in ("Melee", "Ranged", "Fire", "Engineering")}
EXTRA = {"base": "", "Melee": "@Melee=8", "Ranged": "@Ranged=8", "Fire": "@Fire=8", "Engineering": "@Engineering=10 PocketTurret*2", "chick": "RoboChicken*3", "Crit": "@CritChance=20", "Explosive": "@Explosive=25 @Volatile=10", "Dodge": "@Dodge=25", "Sustain": "@MaxHP=30 @Regen=6"}


def kit(who, n, build):
    """The same clanker and fight number always gets the same kit."""
    r = random.Random(f"{who}{n}{build if build in KINDS else ''}")
    pool = KINDS.get(build) or [r.choice(KINDS["Melee"]) for _ in range(2)] + [r.choice(KINDS["Ranged"]) for _ in range(2)]
    guns = [r.choice(pool) for _ in range(2)]; tiers = r.choice([(3, 2, 1, 1), (2, 2, 2, 1), (3, 1, 2, 1)])
    stats = f"@MaxHP={r.randint(8, 20)} @Armor={r.randint(3, 7)} @Damage={r.randint(5, 20)} @AttackSpeed={r.randint(5, 20)} @Regen={r.randint(2, 6)} @Dodge={r.randint(0, 10)}"
    return " ".join(f"#{g}:{t}" for g, t in zip((guns * 2)[:4], tiers)) + f" {stats} {EXTRA[build]}".rstrip()


def fights(tag, build, add="", place=""):
    for who in WHO:
        for n in range(EACH):
            yield f"{tag} {who} {LEVEL}{'@' + place if place else ''} top {START} trial {1000 + 37 * n} {kit(who, n, build)} {add}".rstrip()


def builds(line):
    """The builds an item is made for, judged by what it gives or needs."""
    out = [b for b in ("Melee", "Ranged", "Fire", "Engineering") if re.search(rf"Stat={b},Amount=\d", line)]
    if "bNeedsChicken" in line: return ["chick"]
    for b, words in (("Engineering", r"Perk=(Turret|Mines|TrapPower|ServerTurret|\w*Sentry)"), ("Fire", "Perk=(Ignite|BurnPower)"), ("Crit", r"Stat=CritChance,Amount=\d|CritBlast"), ("Explosive", r"Stat=(Explosive|Volatile),Amount=\d|Perk=(BlastPower|CritBlast)"), ("Dodge", "Stat=Dodge,Amount=\\d|FromStat=Dodge"), ("Sustain", "FromStat=MaxHP|FromStat=Regen")):
        if re.search(words, line) and b not in out: out.append(b)
    return out[:2]


main, maps, refs = [], [], set()
for i, line in ITEMS.items():
    if where(line):
        m = where(line); maps += fights(f"i|{i}|base_{m}", "base", i, m); continue
    need = builds(line)
    if need != ["chick"]: main += fights(f"i|{i}|base", "base", i)
    for b in need: refs.add(b); main += fights(f"i|{i}|ctx_{b}", b, i)
main += [x for n in range(2) for x in fights("base", "base")] + [x for b in sorted(refs) for x in fights(f"ctx_{b}", b)]
FIVE = lambda g: f"#{g}:2*5"
def gun(tag, g, place=""):
    for who in WHO:
        for n in range(EACH):
            k = re.sub(r"#\S+ ?", "", kit(who, n, "base")); yield f"{tag} {who} {LEVEL}{'@' + place if place else ''} top {START} trial {1000 + 37 * n} {FIVE(g)} {k}"
for g in plain: main += gun(f"w_{g}", g)
for m in ("Hellforge", "Reactor"):
    maps += fights(f"base_{m}", "base", place=m)
    for g in [k for k, l in GUNS.items() if where(l) == m] + ["RivetGun", "RedHotPoker", "ArcWelder", "Sledge", "HighNoon", "BoomKettle"]: maps += gun(f"w|{g}|{m}", g, m)
for path, lines in zip(sys.argv[1:3], (main, maps)): open(path, "w", newline="\n").write("\n".join(lines)); print(path, len(lines), "fights")
print({k: len(v) for k, v in KINDS.items()})
