// Tourist Trophy's boxes and frames on made-up layouts (menu/packing_tt.cpp, menu/faces_frame.h).

#include "test_framework.h"

#include "gt4r/menu/faces_frame.h"
#include "gt4r/menu/layout.h"
#include "gt4r/menu/runtime.h"
#include "gt4r/menu/runtime_internal.h"

#include <cmath>

using namespace gt4r;

namespace {

bool is_at(const std::shared_ptr<menu::LiveWidget>& w, float x, float y, float ww, float h) {
    if (!w) return false;
    const std::optional<menu::Rect> r = w->data.rect("geometry");
    const bool same = r && std::fabs(r->x - x) < 0.01f && std::fabs(r->y - y) < 0.01f && std::fabs(r->w - ww) < 0.01f && std::fabs(r->h - h) < 0.01f;
    if (!same && r) std::printf("  %s: %.2f %.2f %.2f %.2f\n", w->name.c_str(), r->x, r->y, r->w, r->h);
    return same;
}

} // namespace

// A dialog: a page that packs, a column of a title, a message and buttons. The message's size makes the column larger, the
// column stands in the middle of the page at the height its layout gives, the title's face keeps its share, and the
// shown button stands in the middle of its row, which is one that fills the column's width.
TEST(tourist_trophy_dialog_grows_to_its_text) {
    const menu::Widget layout = menu::parse_layout(std::string_view(R"(RootWindow {
  name string {"Page"}
  packable digit {1}
  pack_children digit {1}
  children [1] {
    VBox {
      name string {"Dialog"}
      pack_allocate_y digit {0}
      pack_type_x digit {1}
      geometry rectangle {160 136 320 136}
      children [4] {
        ColorFace { name string {"bg"} }
        Composite {
          name string {"Title"}
          packable digit {1}
          pack_type_x digit {4}
          geometry rectangle {0 0 320 20}
          children [1] { TextFace { name string {"title"} geometry rectangle {0 2 320 19} } }
        }
        FBox {
          name string {"Message"}
          pack_type_x digit {4}
          pack_type_y digit {4}
          geometry rectangle {0 20 320 82}
          inner_pad_left digit {10}
          inner_pad_right digit {10}
          inner_pad_top digit {16}
          inner_pad_bottom digit {16}
          children [1] {
            TextFace {
              name string {"message"}
              is_face digit {0}
              packable digit {1}
              pack_type_x digit {4}
              pack_type_y digit {4}
              geometry rectangle {10 16 300 50}
            }
          }
        }
        HBox {
          name string {"Buttons"}
          pack_type_x digit {4}
          geometry rectangle {0 102 320 34}
          children [2] {
            FBox { name string {"OK"} visible digit {0} pack_type_x digit {1} geometry rectangle {90 0 140 32} }
            Composite { name string {"YesNo"} packable digit {1} pack_type_x digit {1} geometry rectangle {40 0 240 32} }
          }
        }
      }
    }
  }
})"));
    const std::shared_ptr<menu::LiveWidget> page = menu::LiveWidget::build(layout, nullptr);
    const auto dialog = page->child("Dialog");
    const auto before = menu::text_measure().measure;
    float w = 100, h = 20;
    menu::text_measure().measure = [&](const menu::LiveWidget& face, float& tw, float& th) { tw = th = 0; if (face.name == "message") tw = w, th = h; };
    menu::note_layout_sizes(*page);
    // A short message: as the layout has it.
    menu::pack_page_tourist_trophy(*page);
    CHECK(is_at(dialog, 160, 136, 320, 136));
    CHECK(is_at(dialog->child("Message")->child("message"), 10, 16, 300, 50));
    CHECK(is_at(dialog->child("Buttons")->child("YesNo"), 40, 0, 240, 32));
    // A long one: 20 wider and 30 higher than its face.
    w = 380, h = 80;
    menu::pack_page_tourist_trophy(*page);
    CHECK(is_at(dialog, 120, 136, 400, 166));
    CHECK(is_at(dialog->child("Title"), 0, 0, 400, 20));
    CHECK(is_at(dialog->child("Title")->child("title"), 0, 2, 400, 19));
    CHECK(is_at(dialog->child("Message"), 0, 20, 400, 112));
    CHECK(is_at(dialog->child("Message")->child("message"), 10, 16, 380, 80));
    CHECK(is_at(dialog->child("Buttons"), 0, 132, 400, 34));
    CHECK(is_at(dialog->child("Buttons")->child("YesNo"), 80, 0, 240, 32));
    // And back.
    w = 100, h = 20;
    menu::pack_page_tourist_trophy(*page);
    CHECK(is_at(dialog, 160, 136, 320, 136));
    CHECK(is_at(dialog->child("Title")->child("title"), 0, 2, 320, 19));
    menu::text_measure().measure = before;
}

// A frame's sides without pictures take no room: a button of six pictures (top and bottom) has only its two rows.
TEST(tourist_trophy_frame_sides) {
    const menu::Widget face = menu::parse_layout(std::string_view(R"(FrameImageFace { name string {"f"} })"));
    // middle, top, bottom, left, right, top left, top right, bottom left, bottom right
    const auto button = menu::frame_parts_pictured(face, 100, 32, {false, true, true, false, false, true, true, true, true});
    CHECK(button[1].at.x == 16 && button[1].at.w == 68 && button[1].at.h == 16 && button[2].at.y == 16);
    const auto middle = menu::frame_parts_pictured(face, 100, 32, {true, false, false, false, false, false, false, false, false});
    CHECK(middle[0].at.x == 0 && middle[0].at.y == 0 && middle[0].at.w == 100 && middle[0].at.h == 32);
}

// A component's face is a share of the component's own size where the layout gives the widget another.
TEST(tourist_trophy_component_faces) {
    const menu::Widget layout = menu::parse_layout(std::string_view(R"(Project {
  name string {"P"}
  project_component MComponent {
    children [1] {
      Composite {
        name string {"Panel"}
        geometry rectangle {0 0 320 20}
        children [1] { TextFace { name string {"title"} geometry rectangle {10 2 300 19} } }
      }
    }
  }
  children [1] {
    RootWindow { name string {"Page"} children [2] {
      'Panel' { name string {"Head"} geometry rectangle {0 0 400 20} }
      'Panel' { name string {"Named"} geometry rectangle {0 40 400 20} children [1] { 'Panel::title' { name string {"title"} } } }
    } }
  }
})"));
    const std::shared_ptr<menu::LiveWidget> top = menu::LiveWidget::build(layout, nullptr);
    const auto page = top->child("Page");
    CHECK(page && page->child("Head"));
    if (!page || !page->child("Head")) return;
    menu::pack_page_tourist_trophy(*page);
    CHECK(is_at(page->child("Head")->child("title"), 12.5f, 2, 375, 19));
    CHECK(is_at(page->child("Named")->child("title"), 12.5f, 2, 375, 19)); // (named again by the layout, without a rectangle)
}
