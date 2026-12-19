"""Every part across every view (work/scores.json, written by score.py) -> work/parts_report.md.
  python parts_report.py
Left/right twins are pooled ("Front Left Lower Arm" + "Front Right Lower Arm" -> "Front Lower Arm"). Per part:
model edge px, their mean distance to the manual's edges (mm, edge-px weighted), the share within 2 px, the
manual ink near the part that has no model edge (missing ink px, a part drawn too small or a feature missing), and the
view where it is worst. Verdict: good = mean <= 0.6 mm and within 2 px >= 0.4 and missing ink <= 15% of its edge px;
bad = mean > 1.0 mm or within 2 px < 0.25 or missing ink > 40%; fair otherwise. Ranked by error mass
(edge px x mean mm + missing ink px x 3 mm), the work that moves the scoreboard most."""
import json, os, re
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
S = json.load(open(os.path.join(HERE, "work", "scores.json")))
SKIP = ("Body", "Wing", "(no part nearby)")


def pooled(name):
    return re.sub(r" (Left|Right) ", " ", name)


SHARP = 5.0          # px/mm: judge a part on the views that resolve it (FV, RV, RC, SV), the rest only if it shows nowhere else
acc = defaultdict(lambda: {"px": 0, "mm": 0.0, "in": 0.0, "miss": 0, "views": {}})
acc_all = defaultdict(lambda: {"px": 0, "mm": 0.0, "in": 0.0, "miss": 0, "views": {}})
for view, s in S.items():
    for A, keep in ((acc, s["px/mm"] >= SHARP), (acc_all, True)):
        if not keep:
            continue
        for name, p in s["parts"].items():
            if any(name == t or name.endswith(" " + t) for t in SKIP):
                continue
            a = A[pooled(name)]
            px = p["edge px"]
            a["px"] += px; a["miss"] += p["missing ink px"]
            if px:
                a["mm"] += px * p["mean mm"]; a["in"] += px * p["within 2px"]
            v = a["views"].setdefault(view, {"px": 0, "mm": 0.0, "miss": 0})
            v["px"] += px; v["miss"] += p["missing ink px"]
            if px:
                v["mm"] += px * p["mean mm"]

rows = []
for name in acc_all:
    a = acc[name] if acc[name]["px"] >= 300 else acc_all[name]
    basis = "sharp" if a is acc[name] else "all"
    if a["px"] == 0:
        continue
    mean = a["mm"] / a["px"]; within = a["in"] / a["px"]; miss = a["miss"] / a["px"]
    verdict = "good" if mean <= 0.6 and within >= 0.4 and miss <= 0.15 else ("bad" if mean > 1.0 or within < 0.25 or miss > 0.4 else "fair")
    worst = max(a["views"].items(), key=lambda kv: kv[1]["mm"] + 3 * kv[1]["miss"])
    wv = worst[1]
    rows.append((a["mm"] + 3 * a["miss"], name, a["px"], mean, within, a["miss"], miss, verdict,
                 "%s (%.2f mm, %d missing)" % (worst[0], wv["mm"] / max(1, wv["px"]), wv["miss"]), basis))
rows.sort(reverse=True)
out = ["# Parts across all views", "", "Source: work/scores.json (the last score.py run). views: sharp = only the views at >= 5 px/mm (FV, RV, RC, SV), all = the part shows too little there. See parts_report.py for the verdict rule.", "",
       "| rank | part | views | edge px | mean mm | within 2 px | missing ink px (share) | verdict | worst view |", "|---|---|---|---|---|---|---|---|---|"]
for i, (mass, name, px, mean, within, miss, missr, verdict, worst, basis) in enumerate(rows, 1):
    out.append("| %d | %s | %s | %d | %.2f | %.2f | %d (%.0f%%) | %s | %s |" % (i, name, basis, px, mean, within, miss, 100 * missr, verdict, worst))
open(os.path.join(HERE, "work", "parts_report.md"), "w", encoding="utf-8").write("\n".join(out) + "\n")
print("\n".join(out))
