"""Turns saved playtests into the strategy guide and the playtest log. It also writes the guide shown on the Help screen.

    python Tools/Guide.py       reads Saved/Guide/*, writes "Strategy Guide.html", "Playtest Log.csv" and Source/Scrapheart/UI/ScrapGuideText.inl

Saved/Guide holds: plays.json (balanced runs on every map and level), level5.json (extra tries on the hardest level),
plans.json (runs that stick to one plan), earlier.json (older runs of that kind, only used to rank the plans),
gear.json (one item or weapon at a time), mapgear.json (the same for map-only gear) and catalog.txt (item texts from the game).
The words of advice are in Tools/guide_notes.json.
"""
import base64, collections, csv, html, io, json, math, os, re, sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "Saved", "Guide")
CFG = open(os.path.join(ROOT, "Config", "DefaultGame.ini"), encoding="utf-8").read()
H = html.escape
LEVELS = ["Fresh Paint", "Loose Screws", "Rust Storm", "Meltdown", "Total Scrap"]
MAPS = {"Yard": "The Scrapyard", "Hellforge": "Hellforge", "Reactor": "Reactor Nine"}
RARITY = ["Common", "Uncommon", "Rare", "Legendary"]
PLANS = {"balanced": "Bit of everything", "tank": "Tank", "damage": "Pure damage", "money": "Money first", "speed": "Fast and dodgy", "gadgets": "Gadgets and helpers", "melee": "Hand weapons", "guns": "Guns only", "sets": "Match weapon sets"}


def mean(x): return sum(x) / len(x) if x else 0.0
def field(line, name, default=""): return (re.search(rf'[(,]{name}="?([^",)]*)', line) or [0, default])[1]
def entries(kind): return {field(l, "Id"): l for l in re.findall(rf"^\+{kind}=.*$", CFG, re.M)}
def load(name):
    p = os.path.join(DATA, name)
    return json.load(open(p, encoding="utf-8")) if os.path.exists(p) else []


CHARS, ITEMS, GUNS, FOES, SETS, SPECIALS = (entries(k) for k in ("Characters", "Items", "Weapons", "Enemies", "Sets", "Specials"))
NAME = {k: field(l, "DisplayName", k) for d in (CHARS, ITEMS, GUNS, FOES, SETS, SPECIALS) for k, l in d.items()}
NAME.update(Scrapfall="Falling junk", FireVent="Fire vents", Lava="Falling lava", Geyser="Toxic geysers", Fallout="Falling fuel rods")
TEXT, PIC = {}, {}
for row in open(os.path.join(DATA, "catalog.txt"), encoding="utf-8") if os.path.exists(os.path.join(DATA, "catalog.txt")) else []:
    i, pic, text = row.rstrip("\n").split("\t"); TEXT[i], PIC[i] = text, pic
NOTES = json.load(open(os.path.join(ROOT, "Tools", "guide_notes.json"), encoding="utf-8"))


def picture(name, size=56, wide=False):
    if name.startswith("Lucky_"): name = "Stat_" + name[6:]
    path = os.path.join(ROOT, "Saved", "Pictures", f"T_{name}.png")
    if not os.path.exists(path): return ""
    if path not in SEEN:
        im = Image.open(path).convert("RGBA"); im.thumbnail((640, 360) if wide else (size * 2, size * 2)); b = io.BytesIO()
        im.save(b, "WEBP", quality=80); SEEN[path] = (f"p{len(SEEN)}", base64.b64encode(b.getvalue()).decode())
    return f'<i class="pic {SEEN[path][0]}{" wide" if wide else ""}" role="img"></i>'
SEEN = {}


def bar(value, most, text, title=""):
    return f'<span class="bar" title="{H(title or text)}"><b style="width:{max(0.0, min(1.0, value / most)) * 100:.0f}%"></b></span><span class="num">{H(text)}</span>'


def rate(runs): return 100 * mean([r["won"] for r in runs])
def logs(runs): return [math.log(max(5, r["alive"])) for r in runs]
def chance(runs): return f"{sum(r['won'] for r in runs)} of {len(runs)}"


NEEDS_BUILD = set()


def effects(runs):
    """How much longer (in %) each gift keeps a clanker alive than the same fight without it."""
    t = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in runs: t[r["tag"]][r["who"]].append(math.log(max(5, r["alive"])))
    pooled = collections.defaultdict(lambda: collections.defaultdict(list))
    for tag in t:
        p = tag.split("|")
        if tag.startswith("w_") or p[0] == "w":
            for k, v in t[tag].items(): pooled[p[2] if len(p) > 2 else ""][k] += v
    out = {}
    for tag, per in t.items():
        p = tag.split("|")
        if "+" in p[-1] or (len(p) == 3 and "+" in p[1]): continue
        if len(p) == 3: kind, i, ref = p[0], p[1], pooled[p[2]] if p[0] == "w" else t.get(p[2])
        elif tag[:2] in ("i_", "w_"): kind, i = tag[0], tag[2:]; ref = pooled[""] if kind == "w" else t["chick" if "bNeedsChicken" in ITEMS.get(i, "") else "base"]
        else: continue
        if not ref: continue
        n = sum(map(len, per.values())); sd = math.sqrt(sum((x - mean(v)) ** 2 for v in per.values() for x in v) / n)
        e = 100 * mean([mean(v) - mean(ref[k]) for k, v in per.items() if k in ref])
        if (kind, i) not in out or e > out[kind, i][0]:
            out[kind, i] = (e, 100 * sd / n ** .5, n)
            # Its best result came from a kit that suits it, so say that it needs one.
            (NEEDS_BUILD.add if p[-1].startswith("ctx_") else NEEDS_BUILD.discard)((kind, i))
    return out


# These pay in bolts, luck or slow growth, which a short fight cannot show.
SLOW = set("PiggyTank ScrapContract BentCoin OpenTill SavingsJar LoyaltyCard CrumpledCoupon CompanyCar NightSchool OwnersManual GrowingPains ProteinGrease SlowLeak VendingKey GoldenScrew CrownOfBolts GoldenGizzard TwoHeadedBolt TaxRefund SelfHelpTape CompostHeater ZoningPermit VentureCapital FreeShipping SnakeOil WantedPoster LoadedDice FourLeafGear Dustpan NightCleaner CombineHarvester LuckyHarvest GoldenCock LooseMatches".split())
def slow(i): return i in SLOW or "LuckStat=" in ITEMS[i]


def held(runs):
    """How many more points of win rate the late runs that held a weapon had than others on the same difficulty. Few runs count for less."""
    late = [r for r in runs if r["round"] >= 12]
    usual = {l: rate([r for r in late if r["level"] == l]) for l in range(1, 6)}
    seen = collections.defaultdict(list)
    for r in late:
        for g in {k[1:].split(":")[0] for k in r["kit"] if k[0] == "#"}: seen[g].append(100 * r["won"] - usual[r["level"]])
    return {g: (sum(v) / (len(v) + 15), len(v)) for g, v in seen.items()}


def with_special(runs, s):
    """How many points more often runs past round 12 were won with a special than others on the same level. The bot takes different ones on different levels."""
    late = [r for r in runs if r["round"] >= 12]; some = [r for r in late if "$" + s in r["kit"]]
    if len(some) < 20: return None
    base = {l: mean([r["won"] for r in late if r["level"] == l]) for l in {r["level"] for r in some}}
    return 100 * mean([r["won"] - base[r["level"]] for r in some])


def rank_weapons(eff, runs):
    """A weapon's rank is half how it does alone in a short fight, and half how full runs with it end."""
    late = held(runs); guns = {i: x for (kind, i), x in eff.items() if kind == "w"}
    # Short fights differ far more than long runs do, so both are brought to the same spread first. Fewer than ten runs say nothing.
    spread = lambda v: math.sqrt(mean([(x - mean(v)) ** 2 for x in v]))
    scale = spread([x[0] for x in guns.values()]) / spread([late.get(i, (0, 0))[0] for i in guns])
    for i, (e, err, n) in guns.items():
        l, m = late.get(i, (0, 0))
        eff["w", i] = ((e + (scale * l if m >= 10 else 0)) / 2, err, n, e, l, m)


def grade(e, cuts): return "SABCD"[sum(e < c for c in cuts)]


def lasted(kind, x, build):
    if kind == "i": return f"Clankers lasted {abs(x[0]):.0f}% {'longer' if x[0] >= 0 else 'shorter'} with it" + (", in a build that suits it" if build else "")
    early, late = ("good" if x[3] >= 5 else "average" if x[3] >= -5 else "weak"), ("good" if x[4] >= 3 else "average" if x[4] >= -3 else "weak")
    return f"{early.capitalize()} early on" + (", too few late runs to say more" if x[5] < 10 else f", {late} in long runs" if early != late else " and in long runs")


def for_game(plays, plans, five, earlier, eff):
    """The same advice as cards for the Help screen: section, picture, name, small line, main line, footnote, frame colour, id."""
    rows = []
    def card(section, image, name, kind, text, foot="", tier=1, id=""): rows.append((section, image, name, kind, text, foot, tier, id))
    rule_pics = ["Stat_MaxHP", "Gun_RivetGun", "Stat_StartHurt", "Stat_Crowd", "Gun_DinnerGong", "Stat_Damage", "Stat_Dodge", "Stat_Interest", "Stat_Speed", field(SPECIALS["IronBubble"], "Picture"), "Stat_Rage", "Stat_Discount"]
    for (a, b), pic in zip(NOTES["rules"], rule_pics, strict=True): card(0, pic, a, "", b)
    for l in range(1, 6):
        runs = [r for r in plays if r["level"] == l]; won = [r["bench"]["10"] for r in runs if r["won"] and "10" in r.get("bench", {})]
        mid = lambda k: sorted(x.get(k, 0) for x in won)[len(won) // 2]
        card(1, "Badge_" + ["Normal", "Loose", "Rust", "Meltdown", "Total"][l - 1], f"{l}. {LEVELS[l - 1]}", f"The test bot won {rate(runs):.0f}%", NOTES["levels"][l - 1],
            f"Winners after round 10: {mid('MaxHP')} Max HP, {mid('Damage'):+}% Damage, {mid('Armor')} Armor" if len(won) >= 3 else "", min(l, 4))
    around = {(l, m): mean(logs([r for r in plans + earlier if r["level"] == l and r["map"] == m])) for l in range(2, 5) for m in MAPS}
    for c in CHARS:
        tried = {s: [math.log(max(5, r["alive"])) - around[r["level"], r["map"]] for r in plans + earlier if r["who"] == c and r["tag"] == "S:" + s] for s in PLANS}
        score = {s: mean(v) for s, v in tried.items() if v}
        mine = [[r for r in plays + five if r["who"] == c and r["level"] == l] for l in range(1, 6)]
        card(2, "Char_" + c, NAME[c], "Best plans: " + ", ".join(PLANS[s].lower() for s in sorted(score, key=lambda s: -score[s])[:2]), NOTES["clankers"][c],
            "Bot wins on difficulty 1 to 5: " + ", ".join(f"{rate(x):.0f}%" for x in mine))
    TIER = dict(S=4, A=3, B=2, C=1, D=1)
    for kind, section, table, cuts in (("w", 3, GUNS, NOTES["weapon_cuts"]), ("i", 4, ITEMS, NOTES["item_cuts"])):
        if kind == "w": card(3, "Gun_NukeLauncher", "", "Grade S", "", "Very rare. Buy it if you ever see it.", 4, "NukeLauncher")
        for i in sorted((i for i in table if (kind, i) in eff and i != "NukeLauncher" and "bUpgrade=True" not in table[i] and not (kind == "i" and slow(i))), key=lambda i: -eff[kind, i][0]):
            g = grade(eff[kind, i][0], cuts); card(section, "", "", f"Grade {g}", "", lasted(kind, eff[kind, i], (kind, i) in NEEDS_BUILD), TIER[g], i)
    for i in sorted((i for i in ITEMS if (("i", i) in eff or i in SLOW) and "bUpgrade=True" not in ITEMS[i] and slow(i)), key=lambda i: ("LuckStat=" in ITEMS[i], NAME[i])):
        card(4, "", "", "Investment, not graded", "", NOTES["slow"].get(i, NOTES["slow_lucky"] if "LuckStat=" in ITEMS[i] else ""), 1, i)
    for s in SPECIALS:
        e = with_special(plays + plans, s)
        card(5, field(SPECIALS[s], "Picture"), NAME[s], "Special" if e is None else "Special. Won about as often as others" if abs(e) < 3 else f"Special. Won {abs(e):.0f} points {'more' if e >= 0 else 'less'} often than others", NOTES["specials"].get(s, ""), "", 4)
    for s in SETS:
        guns = [g for g in GUNS if '"' + s + '"' in (re.search(r"Sets=\(([^)]*)\)", GUNS[g]) or [0, ""])[1]]
        card(5, "Gun_" + guns[0], NAME[s], "Weapon set", NOTES["sets"].get(s, ""), ", ".join(NAME[g] for g in guns))
    for m, n in MAPS.items():
        hurt = collections.Counter()
        for r in plays + plans:
            if r["map"] == m:
                for k, v in r["hurt"].items(): hurt[k] += v
        card(6, "Map_" + m, n, "Map", NOTES["maps"][m], "", 4)
        for k, v in [x for x in hurt.most_common() if x[0] in FOES][:5]:
            card(6, "Enemy_" + k, NAME[k], f"{n}: {100 * v / sum(hurt.values()):.0f}% of all damage", NOTES["foes"].get(k) or NOTES["foes_by_brain"].get(field(FOES[k], "Brain"), ""))
    text = "// Written by Tools/Guide.py from the playtests. Change Tools/guide_notes.json instead.\n"
    for r in rows: text += "{ " + ", ".join(str(x) if isinstance(x, int) else f"TEXT({json.dumps(x)})" for x in r) + " },\n"
    open(os.path.join(ROOT, "Source", "Scrapheart", "UI", "ScrapGuideText.inl"), "w", encoding="utf-8", newline="\n").write(text)


def main():
    plays, plans, gear, mapgear, five, earlier = (load(n + ".json") for n in ("plays", "plans", "gear", "mapgear", "level5", "earlier"))
    eff = effects(gear); eff.update({k: v for k, v in effects(mapgear).items() if k not in eff})
    rank_weapons(eff, plays + plans + five)
    for_game(plays, plans, five, earlier, eff)
    out = []; add = out.append
    def section(key, title, lead=""): add(f'<section id="{key}"><h2>{H(title)}</h2>' + (f'<p class="lead">{lead}</p>' if lead else ""))

    total = len(plays) + len(plans) + len(five); trials = len(gear) + len(mapgear)
    add(f'<header><h1>Rise of the Clankers</h1><p class="sub">Strategy guide, from {total:,} full runs and {trials:,} short item fights played by the test bot</p>'
        '<nav>' + "".join(f'<a href="#{k}">{t}</a>' for k, t in (("short", "Quick advice"), ("levels", "Difficulties"), ("clankers", "Clankers"), ("weapons", "Weapons"), ("items", "Items"), ("sets", "Sets and specials"), ("maps", "Maps and enemies"), ("log", "Testing log"))) + '</nav></header>')

    section("short", "Quick advice"); add("<ol class='rules'>" + "".join(f"<li><strong>{H(a)}</strong> {H(b)}</li>" for a, b in NOTES["rules"]) + "</ol>")
    add(f'<p class="note">{H(NOTES["honest"])}</p></section>')

    # Difficulties
    section("levels", "Difficulties", H(NOTES["levels_lead"]))
    for l in range(1, 6):
        runs = [r for r in plays if r["level"] == l]
        if not runs: continue
        lost = collections.Counter(r["round"] for r in runs if not r["won"]); by = collections.Counter(r["by"] for r in runs if not r["won"])
        add(f'<article class="card"><h3>{picture("Badge_" + ["Normal", "Loose", "Rust", "Meltdown", "Total"][l - 1], 34)}{l}. {LEVELS[l - 1]}</h3><p>{H(NOTES["levels"][l - 1])}</p><div class="cols"><div><h4>Bot wins</h4>')
        for m, n in MAPS.items():
            some = [r for r in runs if r["map"] == m]
            if some: add(f'<div class="row"><span>{n}</span>{bar(rate(some), 100, f"{rate(some):.0f}%", chance(some) + " runs won")}</div>')
        if lost:
            add('</div><div><h4>Rounds where runs end</h4><div class="hist">'); top = max(lost.values())
            for r in range(1, 21): add(f'<span title="Round {r}: {lost[r]} losses"><b style="height:{100 * lost[r] / top:.0f}%"></b><em>{r if r % 5 == 0 or r == 1 else ""}</em></span>')
            add('</div></div><div><h4>What ends them</h4><ul class="plain">' + "".join(f"<li>{H(who.replace('_', ' '))} <small>{100 * n / sum(by.values()):.0f}%</small></li>" for who, n in by.most_common(5)) + "</ul>")
        add("</div></div>")
        won = [r for r in runs if r["won"] and r.get("bench")]
        if len(won) >= 3:
            add(f'<h4>What winners look like at the end of a round <small>middle of {len(won)} winning runs</small></h4><div class="scroll"><table><tr><th>Round</th><th>Max HP</th><th>Damage</th><th>Attack speed</th><th>Armor</th><th>Dodge</th><th>Regen</th><th>Weapon tiers</th></tr>')
            for rd in ("5", "10", "15", "19"):
                b = [r["bench"][rd] for r in won if rd in r["bench"]]
                if len(b) < 3: continue
                mid = lambda k: sorted(x.get(k, 0) for x in b)[len(b) // 2]
                add(f"<tr><td>{rd}</td><td>{mid('MaxHP')}</td><td>{mid('Damage'):+}%</td><td>{mid('AttackSpeed'):+}%</td><td>{mid('Armor')}</td><td>{mid('Dodge')}%</td><td>{mid('Regen')}</td><td>{mid('Tiers')} on {mid('Weapons')} weapons</td></tr>")
            add("</table></div>")
        add("</article>")
    add("</section>")

    # Clankers
    everyone = plays + [r for r in plans if r["tag"] == "S:balanced"]
    section("clankers", "Clankers", H(NOTES["clankers_lead"]))
    order = sorted(CHARS, key=lambda c: -mean([rate([r for r in plays if r["who"] == c and r["level"] == l]) for l in range(1, 6)]))
    plan_mean = {(r_l, r_m): mean(logs([r for r in plans + earlier if r["level"] == r_l and r["map"] == r_m])) for r_l in range(1, 6) for r_m in MAPS}
    for c in order:
        mine = [r for r in plays + five if r["who"] == c]; planned = [r for r in plans if r["who"] == c]
        add(f'<article class="card clanker">{picture("Char_" + c, 110)}<div><h3>{H(NAME[c])}</h3><p>{H(NOTES["clankers"].get(c, ""))}</p><div class="cols"><div><h4>Bot wins by difficulty</h4>')
        for l in range(1, 6):
            some = [r for r in mine if r["level"] == l]
            if some: add(f'<div class="row"><span>{l}. {LEVELS[l - 1]}</span>{bar(rate(some), 100, f"{rate(some):.0f}%", chance(some) + " runs won")}</div>')
        rows = []
        for s, label in PLANS.items():
            some = [r for r in planned + [r for r in earlier if r["who"] == c] if r["tag"] == "S:" + s]
            if some: rows.append((100 * (math.exp(mean([math.log(max(5, r["alive"])) - plan_mean[r["level"], r["map"]] for r in some])) - 1), label, some))
        if rows:
            rows.sort(key=lambda x: -x[0]); most = max(1.0, max(r[0] for r in rows) + 60)
            add('</div><div><h4>Plans, best first <small>rounds reached, wins</small></h4>')
            for e, label, some in rows: add(f'<div class="row"><span>{label}</span>{bar(mean([r["round"] for r in some]), 20, f"{mean([r["round"] for r in some]):.1f}, {rate(some):.0f}%", chance(some) + " runs won on difficulties 2 to 4")}</div>')
        guns = collections.defaultdict(list)
        for r in mine + planned:
            for g in {k[1:].split(":")[0] for k in r["kit"] if k.startswith("#")}: guns[g].append(r["won"])
        base = mean([r["won"] for r in mine + planned])
        best = sorted(((mean(v) - base, g) for g, v in guns.items() if len(v) >= 10), reverse=True)[:4]
        by = collections.Counter(r["by"] for r in mine + planned if not r["won"])
        add('</div></div><p class="facts">' + (f'<strong>Winning runs often carried:</strong> {", ".join(H(NAME[g]) for d, g in best if d > 0)}. ' if best and best[0][0] > 0 else "") + (f'<strong>Usually beaten by:</strong> {", ".join(H(b.replace("_", " ")) for b, _ in by.most_common(3))}.' if by else "") + "</p></div></article>")
    add("</section>")

    # Weapons
    used = collections.defaultdict(list)
    for r in plays + plans:
        for k in {k[1:].split(":")[0] for k in r["kit"] if k.startswith("#")}: used[k].append(r["won"])
    def tier_table(kind, ids, cuts, extra):
        add('<div class="scroll"><table class="sort"><tr><th>Grade</th><th></th><th>Name</th>' + extra[0] + '' + ('<th>Early fights</th><th>Long runs</th>' if kind == "w" else '<th>Helps by</th>') + '</tr>')
        for i in sorted(ids, key=lambda i: -eff[kind, i][0]):
            e, err, n = eff[kind, i][:3]; g = grade(e, cuts)
            pic = picture("Gun_" + i, 44) if kind == "w" else picture(PIC.get(i, ""), 34)
            only = field((GUNS if kind == "w" else ITEMS)[i], "Map")
            add(f'<tr data-g="{g}"><td class="g g{g}">{g}</td><td>{pic}</td><td>{H(NAME[i])}' + (f'<small>{MAPS[only]} only</small>' if only else "") + ('<small>Needs the right build</small>' if (kind, i) in NEEDS_BUILD else "") + f'</td>{extra[1](i)}' + (f'<td class="nowrap" title="give or take {err:.0f}, {n} fights">{eff[kind, i][3]:+.0f}%</td><td class="nowrap" title="{eff[kind, i][5]} runs">{eff[kind, i][4]:+.0f}</td></tr>' if kind == "w" else f'<td class="nowrap" title="give or take {err:.0f}, {n} fights">{e:+.0f}%</td></tr>'))
        add("</table></div>")
    section("weapons", "Weapons, ranked", H(NOTES["weapons_lead"]))
    tier_table("w", [i for i in GUNS if ("w", i) in eff], NOTES["weapon_cuts"], ("<th>Set</th><th>Kind</th><th>Price</th>",
        lambda i: f'<td>{H(", ".join(NAME[s] for s in re.findall(r"\w+", (re.search(r"Sets=\(([^)]*)\)", GUNS[i]) or [0, ""])[1])))}</td><td>{"Hand" if "Melee=" in GUNS[i] else "Gun"}</td><td>{field(GUNS[i], "Price")}</td>'))
    add(f'<p class="note">{H(NOTES["nuke"])}</p></section>')
    section("items", "Items, ranked", H(NOTES["items_lead"]))
    add('<p><input id="find" type="search" placeholder="Search items, such as armor or legendary" aria-label="Search items"></p>')
    about = ("<th>What it does</th><th>Rarity</th><th>Price</th>", lambda i: f'<td>{H(TEXT.get(i, ""))}</td><td>{RARITY[int(field(ITEMS[i], "Tier", "1")) - 1]}</td><td>{field(ITEMS[i], "Price")}</td>')
    ranked = [i for i in ITEMS if (("i", i) in eff or i in SLOW) and "bUpgrade=True" not in ITEMS[i]]
    tier_table("i", [i for i in ranked if not slow(i)], NOTES["item_cuts"], about)
    add(f'<h3>Investments, not ranked</h3><p>{H(NOTES["slow_lead"])}</p><div class="scroll"><table><tr><th></th><th>Name</th>{about[0]}<th>Advice</th></tr>')
    for i in sorted((i for i in ranked if slow(i)), key=lambda i: ("LuckStat=" in ITEMS[i], NAME[i])):
        add(f'<tr><td>{picture(PIC.get(i, ""), 34)}</td><td>{H(NAME[i])}</td>{about[1](i)}<td>{H(NOTES["slow"].get(i, NOTES["slow_lucky"] if "LuckStat=" in ITEMS[i] else ""))}</td></tr>')
    add("</table></div>")
    add("</section>")

    # Sets and specials
    section("sets", "Weapon sets and specials", H(NOTES["sets_lead"])); add('<div class="scroll"><table><tr><th>Set</th><th>Weapons in it</th><th>Advice</th></tr>')
    for s in SETS: add(f'<tr><td><strong>{H(NAME[s])}</strong></td><td>{H(", ".join(NAME[g] for g in GUNS if chr(34) + s + chr(34) in (re.search(r"Sets=\(([^)]*)\)", GUNS[g]) or [0, ""])[1]))}</td><td>{H(NOTES["sets"].get(s, ""))}</td></tr>')
    add('</table></div><h3>Specials</h3><div class="scroll"><table><tr><th></th><th>Special</th><th>Wins against others on the same difficulty</th><th>Advice</th></tr>')
    for s, line in SPECIALS.items():
        e = with_special(plays + plans, s); n = sum("$" + s in r["kit"] for r in plays + plans)
        add(f'<tr><td>{picture(field(line, "Picture"), 34)}</td><td><strong>{H(NAME[s])}</strong></td><td title="{n} runs">{"too few runs" if e is None else f"{e:+.0f} points"}</td><td>{H(NOTES["specials"].get(s, ""))}</td></tr>')
    add("</table></div></section>")

    # Maps
    section("maps", "Maps and enemies", H(NOTES["maps_lead"]))
    for m, n in MAPS.items():
        runs = [r for r in plays + plans if r["map"] == m]; hurt = collections.Counter()
        for r in runs:
            for k, v in r["hurt"].items(): hurt[k] += v
        add(f'<article class="card">{picture("Map_" + m, wide=True)}<h3>{n}</h3><p>{H(NOTES["maps"][m])}</p>')
        if hurt:
            all_ = sum(hurt.values()); most = hurt.most_common(1)[0][1]; add("<h4>Where the damage comes from</h4>")
            for k, v in hurt.most_common(8): add(f'<div class="row foe">{picture("Enemy_" + k, 28)}<span>{H(NAME.get(k, k))}</span>{bar(v, most, f"{100 * v / all_:.0f}%")}<small>{H(NOTES["foes"].get(k) or NOTES["foes_by_brain"].get(field(FOES.get(k, ""), "Brain"), ""))}</small></div>')
        add("</article>")
    add("</section>")

    section("log", "Testing log", H(NOTES["log_lead"])); add('<div class="scroll"><table><tr><th>When</th><th>What was played</th><th>What it showed</th><th>What changed</th></tr>' + "".join("<tr>" + "".join(f"<td>{H(x)}</td>" for x in row) + "</tr>" for row in NOTES["log"]) + "</table></div></section>")

    style = open(os.path.join(ROOT, "Tools", "guide.css"), encoding="utf-8").read() + "".join(f".{c}{{background-image:url(data:image/webp;base64,{d})}}" for c, d in SEEN.values())
    script = "const f=document.getElementById('find');f.oninput=()=>{const q=f.value.toLowerCase();document.querySelectorAll('#items table tr').forEach((r,i)=>{if(i)r.hidden=!r.textContent.toLowerCase().includes(q)})}"
    page = f'<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Rise of the Clankers: Strategy Guide</title><style>{style}</style></head><body><main>{"".join(out)}</main><script>{script}</script></body></html>'
    open(os.path.join(ROOT, "Strategy Guide.html"), "w", encoding="utf-8", newline="\n").write(page)

    with open(os.path.join(ROOT, "Playtest Log.csv"), "w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f); w.writerow(["Clanker", "Map", "Difficulty", "View", "Plan", "Result", "Last round", "Seconds alive", "Damage dealt", "Bolts earned", "Beaten by", "Weapons", "Special", "Items"])
        for r in plays + plans + five:
            kit = r["kit"]; plan = r["tag"][2:] if r["tag"].startswith("S:") else "balanced"
            w.writerow([NAME[r["who"]], MAPS[r["map"]], r["level"], "First person" if r["view"] == "first" else "Overhead", PLANS.get(plan, plan), "Won" if r["won"] else "Lost", r["round"], r["alive"], r["dealt"], r["earned"], r["by"].replace("_", " ").replace("-", ""),
                "; ".join(f"{NAME.get(k[1:].split(':')[0], k)} {'I' * int(k[-1]) if k[-1] != '4' else 'IV'}" for k in kit if k[0] == "#"), "; ".join(NAME.get(k[1:], k) for k in kit if k[0] == "$"), "; ".join(f"{NAME.get(k.split('*')[0], k)} x{k.split('*')[1]}" for k in kit if k[0] not in "#$")])
    print(f"{total} runs, {trials} trials, {len(eff)} ranked, page {len(page) / 1e6:.1f} MB")
    if "rank" in sys.argv:
        for kind in "wi":
            v = sorted(((e[0], i) for (k, i), e in eff.items() if k == kind), reverse=True); print(kind, " ".join(f"{i}:{x:.0f}" for x, i in v))


main()
