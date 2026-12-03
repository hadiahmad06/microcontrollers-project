#!/usr/bin/env python3
# [AI-GENERATED: Claude Code]
"""Vector generator for the imu suite (ticket IMU-1T).

Writes a C header with op sequences (init / feed) and, for each op, the expected return value,
outputs and filter state, all computed by imu_ref.ImuRef (an independent model of
MODE5_spec.md section 2). Also writes physical-sanity streams (rotation about x and y, an
accelerometer step) whose expected values come from closed-form maths, not from the model.

  python3 gen_vectors.py [--seed N] > build/vectors.h

Op kinds: 0 = imu_init at sequence start (C fills the state with garbage first),
          1 = imu_feed, 2 = imu_init in the middle of a stream (state is live).
"""
import argparse
import math
import random
import sys

from imu_ref import (ImuRef, cdiv, w_for_d, IMU_CAL_SKIP, IMU_CAL_N, IMU_TURN, IMU_D_CLAMP,
                     IMU_G_CLAMP)

NCAL = IMU_CAL_SKIP + IMU_CAL_N
A_LO, A_HI = -2048, 2047
W_LO, W_HI = -32768, 32767
ROT_TOL = 4        # counts; justification in test_imu.c
SHAKE_TOL = 2      # counts


class Seq:
    """One named sequence of ops with the model's expectations recorded per op."""

    def __init__(self, name, model):
        """Start a sequence with an imu_init op (kind 0).

        Args:
            name: group name shown by the C test.
            model: shared ImuRef (its coverage counters accumulate over all sequences).

        Returns:
            None.
        """
        self.name = name
        self.m = model
        self.ops = []
        self.init(0)

    def _rec(self, kind, a, w, ret, out):
        """Append one op record.

        Args:
            kind: 0/1/2.
            a: accel 3-seq.
            w: gyro 3-seq.
            ret: bool expected return.
            out: dict or None.

        Returns:
            None.
        """
        g, bs, b, h, n = self.m.state()
        o = out or {"grav": [0, 0, 0], "lin": [0, 0, 0], "heading": 0}
        self.ops.append((kind, list(a), list(w), int(ret), o["grav"], o["lin"], o["heading"], g, bs, b, h, n))

    def init(self, kind=2):
        """Append an imu_init op.

        Args:
            kind: 0 at sequence start, 2 mid-stream.

        Returns:
            None.
        """
        self.m.init()
        self._rec(kind, (0, 0, 0), (0, 0, 0), False, None)

    def feed(self, a, w):
        """Append one imu_feed op.

        Args:
            a: accel 3-seq.
            w: gyro 3-seq.

        Returns:
            bool, the expected return value.
        """
        a = tuple(int(v) for v in a)
        w = tuple(int(v) for v in w)
        ret, out = self.m.feed(a, w)
        self._rec(1, a, w, ret, out)
        return ret

    def calibrate(self, a_last, win, a_win=None, skip_w=None, skip_a=None):
        """Feed the 84 calibration samples.

        Args:
            a_last: accel of the 84th sample (sets g).
            win: list of 64 gyro triples for the window, or a single triple repeated.
            a_win: accel for window samples before the last (default a_last).
            skip_w: gyro triple for the 20 skip samples (default junk).
            skip_a: accel triple for the 20 skip samples (default junk).

        Returns:
            None.
        """
        if isinstance(win[0], int):
            win = [tuple(win)] * IMU_CAL_N
        for i in range(IMU_CAL_SKIP):
            self.feed(skip_a or (A_HI, A_LO, 77), skip_w or (30000, -30000, 12345))
        for i in range(IMU_CAL_N):
            last = i == IMU_CAL_N - 1
            self.feed(a_last if last else (a_win or a_last), win[i])


def window_for_sum(s):
    """64 values whose sum is exactly s, each int16.

    Args:
        s: wanted sum, |s| <= 64*32768-ish.

    Returns:
        list of 64 ints.
    """
    base = cdiv(s, IMU_CAL_N)
    rem = s - base * IMU_CAL_N
    vals = [base] * IMU_CAL_N
    step = 1 if rem > 0 else -1
    for i in range(abs(rem)):
        vals[i] += step
    assert sum(vals) == s and all(W_LO <= v <= W_HI for v in vals)
    return vals


def directed(model):
    """Build the directed sequences.

    Args:
        model: shared ImuRef.

    Returns:
        list of Seq.
    """
    seqs = []
    G1 = (0, 0, 512)

    # --- calibration timing: false for exactly 84 samples, junk in the skip window ignored
    s = Seq("cal_basic", model)
    win = [(100 + (i % 5), -200 - (i % 3), 300 + (i % 7)) for i in range(IMU_CAL_N)]
    s.calibrate((10, -20, 500), win, a_win=(1, 2, 3))
    for i in range(30):
        s.feed((10, -20, 500), (100, -200, 300))
    seqs.append(s)

    # --- bias averaging with negative / positive sums: truncation toward zero
    sums = [(-1, -63, -64), (-65, -127, -128), (-129, 63, 65), (1, 64, 127), (-5, -191, -193),
            (-32768 * 64, 32767 * 64, -32768 * 64 + 1)]
    for n, (sx, sy, sz) in enumerate(sums):
        s = Seq("cal_bias_sum_%d" % n, model)
        wx, wy, wz = window_for_sum(sx), window_for_sum(sy), window_for_sum(sz)
        s.calibrate((0, 0, 512), list(zip(wx, wy, wz)))
        for i in range(4):
            s.feed((0, 0, 512), (wx[0], wy[0], wz[0]))
        seqs.append(s)

    # --- gravity clamp at the end of calibration (a*64 = +-131072/131008 -> +-65535)
    for n, a in enumerate([(2047, -2048, 2047), (-2048, 2047, -2048), (2048, -2048, 100), (1023, 1024, -1024),
                           (1025, -1025, 0)]):
        s = Seq("cal_g_clamp_%d" % n, model)
        s.calibrate(a, (0, 0, 0), a_win=(5, 5, 5))
        for i in range(5):
            s.feed(a, (0, 0, 0))
        seqs.append(s)

    # --- g is taken from the 84th sample, not an average, and cal restarts after init mid-window
    s = Seq("cal_restart", model)
    for i in range(50):
        s.feed((i, -i, 512), (i * 100, 5, -5))
    s.init()
    s.calibrate((300, 301, 302), (7, 8, 9))
    s.feed((300, 301, 302), (7, 8, 9))
    s.init()
    for i in range(83):
        s.feed((1, 2, 3), (4, 5, 6))
    s.init()
    s.calibrate((9, 9, 9), (1, 1, 1))
    s.feed((9, 9, 9), (500, 0, 0))
    seqs.append(s)

    # --- d clamp: bias -32768 on all axes, then +32767 (wc = 65535 -> clamp +8192); mirrored; boundaries
    for n, (bias, wv) in enumerate([(-32768, 32767), (32767, -32768)]):
        s = Seq("d_clamp_%d" % n, model)
        s.calibrate((100, -200, 400), (bias, bias, bias))
        for i in range(25):
            s.feed((100, -200, 400), (wv, wv, wv))
        for i in range(10):
            s.feed((-300, 700, 20), (wv, bias, wv))
        seqs.append(s)
    s = Seq("d_clamp_boundary", model)
    s.calibrate((0, 0, 512), (-32768, -32768, -32768))
    wc8191, wc8192, wc8193 = (next(wc for wc in range(40000, 50000) if cdiv(wc * 1429, 8192) == t)
                              for t in (8191, 8192, 8193))
    for t in (8191, 8192, 8193, 8192):
        wcv = {8191: wc8191, 8192: wc8192, 8193: wc8193}[t]
        w = -32768 + wcv
        s.feed((0, 0, 512), (w, w, w))
        s.feed((0, 0, 512), (w, -32768, -32768))
    seqs.append(s)

    # --- d truncation toward zero for small negative rates (wc = -5 -> 0, not -1)
    s = Seq("d_trunc_small_neg", model)
    s.calibrate((0, 512, 0), (0, 0, 0))
    for wv in (-1, -5, -6, -11, -12, 5, 6, 11, 12, -3000, 3000):
        s.feed((0, 512, 0), (wv, -wv, wv))
    seqs.append(s)

    # --- heading wraps. Steady state g=(0,0,32768) exactly (a = (0,0,512), no x/y rate), so p = d_z.
    def steady(name, steps):
        s = Seq(name, model)
        s.calibrate(G1, (0, 0, 0))
        for dz in steps:
            s.feed(G1, (0, 0, w_for_d(dz, 0)))
        return s

    step = 5000
    n_turn = IMU_TURN // step
    rest = IMU_TURN - n_turn * step
    s = steady("heading_wrap_pos", [step] * n_turn + [rest - 1, 1, 1, 1] + [step] * 30)  # lands on TURN-1 then TURN -> 0
    seqs.append(s)
    s = steady("heading_wrap_pos_exact", [step] * n_turn + [rest, 1, 1])  # hits exactly TURN -> 0
    seqs.append(s)
    s = steady("heading_wrap_neg", [-1, -1, -step, -step, -step] + [-step] * 50)  # 0 -1 -> TURN-1, wraps below 0
    seqs.append(s)
    s = steady("heading_to_zero_no_wrap", [100, -50, -50, 50, -50, 1, -1, 0, 0])  # lands exactly on 0 without wrapping
    seqs.append(s)
    s = steady("heading_u16_sweep", [3000] * 69 + [-3000] * 140 + [5] * 500)
    seqs.append(s)
    s = steady("heading_big_both", [5715] * 100 + [-5715] * 100)
    seqs.append(s)

    # --- lin bounds and sign: extreme accel against clamped gravity
    s = Seq("lin_bounds", model)
    s.calibrate((-2048, -2048, -2048), (0, 0, 0))
    for a in [(2047, 2047, 2047), (-2048, -2048, -2048), (2047, -2048, 2047), (0, 0, 0)] * 5:
        s.feed(a, (0, 0, 0))
    s.init()
    s.calibrate((2047, 2047, 2047), (0, 0, 0))
    for a in [(-2048, -2048, -2048), (2047, 2047, 2047)] * 6:
        s.feed(a, (0, 0, 0))
    seqs.append(s)

    # --- gravity clamp during the run: sustained a = 2047 pushes g toward 131008 -> clamped at 65535
    s = Seq("g_clamp_run", model)
    s.calibrate((0, 0, 1200), (0, 0, 0))
    for i in range(300):
        s.feed((2047, -2048, 2047), (0, 0, 0))
    for i in range(100):
        s.feed((-2048, 2047, -2048), (50, -50, 50))
    seqs.append(s)

    # --- init mid-stream (also back-to-back inits) with live state
    s = Seq("init_mid_stream", model)
    s.calibrate((0, 0, 512), (11, -12, 13))
    for i in range(40):
        s.feed((0, 0, 512), (11 + 500, -12, 13 + 300))
    s.init()
    s.init()
    for i in range(20):
        s.feed((0, 0, 512), (1, 1, 1))
    s.init()
    s.calibrate((100, 100, 100), (-4, 4, -4))
    for i in range(40):
        s.feed((100, 100, 100), (-4 + 800, 4 - 800, -4))
    seqs.append(s)
    return seqs


def rand_a(rng):
    """Uniform accel triple in the legal range.

    Args:
        rng: random.Random.

    Returns:
        list of 3 ints.
    """
    return [rng.randint(A_LO, A_HI) for _ in range(3)]


def clip16(v):
    """Clip to int16.

    Args:
        v: int.

    Returns:
        int in [-32768, 32767].
    """
    return max(W_LO, min(W_HI, v))


def random_seq(model, rng, style, idx, n=2200):
    """One long random sequence.

    Args:
        model: shared ImuRef.
        rng: random.Random.
        style: 0 uniform, 1 extremes, 2 realistic, 3 big-bias then spin, 4 sustained z spins at clamped g,
            5 realistic with mid-stream inits.
        idx: sequence number for the name.
        n: samples after the calibration window.

    Returns:
        Seq.
    """
    names = ["uniform", "extreme", "realistic", "bigbias", "zspin", "midinit"]
    s = Seq("rand_%02d_%s" % (idx, names[style]), model)
    ext_a = [A_LO, A_HI, 0, 1, -1, 512, -512, 1023, -1024]
    ext_w = [W_LO, W_HI, 0, 1, -1, 8000, -8000, 32000, -32000, 100, -100]

    def cal_window(bias, noise, a_last):
        """Calibrate around a true bias with noise.

        Args:
            bias: 3-seq true bias.
            noise: noise amplitude (counts).
            a_last: accel for calibration samples.

        Returns:
            None.
        """
        win = [tuple(clip16(bias[k] + rng.randint(-noise, noise)) for k in range(3)) for _ in range(IMU_CAL_N)]
        s.calibrate(a_last, win, skip_w=tuple(rng.randint(W_LO, W_HI) for _ in range(3)),
                    skip_a=tuple(rng.choice(ext_a) for _ in range(3)))

    def unit_a():
        """Random 1 g accel vector with a little noise.

        Returns:
            3-tuple of ints in range.
        """
        v = [rng.gauss(0, 1) for _ in range(3)]
        nrm = math.sqrt(sum(x * x for x in v)) or 1.0
        return tuple(max(A_LO, min(A_HI, int(round(512 * x / nrm)) + rng.randint(-8, 8))) for x in v)

    if style == 0:
        cal_window([rng.randint(-3000, 3000) for _ in range(3)], 40, tuple(rand_a(rng)))
        for _ in range(n):
            s.feed(rand_a(rng), [rng.randint(W_LO, W_HI) for _ in range(3)])
    elif style == 1:
        cal_window([rng.choice([W_LO, W_HI, 0, 5, -5]) for _ in range(3)], 0, tuple(rng.choice(ext_a) for _ in range(3)))
        for _ in range(n):
            s.feed([rng.choice(ext_a) for _ in range(3)], [rng.choice(ext_w) for _ in range(3)])
    elif style in (2, 5):
        bias = [rng.randint(-600, 600) for _ in range(3)]
        cal_window(bias, 25, unit_a())
        a = unit_a()
        spin = [0, 0, 0]
        for t in range(n):
            if style == 5 and rng.random() < 1 / 300.0:
                s.init()
                cal_window(bias, 25, unit_a())
            if rng.random() < 0.02:
                a = unit_a()
            if rng.random() < 0.01:
                spin = [rng.randint(-20000, 20000) if rng.random() < 0.6 else 0 for _ in range(3)]
            if rng.random() < 0.005:
                spin = [0, 0, 0]
            w = [clip16(bias[k] + spin[k] + rng.randint(-40, 40)) for k in range(3)]
            s.feed([max(A_LO, min(A_HI, a[k] + rng.randint(-15, 15))) for k in range(3)], w)
    elif style == 3:
        bias = [rng.choice([W_LO, W_HI, rng.randint(W_LO, W_HI)]) for _ in range(3)]
        cal_window(bias, 3, unit_a())
        for t in range(n):
            w = [clip16(bias[k] + rng.choice([0, 0, 40000, -40000, 20000, -9000, 65535, -65535, rng.randint(-60000, 60000)]))
                 for k in range(3)]
            s.feed(unit_a() if rng.random() < 0.5 else rand_a(rng), w)
    elif style == 4:
        cal_window([0, 0, 0], 2, (0, 0, A_HI if rng.random() < 0.5 else A_LO))
        sign = 1
        for t in range(n):
            if t % 400 == 0:
                sign = -sign
            amp = rng.choice([100, 3000, 5715])
            w = [rng.randint(-30, 30), rng.randint(-30, 30), sign * amp]
            s.feed([rng.randint(-5, 5), rng.randint(-5, 5), 1500 * sign if t % 500 < 400 else rng.randint(A_LO, A_HI)], w)
    return s


def phys_rot(axis, d_step, ncal_bias, steps=150):
    """Accel/gyro stream for a body rotating about one axis, with a closed-form ideal gravity.

    The body starts level (gravity (0,0,512) in body frame). Rotating the body about its x axis by phi makes
    gravity in the body frame (0, 512 sin phi, 512 cos phi); about y: (-512 sin phi, 0, 512 cos phi).
    Per sample phi advances by d_step / 32768 rad (d_step in the filter's Q15 units); the gyro value is chosen
    so the filter's per-sample angle d equals d_step exactly. The accelerometer reports the ideal gravity
    rounded to integers (no noise, no linear acceleration).

    Args:
        axis: 0 (x) or 1 (y).
        d_step: signed Q15 rad per sample.
        ncal_bias: gyro bias triple (counts) used during calibration and added to the rotation.
        steps: post-calibration samples.

    Returns:
        list of (a, w, ideal_g) with ideal_g zeros during calibration.
    """
    out = []
    for i in range(NCAL):
        out.append(((0, 0, 512), tuple(ncal_bias), (0, 0, 0)))
    for t in range(1, steps + 1):
        phi = t * d_step / 32768.0
        if axis == 0:
            gi = (0.0, 512 * math.sin(phi), 512 * math.cos(phi))
        else:
            gi = (-512 * math.sin(phi), 0.0, 512 * math.cos(phi))
        gi = tuple(int(round(v)) for v in gi)
        w = list(ncal_bias)
        w[axis] = w_for_d(d_step, ncal_bias[axis])
        out.append((gi, tuple(w), gi))
    return out


def emit(seqs, phys, shake, out):
    """Write the C header.

    Args:
        seqs: list of Seq.
        phys: dict name -> list of (a, w, ideal).
        shake: list of (gx, gy, gz) ideal counts after each shake step.
        out: file-like.

    Returns:
        None.
    """
    p = out.write
    p("/* Generated by gen_vectors.py (ticket IMU-1T). Do not edit. */\n")
    p("#ifndef IMU_VECTORS_H\n#define IMU_VECTORS_H\n#include <stdint.h>\n")
    p("typedef struct { int8_t kind; int16_t a[3]; int16_t w[3]; int8_t ret; int16_t grav[3]; int16_t lin[3]; "
      "uint16_t hd; int32_t g[3]; int32_t bsum[3]; int16_t bias[3]; int32_t head; uint8_t cal; } imu_vec_t;\n")
    p("typedef struct { const char *name; uint32_t start; uint32_t count; } imu_grp_t;\n")
    p("typedef struct { int16_t a[3]; int16_t w[3]; int16_t g[3]; } imu_phys_t;\n")
    p("#define V(k,a0,a1,a2,w0,w1,w2,r,q0,q1,q2,l0,l1,l2,h,g0,g1,g2,s0,s1,s2,b0,b1,b2,H,n) "
      "{k,{a0,a1,a2},{w0,w1,w2},r,{q0,q1,q2},{l0,l1,l2},h,{g0,g1,g2},{s0,s1,s2},{b0,b1,b2},H,n}\n")
    p("#define VEC_NCAL %d\n#define VEC_TURN %d\n#define PHYS_ROT_TOL %d\n#define PHYS_SHAKE_TOL %d\n"
      % (NCAL, IMU_TURN, ROT_TOL, SHAKE_TOL))
    p("static const imu_vec_t VEC[] = {\n")
    start = 0
    grp = []
    for s in seqs:
        grp.append((s.name, start, len(s.ops)))
        for op in s.ops:
            k, a, w, r, gr, li, hd, g, bs, b, h, n = op
            vals = [k] + a + w + [r] + gr + li + [hd] + g + bs + b + [h, n]
            p("V(" + ",".join(str(v) for v in vals) + "),\n")
        start += len(s.ops)
    p("};\n#undef V\n")
    p("static const imu_grp_t GRP[] = {\n")
    for name, st, cnt in grp:
        p('{"%s",%du,%du},\n' % (name, st, cnt))
    p("};\n")
    p("#define VEC_N %d\n#define GRP_N %d\n" % (start, len(grp)))
    for name, arr in phys.items():
        p("static const imu_phys_t %s[] = {\n" % name)
        for a, w, gi in arr:
            p("{{%d,%d,%d},{%d,%d,%d},{%d,%d,%d}},\n" % (tuple(a) + tuple(w) + tuple(gi)))
        p("};\n#define %s_N %d\n" % (name, len(arr)))
    p("static const int16_t SHAKE_G[][3] = {\n")
    for g in shake:
        p("{%d,%d,%d},\n" % tuple(g))
    p("};\n#define SHAKE_N %d\n" % len(shake))
    p("#endif\n")


def main():
    """Entry point: build all sequences, check coverage and physics, print the header.

    Returns:
        None.
    """
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()
    rng = random.Random(args.seed)
    model = ImuRef()
    seqs = directed(model)
    for i in range(12):
        seqs.append(random_seq(model, rng, i % 6, i))
    # more random sequences with a different seed stream so the long runs differ per style
    for i in range(12, 18):
        seqs.append(random_seq(model, random.Random(args.seed * 7919 + i), i % 6, i, n=2000))

    # coverage self-check: every special path must be exercised by the vectors
    need = ["bias_trunc_neg", "g_clamp_cal", "g_clamp_run", "d_clamp_pos", "d_clamp_neg", "wrap_pos", "wrap_neg"]
    for k in need:
        if model.cov.get(k, 0) == 0:
            sys.exit("coverage gap: %s never hit" % k)
    sys.stderr.write("coverage: %s\n" % ", ".join("%s=%d" % kv for kv in sorted(model.cov.items())))

    # physical streams (ideal values from closed-form trig, not from the model)
    bias = (7, -5, 12)
    phys = {"PHYS_RX": phys_rot(0, 200, bias), "PHYS_RY": phys_rot(1, -300, bias, steps=120)}
    for name, arr in phys.items():
        m = ImuRef()
        worst = 0
        worst_flip = 0
        for i, (a, w, gi) in enumerate(arr):
            ret, out = m.feed(a, w)
            if i >= NCAL:
                err = max(abs(out["grav"][k] - gi[k]) for k in range(3))
                worst = max(worst, err)
                # same ideal with the rotation sign flipped must be clearly worse (tests discriminate the sign)
                fl = (-gi[0], -gi[1], gi[2]) if name == "PHYS_RX" else (-gi[0], gi[1], gi[2])
                if name == "PHYS_RX":
                    fl = (gi[0], -gi[1], gi[2])
                worst_flip = max(worst_flip, max(abs(out["grav"][k] - fl[k]) for k in range(3)))
        sys.stderr.write("%s: model worst |grav - ideal| = %d (tol %d), flipped-sign ideal worst = %d\n"
                         % (name, worst, ROT_TOL, worst_flip))
        assert worst <= ROT_TOL and worst_flip > 4 * ROT_TOL

    # accel step with zero gyro: g_x,g_y follow (1 - (63/64)^n) of the step, g_z stays
    shake = []
    step = (300, -200, 512)
    m = ImuRef()
    for i in range(NCAL):
        m.feed((0, 0, 512), bias)
    worst = 0
    for n in range(1, 101):
        ret, out = m.feed(step, bias)
        f = 1.0 - (63.0 / 64.0) ** n
        ideal = (int(round(step[0] * f)), int(round(step[1] * f)), 512)
        shake.append(ideal)
        # model's grav vs ideal
        worst = max(worst, max(abs(out["grav"][k] - ideal[k]) for k in range(3)))
    sys.stderr.write("SHAKE: model worst |grav - ideal| = %d (tol %d)\n" % (worst, SHAKE_TOL))
    assert worst <= SHAKE_TOL
    emit(seqs, phys, shake, sys.stdout)
    sys.stderr.write("ops: %d in %d groups\n" % (sum(len(s.ops) for s in seqs), len(seqs)))


if __name__ == "__main__":
    main()
# [END AI-GENERATED]
