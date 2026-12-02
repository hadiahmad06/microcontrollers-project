#!/usr/bin/env python3
# [AI-GENERATED: Claude Code]
"""Vector generator for the tap suite (ticket TAP-1T).

Writes a C header with run-length encoded sample streams and the indices at which tap_feed must
return true, computed with tap_ref.TapRef (an independent reference of MPU spec section 5).
The directed streams are built in terms of the compile-time parameters, so the same generator
serves the default build and a build with -DTAP_THS=... overrides.

  python3 gen_vectors.py [--ths N --limit N --latency N --window N] [--seed N] > build/vectors.h

Streams flagged `sim` are also compiled for the 16-bit-int AVR target (8 KB RAM, const arrays
live in RAM there); the others are host-only. Each directed stream asserts its hand-derived
expectation against TapRef, so a wrong reference fails here, not silently.
"""
import argparse
import random
import sys

from tap_ref import TapRef, trunc_div

LO, HI = -2048, 2047
SIM_BUDGET = 3600  # bytes of segment+expectation data allowed in the AVR build


class Builder:
    """Builds one sample stream while tracking the detector baseline, so hp can be made exact."""

    def __init__(self, params):
        """Start an empty stream.

        Args:
            params: dict with ths, limit, latency, window.

        Returns:
            None.
        """
        self.p = params
        self.r = TapRef(**params)
        self.samples = []

    def emit(self, s):
        """Append one sample (and advance the internal reference).

        Args:
            s: 3-sequence of ints in range.

        Returns:
            None.
        """
        s = tuple(int(v) for v in s)
        assert all(LO <= v <= HI for v in s), s
        self.samples.append(s)
        self.r.feed(s)

    def pos(self):
        """Index the next appended sample will get.

        Returns:
            int.
        """
        return len(self.samples)

    def rest(self, n):
        """Append n samples equal to the current baseline (hp = 0).

        Args:
            n: count.

        Returns:
            None.
        """
        for _ in range(n):
            self.emit(self.r.base)

    def spike(self, axis, mag, n, sign=None):
        """Append n samples whose hp on `axis` is exactly sign*mag.

        Args:
            axis: 0..2.
            mag: hp magnitude (>= 0).
            n: number of samples.
            sign: +1, -1 or None (None re-picks, per sample, the sign that keeps it in range).

        Returns:
            None.
        """
        for _ in range(n):
            sg = sign if sign is not None else (-1 if self.r.base[axis] >= 0 else 1)
            s = list(self.r.base)
            s[axis] += sg * mag
            if not (LO <= s[axis] <= HI):
                raise ValueError("spike out of range (base %r, hp %d)" % (self.r.base, sg * mag))
            self.emit(s)


def double(p, name, len1, gap, len2, axis=0, s1=None, s2=None, mag1=None, mag2=None,
           first=(0, 0, 0), expect=None):
    """Directed double-tap stream: tap(len1), `gap` rest samples (b0..), tap(len2), 3 rest samples.

    Args:
        p: parameter dict.
        name: stream name.
        len1: above samples in the first tap.
        gap: samples between the taps; the second tap starts `gap` samples after b0.
        len2: above samples in the second tap.
        axis: axis carrying the taps.
        s1: sign of tap 1 (None = auto); s2: sign of tap 2.
        mag1: hp magnitude of tap 1 (default ths + 232); mag2 likewise.
        first: first (priming) sample.
        expect: override of the hand-derived expectation (True/False); None = derive.

    Returns:
        (name, samples, expected index list).
    """
    ths, lim, lat, win = p["ths"], p["limit"], p["latency"], p["window"]
    mag1 = ths + 232 if mag1 is None else mag1
    mag2 = ths + 232 if mag2 is None else mag2
    b = Builder(p)
    b.emit(first)
    b.rest(2)
    b.spike(axis, mag1, len1, s1)
    b.rest(gap)
    b.spike(axis, mag2, len2, s2)
    end = b.pos()
    b.rest(3)
    ok = (mag1 >= ths and len1 <= lim and mag2 >= ths and len2 <= lim and lat + 1 <= gap <= lat + win)
    exp = [end] if ok else []
    if expect is not None:
        assert expect == ok, name
    return name, b.samples, exp


def make_directed(p):
    """All directed streams for the given parameters.

    Args:
        p: parameter dict (ths, limit, latency, window).

    Returns:
        List of (name, samples, expected, sim_flag).
    """
    ths, lim, lat, win = p["ths"], p["limit"], p["latency"], p["window"]
    out = []

    def add(t, sim=True):
        out.append((t[0], t[1], t[2], sim))

    # exact second-tap boundaries: first above sample at gap samples after b0
    for g in sorted({1, lat - 1, lat, lat + 1, lat + 2, lat + win - 1, lat + win, lat + win + 1,
                     lat + win + 7, 2 * (lat + win)}):
        if g >= 1:
            add(double(p, "gap_%d" % g, 1, g, 1), g in (lat, lat + 1, lat + win, lat + win + 1))
    # tap lengths
    for n in range(1, lim + 4):
        add(double(p, "len1_%d" % n, n, lat + 1, 1), n in (1, lim, lim + 1))
        add(double(p, "len2_%d" % n, 1, lat + 1, n), n in (1, lim, lim + 1))
    add(double(p, "len1_long", 30, lat + 1, 1), False)
    add(double(p, "len2_long", 1, lat + 1, 30), False)
    add(double(p, "len_both_max", lim, lat + win, lim), True)
    add(double(p, "len_both_over", lim + 1, lat + 1, lim + 1), False)
    # each axis, both signs
    for axis in range(3):
        for sg, tag in ((1, "p"), (-1, "n")):
            add(double(p, "axis%d_%s" % (axis, tag), 1, lat + 1, 1, axis=axis, s1=sg, s2=sg), True)
    add(double(p, "axis_mixed", 2, lat + 3, 3, axis=1, s1=1, s2=-1), True)
    # threshold exactly: ths counts, ths-1 does not (each tap, each sign, each axis)
    for axis in range(3):
        for sg, tag in ((1, "p"), (-1, "n")):
            add(double(p, "thr_eq_ax%d_%s" % (axis, tag), 1, lat + 1, 1, axis=axis, s1=sg, s2=sg,
                       mag1=ths, mag2=ths), axis == 0 or tag == "n")
    for sg, tag in ((1, "p"), (-1, "n")):
        add(double(p, "thr_m1_tap1_%s" % tag, 1, lat + 1, 1, s1=sg, s2=sg, mag1=ths - 1, mag2=ths), True)
        add(double(p, "thr_m1_tap2_%s" % tag, 1, lat + 1, 1, s1=sg, s2=sg, mag1=ths, mag2=ths - 1), True)
        add(double(p, "thr_p1_%s" % tag, 1, lat + 1, 1, s1=sg, s2=sg, mag1=ths + 1, mag2=ths + 1), True)
    # truncation toward zero on a negative hp that is not a multiple of 8 (floor would be off by one)
    for s1, s2, tag in ((-1, -1, "nn"), (-1, 1, "np"), (1, -1, "pn"), (1, 1, "pp")):
        add(double(p, "trunc_%s" % tag, 1, lat + 1, 1, s1=s1, s2=s2, mag1=ths + 233, mag2=ths), True)
        add(double(p, "trunc9_%s" % tag, 1, lat + 1, 1, s1=s1, s2=s2, mag1=ths + 231, mag2=ths), tag == "nn")
        add(double(p, "truncm_%s" % tag, 1, lat + 1, 1, s1=s1, s2=s2, mag1=ths + 233, mag2=ths - 1), tag == "nn")
    # priming: a large first sample is the baseline, not a tap
    b = Builder(p)
    b.emit((2000, -1800, 1500))
    b.rest(60)
    out.append(("prime_const", b.samples, [], True))
    add(double(p, "prime_double", 1, lat + 1, 1, axis=0, first=(2000, -1800, 1500)), True)
    add(double(p, "prime_double_y", 1, lat + 1, 1, axis=1, first=(-2048, 2047, -2048)), False)
    b = Builder(p)
    b.emit((2047, 2047, 2047))
    b.spike(0, ths, 1, -1)
    b.rest(lat + 1)
    b.spike(0, ths, 1, -1)
    end = b.pos()
    b.rest(2)
    out.append(("prime_then_taps", b.samples, [end], True))
    # triple and quadruple taps
    for ntap in (3, 4):
        b = Builder(p)
        b.emit((0, 0, 0))
        b.rest(2)
        exp = []
        for i in range(ntap):
            b.spike(i % 3, ths + 232, 1)
            if i % 2 == 1:
                exp.append(b.pos())
            b.rest(lat + 1)
        b.rest(3)
        out.append(("taps_%d" % ntap, b.samples, exp, True))
    # a long (gesture-like) first tap, then a short tap pair: QUIET must swallow the first
    b = Builder(p)
    b.emit((0, 0, 0))
    b.rest(2)
    b.spike(0, ths + 232, lim + 3)
    b.rest(1)
    b.spike(0, ths + 232, 1)
    b.rest(lat + 1)
    b.spike(0, ths + 232, 1)
    end = b.pos()
    b.rest(3)
    # after QUIET the first below sample returns to IDLE; tap, gap, tap then is a normal double
    out.append(("quiet_then_double", b.samples, [end], True))
    # a slow swing of ths*1.2 amplitude, period 200 samples: hp stays well below the threshold
    import math
    amp = int(ths * 1.2)
    sw = [(int(amp * math.sin(2 * math.pi * i / 200.0)), int(amp * math.sin(2 * math.pi * i / 200.0 + 2.0)),
           int(amp * math.cos(2 * math.pi * i / 200.0))) for i in range(400)]
    out.append(("slow_swing", sw, [], False))
    # extreme values, no overflow: +-2048 alternating (hp up to 4095), then constant
    alt = []
    for i in range(40):
        alt.append((HI, LO, HI) if i % 2 == 0 else (LO, HI, LO))
    alt.extend([(LO, LO, LO)] * 20)
    out.append(("extreme_alt", alt, TapRef(**p).run(alt), True))
    return out


def make_random(p, seed, nsamp, spiky=True):
    """Random stream: noise below threshold plus randomly placed spikes near the boundaries.

    Args:
        p: parameter dict.
        seed: random seed.
        nsamp: approximate number of samples.
        spiky: if False, plain uniform noise over the full range.

    Returns:
        List of samples (tuples).
    """
    ths, lim, lat, win = p["ths"], p["limit"], p["latency"], p["window"]
    rnd = random.Random(seed)
    b = Builder(p)
    b.emit((rnd.randint(LO, HI), rnd.randint(LO, HI), rnd.randint(LO, HI)))
    clamp = lambda v: max(LO, min(HI, v))  # noqa: E731
    while b.pos() < nsamp:
        r = rnd.random()
        if r < 0.55:  # a tap: random length, magnitude near the threshold
            n = rnd.choice([1, 1, 2, lim, lim + 1, rnd.randint(1, lim + 3)])
            mag = rnd.choice([ths - 1, ths, ths + 1, ths + rnd.randint(0, 600), rnd.randint(1, ths + 600)])
            axis = rnd.randrange(3)
            sign = rnd.choice([-1, 1])
            for _ in range(n):
                s = list(b.r.base)
                s[axis] = clamp(s[axis] + sign * mag)
                b.emit(s)
            gap_c = [lat - 1, lat, lat + 1, lat + win - 1, lat + win, lat + win + 1, rnd.randint(1, lat + win + 15)]
            g = rnd.choice(gap_c)
        else:
            g = rnd.randint(1, 12)
        amp = rnd.choice([0, ths // 4, ths - 1, ths // 2])
        for _ in range(max(g, 0)):
            s = [clamp(b.r.base[a] + rnd.randint(-amp, amp)) for a in range(3)]
            b.emit(s)
    return b.samples


def rle(samples):
    """Run-length encode samples.

    Args:
        samples: list of tuples.

    Returns:
        List of (x, y, z, n) with n <= 65535.
    """
    out = []
    for s in samples:
        if out and out[-1][:3] == s and out[-1][3] < 65535:
            out[-1] = (s[0], s[1], s[2], out[-1][3] + 1)
        else:
            out.append((s[0], s[1], s[2], 1))
    return out


def main(argv):
    """Generate the header on stdout.

    Args:
        argv: command line arguments (without the program name).

    Returns:
        Process exit code.
    """
    ap = argparse.ArgumentParser()
    ap.add_argument("--ths", type=int, default=768)
    ap.add_argument("--limit", type=int, default=4)
    ap.add_argument("--latency", type=int, default=16)
    ap.add_argument("--window", type=int, default=48)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--nhost", type=int, default=4000, help="samples per host-only random stream")
    a = ap.parse_args(argv)
    p = dict(ths=a.ths, limit=a.limit, latency=a.latency, window=a.window)

    streams = []  # (name, samples, expected, sim)
    for name, samples, exp, sim in make_directed(p):
        ref = TapRef(**p).run(samples)
        assert ref == exp, "directed stream %s: ref %r != hand-derived %r" % (name, ref, exp)
        streams.append((name, samples, exp, sim))
    n_dir = len(streams)

    def add_random(name, seed, n, sim):
        s = make_random(p, seed, n)
        streams.append((name, s, TapRef(**p).run(s), sim))

    add_random("random_sim", a.seed + 100, 90, True)
    for k in range(6):
        add_random("random_%d" % k, a.seed * 1000 + k, a.nhost, False)
    rr = random.Random(a.seed + 7)
    ext = [tuple(rr.choice((LO, HI)) for _ in range(3)) for _ in range(3000)]
    streams.append(("extreme_rand", ext, TapRef(**p).run(ext), False))
    noise = [tuple(rr.randint(LO, HI) for _ in range(3)) for _ in range(3000)]
    streams.append(("noise_full", noise, TapRef(**p).run(noise), False))
    assert sum(len(s[2]) for s in streams[n_dir:]) > 20, "random streams produce too few double taps"

    sim_bytes = 0
    o = []
    o.append("// [AI-GENERATED: Claude Code]")
    o.append("/* Generated by gen_vectors.py (ths=%d limit=%d latency=%d window=%d seed=%d). Do not edit. */"
             % (p["ths"], p["limit"], p["latency"], p["window"], a.seed))
    o.append("#ifndef TAP_VECTORS_H\n#define TAP_VECTORS_H\n#include <stdint.h>\n#include <stddef.h>")
    o.append("#define VEC_THS %d\n#define VEC_LIMIT %d\n#define VEC_LATENCY %d\n#define VEC_WINDOW %d"
             % (p["ths"], p["limit"], p["latency"], p["window"]))
    o.append("#ifdef __AVR__\n#define VNAME(s) ((const char *)0)\n#else\n#define VNAME(s) (s)\n#endif")
    o.append("typedef struct { int16_t v[3]; uint16_t n; } vec_seg_t;")
    o.append("typedef struct { const char *name; const vec_seg_t *seg; uint16_t nseg; const uint16_t *exp; "
             "uint16_t nexp; uint16_t total; } vec_stream_t;")
    table = []
    for i, (name, samples, exp, sim) in enumerate(streams):
        segs = rle(samples)
        if sim:
            sim_bytes += 8 * len(segs) + 2 * max(1, len(exp))
        guard = "" if sim else "#ifndef __AVR__\n"
        end = "" if sim else "#endif\n"
        body = ",".join("{{%d,%d,%d},%d}" % s for s in segs)
        e = ",".join(str(x) for x in exp) if exp else "0"
        o.append("%sstatic const vec_seg_t SEG_%d[] = {%s};\nstatic const uint16_t EXP_%d[] = {%s};\n%s"
                 % (guard, i, body, i, e, end))
        table.append("%s  {VNAME(\"%s\"), SEG_%d, %d, EXP_%d, %d, %d},\n%s"
                     % (guard, name, i, len(segs), i, len(exp), len(samples), end))
    o.append("static const vec_stream_t STREAMS[] = {\n" + "".join(table) + "};")
    o.append("#define NSTREAMS (sizeof(STREAMS) / sizeof(STREAMS[0]))")
    o.append("#endif\n// [END AI-GENERATED]")
    sys.stdout.write("\n".join(o) + "\n")
    tot = sum(len(s[1]) for s in streams)
    sys.stderr.write("gen_vectors: %d streams (%d directed), %d samples, %d double taps expected, "
                     "AVR data ~%d bytes\n" % (len(streams), n_dir, tot, sum(len(s[2]) for s in streams), sim_bytes))
    if sim_bytes > SIM_BUDGET:
        sys.stderr.write("gen_vectors: AVR data %d exceeds budget %d\n" % (sim_bytes, SIM_BUDGET))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
# [END AI-GENERATED]
