#!/usr/bin/env python3
"""study_report.py -- merge and summarize one run of the Simplify options study.

    python3 test/cluster/study_report.py --out STUDY_OUT --run NAME [--report DIR]

reads the three phases that study_plan.py's SUBMIT runs, as study.sh leaves
them (one task_N.tsv, .err and .done per task, plus TASKS):

    $STUDY_OUT/NAME_generate    corpus generation and projection
    $STUDY_OUT/NAME_stageA      Stage A (pass phase) and the Reapr-budget runs
    $STUDY_OUT/NAME_stageB      Stage B (Reapr, one embedding at a time)

and writes into DIR (default $STUDY_OUT/NAME_report):

    generate.tsv, stageA.tsv, stageB.tsv
        every task's rows, merged, with columns task, size (and, for Stage B,
        depth) added in front
    stageA_summary.tsv      one row per (family, size, configuration)
    stageB_summary.tsv      one row per (family, size, depth, configuration)
    report.md               the tables to read (also printed)

A run with tasks still going is reported, with those groups marked incomplete;
so is a task that exited nonzero (137: killed, usually for memory).

How it compares (docs/simplify-defaults-study.md, sections 3, 4 and 7, Q1):

- The unit is the input file. Every configuration sees the same relabelings
  of the same files (common random numbers), so each Stage A configuration is
  compared with the baseline (--baseline, the library default lol0_t0) file by
  file: the mean over the relabelings of the relative change in final
  crossings, and of log(time ratio). Those per-file numbers are then averaged
  over the files, with a 95% Student-t interval.
- Quality is "same" when that interval contains 0 (within noise), otherwise
  "fewer" or "more" crossings. Speed is "same" when the time ratio's interval
  contains 1 or the ratio is within 3% of 1 (timer and node noise), otherwise
  "faster" or "slower".
- Of the pass-phase configurations whose quality is same or fewer, the
  fastest gets a star (Q1: same quality, then the fastest wins): a filled one
  if it is faster than the baseline, a hollow one if no configuration is
  distinguishably faster.
- Configurations named reapr_e* (the Reapr budgets that make the stuck
  corpora) are not pass-phase settings; they get their own table.
- Stage B: p(R) is the fraction of embeddings that made progress within R
  rotations; t the mean time of one embedding with its rotations (stopping at
  the first that makes progress); t/p the expected time to progress, as for
  independent trials. The p interval is over the diagrams, each diagram's p
  being the fraction of its embeddings that made progress.
- Correctness: every Stage A run on one input must give the same Alexander
  fingerprint (to 1e-5 in each of its five numbers: they are sums printed to
  six decimals). A disagreement means a knot type changed, which stops the
  study.
- Peak memory is a process high-water mark. One Stage A task runs all its
  configurations in one process, so only each task's maximum means anything.

Exit status: 0; 1 if any fingerprint disagrees; 2 if no phase of the run
exists. Standard library only (sapelo2's python3 is 3.9).
"""

import argparse
import csv
import glob
import math
import os
import re
import statistics
import sys

# Two-sided 95% Student-t quantiles. A df between two keys uses the smaller key
# (the larger quantile), which errs toward "same".
T95 = {1: 12.71, 2: 4.30, 3: 3.18, 4: 2.78, 5: 2.57, 6: 2.45, 7: 2.36, 8: 2.31,
       9: 2.26, 10: 2.23, 12: 2.18, 15: 2.13, 20: 2.09, 30: 2.04, 60: 2.00, 120: 1.98}

FINGERPRINT_TOLERANCE = 1e-5
SPEED_TOLERANCE = 0.03      # |time ratio - 1| below this is "same" speed


def t95(df):
    keys = [k for k in T95 if k <= df]
    return T95[max(keys)] if keys else math.inf


def mean_se(values):
    """(n, mean, standard error); se is None with fewer than two values."""
    n = len(values)
    if n == 0:
        return 0, None, None
    m = statistics.fmean(values)
    se = statistics.stdev(values) / math.sqrt(n) if n >= 2 else None
    return n, m, se


def half_width(n, se):
    return None if se is None else t95(n - 1) * se


# ---- Reading -------------------------------------------------------------------

CORPUS_RE = re.compile(r"/corpus/([^/]+)/([^/]+)/(?:pd|stuck/([^/*]+))/")
TASK_CORPUS_RE = re.compile(r"corpus/([^/]+)/([^/]+)/(?:pd|stuck/([^/*]+))/")
TASK_CONFIGS_RE = re.compile(r"--configs\s+\S*/([^/\s]+)\.txt")


def corpus_parts(path):
    """(family, size, depth) from a corpus path; depth is '' for pd/."""
    m = CORPUS_RE.search(path)
    if not m:
        return "?", "?", ""
    return m.group(1), m.group(2), m.group(3) or ""


def task_lines(path):
    with open(path) as f:
        return [line.strip() for line in f if line.strip() and not line.lstrip().startswith("#")]


class Phase:
    """One study.sh run directory: its tasks, their status and their rows."""

    def __init__(self, directory):
        self.dir = directory
        self.exists = os.path.isfile(os.path.join(directory, "TASKS"))
        self.tasks = task_lines(os.path.join(directory, "TASKS")) if self.exists else []
        self.status = {}        # task number -> exit status (absent: not finished)
        self.rows = []          # dicts, each with "task" added
        self.header = []
        if not self.exists:
            return
        for n in range(1, len(self.tasks) + 1):
            done = os.path.join(directory, f"task_{n}.done")
            if os.path.isfile(done):
                with open(done) as f:
                    text = f.read().strip()
                self.status[n] = int(text) if text.lstrip("-").isdigit() else -1
            tsv = os.path.join(directory, f"task_{n}.tsv")
            if os.path.isfile(tsv) and os.path.getsize(tsv) > 0:
                with open(tsv) as f:
                    reader = csv.DictReader(f, delimiter="\t")
                    if reader.fieldnames and not self.header:
                        self.header = list(reader.fieldnames)
                    for r in reader:
                        if r.get(reader.fieldnames[-1]) is None:
                            continue    # a row cut off by a task still writing
                        r["task"] = n
                        self.rows.append(r)

    def finished(self, n):
        return n in self.status

    def last_err_line(self, n):
        path = os.path.join(self.dir, f"task_{n}.err")
        if not os.path.isfile(path):
            return ""
        with open(path) as f:
            lines = [line.rstrip() for line in f if line.strip() and not line.startswith("#")]
        return lines[-1] if lines else ""

    def task_group(self, n):
        """(family, size, depth, configs file) named in task n's command line."""
        line = self.tasks[n - 1]
        m = TASK_CORPUS_RE.search(line)
        c = TASK_CONFIGS_RE.search(line)
        if not m:
            return None
        return m.group(1), m.group(2), m.group(3) or "", c.group(1) if c else ""


# ---- Formatting ----------------------------------------------------------------

def fmt_s(x):
    if x is None:
        return "–"
    if x == math.inf:
        return "∞"
    if x < 1e-3:
        return f"{x * 1e6:.0f} µs"
    if x < 1:
        return f"{x * 1e3:.3g} ms"
    if x < 600:
        return f"{x:.3g} s"
    if x < 36000:
        return f"{x / 60:.3g} min"
    return f"{x / 3600:.3g} h"


def fmt_n(x):
    if x is None:
        return "–"
    if abs(x) >= 100 or x == int(x):
        return f"{x:,.0f}"
    return f"{x:.3g}"


def fmt_x(x):
    return f"{x:.0f}" if x >= 100 else f"{x:.2f}"


def fmt_ratio(m, h):
    """A geometric-mean ratio from the mean m and half-width h of log ratios."""
    if m is None:
        return "–"
    s = fmt_x(math.exp(m))
    if h is not None and h != math.inf:
        s += f" ({fmt_x(math.exp(m - h))}–{fmt_x(math.exp(m + h))})"
    return s


def fmt_pct(m, h):
    if m is None:
        return "–"
    s = f"{100 * m:+.1f}%"
    if h is not None and h != math.inf:
        s += f" ± {100 * h:.1f}"
    return s


def md_table(header, rows):
    out = ["| " + " | ".join(header) + " |", "|" + "|".join("---" for _ in header) + "|"]
    for r in rows:
        out.append("| " + " | ".join(str(c) for c in r) + " |")
    return "\n".join(out)


def depth_key(depth):
    m = re.search(r"(\d+)$", depth)
    return (0 if depth.startswith("lol") else 1, int(m.group(1)) if m and not depth.startswith("lol") else 0, depth)


def depth_label(depth):
    if depth.startswith("reapr_e"):
        return "e" + depth[len("reapr_e"):]
    return "d0" if depth.startswith("lol") else depth


def size_key(fs):
    family, size = fs[:2]
    digits = "".join(ch for ch in size if ch.isdigit())
    return (family, int(digits) if digits else 0, size) + tuple(fs[2:])


# ---- Analysis ------------------------------------------------------------------

def fingerprints_agree(a, b):
    try:
        x = [float(v) for v in a.split(",")]
        y = [float(v) for v in b.split(",")]
    except ValueError:
        return a == b
    return len(x) == len(y) and all(abs(u - v) <= FINGERPRINT_TOLERANCE for u, v in zip(x, y))


def check_fingerprints(rows):
    """(checked inputs, disagreeing inputs as {file: set}, 'fail' runs, unchecked runs)."""
    by_file = {}
    fails = unchecked = 0
    for r in rows:
        fp = r.get("fingerprint", "-")
        if fp in ("-", ""):
            unchecked += 1
            continue
        if fp == "fail":
            fails += 1
            continue
        by_file.setdefault(r["file"], []).append(fp)
    bad = {}
    for f, fps in by_file.items():
        if any(not fingerprints_agree(fps[0], fp) for fp in fps[1:]):
            bad[f] = sorted(set(fps))
    return len(by_file), bad, fails, unchecked


def stage_a_summary(rows, baseline):
    """One dict per (family, size, config), compared with the baseline file by file."""
    cell = {}   # (family, size, config) -> file -> relabeling -> row
    for r in rows:
        family, size, _ = corpus_parts(r["file"])
        cell.setdefault((family, size, r["config"]), {}).setdefault(r["file"], {})[r["relabeling"]] = r
    out = []
    for (family, size, config), files in cell.items():
        base = cell.get((family, size, baseline), {})
        per_file_secs, per_file_cx, d_cx, d_logt = [], [], [], []
        runs = stuck_runs = 0
        stuck_cx, summands, proven, rss = [], [], [], 0.0
        for f, rels in files.items():
            secs = [float(r["seconds"]) for r in rels.values()]
            cx = [int(r["out_crossings"]) for r in rels.values()]
            per_file_secs.append(statistics.fmean(secs))
            per_file_cx.append(statistics.fmean(cx))
            for r in rels.values():
                runs += 1
                stuck_runs += int(r["stuck"]) > 0
                stuck_cx.append(int(r["stuck_crossings"]))
                summands.append(int(r["summands"]))
                proven.append(int(r["proven_minimal"]))
                rss = max(rss, float(r["peak_rss_mib"]))
            pairs = [(rels[k], base[f][k]) for k in rels if f in base and k in base[f]]
            if pairs:
                d_cx.append(statistics.fmean(
                    (int(c["out_crossings"]) - int(b["out_crossings"])) / max(int(b["out_crossings"]), 1)
                    for c, b in pairs))
                d_logt.append(statistics.fmean(
                    math.log(max(float(c["seconds"]), 1e-7) / max(float(b["seconds"]), 1e-7))
                    for c, b in pairs))
        n_cx, m_cx, se_cx = mean_se(d_cx)
        n_t, m_t, se_t = mean_se(d_logt)
        h_cx, h_t = half_width(n_cx, se_cx), half_width(n_t, se_t)
        if n_cx == 0:
            quality = "?"
        elif h_cx is None:
            quality = "1 file"
        elif abs(m_cx) <= h_cx:
            quality = "same"
        else:
            quality = "fewer" if m_cx < 0 else "more"
        if n_t == 0 or h_t is None:
            speed = "?"
        elif abs(m_t) <= h_t or abs(math.exp(m_t) - 1) < SPEED_TOLERANCE:
            speed = "same"
        else:
            speed = "faster" if m_t < 0 else "slower"
        out.append({
            "family": family, "size": size, "config": config, "files": len(files), "runs": runs,
            "seconds_median_file": statistics.median(per_file_secs),
            "crossings_median_file": statistics.median(per_file_cx),
            "time_ratio": math.exp(m_t) if m_t is not None else None,
            "time_ratio_lo": math.exp(m_t - h_t) if h_t not in (None, math.inf) else None,
            "time_ratio_hi": math.exp(m_t + h_t) if h_t not in (None, math.inf) else None,
            "log_time_ratio_mean": m_t, "log_time_ratio_halfwidth": h_t, "speed": speed,
            "crossings_change": m_cx, "crossings_change_halfwidth": h_cx, "quality": quality,
            "stuck_runs": stuck_runs, "stuck_crossings_mean": statistics.fmean(stuck_cx),
            "summands_mean": statistics.fmean(summands), "proven_minimal_mean": statistics.fmean(proven),
            "peak_rss_mib_max": rss, "star": "",
        })
    # Q1: of the pass-phase configurations with the same or fewer crossings, the fastest.
    groups = {}
    for s in out:
        if not s["config"].startswith("reapr_e"):
            groups.setdefault((s["family"], s["size"]), []).append(s)
    for g in groups.values():
        ok = [s for s in g if s["quality"] in ("same", "fewer") and s["log_time_ratio_mean"] is not None]
        if ok:
            best = min(ok, key=lambda s: s["log_time_ratio_mean"])
            best["star"] = "★" if best["speed"] == "faster" else "☆"
    return out


def stage_b_summary(rows, today):
    cell = {}   # (family, size, depth, config) -> file -> list of rows
    max_rot = 0
    for r in rows:
        family, size, depth = corpus_parts(r["file"])
        cell.setdefault((family, size, depth, r["config"]), {}).setdefault(r["file"], []).append(r)
        max_rot = max(max_rot, int(r["rotations_tried"]))
    rs_list = sorted({1, 5, max_rot} - {0})
    out = []
    for (family, size, depth, config), files in cell.items():
        all_rows = [r for rs in files.values() for r in rs]
        t = [float(r["embed_seconds"]) + float(r["rotation_seconds"]) for r in all_rows]
        e = [float(r["embed_seconds"]) for r in all_rows]
        first = [int(r["first_progress"]) for r in all_rows]
        p = {R: sum(1 for x in first if 1 <= x <= R) / len(first) for R in rs_list}
        per_file_p = [sum(1 for r in rs if int(r["first_progress"]) > 0) / len(rs) for rs in files.values()]
        n_p, m_p, se_p = mean_se(per_file_p)
        removed = [(int(r["in_crossings"]) - int(r["out_crossings"])) / max(int(r["in_crossings"]), 1)
                   for r in all_rows if int(r["first_progress"]) > 0]
        removed_abs = [int(r["in_crossings"]) - int(r["out_crossings"])
                       for r in all_rows if int(r["first_progress"]) > 0]
        t_mean = statistics.fmean(t)
        p_full = p[max_rot] if max_rot else 0.0
        s = {
            "family": family, "size": size, "depth": depth, "config": config,
            "diagrams": len(files), "embeddings": len(all_rows),
            "in_crossings_median": statistics.median(int(r["in_crossings"]) for r in all_rows),
            "t_embedding": t_mean, "embed_share": statistics.fmean(e) / t_mean if t_mean > 0 else None,
            "t_over_p": t_mean / p_full if p_full > 0 else math.inf,
            "p_diagram_mean": m_p, "p_diagram_halfwidth": half_width(n_p, se_p),
            "removed_fraction_mean": statistics.fmean(removed) if removed else None,
            "removed_crossings_mean": statistics.fmean(removed_abs) if removed_abs else None,
            "projection_retries": sum(int(r.get("projection_retries", 0) or 0) for r in all_rows),
        }
        for R in rs_list:
            s[f"p{R}"] = p[R]
        out.append(s)
    for s in out:
        ref = next((x for x in out if (x["family"], x["size"], x["depth"], x["config"])
                    == (s["family"], s["size"], s["depth"], today)), None)
        if ref is None or ref["t_over_p"] in (0, math.inf) or s["t_over_p"] == math.inf:
            s["t_over_p_vs_today"] = None
        else:
            s["t_over_p_vs_today"] = s["t_over_p"] / ref["t_over_p"]
    return out, rs_list


# ---- Writing -------------------------------------------------------------------

def write_merged(path, phase, extra):
    """Every row of the phase, with the columns in `extra` (name -> function of row) in front."""
    if not phase.rows:
        return
    names = ["task"] + list(extra) + phase.header
    with open(path, "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(names)
        for r in phase.rows:
            w.writerow([r["task"]] + [fn(r) for fn in extra.values()] + [r.get(h, "") for h in phase.header])


def write_summary(path, rows):
    if not rows:
        return
    names = list(rows[0])
    for r in rows[1:]:
        for k in r:
            if k not in names:
                names.append(k)
    with open(path, "w", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(names)
        for r in rows:
            w.writerow(["" if r.get(k) is None else (f"{r[k]:.6g}" if isinstance(r.get(k), float) else r[k])
                        for k in names])


def status_lines(name, phase):
    if not phase.exists:
        return [f"- **{name}:** not started (no TASKS file)."]
    n = len(phase.tasks)
    done = len(phase.status)
    failed = {k: v for k, v in phase.status.items() if v != 0}
    running = [k for k in range(1, n + 1) if k not in phase.status]
    s = f"- **{name}:** {done} of {n} tasks finished, {len(failed)} with a nonzero exit"
    if running:
        s += f"; not finished: {', '.join(map(str, running))}"
    lines = [s + "."]
    for k, v in sorted(failed.items()):
        why = " (killed by SIGKILL: usually out of memory, or the time limit)" if v == 137 else ""
        err = phase.last_err_line(k)
        lines.append(f"  - task {k} exited {v}{why}" + (f": `{err}`" if err else ""))
    return lines


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True, help="the study's output directory ($STUDY_OUT)")
    ap.add_argument("--run", required=True, help="the run name: pilot reads pilot_generate, pilot_stageA, ...")
    ap.add_argument("--report", help="where to write (default: OUT/RUN_report)")
    ap.add_argument("--baseline", default="lol0_t0", help="Stage A configuration to compare with")
    ap.add_argument("--today", default="today", help="Stage B configuration to compare with")
    a = ap.parse_args(argv)

    gen = Phase(os.path.join(a.out, f"{a.run}_generate"))
    sa = Phase(os.path.join(a.out, f"{a.run}_stageA"))
    sb = Phase(os.path.join(a.out, f"{a.run}_stageB"))
    if not (gen.exists or sa.exists or sb.exists):
        print(f"study_report: no run {a.run} in {a.out}", file=sys.stderr)
        return 2
    report_dir = a.report or os.path.join(a.out, f"{a.run}_report")
    os.makedirs(report_dir, exist_ok=True)

    def size_of(r, key):
        return corpus_parts(r.get(key, ""))[1]

    write_merged(os.path.join(report_dir, "generate.tsv"), gen, {"size": lambda r: size_of(r, "pd_file")})
    write_merged(os.path.join(report_dir, "stageA.tsv"), sa, {"size": lambda r: size_of(r, "file")})
    write_merged(os.path.join(report_dir, "stageB.tsv"), sb, {"size": lambda r: size_of(r, "file"),
                                                              "depth": lambda r: corpus_parts(r["file"])[2]})

    A = stage_a_summary(sa.rows, a.baseline) if sa.rows else []
    B, rs_list = stage_b_summary(sb.rows, a.today) if sb.rows else ([], [])
    write_summary(os.path.join(report_dir, "stageA_summary.tsv"), sorted(A, key=lambda s: size_key((s["family"], s["size"], s["config"]))))
    write_summary(os.path.join(report_dir, "stageB_summary.tsv"),
                  sorted(B, key=lambda s: size_key((s["family"], s["size"])) + (depth_key(s["depth"]), s["config"])))

    md = [f"# Simplify options study: run `{a.run}`", "",
          f"From `{os.path.abspath(a.out)}`, written by `test/cluster/study_report.py`. "
          "How the comparisons work is in the script's header.", "", "## Status", ""]
    md += status_lines("generate", gen) + status_lines("Stage A", sa) + status_lines("Stage B", sb)

    # Groups whose task has not finished or exited nonzero are incomplete; finished Stage B groups with no rows had no stuck diagrams.
    partial = set()
    empty_b = []
    for phase, is_b in ((sa, False), (sb, True)):
        for n in range(1, len(phase.tasks) + 1):
            g = phase.task_group(n)
            if g is None:
                continue
            family, size, depth, _ = g
            if not phase.finished(n) or phase.status[n] != 0:
                partial.add((family, size, depth if is_b else "A"))
            elif is_b and not any(r["task"] == n for r in phase.rows):
                empty_b.append((family, size, depth))

    # Correctness.
    md += ["", "## Correctness", ""]
    checked, bad, fails, unchecked = check_fingerprints(sa.rows)
    if checked == 0:
        md.append(f"No fingerprints in Stage A ({unchecked} runs unchecked): it ran without `--fingerprint`.")
    elif bad:
        md.append(f"**FINGERPRINT DISAGREEMENT on {len(bad)} of {checked} inputs: a knot type changed. "
                  "This stops the study (design section 4).**")
        for f, fps in sorted(bad.items()):
            md.append(f"- `{f}`: " + "; ".join(f"`{fp}`" for fp in fps))
    else:
        md.append(f"Alexander fingerprints agree on all {checked} inputs, across every configuration and "
                  "relabeling (to 1e-5).")
    if fails:
        md.append(f"{fails} runs could not compute a fingerprint (`fail`).")
    if checked and unchecked:
        md.append(f"{unchecked} runs carry no fingerprint.")

    # Corpus.
    if gen.rows:
        md += ["", "## Corpus", ""]
        by = {}
        for r in gen.rows:
            by.setdefault((r["family"], size_of(r, "pd_file")), []).append(r)
        table = []
        for (family, size), rs in sorted(by.items(), key=lambda kv: size_key(kv[0])):
            files = [r for r in rs if r["pd_file"] not in ("-", "")]
            cx = [int(r["crossings"]) for r in files]
            table.append([family, size, len(rs), len(files),
                          fmt_n(statistics.median(int(r["vertices"]) for r in rs)),
                          fmt_n(statistics.median(cx)) if cx else "–",
                          f"{fmt_n(min(cx))}–{fmt_n(max(cx))}" if cx else "–",
                          sum(int(r["projection_retries"]) for r in rs)])
        md.append(md_table(["family", "size", "records", "PD files", "vertices", "crossings (median)",
                            "range", "projection retries"], table))
        md += ["", "Size `?` means a record that projected with no crossings (no PD file)."
               if any(size_of(r, "pd_file") == "?" for r in gen.rows) else ""]

    # Per family and size.
    fams = sorted({(s["family"], s["size"]) for s in A} | {(s["family"], s["size"]) for s in B}, key=size_key)
    for family, size in fams:
        md += ["", f"## {family}, {size}", ""]
        rows_a = [s for s in A if (s["family"], s["size"]) == (family, size)]
        pass_rows = sorted((s for s in rows_a if not s["config"].startswith("reapr_e")),
                           key=lambda s: (s["config"] != a.baseline, s["config"]))
        budget_rows = sorted((s for s in rows_a if s["config"].startswith("reapr_e")),
                             key=lambda s: depth_key(s["config"]))
        if pass_rows:
            files = max(s["files"] for s in pass_rows)
            note = (" (incomplete: a task has not finished or did not exit 0)"
                    if (family, size, "A") in partial else "")
            md += [f"**Stage A, pass phase (Reapr off)**{note}: {files} files × "
                   f"{max(s['runs'] for s in pass_rows) // max(files, 1)} relabelings. Ratios and changes are "
                   f"against `{a.baseline}`, with 95% intervals over the files. ★ = fastest of the same-or-fewer "
                   "quality, and faster than the baseline; ☆ = fastest, but none is distinguishably faster.", ""]
            md.append(md_table(
                ["config", "seconds", "× time", "speed", "crossings", "Δ crossings", "quality", "stuck runs", ""],
                [[s["config"], fmt_s(s["seconds_median_file"]),
                  fmt_ratio(s["log_time_ratio_mean"], s["log_time_ratio_halfwidth"]), s["speed"],
                  fmt_n(s["crossings_median_file"]),
                  fmt_pct(s["crossings_change"], s["crossings_change_halfwidth"]), s["quality"],
                  f"{s['stuck_runs']}/{s['runs']}", s["star"]] for s in pass_rows]))
            md.append("")
            md.append(f"Peak memory (high-water mark of the task's process): "
                      f"{fmt_n(max(s['peak_rss_mib_max'] for s in pass_rows))} MiB.")
            md.append("")
        if budget_rows:
            md += ["**Reapr budgets, end to end** (embeddings × 25 rotations per Rattle call; these runs "
                   "write the stuck corpora for Stage B):", ""]
            md.append(md_table(
                ["config", "seconds", "× time", "crossings", "Δ crossings", "stuck runs", "peak MiB"],
                [[s["config"], fmt_s(s["seconds_median_file"]),
                  fmt_ratio(s["log_time_ratio_mean"], s["log_time_ratio_halfwidth"]),
                  fmt_n(s["crossings_median_file"]),
                  fmt_pct(s["crossings_change"], s["crossings_change_halfwidth"]),
                  f"{s['stuck_runs']}/{s['runs']}", fmt_n(s["peak_rss_mib_max"])] for s in budget_rows]))
            md.append("")

        rows_b = [s for s in B if (s["family"], s["size"]) == (family, size)]
        empties = sorted({d for f, z, d in empty_b if (f, z) == (family, size)}, key=depth_key)
        if not rows_b and empties:
            md += ["**Stage B:** no stuck diagrams at any depth, so there was nothing to test.", ""]
            continue
        if not rows_b:
            continue
        depths = sorted({s["depth"] for s in rows_b}, key=depth_key)
        md += ["**Stage B, today's settings by depth** (depth d0 = left stuck by Stage A's default; eK = "
               "left stuck by a Reapr budget of K embeddings):", ""]
        trows = []
        for d in depths:
            s = next((x for x in rows_b if x["depth"] == d and x["config"] == a.today), None)
            if s is None:
                continue
            ptxt = f"{s['p_diagram_mean']:.2f}"
            h = s["p_diagram_halfwidth"]
            if h not in (None, math.inf):
                lo, hi = max(0.0, s["p_diagram_mean"] - h), min(1.0, s["p_diagram_mean"] + h)
                ptxt += f" ({lo:.2f}–{hi:.2f})"
            trows.append([depth_label(d) + (" (incomplete)" if (family, size, d) in partial else ""),
                          s["diagrams"], s["embeddings"], fmt_n(s["in_crossings_median"])]
                         + [f"{s[f'p{R}']:.2f}" for R in rs_list]
                         + [ptxt, fmt_s(s["t_embedding"]),
                            f"{100 * s['embed_share']:.0f}%" if s["embed_share"] is not None else "–",
                            fmt_s(s["t_over_p"]),
                            f"{100 * s['removed_fraction_mean']:.1f}%" if s["removed_fraction_mean"] is not None else "–"])
        md.append(md_table(["depth", "diagrams", "embeddings", "crossings in"] + [f"p{R}" for R in rs_list]
                           + ["p per diagram", "t", "embedding share", "t/p", "removed when progress"], trows))
        if empties:
            md += ["", "No stuck diagrams at " + ", ".join(depth_label(d) for d in empties) + "."]
        md += ["", f"**Stage B, every configuration:** p = p{rs_list[-1]} and t/p by depth; × = t/p against "
               f"`{a.today}` at the same depth.", ""]
        configs = sorted({s["config"] for s in rows_b}, key=lambda c: (c != a.today, c))
        header = ["config"]
        for d in depths:
            lab = depth_label(d)
            header += [f"{lab} p", f"{lab} t/p", f"{lab} ×"]
        crow = []
        for c in configs:
            line = [c]
            for d in depths:
                s = next((x for x in rows_b if x["depth"] == d and x["config"] == c), None)
                if s is None:
                    line += ["–", "–", "–"]
                else:
                    line += [f"{s[f'p{rs_list[-1]}']:.2f}", fmt_s(s["t_over_p"]),
                             f"{s['t_over_p_vs_today']:.2f}" if s["t_over_p_vs_today"] is not None else "–"]
            crow.append(line)
        md.append(md_table(header, crow))
        md.append("")

    text = "\n".join(md).rstrip() + "\n"
    with open(os.path.join(report_dir, "report.md"), "w") as f:
        f.write(text)
    print(text)
    print(f"study_report: wrote {report_dir}", file=sys.stderr)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
