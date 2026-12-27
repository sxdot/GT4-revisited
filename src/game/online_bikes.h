#pragma once

#include "app/lobby_pickers.h"
#include "game/screens.h"
#include "game/showroom.h"
#include "gt4r/app/car_picker.h"
#include "online/lobby.h"

namespace tt::game {

// A picker embedded in the lobby. The lobby continues to poll the network
// while the rider searches, previews paint or browses the active garage.
class OnlineBikes final : private gt3r::PickerSide {
public:
    using Choice = online::BikeChoice;
    OnlineBikes(App&, const Catalog&, const online::Lobby&);
    void open(const Choice&, bool cpu);
    void refresh() { page_.refresh(); }
    void draw_preview(Ui& ui, const SDL_FRect& box, const Choice& bike) {
        draw_car(ui, box, bikes_.at(db_.bike(bike.model)), bike.paint);
    }
    void render(Ui& ui) { page_.render(ui); }
    void event(const SDL_Event& e) { page_.event(e); }
    void close() { page_.close(); }
    bool clickable(float x, float y) const { return page_.clickable(x, y); }
    gt3r::CarPages::Result update(Choice& out);
    const Bike& info(const Choice& b) const { return db_.bikes[db_.bike(b.model)]; }
    std::vector<gt3r::PaintInfo> colors(const Choice&);
    u32 color(const Choice&);
    Choice restore(Choice b, bool cpu = false) const;
    void remember(gt3r::IniDocument&, const Choice&) const;

    // The same bikes for the pages of the game's own menus, which show and choose them their own way.
    void begin(const Choice& current, bool cpu) { current_ = current, cpu_ = cpu; }
    const std::vector<gt3r::PickerCar>& entries(bool cpu) const { return cpu ? stock_ : bikes_; }
    Choice make(int i, int paint = 0) const { return choice(bikes_.at(size_t(i)), paint); }
    std::string problem(int i) const { return lobby_.rules().problem(lobby_.build(make(i))); }
    std::vector<std::string> facts(int i);
    bool allowed_only() const { return page_.allowed_only(); }
    void set_allowed_only(bool on) { page_.set_allowed_only(on); }

private:
    App& app_;
    const Catalog& db_;
    const online::Lobby& lobby_;
    std::shared_ptr<CarCatalog> catalog_;
    menu::GameState::Unit unit_;
    Showroom showroom_;
    gt3r::CarPages page_{{"Online battle", true, true}};
    std::vector<gt3r::PickerCar> bikes_, stock_;
    std::vector<Choice> garage_;
    Choice current_;
    bool cpu_ = false;

    void apply_sheet(Choice&) const;
    Choice choice(const gt3r::PickerCar&, int paint) const;
    SDL_Renderer* renderer() override { return app_.renderer(); }
    const gt3r::MenuInput& menu() override { return app_.menu(); }
    void sound(const char* name) override;
    std::string maker_title(const std::string& name) override { return name; }
    std::string garage_of() const override { return "TT Mode"; }
    std::vector<gt3r::PaintInfo> paints(const gt3r::PickerCar&) override;
    bool car_icon(const gt3r::PickerCar&, const SDL_FRect&, float, float) override { return false; }
    bool draw_car(Ui&, const SDL_FRect&, const gt3r::PickerCar&, int) override;
    std::vector<std::pair<std::string, std::string>> specs(const gt3r::PickerCar&) override;
};

} // namespace tt::game
