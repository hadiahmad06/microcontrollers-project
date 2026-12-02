#!/usr/bin/env python3
# [AI-GENERATED: Claude Code]
"""Independent Python reference of the software double-tap detector (MPU spec section 5).

Import-safe: nothing runs at import time. Standard library only.
  python3 tap_ref.py --selftest     check the spec's boundary consequences.
Written from the spec text, not from firmware/src/tap.c.
"""
import sys

IDLE, TAP1, LATENCY_S, WINDOW_S, TAP2, QUIET = range(6)


def trunc_div(a, b):
    """Integer division truncating toward zero (C99 semantics), unlike Python's floor //.

    Args:
        a: dividend (int).
        b: positive divisor (int).

    Returns:
        The quotient rounded toward zero.
    """
    q = abs(a) // b
    return -q if a < 0 else q


class TapRef:
    """Reference software double-tap detector (one instance = one tap_t)."""

    def __init__(self, ths=768, limit=4, latency=16, window=48):
        """Create a detector in IDLE, not primed.

        Args:
            ths: high-passed magnitude (counts) at/above which a sample is "above".
            limit: maximum consecutive above samples that still form a tap.
            latency: samples ignored after the first tap ends.
            window: samples after the latency in which the second tap must start.

        Returns:
            None.
        """
        self.ths = ths
        self.limit = limit
        self.latency = latency
        self.window = window
        self.base = [0, 0, 0]
        self.state = IDLE
        self.cnt = 0
        self.timer = 0
        self.primed = False
        self.last_hp = [0, 0, 0]

    def feed(self, s):
        """Process one wand-frame sample.

        Args:
            s: 3-tuple of ints in [-2048, 2047].

        Returns:
            True on the sample that completes a double tap, else False.
        """
        if not self.primed:
            self.base = [int(v) for v in s]
            self.primed = True
        hp = [0, 0, 0]
        for a in range(3):
            hp[a] = int(s[a]) - self.base[a]
            self.base[a] = self.base[a] + trunc_div(hp[a], 8)
        self.last_hp = hp
        mag = max(abs(hp[0]), abs(hp[1]), abs(hp[2]))
        above = mag >= self.ths
        st = self.state
        if st == IDLE:
            if above:
                self.state, self.cnt = TAP1, 1
        elif st == TAP1:
            if above:
                self.cnt += 1
                if self.cnt > self.limit:
                    self.state = QUIET
            else:
                self.state, self.timer = LATENCY_S, 0
        elif st == LATENCY_S:
            self.timer += 1
            if self.timer >= self.latency:
                self.state, self.timer = WINDOW_S, 0
        elif st == WINDOW_S:
            if above:
                self.state, self.cnt = TAP2, 1
            else:
                self.timer += 1
                if self.timer >= self.window:
                    self.state = IDLE
        elif st == TAP2:
            if above:
                self.cnt += 1
                if self.cnt > self.limit:
                    self.state = QUIET
            else:
                self.state = IDLE
                return True
        else:  # QUIET
            if not above:
                self.state = IDLE
        return False

    def run(self, samples):
        """Feed a whole list of samples.

        Args:
            samples: iterable of 3-tuples.

        Returns:
            List of sample indices at which feed() returned True.
        """
        return [i for i, s in enumerate(samples) if self.feed(s)]


def _selftest_double(len1, gap, len2, mag=2000):
    """Build and run a double-tap stream for the selftest (baseline-tracked, 1 axis).

    Args:
        len1: samples above threshold in the first tap.
        gap: rest samples between the taps (b0 is the first of them).
        len2: samples above threshold in the second tap.
        mag: hp magnitude of every above sample.

    Returns:
        (list of true indices from TapRef, index of the first sample after tap 2).
    """
    samples = [(0, 0, 0)] * 3
    base = 0

    def spike(n, sign):
        nonlocal base
        for _ in range(n):
            samples.append((base + sign * mag, 0, 0))
            base += trunc_div(sign * mag, 8)
    spike(len1, -1)
    samples.extend([(base, 0, 0)] * gap)
    spike(len2, +1)
    end = len(samples)
    samples.extend([(base, 0, 0)] * 30)
    return TapRef().run(samples), end


def _selftest():
    """Check the spec's boundary consequences against TapRef.

    Returns:
        Number of failed checks (0 = all pass).
    """
    fails = [0]

    def check(name, got, exp):
        ok = got == exp
        print("%s %s" % ("PASS" if ok else "FAIL", name) + ("" if ok else " got %r expected %r" % (got, exp)))
        if not ok:
            fails[0] += 1

    check("trunc_div(-1,8)==0", trunc_div(-1, 8), 0)
    check("trunc_div(-9,8)==-1", trunc_div(-9, 8), -1)
    check("trunc_div(9,8)==1", trunc_div(9, 8), 1)
    r = TapRef()
    check("priming hp=0", (r.feed((2000, -2000, 5)), r.last_hp), (False, [0, 0, 0]))
    for g, ok in ((16, False), (17, True), (64, True), (65, False)):
        t, e = _selftest_double(1, g, 1)
        check("gap %d" % g, t, [e] if ok else [])
    for n in range(1, 7):
        t, e = _selftest_double(n, 20, 1)
        check("first tap length %d" % n, t, [e] if n <= 4 else [])
        t, e = _selftest_double(1, 20, n)
        check("second tap length %d" % n, t, [e] if n <= 4 else [])
    for v, st, name in ((767, IDLE, "hp 767 below"), (768, TAP1, "hp 768 above"), (-768, TAP1, "hp -768 above"),
                        (-767, IDLE, "hp -767 below")):
        r = TapRef()
        r.feed((0, 0, 0))
        check(name, (r.feed((v, 0, 0)), r.state), (False, st))
    return fails[0]


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        n = _selftest()
        print("tap_ref selftest %s" % ("PASS" if n == 0 else "FAIL (%d)" % n))
        sys.exit(1 if n else 0)
    print("usage: tap_ref.py --selftest")
    sys.exit(2)
# [END AI-GENERATED]
