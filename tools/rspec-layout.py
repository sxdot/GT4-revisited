#!/usr/bin/env python3
"""Writes the layout of the R-Spec Menu's pages (src/rspec/projects/rspec/rspec.mproject; docs/RSPEC_MENU.md).

    tools/rspec-layout.py

The pages are 640 x 480, and on a wider screen as wide as it is (wide(); src/rspec/wide_page.h). Every picture named here is the
player's own disc's, loaded by the script; none is in this repository.
"""
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/rspec/projects/rspec/rspec.mproject")

BLACK, DIM, PALE, WHITE = (0, 0, 0), (92, 92, 98), (165, 165, 167), (235, 235, 235)
GOLD = (184, 132, 46)
WORK, POPUP = "image/DesignWork/", "image/arcade/common/"

ROWS, ROW_H = 10, 30        # the window's rows (rspec.ad has them too: ROWS_SHOWN, ROW_HEIGHT)
PANE_W, ROW_W = 596, 584    # the window, a row (beside the scroll bar)
CONTROL_X, CONTROL_W = 304, 268
WIDER = 1.2                 # how much of the room beside the page the window takes, both sides together


def rgba(c):
    return "RGBA {%d %d %d %d}" % (tuple(c) + ((255,) if len(c) == 3 else ()))


class W:
    """A widget: its class, name, rectangle, properties (as the layout has them) and children."""

    def __init__(self, kind, name, rect=None, props=(), children=()):
        self.kind, self.name, self.rect, self.props, self.children = kind, name, rect, list(props), list(children)

    def write(self, out, depth):
        t = "\t" * depth
        out.append(t + self.kind + " {")
        out.append(t + '\tname string {"%s"}' % self.name)
        for p in self.props:
            for line in p.split("\n"):
                out.append(t + "\t" + line)
        if self.rect:
            out.append(t + "\tgeometry rectangle {%s}" % " ".join("%g" % v for v in self.rect))
        if self.children:
            out.append(t + "\tchildren [%d] {" % len(self.children))
            for c in self.children:
                c.write(out, depth + 2)
            out.append(t + "\t}")
        out.append(t + "}")


def wide(w, x=0, more=0):
    """How a widget follows a wider screen, in shares of what is beside the page on each side: how far it moves right, how much
    wider it gets (its place and size in its parent's)."""
    w.props += ["wide_x digit {%g}" % x] if x else []
    w.props += ["wide_w digit {%g}" % more] if more else []
    return w


def beside(w, x, width, moves=1.2, grows=0.0):
    """Where a row's widget is while a window lies over the rows' right side (PageHost), and its shares of a wider screen then."""
    w.props += ["beside_x digit {%g}" % x, "beside_w digit {%g}" % width, "beside_moves digit {%g}" % moves, "beside_grows digit {%g}" % grows]
    return w


def when(state):
    """A face's condition: its widget focused, or not (plain); a list's row under the cursor (row), or where the list stands (chosen)."""
    if state is None:
        return []
    cond, comp = {"focus": (2, 2), "plain": (0, 2), "chosen": (1, 1), "row": (4, 4)}[state]
    return (["visible_condition digit {%d}" % cond] if cond else []) + ["visible_compare digit {%d}" % comp]


def shown(hidden):
    return ["visible digit {0}"] if hidden else []


def color(name, rect, *colors, state=None, hidden=False):
    c = "color [%d] {\n%s\n}" % (len(colors), "\n".join("\t" + rgba(x) for x in colors))
    return W("ColorFace", name, rect, [c] + when(state) + shown(hidden))


def image(name, rect, path=None, state=None, tint=None, hidden=False):
    p = ["color [1] {\n\t%s\n}" % rgba(tint)] if tint else []
    if path:
        p.append('image_path string {"%s"}' % path)
    return W("ImageFace", name, rect, p + when(state) + shown(hidden))


def text(name, rect, string="", font="hc_20", align=3, col=BLACK, scale=None, state=None, shadow=None, hidden=False, more=()):
    p = ['font string {"%s"}' % font, "align digit {%d}" % align, "text_color " + rgba(col)]
    if scale:
        p += ["scale_x digit {%g}" % scale, "scale_y digit {%g}" % scale]
    if shadow:
        p += ["shadow digit {%g}" % shadow[0], "shadow_color " + rgba(shadow[1])]
    if string:
        p.append('text string {"%s"}' % string)
    return W("TextFace", name, rect, p + list(more) + when(state) + shown(hidden))


def box(name, rect, children, focus=False, script=False, hidden=False, clip=False, align=None):
    p = ["has_script digit {1}"] if script else []
    if focus:
        p.append("can_focus digit {1}")
    if clip:
        p.append("clip digit {1}")
    if align:
        p.append("cursor_align digit {%d}" % align)
    return W("Composite", name, rect, p + shown(hidden), children)


def frame(name, rect, parts, size, state=None, tint=None, hidden=False):
    p = ["color [1] {\n\t%s\n}" % rgba(tint)] if tint else []
    p += ['%simage_path string {"%s"}' % (k + "_" if k else "", path) for k, path in parts.items()]
    return W("FrameImageFace", name, rect, p + ["frame_width digit {%g}" % size[0], "frame_height digit {%g}" % size[1]] + when(state) + shown(hidden))


def plate(name, rect, tint, top=True, bottom=True):
    """An Options window's plate: a flat colour, its corners round at the top, the bottom or both."""
    flat = WORK + "4R_A.png"
    parts = {k: flat for k in ("", "t", "b", "l", "r")}
    parts.update(tl=WORK + "4R_L1.png" if top else flat, tr=WORK + "4R_R1.png" if top else flat,
                 bl=WORK + "4R_L2.png" if bottom else flat, br=WORK + "4R_R2.png" if bottom else flat)
    return frame(name, rect, parts, (4, 4), tint=tint)


def pulldown(name, rect, over=False, state=None, tint=None, hidden=False):
    """The Options' pull-down button."""
    return frame(name, rect, {"": POPUP + ("popup_item_button_o.png" if over else "popup_item_button.png"), "t": WORK + "txtarea_3.png", "b": WORK + "txtarea_4.png",
                              "tl": WORK + "txtarea_1.png", "tr": WORK + ("popup_pulldown_o1.png" if over else "popup_pulldown1.png"),
                              "bl": WORK + "txtarea_2.png", "br": WORK + ("popup_pulldown_o2.png" if over else "popup_pulldown2.png")}, (21, 12), state, tint, hidden)


def pill(name, rect, label):
    """The Options' button at a window's foot."""
    x, y, w, h = rect

    def part(n, o, state=None):
        return frame(n, (0, 0, w, h), {k: WORK + "bt_%s%s.png" % (o, i) for k, i in (("t", 3), ("b", 4), ("tl", 1), ("tr", 5), ("bl", 2), ("br", 6))}, (16, 16), state)
    return box(name, rect, [part("bg", ""), part("bgf", "o", "focus"), text("label", (0, 1, w, h), label, "hm_16", 4)], focus=True, script=True)


def picture(name, rect, more=(), hidden=False):
    """A place the app itself draws in, or asks the pointer about."""
    return W("RaceCourseMapFace", name, rect, list(more) + shown(hidden))


def scroll(name, rect, bar=8, x=0, more=0):
    """A list with its scroll bar at the right; `x`, `more`: wide()'s."""
    w, h = rect[2:]
    return wide(W("ScrollBox", name, rect, ["has_script digit {1}"], [
        wide(W("ListBox", "List", (0, 0, w - bar, h), ["has_script digit {1}", "can_focus digit {1}", "clip digit {1}", "direction digit {1}", "cursor_align digit {3}",
                                                      "interpolate_ratio digit {0.35}"]), 0, more),
        wide(color("base", (w - 7, 1, 6, h - 2), (77, 77, 77, 203), (100, 100, 100, 152), (100, 100, 100, 178), (77, 77, 77, 203)), more),
        wide(color("pinch", (w - 7, 1, 6, h - 2), (212, 212, 212), (170, 170, 172), (170, 170, 172), (212, 212, 212)), more)]), x, more)


def across(w):
    """From edge to edge of a wider screen."""
    return wide(w, -1, 2)


FULL = (0, 0, 640, 480)


def backdrop():
    """What is behind an Options page."""
    return [across(w) for w in (
        image("bg", FULL, "image/option-tt/opt_bg_4.png", tint=(240, 240, 240)),
        color("shade0", (0, 400, 640, 42), (0, 0, 0, 0), (0, 0, 0, 0), (0, 0, 0, 38), (0, 0, 0, 38)),
        color("shade1", (0, 0, 640, 50), (212, 212, 212, 25)),
        color("shade2", (0, 0, 640, 70), (0, 0, 0, 50), (0, 0, 0, 50), (0, 0, 0, 0), (0, 0, 0, 0)),
        color("shade3", FULL, (0, 0, 0, 108), (0, 0, 0, 0), (212, 212, 212, 76), (255, 255, 255, 76)),
    )]


def title(name, rect, scale=1.1):
    return text(name, rect, "", "hb_24", 1, WHITE, scale, shadow=(1.5, (0, 0, 0, 152)))


def page(name, children):
    return box(name, (0, 0, 640, 480), children, hidden=True)


# ---- The R-Spec Menu: the Options' first page.

TILES, GROUPS = 5, 3


def tile(g, i):
    return box("T%d%d" % (g, i), (i * 104, 26, 102, 91), [
        color("bgf", (-3, -3, 104, 96), GOLD + (235,), state="focus"),
        image("plate", (0, 0, 99, 91), "image/option-tt/opt_window2L.png"),
        image("icon", (0, 9, 99, 45), "image/option-tt/Misc.png"),
        text("label", (2, 54, 93, 34), "", "hc_20", 7, BLACK, 0.76, more=["multiline digit {1}"])], focus=True, hidden=True)


def group(g):
    return box("Group%d" % g, (26, 62 + g * 119, 540, 119), [
        color("band0", (0, 2, 520, 21), (235, 235, 235, 101), (212, 212, 212, 25), (212, 212, 212, 0), (212, 212, 212, 76)),
        color("band1", (0, 2, 520, 21), (47, 36, 20, 203), (47, 36, 20, 12), (47, 36, 20, 0), (47, 36, 20, 152)),
        text("label", (4, 1, 500, 24), "", "hm_16", 3, WHITE, more=["skew vector {-10 0}"])] + [tile(g, i) for i in range(TILES)])


menu = page("Menu", [
    title("Title", (30, 16, 580, 50)),
    wide(text("Version", (26, 10, 196, 18), "", "hm_16", 3, WHITE, 0.9, shadow=(1, (0, 0, 0, 152))), -0.9),
    wide(text("Disc", (384, 10, 230, 18), "", "hm_16", 5, WHITE, 0.9, shadow=(1, (0, 0, 0, 152))), 0.9),
    image("logo", (456, 372, 96, 25.6), "image/option-tt/TTlogo.png", tint=(77, 77, 77, 76)),
] + [group(g) for g in range(GROUPS)] + [
    wide(box("Exit", (567, 390, 58, 40), [image("bga", (0, 0, 58, 40), "image/labo/exit.png"), image("bgo", (0, 0, 58, 40), "image/labo/exit_over.png", "focus")], focus=True), 0.9),
])


# ---- Rows: an Options window.

def tab(i):
    return box("Tab%d" % i, (i * 80, 0, 78, 22), [
        color("bg", None, (47, 36, 20, 190), (47, 36, 20, 190), (47, 36, 20, 110), (47, 36, 20, 110)),
        color("on", None, (235, 235, 235, 240), (235, 235, 235, 240), (180, 180, 186, 240), (180, 180, 186, 240), hidden=True),
        color("bgf", (0, 18, 78, 4), GOLD, state="focus"),
        text("label", (4, 0, 70, 22), "", "hm_16", 4, WHITE, 0.9)], focus=True, hidden=True)


def row():
    cx, cw = CONTROL_X, CONTROL_W
    more = WIDER / 2
    return wide(box("Row", (0, 0, ROW_W, ROW_H), [
        color("bg0", None, (154, 154, 161, 215)), color("bg1", None, (144, 144, 150, 215), hidden=True),
        wide(color("head", (0, 5, ROW_W, ROW_H - 7), (47, 36, 20, 215), (47, 36, 20, 60), (47, 36, 20, 40), (47, 36, 20, 180), hidden=True), 0, WIDER),
        color("bgf", None, GOLD + (120,), GOLD + (60,), GOLD + (60,), GOLD + (120,), state="row"),
        color("bga", None, GOLD + (36,), state="chosen"),
        text("title", (8, 4, 500, ROW_H - 6), "", "hm_16", 3, WHITE, more=["skew vector {-10 0}"], hidden=True),
        text("label", (10, 0, cx - 20, ROW_H), "", scale=0.86),
        text("tag", (10, 13, cx - 20, 15), "", "hm_16", 3, (108, 44, 12), 0.78, hidden=True),
        wide(text("info", (cx, 0, cw - 6, ROW_H), "", "hm_16", 5), more, more),
        beside(wide(pulldown("button", (cx, 3, cw, 24)), more, more), 176, 164), beside(wide(pulldown("buttono", (cx, 3, cw, 24), True, "row"), more, more), 176, 164),
        beside(wide(pulldown("buttoni", (cx, 3, cw, 24), tint=(170, 170, 172), hidden=True), more, more), 176, 164),
        beside(wide(text("value", (cx + 10, 3, cw - 40, 24), "", "hm_16", 3), more, more), 186, 124),
        wide(text("amount", (cx, 0, cw - 172, ROW_H), "", "hm_16", 5), more, more),
        wide(image("base", (cx + cw - 162, 3, 160, 24), "image/common/slider/base.png"), 2 * more),
        wide(image("pinch", (cx + cw - 162, 1, 16, 27), "image/common/slider/pinch.png"), 2 * more),
        wide(picture("track", (cx + cw - 154, 0, 144, ROW_H), ["row_index digit {-1}"]), 2 * more),
        wide(picture("swatch", (cx - 34, 7, 26, 16), ["row_index digit {-1}"], hidden=True), more),
        wide(text("more", (cx + cw - 2, 0, 12, ROW_H), ">", "hm_16", 4), 2 * more),
    ], clip=True), 0, WIDER)


def hint(i):
    return box("Hint%d" % i, (8 + i * 90, 0, 90, 32), [
        picture("hint%d" % i, (0, 0, 20, 32)), text("label", (22, 0, 68, 32), "", "hm_16", 3, scale=0.9)], hidden=True)


ASIDE_W = 232 # a car beside the rows
PANE_H = 20 + ROWS * ROW_H + 34
rows = page("Rows", [
    title("Title", (30, 8, 580, 40), 1.0),
    wide(text("Side", (384, 32, 236, 16), "", "hm_16", 5, WHITE, 0.8, shadow=(1, (0, 0, 0, 152))), WIDER / 2),
    wide(picture("car", (560, 0, 60, 34), hidden=True), WIDER / 2),
    wide(box("Tabs", (22, 50, PANE_W, 22), [tab(i) for i in range(10)]), -WIDER / 2, WIDER),
    wide(box("Pane", (22, 76, PANE_W, PANE_H), [
        wide(plate("shadow", (2.25, 2.43, PANE_W, PANE_H), (0, 0, 0, 127)), 0, WIDER),
        wide(plate("titlebg", (0, 0, PANE_W, 20), (41, 34, 29), bottom=False), 0, WIDER),
        wide(text("title", (0, 1, PANE_W, 20), "", "hm_16", 4, PALE, 0.875), 0, WIDER),
        wide(color("under", (0, 20, PANE_W, ROWS * ROW_H), (150, 150, 156, 215)), 0, WIDER),
        wide(text("empty", (20, 40, PANE_W - 40, 28), "", "hc_20", 4, DIM, 0.9), 0, WIDER),
        scroll("Scroll", (0, 20, PANE_W, ROWS * ROW_H), PANE_W - ROW_W, more=WIDER),
        wide(picture("graph", (0, 20 + 3 * ROW_H, PANE_W, (ROWS - 3) * ROW_H), hidden=True), 0, WIDER),
        wide(box("Aside", (ROW_W - ASIDE_W, 20, ASIDE_W, ROWS * ROW_H), [
            color("bg", None, (58, 58, 64), (58, 58, 64), (30, 30, 34), (30, 30, 34)),
            picture("aside", (4, 4, ASIDE_W - 8, 140)),
            text("name", (6, 146, ASIDE_W - 12, 20), "", "hm_16", 4, WHITE, 0.95)] + [
            text("line%d" % i, (6, 166 + i * 15, ASIDE_W - 12, 16), "", "hm_16", 4, PALE, 0.8) for i in range(4)] + [
            text("bar%d" % i, (8, 229 + i * 17, 84, 16), t, "hm_16", 3, PALE, 0.8) for i, t in enumerate(("Speed", "Acceleration", "Handling", "Braking"))] + [
            color("base%d" % i, (94, 234 + i * 17, 130, 7), (20, 20, 22)) for i in range(4)] + [
            color("part%d" % i, (94, 234 + i * 17, 130, 7), GOLD) for i in range(4)], hidden=True), WIDER),
        wide(plate("foot", (0, 20 + ROWS * ROW_H, PANE_W, 34), (171, 171, 178, 235), top=False), 0, WIDER),
        wide(box("Hints", (0, 21 + ROWS * ROW_H, PANE_W - 120, 32), [hint(i) for i in range(6)]), 0, WIDER),
        wide(pill("Back", (PANE_W - 112, 21 + ROWS * ROW_H, 106, 32), "Back"), WIDER),
    ]), -WIDER / 2, WIDER),
])


# ---- Over both: a choice's list, the text being typed, work being done, the line of help.

def panel(w, h):
    return [color("shadow", (4, 4, w, h), (0, 0, 0, 120)), color("bg", (0, 0, w, h), (171, 171, 178)), color("bar", (0, 0, w, 20), (41, 34, 29))]


def shade():
    return across(color("shade", FULL, (0, 0, 0, 130)))


over = [
    # (what is beside the list is a box of its own: one that takes the focus hides what is in it from the pointer)
    box("Drop", (0, 0, 640, 480), [across(box("Beside", FULL, [across(color("face", FULL, (0, 0, 0, 0)))], focus=True, script=True)), box("Box", (330, 100, 268, 240), [
        color("shadow", (2, 2, 268, 240), (0, 0, 0, 120)), color("bg", (0, 0, 268, 240), (196, 196, 196, 248)), scroll("Scroll", (0, 0, 268, 240))])],
        script=True, hidden=True),
    box("Typing", (0, 0, 640, 480), [shade(), box("Box", (100, 170, 440, 98), panel(440, 98) + [
        text("title", (0, 1, 440, 20), "", "hm_16", 4, PALE, 0.875), color("field", (14, 32, 412, 34), (240, 239, 236)), text("text", (22, 34, 396, 30)),
        text("hint", (10, 72, 420, 20), "Enter: done   Esc: leave it as it is", "hm_16", 4, DIM, 0.85)])], hidden=True),
    box("Work", (0, 0, 640, 480), [shade(), box("Box", (160, 180, 320, 96), panel(320, 96) + [
        text("title", (0, 1, 320, 20), "Please wait", "hm_16", 4, PALE, 0.875), text("text", (10, 28, 300, 24), "", "hc_20", 4, scale=0.9),
        color("base", (20, 58, 280, 8), (60, 60, 64)), color("part", (20, 58, 0, 8), GOLD), text("hint", (10, 72, 300, 20), "", "hm_16", 4, DIM, 0.85)])], hidden=True),
    box("ToolTip", (0, 438, 640, 42), [
        across(color("bg", (0, 0, 640, 42), BLACK)),
        W("ToolTipFace", "tip", (0, 8, 640, 34), ["text_color " + rgba(PALE), "scale_x digit {1.15}", "scale_y digit {1.15}"]),
        box("Message", (0, 0, 640, 42), [across(color("bg", (0, 0, 640, 42), (24, 60, 30), (24, 60, 30), (10, 26, 13), (10, 26, 13))),
                                         across(color("bad", (0, 0, 640, 42), (120, 26, 18), (120, 26, 18), (60, 12, 8), (60, 12, 8))),
                                         text("text", (12, 6, 616, 28), "", "hm_16", 4, WHITE)], hidden=True)]),
]

choice = wide(box("ChoiceRow", (0, 0, 268, 24), [
    color("bgf", None, GOLD + (222,), state="row"), image("dot", (4, 10, 4, 4), "image/system/dot.png", tint=(71, 71, 80)),
    text("label", (12, 1, 244, 24), "", "hm_16")], clip=True), 0, WIDER / 2)

# One root: each page a part of it, shown alone; the script opens the root again to go from one to another.
root = W("RootWindow", "RspecRoot", None, ["has_script digit {1}", "wide_page digit {240}", "wide_side digit {0}", "navigate_wraparound digit {0}"],
         backdrop() + [menu, rows] + over + [box("hidden", (0, 0, 640, 480), [row(), choice], hidden=True)])
out = ["Project {", '\tname string {"RspecProject"}', "\thas_script digit {1}", "\tchildren [1] {"]
root.write(out, 2)
out += ["\t}", "}", ""]
with open(OUT, "w") as f:
    f.write("\n".join(out))
