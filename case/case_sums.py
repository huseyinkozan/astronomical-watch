# Which hollow of the back suits most wrists? Cross-section: superellipse through measured width and depth, whose
# exponent gives the measured circumference (flatter top than an ellipse). Bones and tendons are not modelled.
# Width x depth: Folia Morphologica 2019;78(1):182-190, controls. Circumference: ANSUR II (mean, 5th, 95th).
import numpy as np
from math import *


def contour(a, b, n):
    t = np.linspace(0, 2 * pi, 20001)
    c, s = np.cos(t), np.sin(t)
    return a * np.sign(c) * abs(c) ** (2 / n), b * np.sign(s) * abs(s) ** (2 / n)


def girth(a, b, n):
    x, y = contour(a, b, n)
    return np.hypot(np.diff(x), np.diff(y)).sum()


def exponent(w, d, c):
    lo, hi = 1.6, 6
    for i in range(50):
        m = (lo + hi) / 2
        lo, hi = (m, hi) if girth(w / 2, d / 2, m) < c else (lo, m)
    return lo


nm, nw = exponent(63.9, 43.5, 175.9), exponent(56.8, 37.5, 154.8)
print("exponent men %.2f women %.2f" % (nm, nw))
wrists = []
for name, w, d, n, mean, c in (("woman 5%", 56.8, 37.5, nw, 154.8, 142), ("woman mean", 56.8, 37.5, nw, 154.8, 154.8),
                               ("man mean", 63.9, 43.5, nm, 175.9, 175.9), ("man 95%", 63.9, 43.5, nm, 175.9, 191)):
    k = c / mean
    wrists.append((name, w * k / 2, d * k / 2, n))
half = 23.5          # where the back ends at the strap's mouth
y = np.linspace(0, half, 400)
print("fall of the wrist at %.1f from the middle, and gap (middle / end) for hollows of radius:" % half)
Rs = (50, 60, 70, 83, 107)
print(" " * 24 + "".join("%12s" % r for r in Rs))
for name, a, b, n in wrists:
    fall = b - b * (1 - (y / a) ** n) ** (1 / n)
    row = ""
    for R in Rs:
        back = R - np.sqrt(R * R - y * y)
        gap = fall - back
        gap -= gap.min()
        row += "%6.1f/%4.1f " % (gap[0], gap[-1])
    print("%-11s %4.0fx%2.0f %4.1f" % (name, 2 * a, 2 * b, fall[-1]), row)

# Gasket: how far the long sides bend between the screws. PETG E = 2000 N/mm2; cover rim 4 x 5.7, shell wall 3 x 8.6.
for q, what in ((0.05, "soft foam"), (0.3, "silicone")):
    for span in (52, 39):
        d = sum(5 * q * span ** 4 / (384 * 2000 * w * h ** 3 / 12) for w, h in ((4, 5.7), (3, 8.6)))
        print("%-9s %.2f N/mm, screws %d apart: opens %.2f mm" % (what, q, span, d))

# Key tongue of PETG: force and strain for a key's travel of 0.25, pressed `length` from where it is held.
for t_, length in ((0.8, 6.5), (1.0, 6.5)):
    print("tongue %.1f thick: %.1f N more, strain %.1f %%" % (t_, 2000 * 4.2 * t_ ** 3 * 0.25 / (4 * length ** 3), 150 * t_ * 0.25 / length ** 2))
