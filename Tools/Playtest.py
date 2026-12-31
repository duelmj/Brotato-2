"""Plays long lists of runs with the test bot, several copies at once, and saves every result. Build first.

    python Tools/Playtest.py full   --plays 20 [--levels 1,2,3,4,5] [--who Pip,Leo] [--out Saved/Playtest/full.json]
    python Tools/Playtest.py queue  lines.txt --out Saved/Playtest/x.json
    python Tools/Playtest.py show   Saved/Playtest/full.json

A queue line is: tag character level[@map] view round full|expert|trial seed gifts...
Gifts are Item*2, @Stat=5 or #Weapon:Tier*6. A trial has no shops or level ups, so it shows what the gifts do.
"""
import argparse, collections, json, os, random, re, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UE = os.path.join(os.environ["USERPROFILE"], "Epic Games", "UE_5.9", "Engine", "Binaries", "Win64", "UnrealEditor-Cmd.exe")
WORK = os.path.join(ROOT, "Saved", "Playtest")
LEVELS = ["Normal", "Loose", "Rust", "Meltdown", "Total"]
FINAL = re.compile(r"BOT FINAL character=(\w+) round=(\d+) won=(\d) level=(\w+) map=(\w+) view=(\w+) tag=(\S+) alive=(\d+) dealt=(\d+) earned=(\d+) \|(.*)")
HURT = re.compile(r"BOT HURT by=(\S+) \|(.*)")
SHOP = re.compile(r"BOT SHOP (\S+) seen=(\d+) bought=(\d+) worth=(-?[\d.]+) rate=(-?[\d.]+)")
BENCH = re.compile(r"BOT BENCH (\d+) (.*)")
ROUND = re.compile(r"BOT ROUND (\d+): (\d+) s, lowest HP (-?\d+)%, took (\d+) of (\d+)")


def characters():
    text = open(os.path.join(ROOT, "Config", "DefaultGame.ini"), encoding="utf-8").read()
    return re.findall(r'^\+Characters=\(Id="(\w+)"', text, re.M)


def play(lines, copies, minutes, name, port=8100):
    """Shares the lines out between copies of the game and returns one record per finished run."""
    os.makedirs(WORK, exist_ok=True)
    random.Random(1).shuffle(lines)
    jobs = []
    for n in range(min(copies, len(lines))):
        queue, log = (os.path.join(WORK, f"{name}{n}.{e}") for e in ("txt", "log"))
        open(queue, "w").write("\n".join(lines[n::copies]))
        if os.path.exists(log): os.remove(log)
        # No graphics or sound, and time moves as fast as the processor allows in exact 1/30 second steps.
        jobs.append((log, subprocess.Popen(f'"{UE}" "{ROOT}\\Scrapheart.uproject" -game -nullrhi -windowed -ResX=1280 -ResY=720 -benchmark -fps=30 -ScrapBot '
            f'-ScrapBotQueue="{queue}" -ScrapBotSlot={name}{n} -unattended -nosplash -nosound -ModelContextProtocolPort={port + n} -abslog="{log}"',
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=0x4000)))  # below normal priority
    end = time.time() + minutes * 60
    for log, p in jobs:
        try: p.wait(max(1, end - time.time()))
        except subprocess.TimeoutExpired: p.kill(); print("stopped at the time limit:", os.path.basename(log))
    runs, bad, shop = [], collections.Counter(), {}
    for log, _ in jobs:
        rounds, bench, by, hurt = [], {}, "-", {}
        for line in open(log, encoding="utf-8", errors="replace"):
            if m := ROUND.search(line): rounds.append([int(x) for x in m.groups()])
            elif m := BENCH.search(line): bench[int(m[1])] = {k: int(v) for k, v in (x.split(":") for x in m[2].split())}
            elif m := HURT.search(line): by, hurt = m[1], {k: int(v) for k, v in (x.split(":") for x in m[2].split())}
            elif m := SHOP.search(line):
                s = shop.setdefault(m[1], [0, 0, 0.0, 0.0]); n = int(m[2])
                s[0] += n; s[1] += int(m[3]); s[2] += n * float(m[4]); s[3] += n * float(m[5])
            elif m := FINAL.search(line):
                g = m.groups()
                runs.append(dict(who=g[0], round=int(g[1]), won=int(g[2]), level=LEVELS.index(g[3]) + 1, map=g[4], view=g[5], tag=g[6], alive=int(g[7]), dealt=int(g[8]), earned=int(g[9]), kit=g[10].split(), rounds=rounds, by=by, hurt=hurt, bench=bench))
                rounds, bench = [], {}
            elif re.search(r"BOT FAIL|TIMEOUT|Fatal error|Ensure condition", line): bad[line.split("Display:")[-1].strip()[:140]] += 1
    print(f"{len(runs)} of {len(lines)} runs finished")
    for what, times in bad.most_common(8): print(f"  PROBLEM x{times}: {what}")
    if shop: json.dump(shop, open(os.path.join(WORK, name + "_shop.json"), "w"))
    return runs


def show(runs):
    levels = sorted({r["level"] for r in runs})
    print("wins / plays" + "".join(f"{'level ' + str(l):>10}" for l in levels) + "   all   typical last round")
    for who in characters():
        mine = [r for r in runs if r["who"] == who]
        if not mine: continue
        cells = "".join(f"{sum(r['won'] for r in mine if r['level'] == l):>6}/{sum(r['level'] == l for r in mine):<3}" for l in levels)
        ends = [sorted(r["round"] for r in mine if r["level"] == l) for l in levels]
        print(f"{who:<12}{cells} {100 * sum(r['won'] for r in mine) / len(mine):4.0f}%   " + " ".join(str(e[len(e) // 2]) if e else "-" for e in ends))
    for label, pick in (("ALL", lambda r: True), ("first person", lambda r: r["view"] == "first"), ("overhead", lambda r: r["view"] == "top")):
        some = [r for r in runs if pick(r)]
        print(f"{label:<12}" + "".join(f"{100 * sum(r['won'] for r in some if r['level'] == l) / max(1, sum(r['level'] == l for r in some)):>9.0f}%" for l in levels))
    for l in levels:
        lost = collections.Counter(r["round"] for r in runs if r["level"] == l and not r["won"])
        print(f"level {l} losses by round: " + " ".join(f"{k}:{lost[k]}" for k in sorted(lost)))


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("mode", choices=["full", "queue", "show"]); a.add_argument("file", nargs="?")
    a.add_argument("--plays", type=int, default=20); a.add_argument("--levels", default="1,2,3,4,5"); a.add_argument("--who", default=""); a.add_argument("--maps", default="Yard")
    a.add_argument("--expert", type=int, default=3, help="from this level on, a very experienced player takes over")
    a.add_argument("--port", type=int, default=8100, help="another one for a second batch at the same time")
    a.add_argument("--copies", type=int, default=10); a.add_argument("--minutes", type=float, default=120); a.add_argument("--seed", type=int, default=1000); a.add_argument("--out", default="")
    o = a.parse_args()
    if o.mode == "show":
        all_runs = json.load(open(o.file))
        for m in sorted({r.get("map", "Yard") for r in all_runs}): print("\n=== " + m); show([r for r in all_runs if r.get("map", "Yard") == m])
        sys.exit()
    if o.mode == "queue": lines = [l.strip() for l in open(o.file) if l.strip()]
    else: lines = [f"full {w} {l}@{m} {'first' if n % 5 == 4 else 'top'} 1 {'expert' if int(l) >= o.expert else 'full'} {o.seed + n}" for w in (o.who.split(",") if o.who else characters()) for l in o.levels.split(",") for m in o.maps.split(",") for n in range(o.plays)]
    start = time.time()
    name = os.path.splitext(os.path.basename(o.out or "run"))[0]
    runs = play(lines, o.copies, o.minutes, name, o.port)
    json.dump(runs, open(o.out or os.path.join(WORK, "run.json"), "w"))
    print(f"took {(time.time() - start) / 60:.1f} minutes")
    if o.mode == "full":
        for m in o.maps.split(","): print("\n=== " + m); show([r for r in runs if r["map"] == m])
