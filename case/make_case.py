# DRAFT, not for use: never tried on a watch, sizes provisional (docs/case.md).
# The upright case: one surface from the glass down to the strap. Sizes come from the spreadsheet "Sizes".
# Run inside FreeCAD as a macro, or with exec(compile(open(path).read(), path, "exec"), {"__file__": path}).
# x = across (keys at +x), y = towards 12 o'clock, z = up, 0 = back of the case in its middle.
import os
import runpy
from math import pi, sqrt, atan2, asin, cos, sin, radians
import FreeCAD as App
import Part
import Sketcher
from FreeCAD import Vector as V

NAME = "UprightCase"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "upright-case.FCStd")
WATCH = runpy.run_path(os.path.join(os.path.dirname(OUT), "watch_model.py"))     # the watch's own sizes; read again at each run
SIZES = [
    ("height", 14.0, "Back to glass, in the middle; set by the cell's thickness"),
    ("lip", 1.2, "Frame over the glass edge: 0.8 plastic and 0.4 pressed gasket"),
    ("width", 47.0, "Case, across, at its widest"),
    ("corner", 12.5, "Corner radius seen from above"),
    ("flare", 18.0, "Curve from the corner to the strap holder: larger = straighter"),
    ("backR", 8.0, "Rounding of the long sides at the back"),
    ("sideR", 13.0, "Bulge of the long sides above that"),
    ("edge", 1.0, "Rounding of all outer edges"),
    ("rim", 0.7, "Flat rim between glass and slope, at 12 and 6 o'clock"),
    ("shoulderR", 12.0, "Slope from the glass to the strap: larger = flatter and steeper"),
    ("blendR", 3.5, "Soft start of the slope beside the glass"),
    ("lugW", 28.0, "Width of the strap holder"),
    ("channelY", 24.9, "Channel centre from the middle of the case"),
    ("channelZ", 0.25, "Channel centre above the back; sets the hollow: 0.25 = radius 60, 1.0 = 70, 1.6 = 83"),
    ("channel", 6.8, "Strap channel diameter"),
    ("mouth", 3.4, "Mouth of the channel"),
    ("lugWall", 1.8, "Wall round the channel"),
    ("strapAngle", 24.0, "Strap leaves so far outwards of straight down, degrees"),
    ("strapW", 24.0, "Strap width"),
    ("glassL", WATCH["GLASS_L"], "Glass, 12 to 6 o'clock: change it in watch_model.py"),
    ("glassW", WATCH["GLASS_W"], "Glass, across: change it in watch_model.py"),
    ("glassR", WATCH["GLASS_R"], "Glass corner radius: change it in watch_model.py"),
    ("glassGap", 0.2, "Gap round the glass"),
]
val = dict((n, v) for n, v, t in SIZES)
S = "<<Sizes>>."
C = Sketcher.Constraint
Z = V(0, 0, 1)

if NAME in App.listDocuments():
    App.closeDocument(NAME)
doc = App.newDocument(NAME)
sheet = doc.addObject("Spreadsheet::Sheet", "Sizes")
sheet.set("A1", "Name"); sheet.set("B1", "mm / degrees"); sheet.set("C1", "Meaning")
for i, (name, value, text) in enumerate(SIZES):
    row = str(i + 2)
    sheet.set("A" + row, name); sheet.set("B" + row, str(value)); sheet.set("C" + row, text)
    sheet.setAlias("B" + row, name)
sheet.setColumnWidth("C", 420)
doc.recompute()


def plane(b, role):
    return [o for o in b.Origin.OriginFeatures if o.Role == role][0]


def sketch(b, name, role, z=None):
    s = b.newObject("Sketcher::SketchObject", name)
    s.AttachmentSupport = (plane(b, role), [""])
    s.MapMode = "FlatFace"
    if z:
        s.setExpression("AttachmentOffset.Base.z", z)
    return s


def dim(s, kind, *args, expr):
    i = s.addConstraint(C(kind, *args))
    s.setExpression("Constraints[%d]" % i, expr)


def line(s, *points):
    for i in range(len(points) - 1):
        s.addGeometry(Part.LineSegment(points[i], points[i + 1]))


def arc(s, c, r, a, b):
    s.addGeometry(Part.ArcOfCircle(Part.Circle(c, Z, r), a, b))


def feature(b, kind, name, s, length=None, reversed_=False, mid=False):
    f = b.newObject("PartDesign::" + kind, name)
    f.Profile = s
    if length:
        f.setExpression("Length", length)
    else:
        f.Type = "ThroughAll"
    f.Reversed = reversed_
    if mid:
        f.SideType = "Symmetric"
    s.Visibility = False
    doc.recompute()
    return f


def mirror(b, name, originals, role):
    m = b.newObject("PartDesign::Mirrored", name)
    m.Originals = originals
    m.MirrorPlane = (plane(b, role), [""])
    b.Tip = m
    doc.recompute()
    return m


yc, zc, ro, h = val["channelY"], val["channelZ"], val["channel"] / 2 + val["lugWall"], val["height"] + val["lip"]
eRo = "(" + S + "channel/2 + " + S + "lugWall)"
glassEnd = val["glassL"] / 2 + val["glassGap"] + val["rim"]
eGlassEnd = S + "glassL/2 + " + S + "glassGap + " + S + "rim"

case = doc.addObject("PartDesign::Body", "Case")

# 1. Side view, half of it: back, strap holder, slope to the glass. Extruded across the whole width.
Rb = (yc ** 2 + zc ** 2 - ro ** 2) / (2 * (ro - zc))            # the back's hollow, touching the holder
a = atan2(zc + Rb, yc)                                          # direction from its centre to the channel
R = val["shoulderR"]
bl = val["blendR"]
P, B, L = V(glassEnd, h), V(glassEnd, h - bl), V(yc, zc)
d = B.distanceToPoint(L)
along = ((R - bl) ** 2 - (R - ro) ** 2 + d ** 2) / (2 * d)
u = (L - B) / d
cs = B + u * along + V(u.y, -u.x) * sqrt((R - bl) ** 2 - along ** 2)   # centre of the slope's arc
t0 = atan2(B.y - cs.y, B.x - cs.x)
t = (L - cs).normalize()
touch = atan2(t.y, t.x)
s = sketch(case, "SideView", "YZ_Plane")
arc(s, V(0, -Rb), Rb, a, pi / 2)                                # 0 back, ends at the middle
arc(s, L, ro, a - pi, touch)                                    # 1 holder
arc(s, cs, R, touch, t0)                                        # 2 slope
line(s, P, V(0, h), V(0, 0))                                    # 3 glass side, 4 middle
arc(s, B, bl, t0, pi / 2)                                       # 5 soft start
s.addConstraint(C("Tangent", 0, 1, 1, 1))
s.addConstraint(C("Tangent", 1, 2, 2, 1))
s.addConstraint(C("Tangent", 2, 2, 5, 1))
s.addConstraint(C("Tangent", 5, 2, 3, 1))
dim(s, "Radius", 5, bl, expr=S + "blendR")
s.addConstraint(C("Coincident", 3, 2, 4, 1))
s.addConstraint(C("Coincident", 4, 2, 0, 2))
s.addConstraint(C("Coincident", 4, 2, -1, 1))
s.addConstraint(C("Horizontal", 3)); s.addConstraint(C("Vertical", 4))
s.addConstraint(C("PointOnObject", 0, 3, -2))
dim(s, "Radius", 1, ro, expr=eRo)
dim(s, "DistanceX", -1, 1, 1, 3, yc, expr=S + "channelY")
dim(s, "DistanceY", -1, 1, 1, 3, zc, expr=S + "channelZ")
dim(s, "Radius", 2, R, expr=S + "shoulderR")
dim(s, "DistanceX", -1, 1, 5, 2, glassEnd, expr=eGlassEnd)
dim(s, "DistanceY", -1, 1, 5, 2, h, expr=S + "height + " + S + "lip")
half = feature(case, "Pad", "HalfSide", s, S + "width + 10", mid=True)
mirror(case, "WholeSide", [half], "XZ_Plane")

# 2. Seen from above: everything outside the outline is cut away (one quarter drawn, then mirrored twice).
w, r, f, lw = val["width"] / 2, val["corner"], val["flare"], val["lugW"] / 2
cc = V(w - r, glassEnd + 2.2 - r)
fc = V(lw + f, cc.y + sqrt((r + f) ** 2 - (lw + f - cc.x) ** 2))
b1 = atan2(fc.y - cc.y, fc.x - cc.x)
far = 45
s = sketch(case, "FromAbove", "XY_Plane", "-20")
line(s, V(w, 0), V(w, cc.y))                                    # 0
arc(s, cc, r, 0, b1)                                            # 1
arc(s, fc, f, -pi, b1 - pi)                                     # 2
line(s, V(lw, fc.y), V(lw, far), V(far, far), V(far, 0), V(w, 0))   # 3 4 5 6
s.addConstraint(C("Tangent", 0, 2, 1, 1)); s.addConstraint(C("Tangent", 1, 2, 2, 2))
s.addConstraint(C("Tangent", 2, 1, 3, 1))
for g, k in ((3, 4), (4, 5), (5, 6), (6, 0)):
    s.addConstraint(C("Coincident", g, 2, k, 1))
for g in (0, 3, 5):
    s.addConstraint(C("Vertical", g))
for g in (4, 6):
    s.addConstraint(C("Horizontal", g))
s.addConstraint(C("PointOnObject", 0, 1, -1))
s.addConstraint(C("DistanceX", -1, 1, 4, 2, far)); s.addConstraint(C("DistanceY", -1, 1, 4, 2, far))
dim(s, "DistanceX", -1, 1, 0, 1, w, expr=S + "width/2")
dim(s, "Radius", 1, r, expr=S + "corner")
dim(s, "Radius", 2, f, expr=S + "flare")
dim(s, "DistanceX", -1, 1, 3, 1, lw, expr=S + "lugW/2")
dim(s, "DistanceY", -1, 1, 1, 3, cc.y, expr=eGlassEnd + " + 2.2 - " + S + "corner")
cutQ = feature(case, "Pocket", "CornerCut", s, reversed_=True)

# 3. Seen from the strap: the long sides are rounded at the back. Starts a little outside the
#    side wall, so that the edge left between them can be rounded too.
br, out = val["backR"], 0.3
s = sketch(case, "FromStrap", "XZ_Plane")
c3 = V(w + out - br, br)
arc(s, c3, br, -pi / 2, 0)                                      # 0
sr, top = val["sideR"], h + 4
c4 = V(w + out - sr, br)
side4 = asin((top - br) / sr)
pTop = V(c4.x + sr * cos(side4), top)
line(s, pTop, V(far, top), V(far, -12), V(c3.x, -12), V(c3.x, 0))   # 1 2 3 4
arc(s, c4, sr, 0, side4)                                        # 5
s.addConstraint(C("Tangent", 0, 2, 5, 1)); s.addConstraint(C("Coincident", 5, 2, 1, 1))
dim(s, "Radius", 5, sr, expr=S + "sideR")
s.addConstraint(C("DistanceY", -1, 1, 1, 1, top))
for g, k in ((1, 2), (2, 3), (3, 4)):
    s.addConstraint(C("Coincident", g, 2, k, 1))
s.addConstraint(C("Coincident", 4, 2, 0, 1))
for g in (1, 3):
    s.addConstraint(C("Horizontal", g))
for g in (2, 4):
    s.addConstraint(C("Vertical", g))
s.addConstraint(C("DistanceX", -1, 1, 2, 1, far)); s.addConstraint(C("DistanceY", 2, 2, -1, 1, 12))
s.addConstraint(C("Vertical", 0, 3, 0, 1)); s.addConstraint(C("Horizontal", 0, 3, 0, 2))
dim(s, "Radius", 0, br, expr=S + "backR")
dim(s, "DistanceX", -1, 1, 0, 3, c3.x, expr="%swidth/2 + %s - %sbackR" % (S, out, S))
s.addConstraint(C("PointOnObject", 0, 1, -1))
# the cut turns round the centre of the back's hollow, so it meets the back smoothly everywhere
n = s.addGeometry(Part.LineSegment(V(-5, -Rb), V(5, -Rb)), True)
s.addConstraint(C("Symmetric", n, 1, n, 2, -2)); s.addConstraint(C("DistanceX", n, 1, n, 2, 10))
dim(s, "DistanceY", n, 1, -1, 1, Rb, expr="({0}channelY^2 + {0}channelZ^2 - {1}^2) / (2*({1} - {0}channelZ))".format(S, eRo))
s.Visibility = False
cutB = case.newObject("PartDesign::Groove", "BackCut")
cutB.Profile = s
cutB.ReferenceAxis = (s, ["Axis0"])
cutB.Angle = 50
cutB.Midplane = True
doc.recompute()
mirror(case, "BackCutOther", [cutB], "YZ_Plane")

corners = case.newObject("PartDesign::MultiTransform", "AllCorners")
corners.Originals = [cutQ]
m1 = case.newObject("PartDesign::Mirrored", "MirrorAcross"); m1.MirrorPlane = (plane(case, "YZ_Plane"), [""])
m2 = case.newObject("PartDesign::Mirrored", "MirrorAlong"); m2.MirrorPlane = (plane(case, "XZ_Plane"), [""])
corners.Transformations = [m1, m2]
case.Tip = corners
doc.recompute()


def sharpEdges(shape):
    names = []
    for i, e in enumerate(shape.Edges):
        mid = e.valueAt((e.FirstParameter + e.LastParameter) / 2)
        faces = [q for q in shape.Faces if any(e.isSame(k) for k in q.Edges)]
        if len(faces) == 2:
            n = [q.normalAt(*q.Surface.parameter(mid)) for q in faces]
            if n[0].getAngle(n[1]) > 0.07:
                names.append("Edge%d" % (i + 1))
    return names


# 4. All outer edges rounded at once.
sharp = sharpEdges(corners.Shape)
rounding = case.newObject("PartDesign::Fillet", "Edges")
rounding.Base = (corners, sharp)
rounding.setExpression("Radius", S + "edge")
case.Tip = rounding
doc.recompute()
print("rounded edges", len(sharp), "valid", rounding.Shape.isValid(), rounding.State)


# 5. Strap channel and its mouth, at both ends.
def mouthSketch(b, name, width, expr, length):
    s = sketch(b, name, "YZ_Plane")
    q = [V(-width / 2, 0), V(width / 2, 0), V(width / 2, -length), V(-width / 2, -length)]
    line(s, q[0], q[1], q[2], q[3], q[0])
    for i in range(4):
        s.addConstraint(C("Coincident", i, 2, (i + 1) % 4, 1))
        s.addConstraint(C("Vertical" if i % 2 else "Horizontal", i))
    s.addConstraint(C("Symmetric", 0, 1, 0, 2, -1, 1))
    dim(s, "DistanceX", 0, 1, 0, 2, width, expr=expr)
    s.addConstraint(C("DistanceY", 2, 1, -1, 1, length))
    s.setExpression("AttachmentOffset.Base.x", S + "channelY")
    s.setExpression("AttachmentOffset.Base.y", S + "channelZ")
    s.setExpression("AttachmentOffset.Rotation.Angle", S + "strapAngle")
    return s


s = sketch(case, "ChannelRound", "YZ_Plane")
s.addGeometry(Part.Circle(L, Z, val["channel"] / 2))
dim(s, "Radius", 0, val["channel"] / 2, expr=S + "channel/2")
dim(s, "DistanceX", -1, 1, 0, 3, yc, expr=S + "channelY")
dim(s, "DistanceY", -1, 1, 0, 3, zc, expr=S + "channelZ")
channel = feature(case, "Pocket", "Channel", s, mid=True)
mouth = feature(case, "Pocket", "Mouth", mouthSketch(case, "MouthSides", val["mouth"], S + "mouth", 9), mid=True)
mirror(case, "ChannelOtherEnd", [channel, mouth], "XZ_Plane")

gw, gl, gr, gg = val["glassW"], val["glassL"], val["glassR"], val["glassGap"]

# 7. Stand-ins: the watch (watch_model.py) and the strap.
parts = []
for name, shape in WATCH["watchParts"]():
    o = doc.addObject("Part::Feature", name)
    o.Shape = shape
    o.setExpression("Placement.Base.z", S + "height")
    if App.GuiUp:
        o.ViewObject.ShapeColor = (0.8, 0.2, 0.2)
    parts.append(o)
screen = parts.pop(0)
doc.recompute()
byName = dict((o.Name, o) for o in parts)
strap = doc.addObject("PartDesign::Body", "Strap")
p = feature(strap, "Pad", "StrapEnd", mouthSketch(strap, "StrapSides", 2.6, S + "mouth - 0.8", 22), S + "strapW", mid=True)
if App.GuiUp:
    case.ViewObject.ShapeColor = (0.45, 0.50, 0.56)
    screen.ViewObject.ShapeColor = (0.03, 0.04, 0.08)
    strap.ViewObject.ShapeColor = (0.55, 0.33, 0.18)
doc.recompute()
other = doc.addObject("Part::Mirroring", "StrapOther")
other.Source = strap; other.Normal = V(0, 1, 0)
if App.GuiUp:
    other.ViewObject.ShapeColor = (0.55, 0.33, 0.18)
    strap.ViewObject.Visibility = True
doc.recompute()

for o in doc.Objects:
    if "Invalid" in o.State or "Error" in o.State:
        print("ERROR", o.Name, o.State)
    if o.TypeId == "Sketcher::SketchObject" and (o.solve() != 0 or not o.FullyConstrained):
        print("SKETCH", o.Name, o.solve(), o.FullyConstrained)


# 8. The case cut into shell and back cover. Plain shapes: they do not follow the spreadsheet, run the script again.
SEAM, OVER, FLOOR = 5.0, 1.0, 1.2      # height of the joint, frame over the glass edge, thickness of the cover
GASKET = 1.65                          # left for the gasket between the glass opening and a screw's hole
SCREW_ANGLE = 28                       # where on the corner the screw sits; more brings its hole too near the strap channel (31: 0.3)
SEAT = 1.6                             # under the screws' heads; higher leaves only 0.5 beside them
TONGUE, KEY_Z = 0.8, val["height"] + WATCH["KEY_Z"]      # thickness of the keys' tongues, middle of the keys
CELL = (25.42, 25.75, 4.85)            # x, y, z: HB532729ECW, from a shop's list: TO BE MEASURED
SPEAKER = (15.0, 10.5, 4.0)            # the stock one; measured without its tape
PARTS_DEPTH = WATCH["BOARD"] + 0.85    # glass to the lowest part of the board above the cell


def block(w, l, r, z0, z1):
    b = Part.makeBox(w, l, z1 - z0, V(-w / 2, -l / 2, z0))
    return b.makeFillet(r, [e for e in b.Edges if abs(e.tangentAt(e.FirstParameter).z) > 0.99])


def side(points, width):
    """Closed side view (y, z) made `width` wide."""
    p = [V(-width / 2, y, z) for y, z in points]
    return Part.Face(Part.makePolygon(p + [p[0]])).extrude(V(width, 0, 0))


sa, ca = sin(radians(val["strapAngle"])), cos(radians(val["strapAngle"]))
q = [(27.6, SEAM), (27.6, zc + 1.2), (yc, zc), (yc + 14 * sa, zc - 14 * ca)]
coverBlock = side([(y + yc - 24.9 if k < 2 else y, z) for k, (y, z) in enumerate(q)] + [(-y, z) for y, z in reversed(q)], 80)
solid = case.Shape.copy()
# FreeCAD's rounding leaves a fold of 0.2 under each corner, which would open the mesh to print; these places
# belong to the sizes above ("solid False" at the end: look for the fold again)
for sx in (-1, 1):
    for sy in (-1, 1):
        solid = solid.cut(Part.makeSphere(0.3, V(sx * 15.85, sy * 22.95, -4.6)))
cavity = block(gw + 2 * gg, gl + 2 * gg, gr + gg, -20, val["height"] + 0.4)
window = block(gw - 2 * OVER, gl - 2 * OVER, gr - OVER, 5, 30)
shell = solid.cut(coverBlock).cut(cavity).cut(window)


def box3(x0, x1, y0, y1, z0, z1):
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, V(x0, y0, z0))


# The room in the cover: wider above, where the rounded side leaves enough wall, and narrower beside the screws.
inner = yc - val["channel"] / 2 - 1.6
room = box3(-16.8, 16.8, -inner, inner, -5, 25).fuse(box3(-18.4, 18.4, -16.8, 16.8, 2.5, 25))
room = room.cut(Part.makeCylinder(Rb + FLOOR, 80, V(-40, 0, -Rb), V(1, 0, 0)))
# The speaker lies on a flat ledge with its foam ring, which keeps its front apart from the inside of the case.
LEDGE, FOAM, RING = 1.2, 0.4, 1.5      # foam pressed from 0.7; width of the ring: TO BE MEASURED
SX, SY = 2.9, 6.6                      # the speaker's corner
room = room.cut(box3(SX - 0.7, 18.4, SY - 0.7, inner, -10, LEDGE))
room = room.fuse(box3(SX - 0.3, SX + SPEAKER[0] + 0.3, SY - 0.3, SY + SPEAKER[1] + 0.3, LEDGE, 25))
cover = solid.common(coverBlock).cut(room)
cell = Part.makeBox(*CELL, V(-CELL[0] / 2, -19.6, FLOOR + 0.1))
speaker = Part.makeBox(*SPEAKER, V(SX, SY, LEDGE + FOAM))
# In front of it a wedge: flat ledge above, the hollow back below, so it deepens towards 12 o'clock.
def soundFloor(y): return sqrt(Rb ** 2 - y ** 2) - Rb + 1.0
chamber = box3(SX + RING, SX + SPEAKER[0] - RING, SY + RING, SY + SPEAKER[1] - RING, -5, LEDGE + 0.1)
cover = cover.cut(chamber.cut(Part.makeCylinder(Rb + 1.0, 80, V(-40, 0, -Rb), V(1, 0, 0))))


# one M1.6 screw in each corner, from below, outside the gasket
reach = gr + gg + GASKET + 0.65
screwX = gw / 2 - gr + reach * cos(radians(SCREW_ANGLE))
screwY = gl / 2 - gr + reach * sin(radians(SCREW_ANGLE))
for sx in (-1, 1):
    for sy in (-1, 1):
        at = V(sx * screwX, sy * screwY, 0)
        cover = cover.cut(Part.makeCylinder(0.9, 30, at - V(0, 0, 15)))
        cover = cover.cut(Part.makeCone(1.6, 0.9, 0.8, at + V(0, 0, SEAT))).cut(Part.makeCylinder(1.6, 15 + SEAT, at - V(0, 0, 15)))
        shell = shell.cut(Part.makeCylinder(0.65, 4.5, at + V(0, 0, SEAM)))

# The sound leaves through the screw's hole at the 12 o'clock end on the keys' side, made longer towards the middle: no opening of
# its own in the case. From the wedge's deep end a short flat passage leads into it. Its roof stays below the screw's head.
END, ROOF = SY + SPEAKER[1] - RING, LEDGE - 0.8
SLOT_X, SLOT_Y = 13.5, 18.4            # the slot's inner end
def section(y, x0, x1, low):
    return Part.makePolygon([V(x0, y, low), V(x1, y, low), V(x1, y, ROOF), V(x0, y, ROOF), V(x0, y, low)])


along = V(screwX - SLOT_X, screwY - SLOT_Y, 0)
across = V(-along.y, along.x, 0).normalize() * 1.6
corners = [V(SLOT_X, SLOT_Y, -15) + across, V(SLOT_X, SLOT_Y, -15) - across, V(screwX, screwY, -15) - across, V(screwX, screwY, -15) + across]
slot = Part.Face(Part.makePolygon(corners + corners[:1])).extrude(V(0, 0, 15 + ROOF))
slot = slot.fuse([Part.makeCylinder(1.6, 15 + ROOF, V(x, y, -15)) for x, y in ((SLOT_X, SLOT_Y), (screwX, screwY))])
ways = [section(END - 0.3, 9.4, SX + SPEAKER[0] - RING, soundFloor(END) + 0.1), section(18.0, 11.9, 17.4, soundFloor(END) - 0.1)]
passage = Part.makeLoft(ways, True, True)
cover = cover.cut(passage).cut(slot)
print("sound: passage", ["%.1f mm2" % Part.Face(w).Area for w in ways], "slot %.1f mm2" % (pi * 1.6 ** 2 + 3.2 * along.Length))


def span(x0, x1, y0, y1, z0, z1):
    return Part.makeBox(x1 - x0, abs(y1 - y0), z1 - z0, V(x0, min(y0, y1), z0))


# Keys: a thin tongue of the side wall, held at its outer end, presses the key through a TPU sheet that keeps water out.
# The keys lie behind the glass's edge, so the sheet has a hollow dome that reaches them and the tongue's pip stands in it.
# On its way in the glass pushes dome, pip and tongue outwards by GLASS_PUSH (the screen moved to the other side in its gap).
wallX = gw / 2 + gg
SHEET = 0.4
DOME = wallX - (WATCH["KEY_FACE"] + 0.05)           # its height over the sheet
GLASS_PUSH = gw / 2 - gg - (wallX - DOME)
inwards = solid.copy(); inwards.translate(V(-TONGUE, 0, 0))
seals, tabs = [], []
for m, keyY in zip((1, -1), WATCH["KEYS_Y"]):
    keyY = abs(keyY)

    def keyBox(x0, x1, y0, y1, half_):           # y0 from the key's middle, y1 from the case's: nearer the screw no wall is left
        b = span(x0, x1, keyY + y0, y1, KEY_Z - half_, KEY_Z + half_)
        return b if m == 1 else b.mirror(V(), V(0, 1, 0))
    shell = shell.cut(keyBox(wallX - 2, wallX + SHEET, -4.3, 17.8, 3.6))                      # seat of the sheet, glued on its rim
    shell = shell.cut(keyBox(wallX, 40, -3.4, 17.0, 2.6).common(inwards))                     # room behind the tongue
    shell = shell.cut(keyBox(wallX, 40, -3.4, 17.0, 2.6).cut(keyBox(wallX, 40, -2.9, 17.0, 2.1)))  # slot round it
    at = V(wallX, m * keyY, KEY_Z)
    pipEnd = wallX - DOME + SHEET + 0.05
    pip = Part.makeCone(0.6, 1.5, wallX + 1.1 - pipEnd, V(pipEnd, at.y, at.z), V(1, 0, 0))
    pip = pip.fuse(Part.makeCylinder(1.5, 6, V(wallX + 1.1, at.y, at.z), V(1, 0, 0)).common(inwards))
    shell = shell.fuse(pip)
    # cut away after printing: they carry the tongue's free edge, which would start in the air
    for y in (keyY - 2.5, keyY + 0.2, keyY + 2.9):
        tabs.append(span(wallX, 40, m * y, m * (y + 0.4), KEY_Z + 2.0, KEY_Z + 2.7).common(solid).cut(inwards))
    dome = Part.makeCone(2.1, 1.1, DOME, at, V(-1, 0, 0))
    hollow = Part.makeCone(1.9, 0.9, DOME, at + V(SHEET, 0, 0), V(-1, 0, 0))
    seals.append(keyBox(wallX, wallX + SHEET, -4.2, 17.7, 3.5).fuse(dome).cut(hollow))
# USB-C: the socket's opening, and a seat for the cable's body, closed by a TPU plug
usbY = WATCH["USB_Y"]
shell = shell.cut(span(wallX - 2, 40, usbY - 4.8, usbY + 4.8, val["height"] - 7.0, val["height"] - 3.4)).cut(span(wallX + 1.2, 40, usbY - 6.3, usbY + 6.3, SEAM - 1, val["height"] - 1.9))    # down to the cover: no thin edge left
plug = span(wallX + 1.3, 40, usbY - 6.15, usbY + 6.15, 5.15, val["height"] - 2.05).common(solid).fuse(span(wallX - 4, wallX + 1.3, usbY - 4.2, usbY + 4.2, val["height"] - 6.5, val["height"] - 3.9))


# Shell and cover go into each other: a rib of the shell stands in a step of the cover, along the straight part of the long sides.
# It is the shell's, as the cover is printed on its joint; at the strap's ends the channel leaves no room for it. It also holds the gasket.
RIB_T, RIB_H, RIB_GAP = 0.8, 1.5, 0.15
ribY = gl / 2 - gr - 0.4
for sx in (-1, 1):
    rib = span(wallX, wallX + RIB_T, -ribY, ribY, SEAM - RIB_H, SEAM + 0.5)
    step = span(18.0, wallX + RIB_T + RIB_GAP, -ribY - RIB_GAP, ribY + RIB_GAP, SEAM - RIB_H - 0.2, SEAM + 1)
    shell = shell.fuse(rib if sx == 1 else rib.mirror(V(), V(1, 0, 0)))
    cover = cover.cut(step if sx == 1 else step.mirror(V(), V(1, 0, 0)))


def show(name, shape, color, transparency=0):
    o = doc.addObject("Part::Feature", name)
    o.Shape = shape
    if App.GuiUp:
        o.ViewObject.ShapeColor = color
        o.ViewObject.Transparency = transparency
    return o


shellO = show("Shell", shell, (0.45, 0.50, 0.56))
coverO = show("BackCover", cover, (0.80, 0.72, 0.40))
sealO = show("KeySeals", Part.makeCompound(seals), (0.85, 0.35, 0.25))
cellO = show("Cell", cell, (0.35, 0.60, 0.35))
speakerO = show("Speaker", speaker, (0.80, 0.55, 0.15))
plugO = show("UsbPlug", plug, (0.85, 0.35, 0.25))

# 9. Wrists (sources and exponent: case_sums.py), pushed up until they touch the back.
def wristOutline(wide, deep, n, count=90):
    pts = []
    for k in range(count):
        c, s_ = cos(2 * pi * k / count), sin(2 * pi * k / count)
        pts.append(V(0, wide / 2 * abs(c) ** (2 / n) * (1 if c > 0 else -1), deep / 2 * abs(s_) ** (2 / n) * (1 if s_ > 0 else -1)))
    return pts


def backZ(y): return sqrt(Rb ** 2 - y ** 2) - Rb
for name, wide, deep, n in (("WristWomanMean", 56.8, 37.5, 2.43), ("WristManMean", 63.9, 43.5, 2.41), ("WristManLarge", 69.4, 47.2, 2.41)):
    pts = wristOutline(wide, deep, n)
    lift = min(backZ(q.y) - q.z for q in pts if q.z > 0 and abs(q.y) < yc - 1.4)
    curve = Part.BSplineCurve(); curve.interpolate(pts, PeriodicFlag=True)
    body = Part.Face(Part.Wire(curve.toShape())).extrude(V(90, 0, 0))
    body.translate(V(-45, 0, lift))
    o = show(name, body, (0.87, 0.70, 0.58), 30)
    o.Visibility = name == "WristManMean"
    for deg in range(-10, 60):                # the strap's direction that just touches this wrist
        u_ = V(0, sin(radians(deg)), -cos(radians(deg)))
        if all((q.y * -u_.z + (q.z + lift) * u_.y) <= (yc * -u_.z + zc * u_.y) for q in pts):
            break
    print(name, "%.0f x %.0f" % (wide, deep), "strap leaves at", deg, "degrees")
case.Visibility = False
doc.recompute()
print("back radius %.0f" % Rb)
for o in (shellO, coverO):
    b = o.Shape.BoundBox
    print(o.Name, o.Shape.isValid(), "solids", len(o.Shape.Solids), "%.1f x %.1f x %.1f  cm3 %.1f" % (b.XLength, b.YLength, b.ZLength, o.Shape.Volume / 1000))
swept = block(gw, gl, gr, -20, val["height"])
print("screws at %.1f, %.1f" % (screwX, screwY), "hole to outside %.2f" % min(
    f.distToShape(Part.makeCylinder(0.65, 3, V(screwX, screwY, SEAM + 0.5)))[0] for f in solid.Faces))
print("screen's way in from below is blocked by", round(swept.common(shell).Volume, 2), "mm3")
print("cover hits parts", [(o.Name, round(o.Shape.common(cover).Volume, 2)) for o in parts + [screen, cellO, speakerO]])
print("shell hits parts", [(o.Name, round(o.Shape.common(shell).Volume, 2)) for o in parts + [screen]])
print("keys: dome %.2f high, the glass pushes it out by %.2f" % (DOME, GLASS_PUSH),
      "sheet in shell %.2f, in the watch %.2f mm3" % (sealO.Shape.common(shell).Volume, sum(sealO.Shape.common(o.Shape).Volume for o in parts + [screen])))
print("shell and cover overlap %.3f mm3" % shell.common(cover).Volume)
print("above the cell %.2f free" % (val["height"] - PARTS_DEPTH - cell.BoundBox.ZMax),
      [(a_.Name, b_.Name, round(a_.Shape.distToShape(b_.Shape)[0], 2)) for a_, b_ in ((cellO, speakerO), (cellO, byName["BatterySocketEnds"]), (speakerO, byName["BatterySocket"]), (speakerO, byName["BatterySocketEnds"]), (speakerO, byName["MicrophoneAt12"]), (byName["KeyAt12"], sealO), (byName["KeyAt6"], sealO))])
bb = case.Shape.BoundBox
print("case valid", case.Shape.isValid(), len(case.Shape.Solids), "%.1f x %.1f, z %.1f..%.1f" % (bb.XLength, bb.YLength, bb.ZMin, bb.ZMax))
tube = Part.makeCylinder(val["channel"] / 2, 28, V(-14, yc, zc), V(1, 0, 0))
for o in parts + [screen]:
    print("channel to", o.Name, "%.1f" % min(tube.distToShape(o.Shape)[0], tube.mirror(V(), V(0, 1, 0)).distToShape(o.Shape)[0]))
if os.path.exists(OUT):
    os.remove(OUT)
doc.saveAs(OUT)
if App.GuiUp:
    import FreeCADGui as Gui
    App.setActiveDocument(NAME)
    view = Gui.getDocument(NAME).ActiveView
    view.viewIsometric(); view.fitAll()


# 10. The same parts pulled apart, in a document of their own, only to look at.
if "CaseOpen" in App.listDocuments():
    App.closeDocument("CaseOpen")
opened = App.newDocument("CaseOpen")
for source, up, color in ((shellO, 26, (0.45, 0.50, 0.56)), (screen, 8, (0.03, 0.04, 0.08)),
                          (sealO, 26, (0.85, 0.35, 0.25)), (plugO, 26, (0.85, 0.35, 0.25)), (coverO, -8, (0.80, 0.72, 0.40)),
                          (cellO, 0, (0.35, 0.60, 0.35)), (speakerO, 0, (0.80, 0.55, 0.15))) + tuple((o, 8, (0.8, 0.2, 0.2)) for o in parts):
    o = opened.addObject("Part::Feature", source.Name)
    o.Shape = source.Shape
    o.Placement.Base.z += up
    if source in (sealO, plugO):
        o.Placement.Base.x += 14
    if App.GuiUp:
        o.ViewObject.ShapeColor = color
opened.recompute()
if App.GuiUp:
    view = Gui.getDocument("CaseOpen").ActiveView
    view.viewIsometric(); view.fitAll()
opened.saveAs(OUT.replace(".FCStd", "-open.FCStd"))


ROD_L = 28.0                           # 2 more than the strap at each end, to push and to hold it


# 11. Test piece: the 12 o'clock end with the whole strap channel, two screws and one key, and rods to fold the strap round.
testZone = span(-40, 40, 5.85, 60, -30, 40)
shellPrint = shell.multiFuse(tabs)
testShell, testCover = shellPrint.common(testZone), cover.common(testZone)


def rod(leather):
    """A hexagon with rounded corners, lying on a flat; the notches at one end tell the leather: 1 = 1.2, 2 = 1.3, 3 = 1.5."""
    size = 6.0 - 2 * leather
    flats = size - 0.2
    points = [V(0, flats / sqrt(3) * cos(radians(a_ + 30)), flats / sqrt(3) * sin(radians(a_ + 30))) for a_ in range(0, 361, 60)]
    body = Part.Face(Part.makePolygon(points)).extrude(V(ROD_L, 0, 0))
    body.rotate(V(), V(1, 0, 0), 30)
    body = body.common(Part.makeCylinder(size / 2 + 0.05, ROD_L, V(), V(1, 0, 0)))
    for k in range([1.2, 1.3, 1.5].index(leather) + 1):
        body = body.cut(span(1.2 + 1.6 * k, 1.8 + 1.6 * k, -5, 5, size / 2 - 0.5, 5))
    body.translate(V(0, 0, flats / 2))
    return body


rods = []
for k, leather in enumerate((1.2, 1.2, 1.3, 1.5)):        # the first is the one that fits best: one for each end
    r_ = rod(leather)
    r_.translate(V(0, k * 8, 0))
    rods.append(r_)

test = App.newDocument("CaseTest") if "CaseTest" not in App.listDocuments() else App.getDocument("CaseTest")
for o in list(test.Objects):
    test.removeObject(o.Name)
inChannel = rod(1.2)
inChannel.translate(V(-ROD_L / 2, yc, zc - 1.6))
for name, shape, up, color in (("TestShell", testShell, 14, (0.45, 0.50, 0.56)), ("TestCover", testCover, 0, (0.80, 0.72, 0.40)),
                               ("Rod", inChannel, 0, (0.9, 0.9, 0.9)), ("Rods", Part.makeCompound(rods), -5, (0.9, 0.9, 0.9))):
    o = test.addObject("Part::Feature", name)
    o.Shape = shape
    o.Placement.Base.z += up
    if name == "Rods":
        o.Placement.Base.x, o.Placement.Base.y = -27, -25
    if App.GuiUp:
        o.ViewObject.ShapeColor = color
test.recompute()
if App.GuiUp:
    view = Gui.getDocument("CaseTest").ActiveView
    view.viewIsometric(); view.fitAll()
test.saveAs(OUT.replace(".FCStd", "-test.FCStd"))

# 12. Files to print, lying as they are printed: the shell on its glass side, the cover on its joint.
import MeshPart
flatSeals = Part.makeCompound(seals)
flatSeals.rotate(V(), V(0, 1, 0), 90)        # lying on their outer side, domes up
for name, shape, turn in (("shell", shellPrint, True), ("cover", cover, True), ("test-shell", testShell, True),
                          ("test-cover", testCover, True), ("test-rods", Part.makeCompound(rods), False),
                          ("seals", flatSeals, False), ("test-seal", flatSeals.Solids[0], False)):
    shape = shape.copy()
    if turn:
        shape.rotate(V(), V(1, 0, 0), 180)
    shape.translate(V(0, 0, -shape.optimalBoundingBox(False).ZMin))
    path = OUT.replace("upright-case.FCStd", "print-" + name + ".stl")
    mesh = MeshPart.meshFromShape(Shape=shape, LinearDeflection=0.03, AngularDeflection=0.15)
    mesh.write(path)
    print(os.path.basename(path), "closed", mesh.isSolid(), "pieces", len(shape.Solids), "%.1f x %.1f x %.1f, %.1f cm3" % (
        mesh.BoundBox.XLength, mesh.BoundBox.YLength, mesh.BoundBox.ZLength, shape.Volume / 1000))
