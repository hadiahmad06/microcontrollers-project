#!/usr/bin/env python3
# [AI-GENERATED: Claude Code]
"""Render the slide deck and the talk script from one parameter file.

Reads params.toml (plus command-line overrides) and writes:
  build/params.tex   \\param{key} definitions used by slides.tex
  build/members.tex  one Beamer frame per [[members]] entry
  build/script.md    script.template.md with every {{key}} filled in
and, unless --no-pdf, runs pdflatex twice to make build/slides.pdf.

Usage:
  python3 build.py                                   # draft: tentative values marked
  python3 build.py --final                           # no tentative marks
  python3 build.py --set results.acc_test=91.2       # override any key (repeatable)
  python3 build.py --model-report ../out/real1/report.json   # import accuracy numbers
  python3 build.py --no-pdf                          # only regenerate tex/md

Standard library only (Python >= 3.11 for tomllib).
"""
import argparse
import json
import re
import shutil
import subprocess
import sys
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE / "build"
CLASS_NAMES = ["none", "swipe right", "swipe left", "raise", "push down",
               "circle CW", "circle CCW", "twist", "thrust"]


def flatten(obj, prefix=""):
    """Flatten nested tables/arrays-of-tables to {"a.b": value}.

    Args:
        obj: parsed TOML value (dict, list or scalar).
        prefix: dotted key of obj.
    Returns:
        dict mapping dotted keys to leaf values; lists of scalars/pairs stay lists,
        lists of tables are indexed ("members.0.name").
    """
    out = {}
    if isinstance(obj, dict):
        for k, v in obj.items():
            out.update(flatten(v, f"{prefix}.{k}" if prefix else k))
    elif isinstance(obj, list) and obj and all(isinstance(x, dict) for x in obj):
        for i, v in enumerate(obj):
            out.update(flatten(v, f"{prefix}.{i}"))
        out[prefix + ".count"] = len(obj)
    else:
        out[prefix] = obj
    return out


def set_dotted(params, key, value):
    """Set params["a.b"] = value, parsing value as a number when it looks like one.

    Args:
        params: flat parameter dict (modified in place).
        key: dotted key.
        value: string from the command line.
    Returns:
        None.
    """
    try:
        value = json.loads(value)          # numbers, lists, quoted strings
    except (json.JSONDecodeError, TypeError):
        pass
    params[key] = value


def import_report(params, path):
    """Copy accuracy numbers from a train.py report.json into results.*.

    Args:
        params: flat parameter dict (modified in place).
        path: path to report.json.
    Returns:
        None.
    """
    rep = json.loads(Path(path).read_text())
    t = rep["test"]
    params["results.acc_test"] = f"{100 * t['int_acc']:.1f}"
    lo, hi = t["int_ci"]
    params["results.acc_ci"] = f"{100 * lo:.1f}--{100 * hi:.1f}"
    params["results.n_test"] = t["n"]
    params["results.n_windows"] = rep["n_total"]
    params["results.reject_rate"] = f"{100 * t['reject_rate_gestures']:.1f}"
    params["results.float_int_agree"] = f"{100 * t['agreement']:.0f}"
    cm = t["confusion"]
    recall = [(row[i] / sum(row) if sum(row) else 0.0, i) for i, row in enumerate(cm) if i > 0]
    recall.sort()
    worst = [f"{CLASS_NAMES[i]} ({100 * r:.0f} %)" for r, i in recall[:2]]
    top = max(r for r, _ in recall)
    best = [CLASS_NAMES[i] for r, i in recall if r == top][:3]
    params["results.worst_classes"] = ", ".join(worst)
    params["results.best_classes"] = f"{', '.join(best)} ({100 * top:.0f} %)"


TEX_ESC = {"\\": r"\textbackslash{}", "&": r"\&", "%": r"\%", "$": r"\$", "#": r"\#",
           "_": r"\_", "{": r"\{", "}": r"\}", "~": r"\textasciitilde{}", "^": r"\^{}"}


def tex_escape(s):
    """Escape LaTeX special characters in s.

    Args:
        s: any value (converted with str()).
    Returns:
        LaTeX-safe string.
    """
    return "".join(TEX_ESC.get(c, c) for c in str(s))


def to_tex(key, value):
    """Render one value as LaTeX.

    Args:
        key: dotted key ("_tex" suffix = raw LaTeX).
        value: scalar, list of scalars (itemize) or list of pairs (two-column table rows).
    Returns:
        LaTeX string.
    """
    if isinstance(value, list):
        if value and all(isinstance(v, list) for v in value):
            return "".join(rf"\texttt{{{tex_escape(a)}}} & {tex_escape(b)} \\[1pt] " for a, b in value)
        return r"\begin{itemize}" + "".join(r"\item " + tex_escape(v) for v in value) + r"\end{itemize}"
    return str(value) if key.endswith("_tex") else tex_escape(value)


def to_md(value):
    """Render one value as Markdown for the talk script.

    Args:
        value: scalar or list.
    Returns:
        Markdown string.
    """
    if isinstance(value, list):
        return "\n".join(f"- {' — '.join(map(str, v)) if isinstance(v, list) else v}" for v in value)
    return str(value)


def is_tentative(key, tentative):
    """True when key, or a parent of key, is listed as tentative."""
    return any(key == t or key.startswith(t + ".") for t in tentative)


def write_params_tex(params, tentative, final):
    """Write build/params.tex: one \\param definition per key."""
    lines = ["% generated by build.py: edit params.toml, not this file"]
    for key, value in sorted(params.items()):
        body = to_tex(key, value)
        if not final and is_tentative(key, tentative):
            body = r"\tent{" + body + "}"
        lines.append(r"\expandafter\def\csname param@" + key + r"\endcsname{" + body + "}")
    lines.append(r"\draft" + ("false" if final else "true"))
    (BUILD / "params.tex").write_text("\n".join(lines) + "\n")


def write_members_tex(params):
    """Write build/members.tex: one frame per member, filled from members.N.* keys."""
    frames = []
    for i in range(params.get("members.count", 0)):
        frames.append(
            r"\begin{frame}{\param{members.%d.name}: \param{members.%d.role}}" % (i, i) + "\n"
            r"\param{members.%d.points}" % i + "\n"
            r"\end{frame}" + "\n")
    (BUILD / "members.tex").write_text("% generated by build.py\n" + "\n".join(frames))


def render_script(params, tentative, final):
    """Fill script.template.md; {{#members}}...{{/members}} repeats per member with {{m.key}}.

    Returns:
        (text, missing): rendered Markdown and the set of keys not found.
    """
    tpl = (HERE / "script.template.md").read_text()
    missing = set()

    def expand_members(m):
        block = m.group(1)
        return "".join(block.replace("{{m.", "{{members.%d." % i)
                       for i in range(params.get("members.count", 0)))

    tpl = re.sub(r"\{\{#members\}\}(.*?)\{\{/members\}\}", expand_members, tpl, flags=re.S)

    def fill(m):
        key = m.group(1).strip()
        if key not in params:
            missing.add(key)
            return f"??{key}??"
        text = to_md(params[key])
        if not final and is_tentative(key, tentative):
            text += " [?]"
        return text

    return re.sub(r"\{\{([^{}#/]+)\}\}", fill, tpl), missing


def check_tex_keys(params):
    """Return the \\param{...} keys used in slides.tex that are not defined."""
    used = set(re.findall(r"\\param\{([^}]+)\}", (HERE / "slides.tex").read_text()))
    return {k for k in used if k not in params}


def timing_report(params):
    """Print the planned talk length against timing.target_s."""
    t = {k[7:]: v for k, v in params.items() if k.startswith("timing.") and k != "timing.target_s"}
    members = params.get("members.count", 0)
    total = sum(v for k, v in t.items() if k != "member") + t.get("member", 0) * members
    target = params.get("timing.target_s", 420)
    print(f"planned talk: {total // 60}:{total % 60:02d} (target {target // 60}:{target % 60:02d}; "
          f"rubric full marks 5:00-9:00)")


def main():
    """Command-line entry point. Returns the process exit code."""
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--params", default=str(HERE / "params.toml"))
    ap.add_argument("--set", action="append", default=[], metavar="KEY=VALUE")
    ap.add_argument("--model-report", metavar="REPORT_JSON")
    ap.add_argument("--final", action="store_true", help="hide tentative marks")
    ap.add_argument("--no-pdf", action="store_true")
    args = ap.parse_args()

    raw = tomllib.loads(Path(args.params).read_text())
    tentative = raw.pop("tentative", [])
    params = flatten(raw)
    if args.model_report:
        import_report(params, args.model_report)
    for kv in args.set:
        key, _, value = kv.partition("=")
        set_dotted(params, key.strip(), value)

    BUILD.mkdir(exist_ok=True)
    write_params_tex(params, tentative, args.final)
    write_members_tex(params)
    script, missing = render_script(params, tentative, args.final)
    (BUILD / "script.md").write_text(script)
    missing |= check_tex_keys(params)
    if missing:
        print("WARNING: undefined keys:", ", ".join(sorted(missing)), file=sys.stderr)
    timing_report(params)

    if not args.no_pdf:
        tex = shutil.which("pdflatex")
        if not tex:
            print("pdflatex not found; tex files are in build/", file=sys.stderr)
            return 1
        for _ in range(2):
            r = subprocess.run([tex, "-interaction=nonstopmode", "-halt-on-error",
                                "-output-directory", str(BUILD), str(HERE / "slides.tex")],
                               cwd=HERE, capture_output=True, text=True)
            if r.returncode:
                print(r.stdout[-3000:], file=sys.stderr)
                return r.returncode
        print("wrote", BUILD / "slides.pdf", "and", BUILD / "script.md")
    return 0


if __name__ == "__main__":
    sys.exit(main())
# [END AI-GENERATED]
