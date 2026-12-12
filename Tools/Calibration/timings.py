"""GPU cost of a calibration run, per pass, against a saved baseline.

    python timings.py <project dir> [capture filter] [--save-baseline]

SeeD writes gpuTimings.csv next to the project during the capture: the avg and min
of each profiled pass over the last 64 warmup frames of every entry. This sums them
over the entries whose name contains the filter (all by default) and prints the
change against gpuTimings_baseline.csv. --save-baseline makes the current run the
baseline. Report only: GPU clocks and heat move these numbers by several percent.
"""
import csv
import os
import shutil
import sys


def read(path, capture_filter):
    passes = {}
    if not os.path.exists(path):
        return None
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            if capture_filter not in row["capture"]:
                continue
            key = (row["queue"], row["pass"])
            avg, low = passes.get(key, (0.0, 0.0))
            passes[key] = (avg + float(row["avgMs"]), low + float(row["minMs"]))
    return passes


def delta(now, before):
    if before is None:
        return ""
    if before == 0.0:
        return "%+8.3f" % now
    return "%+8.3f %+6.1f%%" % (now - before, 100.0 * (now - before) / before)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        raise SystemExit(__doc__)
    project_dir = args[0]
    capture_filter = args[1] if len(args) > 1 else ""
    current_path = os.path.join(project_dir, "gpuTimings.csv")
    baseline_path = os.path.join(project_dir, "gpuTimings_baseline.csv")

    if "--save-baseline" in sys.argv:
        shutil.copyfile(current_path, baseline_path)
        print("baseline saved: %s" % baseline_path)
        return

    current = read(current_path, capture_filter)
    if not current:
        raise SystemExit("no timings in %s for '%s'" % (current_path, capture_filter))
    baseline = read(baseline_path, capture_filter)

    print("GPU ms summed over captures matching '%s'%s" % (capture_filter, "" if baseline else " (no baseline)"))
    print("%-8s %-24s %9s %9s   %s" % ("queue", "pass", "avg", "min", "min vs baseline"))
    keys = sorted(set(current) | set(baseline or {}))
    for key in keys:
        avg, low = current.get(key, (0.0, 0.0))
        before = baseline.get(key, (0.0, 0.0))[1] if baseline else None
        print("%-8s %-24s %9.3f %9.3f   %s" % (key[0], key[1], avg, low, delta(low, before)))


if __name__ == "__main__":
    main()
