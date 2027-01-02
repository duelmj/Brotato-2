"""Works out what a winning build has in each round, for the marks in the stats panel, and writes it into Config/DefaultGame.ini.
    python Tools/Goals.py <folder with plays.json and plans.json> [--show]
Low and High are the middle half of all bot games that were won: a quarter had less than Low, a quarter more than High."""
import json, os, re, sys
from statistics import quantiles

INI = "Config/DefaultGame.ini"
# Only what every build needs. How much Melee, Luck or Range is right depends on the build, so they get no mark.
STATS = ("MaxHP", "Armor", "Dodge", "Regen", "LifeSteal", "Damage", "AttackSpeed", "CritChance")
runs = []
for name in ("plays.json", "plans.json"):
    data = json.load(open(os.path.join(sys.argv[1], name), encoding="utf-8"))
    runs += data.get("runs", data) if isinstance(data, dict) else data
# Big Chungus fights without weapons and would pull everything his way.
runs = [r for r in runs if r["won"] and r["who"] != "Chungus" and r.get("bench")]
lines = []
for stat in STATS:
    low, high = [], []
    for n in range(1, 21):
        q = quantiles([r["bench"][str(n)][stat] for r in runs if str(n) in r["bench"]], n=4)
        # They only go up, so that luck in one round does not show.
        low.append(max([0, round(q[0])] + low)); high.append(max([0, round(q[2])] + high))
    lines.append("+StatGoals=(Stat=%s,Low=(%s),High=(%s))" % (stat, ",".join(map(str, low)), ",".join(map(str, high))))
print(len(runs), "won games\n" + "\n".join(lines))
if "--show" not in sys.argv:
    text = open(INI, encoding="utf-8", newline="").read()
    end = "\r\n" if "\r\n" in text else "\n"
    new, n = re.subn(r"(?:^\+StatGoals=.*\r?\n)+", lambda m: end.join(lines) + end, text, flags=re.M)
    if n != 1: sys.exit("StatGoals not found in " + INI)
    open(INI, "w", encoding="utf-8", newline="").write(new)
