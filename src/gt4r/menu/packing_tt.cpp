// Tourist Trophy's boxes (docs/formats/menu.md "Tourist Trophy's boxes"): what a widget asks for bottom up, then the places
// top down, as Gran Turismo 4's (packing.cpp) with other properties. A box packs when its `pack_children` is on, and a child
// takes part when it is visible and `packable`; both are on by default for HBox, VBox, SBox and FBox and off for every other
// class, a page and a scroll window among them. `pack_type_x` / `pack_type_y` say how a child uses the room its box has left
// over: 0 none of it, 1 in the middle, 2 at the start, 3 at the end, 4 filled. `pack_side` is the side it is put at (0 top,
// 1 left, 2 right, 3 bottom).

#include "gt4r/menu/runtime_internal.h"

#include <algorithm>
#include <map>

namespace gt4r::menu {

using script::Value;

namespace {

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
};
struct Pads {
    float l = 0, r = 0, t = 0, b = 0;
};
enum Side { kTop, kLeft, kRight, kBottom };
enum Type { kNone, kCenter, kStart, kEnd, kFill };

float num(const LiveWidget& w, const char* name, float fallback = 0) { return w.data.has(name) ? w.data.number(name) : fallback; }

bool is_line(const LiveWidget& w) { return w.is("HBox") || w.is("VBox"); }
// (An option menu, a scale bar and a slider bar are SBoxes too; their own steps place what is in them: widget_classes.cpp.)
bool is_box(const LiveWidget& w) { return is_line(w) || w.is("SBox") || w.is("FBox"); }
// A page and a scroll window are FBoxes that pack only when the layout says so.
bool is_frame(const LiveWidget& w) { return w.is("FBox") || w.is("RootWindow") || w.is("ScrollWindow"); }
bool packs(const LiveWidget& w) { return num(w, "pack_children", is_box(w) ? 1.0f : 0.0f) != 0 && (is_box(w) || is_frame(w)); }
bool packable(const LiveWidget& w) {
    const bool box = is_box(w) || w.is("OptionMenu") || w.is("ScaleBar") || w.is("SliderBar");
    return num(w, "packable", box ? 1.0f : 0.0f) != 0;
}
bool takes_part(const LiveWidget& box, const LiveWidget& c) { return packs(box) && packable(c) && c.visible(); }

// A widget without a rectangle: a page's size, a face's parent's, else the prototype's.
Box rect_of(const LiveWidget& w) {
    if (const std::optional<Rect> g = w.data.rect("geometry")) return {g->x, g->y, g->w, g->h};
    if (w.is("RootWindow") || w.is("Project")) return {0, 0, 640, 480};
    if (is_face(w))
        if (const LiveWidget* up = w.parent_widget()) {
            const Box p = rect_of(*up);
            return {0, 0, p.w, p.h};
        }
    return is_face(w) ? Box{} : Box{0, 0, 128, 128};
}

void set(LiveWidget& w, const char* name, float v) { w.set_property(name, Value::number(v)); }

void put(LiveWidget& w, const Box& b) {
    const Box g = rect_of(w);
    if (g.x == b.x && g.y == b.y && g.w == b.w && g.h == b.h) return;
    set(w, "x", b.x), set(w, "y", b.y), set(w, "w", b.w), set(w, "h", b.h);
}

Pads inner_pads(const LiveWidget& w) { return {num(w, "inner_pad_left"), num(w, "inner_pad_right"), num(w, "inner_pad_top"), num(w, "inner_pad_bottom")}; }
Pads pack_pads(const LiveWidget& w) { return {num(w, "pack_pad_left"), num(w, "pack_pad_right"), num(w, "pack_pad_top"), num(w, "pack_pad_bottom")}; }

int side_of(const LiveWidget& w) { return int(num(w, "pack_side")); }
// One axis of a child: whether it takes room left over, all of it, or where in it it stands.
struct Use {
    bool expand, fill;
    float align;
};
Use use_of(const LiveWidget& w, bool x) {
    const int t = int(num(w, x ? "pack_type_x" : "pack_type_y"));
    return {t != kNone, t == kFill, t == kCenter ? 0.5f : t == kEnd ? 1.0f : 0.0f};
}

struct Packer {
    std::map<const LiveWidget*, Box> request; // what a box or a text needs (w, h)
    std::map<const LiveWidget*, Box> rest;    // a frame's child: the room it and those after it need (w, h)

    // What a child asks its box for: on an axis it lets the box set (`pack_allocate_w` / `_h`, on by default) the larger of
    // its size in the layout and what it needs; else the size it has.
    Box asked(const LiveWidget& c) {
        Box b = rect_of(c);
        if (!packable(c)) return b;
        const Box r = request[&c];
        if (num(c, "pack_allocate_w", 1) != 0) b.w = std::max({num(c, "pack_nw", b.w), num(c, "minimum_width"), r.w});
        if (num(c, "pack_allocate_h", 1) != 0) b.h = std::max({num(c, "pack_nh", b.h), num(c, "minimum_height"), r.h});
        return b;
    }
    Box slot(const LiveWidget& c) {
        const Box a = asked(c);
        const Pads p = pack_pads(c);
        return {0, 0, a.w + p.l + p.r, a.h + p.t + p.b};
    }

    void update(LiveWidget& w) {
        if (w.is("TextFace")) {
            // (A text drawn smaller to fit its face needs nothing where it fills its box.)
            if (!packable(w) || (num(w, "adjust_scale") != 0 && use_of(w, true).fill)) return;
            float tw = 0, th = 0;
            if (text_measure().measure) text_measure().measure(w, tw, th);
            request[&w] = {0, 0, tw, th};
            return;
        }
        if (w.children.empty() || !w.visible()) return;
        for (const auto& c : w.children) update(*c);
        if (!packs(w)) return;
        const Pads p = inner_pads(w);
        Box r;
        if (is_line(w)) {
            const bool across = w.is("HBox");
            float along = 0, largest = 0, side = 0;
            int n = 0;
            for (const auto& c : w.children) {
                if (!takes_part(w, *c)) continue;
                const Box s = slot(*c);
                const float a = across ? s.w : s.h;
                along += a, largest = std::max(largest, a), side = std::max(side, across ? s.h : s.w), ++n;
            }
            if (num(w, "homogeneous") != 0) along = largest * float(n);
            if (n > 1) along += num(w, "spacing") * float(n - 1);
            r = across ? Box{0, 0, along, side} : Box{0, 0, side, along};
        } else if (is_frame(w)) {
            // Each child takes its side of the space the earlier ones left.
            float left = 0, top = 0, right = 0, bottom = 0;
            for (const auto& c : w.children) {
                if (!takes_part(w, *c)) continue;
                const Box s = slot(*c);
                const int at = side_of(*c);
                if (at == kRight && right - s.w < left) r.w += left - (right - s.w), right = left + s.w;
                else if (at != kRight && left + s.w > right) r.w += left + s.w - right, right = left + s.w;
                if (at == kBottom && bottom - s.h < top) r.h += top - (bottom - s.h), bottom = top + s.h;
                else if (at != kBottom && top + s.h > bottom) r.h += top + s.h - bottom, bottom = top + s.h;
                if (at == kTop) top += s.h;
                else if (at == kLeft) left += s.w;
                else if (at == kRight) right -= s.w;
                else bottom -= s.h;
            }
        } else {
            for (const auto& c : w.children)
                if (takes_part(w, *c)) {
                    const Box s = slot(*c);
                    r.w = std::max(r.w, s.w), r.h = std::max(r.h, s.h);
                }
        }
        r.w += p.l + p.r, r.h += p.t + p.b;
        request[&w] = r;
    }

    // A child's place, on the axes it lets the box set.
    void place(LiveWidget& c, Box b) {
        const Box own = rect_of(c);
        if (num(c, "pack_allocate_x", 1) == 0) b.x = own.x;
        if (num(c, "pack_allocate_y", 1) == 0) b.y = own.y;
        if (num(c, "pack_allocate_w", 1) == 0) b.w = own.w;
        if (num(c, "pack_allocate_h", 1) == 0) b.h = own.h;
        b.w = std::max(b.w, 0.0f), b.h = std::max(b.h, 0.0f);
        put(c, b);
    }

    void line(LiveWidget& w) {
        const bool across = w.is("HBox"), even = num(w, "homogeneous") != 0;
        const Pads p = inner_pads(w);
        const Box self = rect_of(w), need = request[&w];
        const float length = across ? self.w : self.h, inner = across ? self.h - p.t - p.b : self.w - p.l - p.r;
        int expanding = 0;
        float largest = 0;
        for (const auto& c : w.children) {
            if (!takes_part(w, *c)) continue;
            const Box s = slot(*c);
            largest = std::max(largest, across ? s.w : s.h);
            expanding += use_of(*c, across).expand;
        }
        const float extra = expanding ? (length - (across ? need.w : need.h)) / float(expanding) : 0.0f, gap = num(w, "spacing");
        float front = across ? p.l : p.t, back = length - (across ? p.r : p.b);
        for (const auto& cp : w.children) {
            LiveWidget& c = *cp;
            if (!takes_part(w, c)) continue;
            const Box a = asked(c);
            const Pads q = pack_pads(c);
            const float before = across ? q.l : q.t, pads = across ? q.l + q.r : q.t + q.b;
            const Use along = use_of(c, across), side = use_of(c, !across);
            float size = across ? a.w : a.h, taken = size + pads;
            if (even) taken = largest, size = largest - pads;
            // (Children of one size each: the size asked for stands in its share as the type has it.)
            const float own = std::min(across ? a.w : a.h, size);
            float room = even && !along.fill ? size - own : 0.0f;
            if (even && !along.fill) size = own;
            if (along.expand) taken += extra, room += extra;
            float at;
            if (side_of(c) == kRight || side_of(c) == kBottom) back -= taken, at = back, back -= gap;
            else at = front, front += taken + gap;
            at += before;
            if (along.fill) size += extra;
            else at += room * along.align;
            const float across_pads = across ? q.t + q.b : q.l + q.r, across_room = inner - (across ? a.h : a.w) - across_pads;
            float cross = across ? a.h : a.w, off = (across ? p.t + q.t : p.l + q.l);
            if (side.fill) cross += across_room;
            else if (side.expand) off += across_room * side.align;
            place(c, across ? Box{at, off, size, cross} : Box{off, at, cross, size});
        }
    }

    void stack(LiveWidget& w) {
        const Pads p = inner_pads(w);
        const Box self = rect_of(w);
        const float iw = self.w - p.l - p.r, ih = self.h - p.t - p.b;
        for (const auto& cp : w.children) {
            LiveWidget& c = *cp;
            if (!takes_part(w, c)) continue;
            const Box a = asked(c), s = slot(c);
            const Pads q = pack_pads(c);
            const Use ux = use_of(c, true), uy = use_of(c, false);
            const float ax = ux.expand ? ux.align : side_of(c) == kRight ? 1.0f : 0.0f, ay = uy.expand ? uy.align : side_of(c) == kBottom ? 1.0f : 0.0f;
            Box b{p.l + (iw - s.w) * ax + q.l, p.t + (ih - s.h) * ay + q.t, a.w, a.h};
            if (ux.fill) b.x = p.l, b.w = iw;
            if (uy.fill) b.y = p.t, b.h = ih;
            place(c, b);
        }
    }

    // The children of a frame from `i` on, at `at` (left, top, right, bottom): the bounds of what they need, each one's kept in
    // `rest`; `nx`, `ny`: how many of them share the room left over on each axis.
    Box measure_rest(LiveWidget& w, size_t i, Box at, int& nx, int& ny) {
        while (i < w.children.size() && !takes_part(w, *w.children[i])) ++i;
        if (i >= w.children.size()) return nx = ny = 0, Box{1e6f, 1e6f, -1e6f, -1e6f};
        LiveWidget& c = *w.children[i];
        const Box s = slot(c);
        const int side = side_of(c);
        const float x = side == kRight ? at.w - s.w : at.x, y = side == kBottom ? at.h - s.h : at.y;
        if (side == kTop) at.y += s.h;
        else if (side == kLeft) at.x += s.w;
        else if (side == kRight) at.w -= s.w;
        else at.h -= s.h;
        const Box after = measure_rest(w, i + 1, at, nx, ny);
        const Box all{std::min(after.x, x), std::min(after.y, y), std::max(after.w, x + s.w), std::max(after.h, y + s.h)};
        rest[&c] = {0, 0, all.w - all.x, all.h - all.y};
        const bool ex = use_of(c, true).expand, ey = use_of(c, false).expand;
        if (side == kLeft || side == kRight) nx += ex, ny = std::max(ny, int(ey));
        else ny += ey, nx = std::max(nx, int(ex));
        return all;
    }

    void frame(LiveWidget& w) {
        const Pads p = inner_pads(w);
        const Box self = rect_of(w);
        int nx = 0, ny = 0;
        measure_rest(w, 0, {}, nx, ny);
        float left = p.l, top = p.t, right = self.w - p.r, bottom = self.h - p.b;
        for (const auto& cp : w.children) {
            LiveWidget& c = *cp;
            if (!takes_part(w, c)) continue;
            const Box a = asked(c), s = slot(c), need = rest[&c];
            const Pads q = pack_pads(c);
            const Use ux = use_of(c, true), uy = use_of(c, false);
            const int side = side_of(c);
            const bool sideways = side == kLeft || side == kRight;
            float ex = sideways ? (right - left - need.w) / float(std::max(nx, 1)) : right - left - s.w;
            float ey = sideways ? bottom - top - s.h : (bottom - top - need.h) / float(std::max(ny, 1));
            if (!ux.expand) ex = 0;
            if (!uy.expand) ey = 0;
            Box b{left + q.l, top + q.t, a.w, a.h};
            if (side == kRight) b.x = right - a.w - q.r;
            if (side == kBottom) b.y = bottom - a.h - q.b;
            if (ux.fill) b.w += ex, b.x -= side == kRight ? ex : 0.0f;
            else b.x += side == kRight ? -ex * (1 - ux.align) : ex * ux.align;
            if (uy.fill) b.h += ey, b.y -= side == kBottom ? ey : 0.0f;
            else b.y += side == kBottom ? -ey * (1 - uy.align) : ey * uy.align;
            place(c, b);
            if (side == kTop) top += s.h + ey;
            else if (side == kLeft) left += s.w + ex;
            else if (side == kRight) right -= s.w + ex;
            else bottom -= s.h + ey;
            if (sideways) nx -= ux.expand;
            else ny -= uy.expand;
        }
    }

    void draw(LiveWidget& w) {
        if (!w.visible()) return;
        if (packs(w)) {
            if (is_line(w)) line(w);
            else if (is_frame(w)) frame(w);
            else stack(w);
        }
        const Box self = rect_of(w);
        for (const auto& cp : w.children) {
            LiveWidget& c = *cp;
            if (takes_part(w, c)) {
                // (Placed by the box: its rectangle is of the box's size from now on.)
                if (is_face(c)) set(c, "pack_pw", self.w), set(c, "pack_ph", self.h);
            } else {
                face_follows(c, w);
                // A box in a widget that does not pack takes the size it asks for.
                if (!packs(w) && packs(c) && packable(c) && c.visible()) {
                    Box b = rect_of(c);
                    const Box a = asked(c);
                    b.w = a.w, b.h = a.h;
                    put(c, b);
                }
            }
            draw(c);
        }
    }
};

} // namespace

// The sizes the layout gives, which a packed widget keeps as its least: noted before the page's scripts run.
void note_layout_sizes(LiveWidget& w) {
    if (packable(w) && !w.data.has("pack_nw")) {
        const Box b = rect_of(w);
        set(w, "pack_nw", b.w), set(w, "pack_nh", b.h);
    }
    for (const auto& c : w.children) note_layout_sizes(*c);
}

void pack_page_tourist_trophy(LiveWidget& page) {
    note_face_sizes(page), note_layout_sizes(page); // (widgets made since)
    Packer p;
    p.update(page);
    p.draw(page);
}

} // namespace gt4r::menu
