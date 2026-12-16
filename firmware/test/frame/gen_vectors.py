# [AI-GENERATED: Claude Code]
"""Vectors and physical checks for frame.c (CONTRACTS C8).

Simulates a wand (float maths, test code only): orientation body->world R = Rz(yaw) Ry(pitch) Rx(roll), body axes
X tip / Y left / Z up, world x forward / y left / z up. Accel = R^T (up + linear) * 512 counts/g (a resting axis
pointing up reads +1 g), gyro = body angular rate * 32.8 counts/(deg/s) + bias. Each sequence starts with the
84-sample still calibration of imu_fusion. Runs imu_ref + frame_ref, asserts the physical properties below, and
prints a C header (to stdout) with every sample's inputs and the expected outputs.

Physical checks (tolerances in counts, 512 = 1 g):
  roll / pitch: the same thrust with the wand rolled 60 deg or pitched 25 deg gives the same F/L/U (within 25);
  facing: a gesture made while facing 0, 90 or 200 deg gives the same output (within 3);
  circles: a flat circle moves F and L but not U, an upright circle moves U;
  hold: a push in a fixed room direction while the wand yaws 60 deg stays on F (frame fixed during motion);
  re-aim: after the user turns 90 deg and holds still 1 s, a thrust along the tip is on F again.
"""
import argparse
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "tools"))
sys.path.insert(0, os.path.join(HERE, "..", "imu"))
import frame_ref  # noqa: E402
import imu_ref  # noqa: E402

G = 512.0
DPS = 32.8
DT = 0.01


def rot(yaw, pitch, roll):
    """Body->world rotation matrix. Args: angles in radians. Returns: 3x3 list."""
    cy, sy, cp, sp, cr, sr = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
    rz = [[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]]
    ry = [[cp, 0, sp], [0, 1, 0], [-sp, 0, cp]]
    rx = [[1, 0, 0], [0, cr, -sr], [0, sr, cr]]
    return mm(rz, mm(ry, rx))


def mm(a, b):
    """3x3 matrix product. Args: a, b. Returns: a b."""
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def tr(a):
    """Transpose. Args: a 3x3. Returns: a^T."""
    return [[a[j][i] for j in range(3)] for i in range(3)]


def mv(a, v):
    """Matrix times vector. Args: a 3x3, v 3. Returns: list."""
    return [sum(a[i][k] * v[k] for k in range(3)) for i in range(3)]


def simulate(poses, lins, bias=(30, -20, 12), noise=0, rng=None):
    """Raw samples from a pose track.

    Args: poses (list of (yaw, pitch, roll) radians per sample); lins (list of world linear accel in g);
    bias (gyro bias counts); noise (counts of uniform noise on accel and gyro); rng (random.Random or None).
    Returns: list of (a, w) int triples.
    """
    out = []
    for i, (p, lin) in enumerate(zip(poses, lins)):
        r = rot(*p)
        rn = rot(*poses[min(i + 1, len(poses) - 1)])
        dr = mm(tr(r), rn)   # ~ I + [w dt]x
        wb = [(dr[2][1] - dr[1][2]) / 2 / DT, (dr[0][2] - dr[2][0]) / 2 / DT, (dr[1][0] - dr[0][1]) / 2 / DT]
        acc = mv(tr(r), [lin[0], lin[1], 1.0 + lin[2]])
        a = [max(-2048, min(2047, int(round(x * G + (rng.uniform(-noise, noise) if rng else 0))))) for x in acc]
        w = [max(-32768, min(32767, int(round(math.degrees(x) * DPS + bias[k] + (rng.uniform(-noise, noise) if rng else 0)))))
             for k, x in enumerate(wb)]
        out.append((a, w))
    return out


def run(samples):
    """Feed imu_ref + frame_ref. Args: samples (list of (a, w)). Returns: list of (a, w, ret, out or None)."""
    imu = imu_ref.ImuRef()
    fr = frame_ref.FrameRef()
    rec = []
    for a, w in samples:
        ok, io = imu.feed(a, w)
        o = fr.feed(imu.bias, io["grav"], io["lin"], a, w) if ok else None
        rec.append((a, w, ok, o))
    return rec


def still(n, yaw=0.0, pitch=0.0, roll=0.0):
    """n still poses. Returns: (poses, lins)."""
    return [(yaw, pitch, roll)] * n, [(0.0, 0.0, 0.0)] * n


def bump(n, amp):
    """Smooth 0 -> amp -> -amp -> 0 profile (one push and stop). Returns: list of n floats."""
    return [amp * math.sin(2 * math.pi * i / n) for i in range(n)]


def thrust(yaw, pitch, roll, cal=120, n=100):
    """Still, then a push along the tip's horizontal direction. Returns: (poses, lins), index of the gesture start."""
    p, l = still(cal, yaw, pitch, roll)
    b = bump(n, 0.8)
    p += [(yaw, pitch, roll)] * n
    l += [(v * math.cos(yaw), v * math.sin(yaw), 0.0) for v in b]
    return p, l, cal


def outs(rec, start):
    """Frame outputs from index start. Args: rec, start. Returns: list of [F, L, U]."""
    return [r[3] for r in rec[start:]]


def maxdiff(x, y):
    """Largest per-component difference. Args: x, y lists of triples. Returns: int."""
    return max(abs(p[k] - q[k]) for p, q in zip(x, y) for k in range(3))


def physical(seqs):
    """Run and assert the physical checks; append each sequence to seqs. Args: seqs (list). Returns: None."""
    base_p, base_l, s0 = thrust(0.0, 0.0, 0.0)
    base = run(simulate(base_p, base_l))
    seqs.append(("thrust_level", base))
    ob = outs(base, s0)
    assert max(abs(o[0] - ob[0][0]) for o in ob) > 300, "thrust shows on F"
    # U moves up to ~0.15 g: imu_fusion pulls gravity 1/64 per sample toward the accelerometer during the push
    assert max(abs(o[1]) for o in ob) < 10 and max(abs(o[2] - 512) for o in ob) < 80, "thrust stays off L, near-off U"
    for name, (y, p, r), tol in (("roll60", (0.0, 0.0, math.radians(60)), 25),
                                 ("pitch25", (0.0, math.radians(25), 0.0), 25),
                                 ("face90", (math.radians(90), 0.0, 0.0), 3),
                                 ("face200_roll30", (math.radians(200), 0.0, math.radians(30)), 25)):
        pp, ll, s = thrust(y, p, r)
        rec = run(simulate(pp, ll))
        seqs.append(("thrust_" + name, rec))
        d = maxdiff(outs(rec, s), ob)
        assert d <= tol, "%s differs from level thrust by %d" % (name, d)
    # circles: flat (world x-y plane) vs upright (world x-z plane), wand level, translation only
    for name, plane in (("circle_flat", (0, 1)), ("circle_upright", (0, 2))):
        pp, ll = still(120)
        n = 120
        for i in range(n):
            ph = 2 * math.pi * i / n
            v = [0.0, 0.0, 0.0]
            v[plane[0]] = -0.5 * math.cos(ph)
            v[plane[1]] = -0.5 * math.sin(ph)
            pp.append((0.0, 0.0, 0.0))
            ll.append(tuple(v))
        rec = run(simulate(pp, ll))
        seqs.append((name, rec))
        o = outs(rec, 120)
        span = [max(x[k] for x in o) - min(x[k] for x in o) for k in range(3)]
        if name == "circle_flat":
            assert span[0] > 400 and span[1] > 400 and span[2] < 80, span
        else:
            assert span[0] > 400 and span[2] > 400 and span[1] < 80, span
    # hold: the wand yaws 60 deg during a push along world x; the push must stay on F
    pp, ll = still(120)
    n = 100
    for i in range(n):
        pp.append((math.radians(60) * i / n, 0.0, 0.0))
        ll.append((0.6 * math.sin(2 * math.pi * i / n), 0.0, 0.0))
    rec = run(simulate(pp, ll))
    seqs.append(("hold_during_yaw", rec))
    o = outs(rec, 120)
    assert max(abs(x[0]) for x in o) > 250 and max(abs(x[1]) for x in o) < 60, "push stays on F while the wand turns"
    # re-aim: turn 90 deg (moving), hold still 1 s, then thrust along the new tip direction
    pp, ll = still(120)
    for i in range(50):
        pp.append((math.radians(90) * (i + 1) / 50, 0.0, 0.0))
        ll.append((0.0, 0.0, 0.0))
    p2, l2 = still(100, math.radians(90))
    pp += p2
    ll += l2
    b = bump(100, 0.8)
    pp += [(math.radians(90), 0.0, 0.0)] * 100
    ll += [(0.0, v, 0.0) for v in b]
    rec = run(simulate(pp, ll))
    seqs.append(("reaim_after_turn", rec))
    d = maxdiff(outs(rec, len(pp) - 100), ob[:100])
    assert d <= 25, "after re-aim the thrust is on F again (diff %d)" % d


def random_seqs(seqs, rng, count):
    """Random tracks with noise, fast rotations, tip near vertical and clipped values. Args: seqs, rng, count."""
    for s in range(count):
        n = 400
        pp, ll = still(100, rng.uniform(-3, 3), rng.uniform(-1.5, 1.5), rng.uniform(-3, 3))
        y, p, r = pp[-1]
        for i in range(n):
            y += rng.gauss(0, 0.08 if s % 3 else 0.4)
            p = max(-1.57, min(1.57, p + rng.gauss(0, 0.05 if s % 3 else 0.3)))
            r += rng.gauss(0, 0.08)
            pp.append((y, p, r))
            amp = 4.5 if s % 5 == 0 else 1.0
            ll.append((rng.uniform(-amp, amp), rng.uniform(-amp, amp), rng.uniform(-amp, amp)))
        seqs.append(("random_%d" % s, run(simulate(pp, ll, bias=(rng.randint(-600, 600), rng.randint(-600, 600),
                                                                  rng.randint(-600, 600)), noise=20, rng=rng))))
    # tip straight up and straight down (fallback path)
    for name, pitch in (("tip_up", -math.pi / 2), ("tip_down", math.pi / 2)):
        pp, ll = still(200, 0.3, pitch, 0.2)
        seqs.append((name, run(simulate(pp, ll))))
    # extreme raw values: full-scale gyro and accel
    smp = [([0, 0, 512], [0, 0, 0])] * 90
    smp += [([rng.randint(-2048, 2047) for _ in range(3)], [rng.randint(-32768, 32767) for _ in range(3)])
            for _ in range(600)]
    seqs.append(("extreme", run(smp)))


def emit(seqs):
    """Print the C header. Args: seqs (list of (name, rec)). Returns: None."""
    p = sys.stdout.write
    p("/* generated by gen_vectors.py - do not edit */\n#ifndef FRAME_VECTORS_H\n#define FRAME_VECTORS_H\n")
    p("#include <stdint.h>\ntypedef struct { int16_t a[3]; int16_t w[3]; int8_t ret; int16_t o[3]; } fv_t;\n")
    p("typedef struct { const char *name; uint32_t start; uint32_t count; } fv_seq_t;\n")
    p("static const fv_t fv[] = {\n")
    idx = []
    k = 0
    for name, rec in seqs:
        idx.append((name, k, len(rec)))
        for a, w, ok, o in rec:
            o = o or [0, 0, 0]
            p("{{%d,%d,%d},{%d,%d,%d},%d,{%d,%d,%d}},\n" % (a[0], a[1], a[2], w[0], w[1], w[2], 1 if ok else 0, o[0], o[1], o[2]))
            k += 1
    p("};\nstatic const fv_seq_t fv_seq[] = {\n")
    for name, st, n in idx:
        p("{\"%s\", %du, %du},\n" % (name, st, n))
    p("};\n#define FV_NSEQ %du\n#endif\n" % len(idx))


def main():
    """Entry point: physical checks, random sequences, header on stdout. Returns: None."""
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()
    seqs = []
    physical(seqs)
    random_seqs(seqs, random.Random(args.seed), 12)
    print("frame physical checks passed", file=sys.stderr)
    emit(seqs)


if __name__ == "__main__":
    main()
# [END AI-GENERATED]
