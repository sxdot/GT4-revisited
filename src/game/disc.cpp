// Supply the R-Spec app's Disc interface over TT.VOL. The original program
// and console memory cards play no part in the native game.
#include "tt/assets.h"
#include "base/file.h"
#include "disc/chd_image.h"
#include "disc/timed_disc.h"
#include "gt4r/disc/disc.h"

namespace gt4r {
const char* game_name(Game) { return "Tourist Trophy"; }
std::string own_games_folder(const DiscInfo& info) {
    // Preserve existing US slots. Prize numbers and license IDs are regional.
    return info.region == "us" ? "tt/" : "tt/" + info.key + "/";
}

std::unique_ptr<Disc> Disc::open(const std::string& path) {
    auto file = gt3r::File::open(path);
    if (!file) throw FormatError("Could not open the disc image. Choose a local ISO or CHD.");
    auto disc = std::unique_ptr<Disc>(new Disc);
    if (gt3r::ChdImage::is_chd(*file)) disc->file_ = gt3r::ChdImage::open(std::move(file));
    else disc->file_ = std::move(file);
    disc->file_ = std::make_unique<gt3r::TimedDisc>(std::move(disc->file_));
    auto& input = *disc->file_;
    tt::DiscLayout layout;
    disc->image_.reset(new ArchiveImage(tt::mount(input, &layout)));
    disc->layers_.push_back(std::make_unique<gt3r::Iso9660>(input));
    auto& fs = *disc->layers_.front();
    disc->volumes_.push_back({"TT.VOL", layout.base, layout.size, true, disc->files().size(), 0});
    for (size_t i = 0; i < disc->files().size(); ++i) disc->by_path_.emplace(disc->files()[i].path, i);
    disc->volume_ = std::make_unique<gt3r::Volume>(*disc->image_, 0, disc->image_->size(), "TT.VOL");
    auto& info = disc->info_;
    const auto& release = *layout.release;
    info.serial = release.serial;
    info.version = release.version;
    info.video = release.video;
    info.volume_id = fs.volume_id();
    info.key = release.key;
    info.product = release.card;
    info.region = release.region;
    info.language = release.language;
    info.description = "Tourist Trophy  /  " + release.name;
    info.verified = true; // SYSTEM.CNF, volume and archive index checked by mount.
    return disc;
}

const ImageFile* Disc::file(const std::string& path) const {
    const auto it = by_path_.find(path);
    return it == by_path_.end() ? nullptr : &files()[it->second];
}

std::vector<gt3r::Iso9660*> Disc::file_systems() const { return {layers_.front().get()}; }
std::optional<std::pair<gt3r::Iso9660*, gt3r::Iso9660::Entry>> Disc::find_file(const std::string& name) const {
    auto* layer = layers_.front().get();
    if (auto f = layer->find(name)) return std::make_pair(layer, *f);
    return std::nullopt;
}

void Disc::prepare_program() {}
Bytes Disc::read_program() { throw FormatError("R-Spec reads TT.VOL only"); }
std::shared_ptr<const gt3r::CoreImage> Disc::program_image() { throw FormatError("No GT4 program for this disc"); }
} // namespace gt4r
