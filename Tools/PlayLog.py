"""Reads the play logs the game writes and shows how the runs went.

    python Tools/PlayLog.py                 one line per run, then what the runs have in common
    python Tools/PlayLog.py --run last      everything about one run: "last", or part of its file name
    python Tools/PlayLog.py --since 2026-12-29   only runs from this day on
    python Tools/PlayLog.py --bots --check  check the logs of the test bots

The owner's logs are in %LOCALAPPDATA%/Scrapheart/Saved/PlayLog. Runs a bot played are left out unless --watched is given.
"""
import argparse, collections, glob, json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MINE = os.path.join(os.environ["LOCALAPPDATA"], "Scrapheart", "Saved", "PlayLog")
BOTS = os.path.join(ROOT, "Saved", "PlayLogBot")


def load(path):
    events = [json.loads(l) for l in open(path, encoding="utf-8") if l.strip()]
    run = dict(name=os.path.basename(path)[:-6], start=events[0], events=events, rounds=[], shops=[], ends=[], paused=0.0, picks=[], boxes=[], cheats=False, continued=0)
    fight, shop, build, paused_at, speed = None, None, None, None, 1
    changed = collections.Counter() # what changed in the build since the last round
    for e in events:
        kind = e["e"]
        # A pause also ends when the game moves on, as after Restart.
        if paused_at is not None and kind not in ("pause", "s", "hit"):
            run["paused"] += e["t"] - paused_at; paused_at = None
        if kind in ("buy", "sell", "combine", "level_up"): changed[kind] += 1
        if kind == "pause": paused_at = e["t"]
        elif kind == "build": build = e
        elif kind == "round":
            if shop: shop["seconds"] = e["t"] - shop["t"]; shop = None
            fight = dict(e, samples=[], hit_list=[], build=build, specials=0, end=None, speeds=collections.Counter(), again=run["continued"], changed=changed); run["rounds"].append(fight)
            changed = collections.Counter()
        elif kind == "speed": speed = e["x"]
        elif kind == "s" and fight: fight["samples"].append(e); fight["speeds"][speed] += 1; fight["last_speed"] = speed
        elif kind == "hit" and fight: fight["hit_list"].append(e)
        elif kind == "special" and fight: fight["specials"] += 1
        elif kind == "round_end" and fight: fight["end"] = e
        elif kind == "shelf":
            if not shop: shop = dict(t=e["t"], round=e["round"], bolts=e["bolts"], shelves=[], did=[], seconds=0); run["shops"].append(shop)
            shop["shelves"].append(e)
        elif kind in ("buy", "sell", "combine", "reroll", "lock", "unlock", "too_dear", "no_room") and shop: shop["did"].append(e)
        elif kind == "level_up": run["picks"].append(e)
        elif kind == "box": run["boxes"].append(e)
        elif kind == "end": run["ends"].append(dict(e, build=build))
        elif kind == "cheats": run["cheats"] = True
        elif kind == "continue": run["continued"] += 1; changed = collections.Counter()
    return run


def result(run):
    """The first ending counts. What follows a win is endless, and what follows a loss was continued."""
    return run["ends"][0]["result"] if run["ends"] else "unfinished"


def version(run):
    """Logs name their version from 0.2 on. The copy called 0.1 was put in place on 2026-12-31 at 6:03. 0.2.1 was first called 0.21."""
    s = run["start"]
    if s.get("version") == "0.21": return "0.2.1"
    return s.get("version") or ("0.1" if s["date"] >= "2026-12-31 06:03" else "older")


def speeds(r):
    """How much of a round was played at which speed, such as 4x 80%, 1x 20%."""
    return ", ".join(f"{x:g}x" + (f" {pct(n, sum(r['speeds'].values()))}" if len(r["speeds"]) > 1 else "") for x, n in r["speeds"].most_common()) or "-"


def retries(run):
    """Every lost round that was played again after Continue: was it the speed, or the round?"""
    out = []
    for a, b in zip(run["rounds"], run["rounds"][1:]):
        if b["again"] > a["again"] and a["end"] and b["end"]:
            out.append(f"round {a['round']}: died at {a.get('last_speed', 1):g}x after {a['end']['seconds']:.0f} s, then {b['end']['how']} at {speeds(b)}" + (f" after {b['end']['seconds']:.0f} s" if b["end"]["how"] == "died" else f" with lowest HP {100 * b['end']['lowest']:.0f}%")
                       + (" (same build)" if not b["changed"] else " (NOT the same build: " + ", ".join(f"{n} {k.replace('_', ' ')}" for k, n in b["changed"].items()) + ")"))
    return out


def last_round(run): return run["ends"][0]["round"] if run["ends"] else max((r["round"] for r in run["rounds"]), default=0)
def cards(shelf): return {(c[1], c[2]) for c in shelf["cards"]}
def top(counts, n=6): return ", ".join(f"{k} {v:.0f}" for k, v in collections.Counter(counts).most_common(n)) or "-"
def guns(build): return " ".join(f"{w[0]}{w[1]}" for w in build["weapons"]) or "none"
def pct(a, b): return f"{100 * a / b:.0f}%" if b else "-"


def kept_bolts(run):
    """Up to version 0.1, a lost try kept its bolts when the round was played again, so later rounds were richer than normal."""
    if version(run) not in ("older", "0.1"): return 0
    lost = total = 0
    for e in run["events"]:
        if e["e"] == "round_end": lost = e["earned"] if e["how"] == "died" else 0
        elif e["e"] == "continue": total += lost; lost = 0
    return total


def line(run):
    s = run["start"]; r = result(run); e = run["ends"][0] if run["ends"] else {}
    extra = (" CHEATS" if run["cheats"] else "") + (f" continued x{run['continued']}" if run["continued"] else "") + (f" (+{kept_bolts(run)} bolts from lost tries)" if kept_bolts(run) else "") + (" bot" if s["watched"] else "")
    return f"{run['name']}  version {version(run)}  level {s['levelIndex']} {s['map']} {s['view']} {s['mode']}: {r} in round {last_round(run)}" + (f" by {e['by']}" if e.get("by") else "") + f", {run['events'][-1]['t'] / 60:.0f} min{extra}"


def one(run):
    print(line(run)); print(f"paused {run['paused']:.0f} s\n")
    shops = collections.defaultdict(list)
    for s in run["shops"]: shops[s["round"]].append(s)
    for r in run["rounds"]:
        e = r["end"]
        if not e: print(f"ROUND {r['round']}: no end was written (crash or still playing)"); continue
        n = max(1, len(r["samples"])); b = r["build"]
        print(f"ROUND {r['round']}{' endless' if r['endless'] else ''}: {e['how']} after {e['seconds']:.0f} s, lowest HP {100 * e['lowest']:.0f}% of {e['maxhp']}, {e['hits']} hits, kills {e['kills']}, earned {e['earned']}, bolts left {e['left']} (harvested {e['harvested']})")
        print(f"   guns  " + (", ".join(f"{w[0]}{w[1]} {pct(w[2], e['dealt'])}" for w in e["weapons"]) or "none") + f", other {pct(e['other'][0], e['dealt'])}   damage {e['dealt']}")
        # How the round was played: a defensive round has few kills a second and many left alive.
        left = r["samples"][-1]["n"] if r["samples"] else 0
        print(f"   pace  {e['kills'] / max(1, e['seconds']):.1f} kills a second, {e['dealt'] / max(1, e['seconds']):.0f} damage a second, {e['dealt'] / max(1, e['kills']):.0f} damage a kill, {left} still alive at the end, moving {pct(n - sum(s['still'] for s in r['samples']), n)}")
        print(f"   hurt  {top(e['hurt'])}   standing still {pct(sum(s['still'] for s in r['samples']), n)}, near {sum(s['near'] for s in r['samples']) / n:.1f} on average, most enemies {e['most_enemies']}, specials {r['specials']}")
        print(f"   speed {e['frame_ms']} ms a frame, worst {e['worst_ms']} ms, {e['slow_frames']} slow frames, {'controller' if e['pad'] else 'keyboard'}, played at {speeds(r)}{', after a continue' if r['again'] else ''}")
        print(f"   stats {' '.join(f'{k}:{v:g}' for k, v in b['stats'].items())}")
        for s in shops.pop(r["round"], []):
            print(f"  SHOP {s['bolts']} bolts, {s['seconds']:.0f} s, {len(s['shelves']) - 1} rerolls")
            for d in s["did"]: print("     " + d["e"] + " " + " ".join(f"{k}={v}" for k, v in d.items() if k not in ("t", "e")))
            bought = {(d["id"], d["tier"]) for d in s["did"] if d["e"] == "buy"}
            passed = {c for shelf in s["shelves"] for c in cards(shelf)} - bought
            print("     passed over: " + ", ".join(f"{i}{t}" for i, t in sorted(passed)))
    print("\nlevel ups: " + ", ".join(f"{p['choices'][p['pick']][0]} {p['choices'][p['pick']][1]}" for p in run["picks"]))
    print("boxes: " + (", ".join(b["id"] + (" kept" if b["keep"] else " recycled") for b in run["boxes"]) or "-"))
    for e in run["ends"]: print(f"END {e['result']} round {e['round']}  guns {guns(e['build'])}  items {top(e['build']['items'], 60)}")


def together(runs):
    done = [r for r in runs if result(r) in ("won", "died")]
    print(f"\n{len(runs)} runs, {len(done)} played to an end, {sum(result(r) == 'won' for r in done)} won")
    for what, key in (("clanker", "who"), ("level", "levelIndex"), ("map", "map"), ("view", "view"), ("version", None)):
        groups = collections.defaultdict(list)
        for r in done: groups[r["start"][key] if key else version(r)].append(r)
        print(f"by {what}: " + "; ".join(f"{k} {sum(result(r) == 'won' for r in g)}/{len(g)} won, round {sum(map(last_round, g)) / len(g):.1f} on average" for k, g in sorted(groups.items(), key=lambda x: str(x[0]))))
    print("killed by: " + top(collections.Counter(r["ends"][0]["by"] for r in done if result(r) == "died")))
    print("quit in round: " + top(collections.Counter(str(last_round(r)) for r in runs if result(r) == "quit")))
    again = [(run["name"], t) for run in runs for t in retries(run)]
    if again: print("played again after dying:\n" + "\n".join(f"  {n} {t}" for n, t in again))
    hurt, dealt, by_round = collections.Counter(), collections.Counter(), collections.defaultdict(list)
    for run in runs:
        for r in run["rounds"]:
            if not (e := r["end"]): continue
            hurt.update(e["hurt"])
            for w in e["weapons"]: dealt[w[0]] += w[2]
            dealt["(other)"] += e["other"][0]
            if not r["endless"]: by_round[r["round"]].append(e)
    print("damage taken from: " + top(hurt, 12)); print("damage dealt by: " + top(dealt, 12))
    print("\nround  played  died  lowest HP  hits  earned  left on floor  frame ms  worst ms")
    for n, es in sorted(by_round.items()):
        avg = lambda k: sum(e[k] for e in es) / len(es)
        print(f"{n:>5}{len(es):>8}{sum(e['how'] == 'died' for e in es):>6}{100 * avg('lowest'):>10.0f}%{avg('hits'):>6.1f}{avg('earned'):>8.0f}{avg('left'):>15.0f}{avg('frame_ms'):>10.1f}{max(e['worst_ms'] for e in es):>10}")
    # How often a card was taken when it was on offer, and how those runs went. A card counts once per shop.
    seen, got, won = collections.Counter(), collections.Counter(), collections.defaultdict(list)
    for run in runs:
        owned = set()
        for s in run["shops"]:
            here = {c[1] for shelf in s["shelves"] for c in shelf["cards"]}; seen.update(here)
            mine = {d["id"] for d in s["did"] if d["e"] == "buy"}; got.update(mine); owned |= mine
        if run in done:
            for i in owned: won[i].append(result(run) == "won")
    rows = sorted(seen, key=lambda i: (-got[i], -seen[i]))
    say = lambda i: f"{i} {got[i]}/{seen[i]}" + (f" ({sum(won[i])}/{len(won[i])} won)" if won[i] else "")
    print("\nbought / offered: " + ", ".join(say(i) for i in rows if got[i]))
    print("never bought: " + (", ".join(f"{i} 0/{seen[i]}" for i in rows if not got[i] and seen[i] >= 3) or "-") + "  (offered 3 times or more)")
    offered, taken = collections.Counter(), collections.Counter()
    for run in runs:
        for p in run["picks"]: offered.update(c[0] for c in p["choices"]); taken[p["choices"][p["pick"]][0]] += 1
    print("level ups taken / offered: " + ", ".join(f"{k} {taken[k]}/{offered[k]}" for k, _ in taken.most_common()))


def check(run):
    """Problems that would make the numbers untrustworthy."""
    bad = []
    times = [e["t"] for e in run["events"]]
    if times != sorted(times): bad.append("times go backwards")
    if run["start"]["e"] != "start": bad.append("no start line")
    for r in run["rounds"]:
        e = r["end"]
        if not e: continue
        by_guns = sum(w[2] for w in e["weapons"]) + e["other"][0]
        # Leaving a round halfway with a cheat empties the damage per weapon first.
        if abs(by_guns - e["dealt"]) > 20 + 0.02 * e["dealt"] and not r["endless"] and e["how"] != "restarted": bad.append(f"round {r['round']}: damage per weapon {by_guns} is not {e['dealt']}")
        cheated = any(h["d"] > 9999 for h in r["hit_list"])  # the test bot ends runs with a blow that partly skips the game
        if len(r["hit_list"]) < e["hits"] and not cheated: bad.append(f"round {r['round']}: {len(r['hit_list'])} hits written, {e['hits']} counted")
        if abs(sum(h["d"] for h in r["hit_list"]) - sum(e["hurt"].values())) > 2: bad.append(f"round {r['round']}: damage taken does not add up")
        if not r["endless"] and abs(len(r["samples"]) - e["seconds"]) > 3 + 0.1 * e["seconds"]: bad.append(f"round {r['round']}: {len(r['samples'])} samples in {e['seconds']} s")
    for s in run["shops"]:
        for d in s["did"]:
            if d["e"] == "buy" and not any((d["id"], d["tier"]) in cards(shelf) for shelf in s["shelves"]): bad.append(f"shop {s['round']}: {d['id']} was bought but never on the shelf")
    return bad


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--run", default=""); a.add_argument("--since", default=""); a.add_argument("--folder", default="")
    a.add_argument("--bots", action="store_true"); a.add_argument("--watched", action="store_true"); a.add_argument("--check", action="store_true")
    o = a.parse_args()
    runs, broken = [], 0
    for path in sorted(glob.glob(os.path.join(o.folder or (BOTS if o.bots else MINE), "*.jsonl"))):
        try: runs.append(load(path))
        except (ValueError, KeyError, IndexError) as problem: broken += 1; print(f"UNREADABLE {os.path.basename(path)}: {problem!r}")
    runs = [r for r in runs if r["start"]["date"] >= o.since and (o.bots or o.watched or not r["start"]["watched"])]
    if o.check:
        for r in runs:
            for problem in check(r): broken += 1; print(f"PROBLEM {r['name']}: {problem}")
        print(f"{len(runs)} play logs read, {sum(len(r['rounds']) for r in runs)} rounds, {broken} problems")
        sys.exit(1 if broken or not runs else 0)
    if not runs: print("No runs yet."); sys.exit()
    if o.run:
        found = runs[-1:] if o.run == "last" else [r for r in runs if o.run in r["name"]]
        for r in found: one(r)
        if not found: print("No such run.")
    else:
        for r in runs: print(line(r))
        together(runs)
