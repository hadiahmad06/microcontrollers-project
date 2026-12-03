#!/usr/bin/env python3
# [AI-GENERATED: Claude Code]
"""Reference model of the integer complementary filter (ticket IMU-1T).

Written from docs/agent/hadi/briefs/MODE5_spec.md section 2 only (not from imu_fusion.c).
Integer arithmetic only. Python `//` floors, which differs from C99 `/` for negative operands,
so every division goes through cdiv() (truncate toward zero). Every product and sum is checked
against the int32 range and raises OverflowError if it would not fit (the spec promises this
cannot happen for in-range inputs).

  python3 imu_ref.py --selftest      hand-derived checks of the model itself
"""
import sys

IMU_CAL_SKIP = 20
IMU_CAL_N = 64
IMU_ALPHA_DIV = 64
IMU_G_CLAMP = 65535
IMU_D_CLAMP = 8192
IMU_TURN = 205887
I32_MIN, I32_MAX = -(1 << 31), (1 << 31) - 1


def cdiv(a, b):
    """C99 integer division: quotient truncated toward zero.

    Args:
        a: dividend (int).
        b: divisor (int, non-zero).

    Returns:
        int, e.g. cdiv(-7, 2) == -3 (Python -7 // 2 is -4).
    """
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


def c32(x):
    """Check that x fits int32_t (the C intermediate would not overflow).

    Args:
        x: int.

    Returns:
        x unchanged; raises OverflowError otherwise.
    """
    if not I32_MIN <= x <= I32_MAX:
        raise OverflowError("int32 overflow: %d" % x)
    return x


def clamp(v, lim):
    """Clamp v to [-lim, lim].

    Args:
        v: value.
        lim: positive limit.

    Returns:
        clamped int.
    """
    return max(-lim, min(lim, v))


class ImuRef:
    """Python twin of imu_t + imu_init + imu_feed (spec section 2)."""

    def __init__(self):
        """Create a freshly initialised filter.

        Returns:
            None.
        """
        self.cov = {}
        self.init()

    def _hit(self, name):
        """Count a coverage event (used by the generator to prove directed coverage).

        Args:
            name: event label.

        Returns:
            None.
        """
        self.cov[name] = self.cov.get(name, 0) + 1

    def init(self):
        """imu_init: zero everything, cal_n = 0.

        Returns:
            None.
        """
        self.g = [0, 0, 0]
        self.bias_sum = [0, 0, 0]
        self.bias = [0, 0, 0]
        self.heading = 0
        self.cal_n = 0

    def state(self):
        """Snapshot of the exposed state fields.

        Returns:
            tuple (g, bias_sum, bias, heading, cal_n) of copies.
        """
        return (list(self.g), list(self.bias_sum), list(self.bias), self.heading, self.cal_n)

    def feed(self, a, w):
        """imu_feed for one sample (spec steps 1-6).

        Args:
            a: 3 ints (accel counts, int16 range).
            w: 3 ints (raw gyro counts, int16 range).

        Returns:
            (ret, out): ret bool; out is None when ret is False, else dict with grav, lin, heading.
        """
        for v in list(a) + list(w):
            assert -32768 <= v <= 32767, v
        # step 1: calibration
        if self.cal_n < IMU_CAL_SKIP:
            self.cal_n += 1
            return False, None
        if self.cal_n < IMU_CAL_SKIP + IMU_CAL_N:
            for k in range(3):
                self.bias_sum[k] = c32(self.bias_sum[k] + w[k])
            self.cal_n += 1
            if self.cal_n == IMU_CAL_SKIP + IMU_CAL_N:
                for k in range(3):
                    b = cdiv(self.bias_sum[k], IMU_CAL_N)
                    assert -32768 <= b <= 32767
                    if self.bias_sum[k] < 0 and self.bias_sum[k] % IMU_CAL_N:
                        self._hit("bias_trunc_neg")
                    self.bias[k] = b
                    raw = c32(a[k] * 64)
                    if abs(raw) > IMU_G_CLAMP:
                        self._hit("g_clamp_cal")
                    self.g[k] = clamp(raw, IMU_G_CLAMP)
                self.heading = 0
            return False, None
        # step 2: rate to angle
        d = [0, 0, 0]
        for k in range(3):
            wc = c32(w[k] - self.bias[k])
            raw = cdiv(c32(wc * 1429), 8192)
            if abs(raw) > IMU_D_CLAMP:
                self._hit("d_clamp_pos" if raw > 0 else "d_clamp_neg")
            d[k] = clamp(raw, IMU_D_CLAMP)
        g = self.g
        # step 3: rotate gravity with the gyro (old g on the right for all three)
        c = [
            c32(c32(g[1] * d[2]) - c32(g[2] * d[1])),
            c32(c32(g[2] * d[0]) - c32(g[0] * d[2])),
            c32(c32(g[0] * d[1]) - c32(g[1] * d[0])),
        ]
        ng = [c32(g[k] + cdiv(c[k], 32768)) for k in range(3)]
        # step 4: accel correction, then clamp
        for k in range(3):
            diff = c32(c32(a[k] * 64) - ng[k])
            v = c32(ng[k] + cdiv(diff, IMU_ALPHA_DIV))
            if abs(v) > IMU_G_CLAMP:
                self._hit("g_clamp_run")
            ng[k] = clamp(v, IMU_G_CLAMP)
        self.g = ng
        # step 5: heading
        dot = c32(c32(c32(d[0] * ng[0]) + c32(d[1] * ng[1])) + c32(d[2] * ng[2]))
        p = cdiv(dot, 32768)
        h = c32(self.heading + p)
        if h < 0:
            h += IMU_TURN
            self._hit("wrap_neg")
        if h >= IMU_TURN:
            h -= IMU_TURN
            self._hit("wrap_pos")
        assert 0 <= h < IMU_TURN, h
        self.heading = h
        # step 6: outputs
        grav = [cdiv(ng[k], 64) for k in range(3)]
        lin = [a[k] - grav[k] for k in range(3)]
        for k in range(3):
            assert abs(lin[k]) <= 4095, lin
        prod = h * 20860
        assert prod < (1 << 32)
        hd = prod >> 16  # h >= 0, so the shift equals the C unsigned shift
        assert 0 <= hd <= 65535
        return True, {"grav": grav, "lin": lin, "heading": hd}


def w_for_d(d, bias=0):
    """Find a raw gyro value whose per-sample angle d[k] (before clamp) equals d.

    Args:
        d: wanted angle in Q15 rad, |d| <= IMU_D_CLAMP.
        bias: gyro bias subtracted by the filter.

    Returns:
        int16 raw gyro value w with cdiv((w - bias) * 1429, 8192) == d (closest to bias).
    """
    est = int(round(d * 8192 / 1429.0))
    best = None
    for wc in range(est - 10, est + 11):
        w = bias + wc
        if -32768 <= w <= 32767 and cdiv(wc * 1429, 8192) == d:
            if best is None or abs(wc) < abs(best - bias):
                best = w
    if best is None:
        raise ValueError("no w for d=%d bias=%d" % (d, bias))
    return best


def _selftest():
    """Check the model against hand-derived values from the spec.

    Returns:
        None; raises AssertionError on failure.
    """
    # cdiv truncates toward zero
    for a, b, q in [(7, 2, 3), (-7, 2, -3), (7, -2, -3), (-7, -2, 3), (-1, 64, 0), (-64, 64, -1),
                    (-65, 64, -1), (0, 5, 0), (-129, 64, -2)]:
        assert cdiv(a, b) == q, (a, b, q)
    # calibration: false on the first 84 samples; the 84th sets bias/g/heading
    m = ImuRef()
    for i in range(84):
        ret, out = m.feed((0, 0, 512), (3, -4, 5))
        assert ret is False and out is None
        assert m.cal_n == i + 1
    assert m.bias == [3, -4, 5] and m.g == [0, 0, 32768] and m.heading == 0
    # one z-rate sample: d_z = 1000*1429/8192 = 174 (174.4), heading += 174, u16 = 174*20860>>16 = 55
    ret, out = m.feed((0, 0, 512), (3, -4, 1005))
    assert ret and out == {"grav": [0, 0, 512], "lin": [0, 0, 0], "heading": 55}, out
    assert m.heading == 174
    # cross product direction and truncation toward zero:
    # g=(0,32768,0), d=(174,0,0): c_z = gx*dy - gy*dx = -32768*174 -> g_z -= 174; step 4 adds +174/64 = +2 (trunc)
    # -> g_z = -172, grav_z = cdiv(-172,64) = -2 (floor would give -3), lin_z = 0 - (-2) = 2
    m = ImuRef()
    for i in range(84):
        m.feed((0, 512, 0), (0, 0, 0))
    ret, out = m.feed((0, 512, 0), (1000, 0, 0))
    assert m.g == [0, 32768, -172], m.g
    assert out == {"grav": [0, 512, -2], "lin": [0, 0, 2], "heading": 0}, out
    # negative bias average truncates toward zero: sum -65 -> -1, sum -1 -> 0
    m = ImuRef()
    for i in range(20):
        m.feed((0, 0, 0), (9999, 9999, 9999))
    for i in range(64):
        m.feed((0, 0, 0), (-2 if i == 0 else -1, -1 if i == 0 else 0, 0))
    assert m.bias == [-1, 0, 0], m.bias
    # int32 guard works
    try:
        c32(1 << 31)
        raise SystemExit("c32 failed to raise")
    except OverflowError:
        pass
    # w_for_d round trip
    for d in range(-5715, 5716, 7):
        w = w_for_d(d, 0)
        assert cdiv(w * 1429, 8192) == d
    print("imu_ref selftest: ok")


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        _selftest()
    else:
        print(__doc__)
        sys.exit(2)
# [END AI-GENERATED]
