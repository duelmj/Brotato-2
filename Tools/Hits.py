"""Prints the worst single hit of each round and level after armor, as a share of the health of a normal build.
    python Tools/Hits.py [--hp 1.0] [--armor 1.0] [--map Yard]
Ordinary evil clankers should take about 15 to 25% and big ones 35 to 45%, a little more on level 5."""
import argparse
import re

INI = "Config/DefaultGame.ini"
# What a good health build has at the start of a round, from bot games: round, max health, armor.
BUILD = ((1, 26, 1), (5, 45, 6), (10, 76, 13), (14, 100, 20), (17, 122, 25), (20, 140, 29))
BIG = {"Slab", "Rammer", "Lobber", "Ticker", "Bouncer", "Longshot", "Slinker", "Hatchback", "Nester", "Pinball"}


def rows(text, kind): return re.findall(r"^\+" + kind + r"=\((.*)\)\s*$", text, re.M)


def num(line, key, other=1.0):
    m = re.search(r"(?:^|[,(])" + key + r"=(-?[\d.]+)", line)
    return float(m.group(1)) if m else other


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--hp", type=float, default=1); a.add_argument("--armor", type=float, default=1); a.add_argument("--map", default="Yard")
    o = a.parse_args()
    t = open(INI, encoding="utf-8").read()
    one = lambda k: float(re.search(r"^" + k + r"=([\d.-]+)", t, re.M).group(1))
    foes = {re.search(r'Id="(\w+)"', l).group(1): l for l in rows(t, "Enemies")}
    swaps = {}
    for l in rows(t, "Maps"):
        if f'Id="{o.map}"' in l: swaps = dict(re.findall(r'From="(\w+)",To="(\w+)"', l))
    rounds, levels = rows(t, "Rounds"), rows(t, "DifficultyLevels")
    half, grow, late, start, full = one("ArmorHalfPoint"), one("EnemyDamageGrowth"), one("LateDamageGrowth"), one("LateFromRound"), one("DifficultyFullRound")
    ease0 = one("DifficultyEaseStart")
    print("round  health armor" + "".join(f"{'level ' + str(i + 1) + ': small, big':>28}" for i in range(len(levels))))
    for r, line in enumerate(rounds[:-1], 1):
        lo = max(b for b in BUILD if b[0] <= r); hi = min(b for b in BUILD if b[0] >= r)
        k = 0 if hi == lo else (r - lo[0]) / (hi[0] - lo[0])
        hp, armor = (lo[1] + k * (hi[1] - lo[1])) * o.hp, (lo[2] + k * (hi[2] - lo[2])) * o.armor
        cells = ""
        for level in levels:
            mult = 1 + (num(level, "EnemyDamage") - 1) * (ease0 + (1 - ease0) * min(1, (r - 1) / (full - 1)))
            names = set(re.findall(r'"(\w+)"', re.search(r"Enemies=\((\".*?)\)", line).group(1)))
            names |= {n for f, n in re.findall(r'FromRound=(\d+),Enemy="(\w+)"', level) if int(f) <= r}
            worst = {False: (0, ""), True: (0, "")}
            for n in names:
                e = foes[swaps.get(n, n)]
                hit = (num(e, "Damage") + num(e, "DamagePerRound") * (r - 1)) * (1 + grow) ** (r - 1) * (1 + late) ** max(0, r - start) * num(line, "EnemyDamage") * mult
                part = round(hit * half / (half + armor)) / hp
                worst[n in BIG] = max(worst[n in BIG], (part, n))
            cells += f"{worst[False][0]:>10.0%} {worst[True][0]:>4.0%} {worst[True][1][:10]:>11}"
        print(f"{r:>5} {hp:>7.0f} {armor:>5.0f}" + cells + ("   calm" if "bBreak" in line else ""))


main()
