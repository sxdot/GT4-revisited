#include "rspec/rspec_page.h"

#include "gt4r/save/host_files.h"

#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

namespace gt4r::menu_projects { // (tools/Game.cmake embeds them)
extern const unsigned char kRspecLayout[];
extern const std::size_t kRspecLayout_size;
extern const unsigned char kRspecScript[];
extern const std::size_t kRspecScript_size;
extern const unsigned char kLobbyLayout[];
extern const std::size_t kLobbyLayout_size;
extern const unsigned char kLobbyScript[];
extern const std::size_t kLobbyScript_size;
} // namespace gt4r::menu_projects

namespace gt4r::menu::rspec {

FileReader reader(FileReader disc) {
    return [disc = std::move(disc)](const std::string& path) -> std::optional<Bytes> {
        namespace files = menu_projects;
        const std::string_view name = !path.empty() && path[0] == '/' ? std::string_view(path).substr(1) : std::string_view(path);
        const struct {
            const char* name;
            const unsigned char* data;
            std::size_t size;
        } own[] = {
            {"projects/rspec/rspec.mproject", files::kRspecLayout, files::kRspecLayout_size},
            {"projects/rspec/rspec.adc", files::kRspecScript, files::kRspecScript_size},
            {"projects/lobby/lobby.mproject", files::kLobbyLayout, files::kLobbyLayout_size},
            {"projects/lobby/lobby.adc", files::kLobbyScript, files::kLobbyScript_size},
        };
        for (const auto& f : own) {
            if (name != f.name) continue;
            if (const char* folder = std::getenv("TTR_MENU_PROJECTS"); folder && *folder)
                if (const std::optional<std::string> t = host::read_text(std::string(folder) + "/" + std::string(name.substr(9)))) return Bytes(t->begin(), t->end());
            return Bytes(f.data, f.data + f.size);
        }
        // The lobby's script asks for four packs of pictures by names this disc has none of: the Options' hold what its layout names.
        if (disc && name.starts_with("projects/online/") && name.ends_with(".gpb")) {
            const std::size_t file = name.rfind('/') + 1;
            return disc("projects/option" + std::string(name.substr(15, file - 15)) + (name.substr(file) == "HomeRoot.gpb" ? "OptionRoot.gpb" : "MiscRoot.gpb"));
        }
        return disc ? disc(path) : std::nullopt;
    };
}

} // namespace gt4r::menu::rspec
