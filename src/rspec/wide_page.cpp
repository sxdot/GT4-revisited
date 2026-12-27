#include "rspec/wide_page.h"

#include <algorithm>
#include <cmath>

namespace gt4r::menu {

namespace {

using script::Value;

void number(LiveWidget& w, const char* name, float v) { w.set_property(name, Value::number(v)); }

void fit(LiveWidget& w, float side) {
    const float x = w.data.number("wide_x"), width = w.data.number("wide_w");
    if (x != 0 || width != 0) {
        // (What it already took is kept with it: a copy of a widget laid out wide is one too.)
        if (const float more = side - w.data.number("wide_done"); std::fabs(more) > 0.001f) {
            if (const std::optional<Rect> g = w.data.rect("geometry")) {
                if (x != 0) number(w, "x", g->x + x * more);
                if (width != 0) {
                    const float now = g->w + width * more;
                    number(w, "w", now);
                    // (A face takes its share of its parent's new size, packing.cpp: here each says itself how it follows.)
                    for (const std::shared_ptr<LiveWidget>& c : w.children)
                        if (c->data.has("pack_pw")) number(*c, "pack_pw", now);
                }
            }
            number(w, "wide_done", side);
        }
    }
    for (const std::shared_ptr<LiveWidget>& c : w.children) fit(*c, side);
    // A list box's rows, and what they are copied from.
    if (w.list_template) {
        fit(*w.list_template, side);
        if (const std::optional<Rect> g = w.list_template->data.rect("geometry"); g && g->w != w.item_w) {
            for (LiveWidget::ListItem& item : w.list_items) item.w += g->w - w.item_w;
            w.item_w = g->w;
        }
    }
    for (LiveWidget::ListItem& item : w.list_items) {
        if (item.widget) fit(*item.widget, side);
        if (item.drawn) fit(*item.drawn, side);
    }
}

} // namespace

void fit_wide(LiveWidget& page, float side) {
    if (!page.data.has("wide_page")) return;
    side = std::clamp(side, 0.0f, std::max(page.data.number("wide_page"), 0.0f));
    if (side != wide_side(page)) number(page, "wide_side", side);
    fit(page, side);
}

} // namespace gt4r::menu
