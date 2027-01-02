# The watch without its stock shell, as simple solids: what the case is drawn round.
# Measured on the owner's 3D scan of 2027-01-02 (not in the repository), about +-0.1. The scanner could not see the glass,
# which mirrors: its thickness in all (BOARD) and its outline come from the caliper and Waveshare's drawing.
# Run inside FreeCAD it writes watch-model.FCStd and .stl; make_case.py takes its parts from here.
# x = across (keys at +x), y = towards 12 o'clock, z = 0 at the glass face, the board below it. Middle = the glass's middle.
import os
import FreeCAD as App
import Part
from FreeCAD import Vector as V

GLASS_L, GLASS_W, GLASS_R = 46.6, 37.8, 10.5     # caliper 46.45 x 37.6, scanned edge about 46.9 x 38.0
GLASS_T = 0.7                # where the scan shows its edge begin
BOARD = 6.1                  # glass face to the back of the bare board
KEYS_Y = (10.05, -10.95)     # the board sits 0.45 towards 6 o'clock under the glass
KEY_Z = -4.2                 # middle of the keys
KEY_FACE = 18.2              # the glass reaches 18.9, so the keys lie 0.7 behind its edge
USB_Y, USB_Z = -0.45, -5.1   # middle of the socket

# Parts on the board's back: x0, x1, y0, y1, height over the board
ON_BOARD = [
    ("BatterySocket", -3.2, 0.9, 12.1, 16.9, 3.6),
    ("BatterySocketEnds", -2.2, 0.5, 10.9, 18.4, 2.8),
    ("MicrophoneAt12", 14.1, 17.0, 14.0, 17.6, 1.1),
    ("MicrophoneAt6", 14.1, 17.0, -18.4, -14.8, 1.1),
    ("Antenna", -12.9, -7.1, 17.0, 19.2, 1.0),
    ("Chip1", -5.6, 1.5, 1.1, 8.4, 0.85),
    ("Chip2", -8.3, -2.2, -9.2, -0.9, 0.8),
    ("Chip3", -0.1, 2.5, -4.0, -0.7, 0.85),
    ("Chip4", -0.5, 2.1, -12.6, -9.8, 0.5),
    ("Chip5", -0.2, 1.8, -8.4, -7.1, 0.55),
    ("Chip6", -8.8, -7.2, 5.2, 7.3, 0.55),
    ("SpeakerPads", -15.9, -14.5, -17.5, -15.5, 0.7),
]


def box(x0, x1, y0, y1, z0, z1):
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, V(x0, y0, z0))


def plate(x0, x1, y0, y1, r, z0, z1):
    b = box(x0, x1, y0, y1, z0, z1)
    return b.makeFillet(r, [e for e in b.Edges if abs(e.tangentAt(e.FirstParameter).z) > 0.99])


def watchParts():
    """Name and shape of each part; the first is the screen with its frame and the board."""
    glass = plate(-GLASS_W / 2, GLASS_W / 2, -GLASS_L / 2, GLASS_L / 2, GLASS_R, -GLASS_T, 0)
    frame = plate(-18.4, 18.85, -23.3, 22.65, 10.1, -BOARD + 1.3, -GLASS_T)
    frame = frame.cut(box(17.3, 20, -15.1, 14.2, -BOARD, -BOARD + 3.0))           # room for the keys
    for y in KEYS_Y:
        frame = frame.cut(box(17.3, 20, y - 2.7, y + 2.7, -BOARD, -BOARD + 3.8))
    board = plate(-18.3, 17.4, -23.2, 22.55, 10.0, -BOARD, -BOARD + 1.3)
    board = board.fuse(box(12, 18.6, USB_Y - 6.2, USB_Y + 6.2, -BOARD, -BOARD + 1.3))
    parts = [("Screen", glass.fuse([frame, board]).removeSplitter())]
    parts.append(("UsbSocket", box(12.6, 19.0, USB_Y - 4.45, USB_Y + 4.45, USB_Z - 1.6, USB_Z + 1.6)))
    for y, name in zip(KEYS_Y, ("KeyAt12", "KeyAt6")):
        parts.append((name, box(17.3, KEY_FACE, y - 1.0, y + 1.0, KEY_Z - 0.5, KEY_Z + 0.5)))
    for name, x0, x1, y0, y1, high in ON_BOARD:
        parts.append((name, box(x0, x1, y0, y1, -BOARD - high, -BOARD)))
    return parts


def writeFiles(folder):
    import MeshPart
    doc = App.newDocument("WatchModel")
    parts = watchParts()
    for name, shape in parts:
        doc.addObject("Part::Feature", name).Shape = shape
    doc.recompute()
    doc.saveAs(os.path.join(folder, "watch-model.FCStd"))
    whole = parts[0][1].fuse([shape for name, shape in parts[1:]])
    mesh = MeshPart.meshFromShape(Shape=whole, LinearDeflection=0.03, AngularDeflection=0.15)
    mesh.write(os.path.join(folder, "watch-model.stl"))
    print("watch-model.stl closed", mesh.isSolid(), "triangles", mesh.CountFacets, "%.1f x %.1f x %.1f" % (
        mesh.BoundBox.XLength, mesh.BoundBox.YLength, mesh.BoundBox.ZLength))


if __name__ == "__main__":
    writeFiles(os.path.dirname(os.path.abspath(__file__)))
