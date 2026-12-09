# [AI-GENERATED: Claude Code]
"""Bit-exact Python twin of firmware/src/frame.c (gravity-aligned gesture frame, CONTRACTS C8).

Every integer step matches the C code: C99 division truncates toward zero (cdiv), isqrt is floor(sqrt), and every
intermediate is checked to fit int32 (c32) or uint32 (squared lengths).
"""
import math

ONE = 16384
STILL_W = 656
STILL_A = 102
PULL_DIV = 8
MIN_PROJ = 4096
D_CLAMP = 8192
I32 = (-(1 << 31), (1 << 31) - 1)


def cdiv(a, b):
    """C99 '/': quotient truncated toward zero. Args: a, b ints (b != 0). Returns: int."""
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


def c32(x):
    """Check x fits int32_t. Args: x int. Returns: x. Raises OverflowError."""
    if not I32[0] <= x <= I32[1]:
        raise OverflowError("int32 overflow: %d" % x)
    return x


def _unitize(v, min_len):
    """frame.c unitize. Args: v (list of 3 ints, changed in place); min_len (int). Returns: bool."""
    sq = [c32(x * x) for x in v]
    n2 = sum(sq)
    assert n2 < (1 << 32), n2
    n = math.isqrt(n2)
    if n < min_len:
        return False
    for k in range(3):
        v[k] = cdiv(c32(v[k] * ONE), n)
    return True


def _tip_target(u):
    """frame.c tip_target. Args: u (3 ints, Q14). Returns: (bool valid, list t)."""
    t = [ONE - cdiv(c32(u[0] * u[0]), ONE), -cdiv(c32(u[0] * u[1]), ONE), -cdiv(c32(u[0] * u[2]), ONE)]
    ok = _unitize(t, MIN_PROJ)
    return ok, t


def _cross_q14(p, q):
    """(p x q) / ONE per component, C order. Args: p, q (3 ints). Returns: list of 3 ints."""
    return [cdiv(c32(c32(p[1] * q[2]) - c32(p[2] * q[1])), ONE),
            cdiv(c32(c32(p[2] * q[0]) - c32(p[0] * q[2])), ONE),
            cdiv(c32(c32(p[0] * q[1]) - c32(p[1] * q[0])), ONE)]


def _dot(p, q):
    """Sum of products with int32 checks. Args: p, q (3 ints). Returns: int."""
    return c32(c32(p[0] * q[0]) + c32(p[1] * q[1]) + c32(p[2] * q[2]))


class FrameRef:
    """Python twin of frame_t + frame_init + frame_feed."""

    def __init__(self):
        """Create a reset frame. Returns: None."""
        self.init()

    def init(self):
        """frame_init. Returns: None."""
        self.f = [ONE, 0, 0]
        self.ready = False

    def _set_from_tip(self, u):
        """frame.c set_from_tip. Args: u (3 ints, Q14). Returns: None."""
        ok, t = _tip_target(u)
        self.f = t
        if ok:
            return
        q = [-cdiv(c32(u[1] * u[0]), ONE), ONE - cdiv(c32(u[1] * u[1]), ONE), -cdiv(c32(u[1] * u[2]), ONE)]
        self.f = _cross_q14(q, u)
        if not _unitize(self.f, 1):
            self.f = [ONE, 0, 0]

    def feed(self, bias, grav, lin, a, w):
        """frame_feed for one sample.

        Args: bias (3 ints, imu_t.bias); grav, lin (3 ints each, imu_out_t); a (3 ints, accel counts);
        w (3 ints, raw gyro counts).
        Returns: list of 3 ints {F, L, U} in [-2048, 2047].
        """
        u = list(grav)
        if not _unitize(u, 128):
            u = [0, 0, ONE]
        d = []
        still = True
        for k in range(3):
            wc = w[k] - bias[k]
            d.append(max(-D_CLAMP, min(D_CLAMP, cdiv(c32(wc * 1429), 8192))))
            if abs(wc) >= STILL_W or abs(lin[k]) >= STILL_A:
                still = False
        if not self.ready:
            self._set_from_tip(u)
            self.ready = True
        else:
            f = self.f
            c = [cdiv(c32(c32(f[1] * d[2]) - c32(f[2] * d[1])), 32768),
                 cdiv(c32(c32(f[2] * d[0]) - c32(f[0] * d[2])), 32768),
                 cdiv(c32(c32(f[0] * d[1]) - c32(f[1] * d[0])), 32768)]
            for k in range(3):
                f[k] = c32(f[k] + c[k])
            valid, t = _tip_target(u)
            if still and valid:
                for k in range(3):
                    f[k] += cdiv(c32(t[k] - f[k]), PULL_DIV)
        dt = cdiv(_dot(self.f, u), ONE)
        for k in range(3):
            self.f[k] = c32(self.f[k] - cdiv(c32(dt * u[k]), ONE))
        if not _unitize(self.f, 1024):
            self._set_from_tip(u)
        l = _cross_q14(u, self.f)
        return [max(-2048, min(2047, cdiv(_dot(a, v), ONE))) for v in (self.f, l, u)]
# [END AI-GENERATED]
