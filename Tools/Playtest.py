"""Plays long lists of runs with the test bot, several copies at once, and saves every result. Build first.

    python Tools/Playtest.py full   --plays 20 [--levels 1,2,3,4,5] [--who Pip,Leo] [--out Saved/Playtest/full.json]
    python Tools/Playtest.py queue  lines.txt --out Saved/Playtest/x.json
    python Tools/Playtest.py show   Saved/Playtest/full.json

A queue line is: tag character level[@map] view round full|expert|aggressive|defensive|trial seed gifts...
Gifts are Item*2, @Stat=5 or #Weapon:Tier*6, and $IronBubble (or $no) for the special after round 10. A plan can follow the player, such as expert:tank, chicken or melee. expert is the balanced one, as in the game. aggressive and defensive have the same skills and shop the same way, but fight closer or keep away.
A trial has no shops or level ups, so it shows what the gifts do.
"""
import argparse, collections, json, os, random, re, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UE = os.path.join(os.environ["USERPROFILE"], "Epic Games", "UE_5.9", "Engine", "Binaries", "Win64", "UnrealEditor-Cmd.exe")
WORK = os.path.join(ROOT, "Saved", "Playtest")
LEVELS = ["Normal", "Loose", "Rust", "Meltdown", "Total"]
FINAL = re.compile(r"BOT FINAL character=(\w+) round=(\d+) won=(\d) level=(\w+) map=(\w+) view=(\w+) tag=(\S+) alive=(\d+) dealt=(\d+) earned=(\d+) \|(.*)")
HURT = re.compile(r"BOT HURT by=(\S+) \|(.*)")
SHOP = re.compile(r"BOT SHOP (\S+) seen=(\d+) bought=(\d+) worth=(-?[\d.]+) rate=(-?[\d.]+)")
BOSS = re.compile(r"BOT BOSS (\w+) lasted=(\d+) angry=(\d) big=(\d)")
PLACE = re.compile(r"BOT PLACE open:(\d+) wall:(\d+) corner:(\d+) died:(\w+)")
BENCH = re.compile(r"BOT BENCH (\d+) (.*)")
ROUND = re.compile(r"BOT ROUND (\d+): (\d+) s, lowest HP (-?\d+)%, took (\d+) of (\d+), killed (\d+), earned \d+, dealt (\d+)")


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
        # A save from an earlier batch would change the games, so every batch starts without one.
        for old in ("", "Backup"):
            save = os.path.join(ROOT, "Saved", "SaveGames", f"ScrapheartBot{name}{n}{old}.sav")
            if os.path.exists(save): os.remove(save)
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
        rounds, bench, by, hurt, bosses, place, died = [], {}, "-", {}, [], [0, 0, 0], "no"
        for line in open(log, encoding="utf-8", errors="replace"):
            if m := ROUND.search(line): rounds.append([int(x) for x in m.groups()])
            elif m := PLACE.search(line): place = [a + int(b) for a, b in zip(place, m.groups())]; died = m[4]
            elif m := BOSS.search(line): bosses.append([m[1], int(m[2]), int(m[3]), int(m[4])])
            elif m := BENCH.search(line): bench[int(m[1])] = {k: int(v) for k, v in (x.split(":") for x in m[2].split())}
            elif m := HURT.search(line): by, hurt = m[1], {k: int(v) for k, v in (x.split(":") for x in m[2].split())}
            elif m := SHOP.search(line):
                s = shop.setdefault(m[1], [0, 0, 0.0, 0.0]); n = int(m[2])
                s[0] += n; s[1] += int(m[3]); s[2] += n * float(m[4]); s[3] += n * float(m[5])
            elif m := FINAL.search(line):
                g = m.groups()
                runs.append(dict(who=g[0], round=int(g[1]), won=int(g[2]), level=LEVELS.index(g[3]) + 1, map=g[4], view=g[5], tag=g[6], alive=int(g[7]), dealt=int(g[8]), earned=int(g[9]), kit=g[10].split(), rounds=rounds, by=by, hurt=hurt, bench=bench, bosses=bosses, place=place, died=died))
                rounds, bench, bosses, place, died = [], {}, [], [0, 0, 0], "no"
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
    styles = sorted({r["tag"] for r in runs} & {"expert", "aggressive", "defensive"})
    if len(styles) > 1:
        print("\nby style      wins   kills a second in rounds 5-9, 10-14, 15-19   health lost a round")
        for s in styles:
            mine = [r for r in runs if r["tag"] == s]; played = [x for r in mine for x in r["rounds"]]
            pace = [[x for x in played if a <= x[0] < a + 5] for a in (5, 10, 15)]
            print(f"{s:<12}{100 * sum(r['won'] for r in mine) / len(mine):5.0f}%   " + "  ".join(f"{sum(x[5] for x in p) / max(1, sum(x[1] for x in p)):5.1f}" for p in pace)
                + f"   {100 * sum(x[3] / max(1, x[4]) for x in played) / max(1, len(played)):5.0f}%")
    spent = [sum(r["place"][k] for r in runs if "place" in r) for k in range(3)]
    if sum(spent):
        fell = collections.Counter(r["died"] for r in runs if not r["won"] and "died" in r)
        print("\ntime in the open / along a wall / in a corner: " + " / ".join(f"{100 * s / sum(spent):.0f}%" for s in spent) + "   losses there: " + " / ".join(str(fell[k]) for k in ("open", "wall", "corner")))
    print("\nseconds until scrapped, middle of those that fell")
    for l in levels:
        for big, label in ((0, "mini bosses"), (1, "final boss")):
            t = sorted(b[1] for r in runs if r["level"] == l for b in r.get("bosses", []) if b[3] == big)
            if t: print(f"level {l} {label:<12} {t[len(t) // 2]:>4} s   a quarter under {t[len(t) // 4]} s   ({len(t)})")
    for l in levels:
        lost = collections.Counter(r["round"] for r in runs if r["level"] == l and not r["won"])
        print(f"level {l} losses by round: " + " ".join(f"{k}:{lost[k]}" for k in sorted(lost)))


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("mode", choices=["full", "queue", "show"]); a.add_argument("file", nargs="?")
    a.add_argument("--plays", type=int, default=21); a.add_argument("--levels", default="1,2,3,4,5"); a.add_argument("--who", default=""); a.add_argument("--maps", default="Yard")
    a.add_argument("--expert", type=int, default=2, help="from this level on, a very experienced player takes over. Below it the plain bot stands in for a newer player")
    a.add_argument("--styles", default="expert,aggressive,defensive", help="how the expert fights. The plays are shared out between them, with the same seeds for each")
    a.add_argument("--port", type=int, default=8100, help="another one for a second batch at the same time")
    a.add_argument("--copies", type=int, default=8); a.add_argument("--minutes", type=float, default=120); a.add_argument("--seed", type=int, default=1000); a.add_argument("--out", default="")
    o = a.parse_args()
    if o.mode == "show":
        all_runs = json.load(open(o.file))
        for m in sorted({r.get("map", "Yard") for r in all_runs}): print("\n=== " + m); show([r for r in all_runs if r.get("map", "Yard") == m])
        sys.exit()
    if o.mode == "queue": lines = [l.strip() for l in open(o.file) if l.strip()]
    else:
        styles = o.styles.split(",")
        k = len(styles)
        # On level 1 a plain bot can stand in for a beginner. Otherwise every seed is played once in each style.
        def who_plays(level, n): return (styles[n % k], n // k) if level >= o.expert else ("full", n)
        lines = []
        for w in (o.who.split(",") if o.who else characters()):
            for l in o.levels.split(","):
                for m in o.maps.split(","):
                    for n in range(o.plays):
                        style, game = who_plays(int(l), n)
                        lines.append(f"{style} {w} {l}@{m} {'first' if game % 5 == 4 else 'top'} 1 {style} {o.seed + game}")
    start = time.time()
    name = os.path.splitext(os.path.basename(o.out or "run"))[0]
    runs = play(lines, o.copies, o.minutes, name, o.port)
    json.dump(runs, open(o.out or os.path.join(WORK, "run.json"), "w"))
    print(f"took {(time.time() - start) / 60:.1f} minutes")
    if o.mode == "full":
        for m in o.maps.split(","): print("\n=== " + m); show([r for r in runs if r["map"] == m])
