#include "tt/rider_card.h"
#include "tt/storage.h"
#include "gt4r/save/save_edit.h"
#include "base/file.h"

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace tt::tour::ps2 {
namespace {
using namespace gt3r;
using std::string;
namespace save=gt4r::save;
constexpr u32 no_time=359999999;

void check(bool pass,const string& why) {
    if(!pass)throw FormatError(why);
}

// Preserve the entire source file including unknown fields and padding.
// Only transfer edits made since the original PS2 rider was opened.
struct Writer {
    const Rider& base;
    const Events& book;
    gt4r::db::SpecDb& db;
    const size_t length;
    const Progress before;
    Progress after;
    Bytes data,garage;

    Writer(const Rider& input,const Progress& edited,const Events& events,gt4r::db::SpecDb& database):
        base(input),book(events),db(database),length(layout(events.release).length),
        before(import_card_rider(input,events,database)),
        after(Progress::decode(events,edited.encode())),data(input.payload),garage(input.garage) {
        check(data.size()>=length && !base.image.empty(),"Open a memory card image to save a PS2 copy.");
        check(after.encode()==edited.encode(),"An edited value could not be saved.");
    }

    void word(size_t at,u32 value) {write_le<u32>(data,at,value);}
    void wide(size_t at,u64 value) {write_le<u64>(data,at,value);}

    void career() {
        if(before.name!=after.name) {
            check(!after.name.empty() && after.name.size()<32,"Use a shorter name for the PS2 copy.");
            std::fill_n(data.begin()+16,32,0);
            std::copy(after.name.begin(),after.name.end(),data.begin()+16);
        }
        word(0x58,after.prize_bikes);
        for(size_t i=0;i<after.rank_counts.size();++i)word(0x5c+i*4,after.rank_counts[i]);
        wide(0x78,after.aspec_distance);
        wide(0x80,after.bspec_distance);
        if(before.days!=after.days)word(0x270,after.days?1u:0u);
        word(0x284,gt4r::menu::GameState::kFirstDay+after.days);
        if(before.days && !after.days)std::fill_n(data.begin()+0x274,16,0);
        word(ending_offset,after.ending);
        word(0x233a4,after.fitting);
        word(0x23e54,after.style);
        if(before.height!=after.height)
            for(size_t i=0;i<4;++i)data[0x23e80+0x30*i]=u8(after.height);
        if(!before.cup.series.empty() && after.cup.series.empty())data[0x23300]=0; // 112290
    }

    void gear(const std::set<string>& old,const std::set<string>& next,size_t offset) {
        if(old==next)return;
        check(next.size()<=320,"The PS2 closet is full.");
        // Preserve display order of all retained items.
        auto add=next;
        const size_t first=offset+0x10;
        size_t n=0;
        for(size_t i=0;i<old.size();++i) {
            auto id=rd32(data,first+i*4);
            if(add.erase(book.equipment_ids.at(id)))word(first+(n++)*4,id);
        }
        for(const auto& label:add)word(first+(n++)*4,book.gear.at(label).id);
        for(size_t i=n;i<old.size();++i)word(first+i*4,0);
        word(offset+4,u32(n));
    }

    // A School ranking includes a private recording reference after
    // its medal. Only move that reference with its own unchanged row.
    // Editing a time cannot attach somebody else's recording to it.
    void school() {
        for(size_t i=0;i<book.licenses.size();++i) {
            const auto& key=book.licenses[i];
            const std::vector<LapTime> empty;
            const auto& old=before.rankings.contains(key)?before.rankings.at(key):empty;
            const auto& next=after.rankings.contains(key)?after.rankings.at(key):empty;
            if(next==old)continue;
            const size_t first=0x1b590+gt4r::menu::kLicenseUnit*i;
            std::array<bool,10> used{};
            for(size_t j=0;j<std::max(next.size(),old.size());++j) {
                const auto at=first+44*j;
                size_t k=0;
                if(j<next.size()) {
                    while(k<old.size() && (used.at(k) || old[k]!=next[j]))++k;
                    if(k<old.size()) {
                        used.at(k)=true;
                        std::copy_n(base.payload.begin()+first+44*k,44,data.begin()+at);
                        continue;
                    }
                }
                std::fill_n(data.begin()+at,44,0);
                word(at,j<next.size()?next[j].ms:no_time);
                if(j<next.size())word(at+4,next[j].date);
                data[at+8]=j<next.size()?u8(12-next[j].medal):13;
            }
        }
    }

    // 3F62E8 inserts a car by numeric database code. The next 128
    // slots are course codes, a separate table untouched by bike edits.
    void lists() {
        const auto* models=db.labels("GENERIC_CAR");
        check(models,"Missing TT motorcycle list.");
        auto id=[&](const string& label) {return models->id(label).value();};
        if(before.arcade_unlocks!=after.arcade_unlocks) {
            constexpr size_t start=0x20c30,count=1024;
            std::set<u64> available;
            for(size_t i=0;i<count;++i) {
                const auto code=rd64(data,start+i*8);
                if(code!=~u64(0))available.insert(code);
            }
            for(const auto& label:before.arcade_unlocks)available.erase(id(label));
            for(const auto& label:after.arcade_unlocks)available.insert(id(label));
            check(available.size()<=count,"The Arcade selection is full.");
            std::fill_n(data.begin()+start,count*8,0xff);
            size_t at=start;
            for(auto code:available) {
                wide(at,code);
                at+=8;
            }
        }
        // 148A20 and 148AD8 expose motorcycles and courses separately.
        // 3F7B58 appends and 3F7BC0 compacts without sorting.
        if(before.favorite_bikes!=after.favorite_bikes) {
            constexpr size_t at=0x23040;
            const auto& favorites=after.favorite_bikes;
            check(rd32(data,at)==30 && favorites.size()<=30,"Invalid PS2 favorites list.");
            word(at+4,u32(favorites.size()));
            for(size_t i=0;i<30;++i)wide(at+8+8*i,i<favorites.size()?u64(id(favorites[i])):~u64(0));
        }
    }

    // Keep the driver name, recording reference and date with their
    // original time. The editor can remove laps, never invent them.
    void laps() {
        const std::vector<CourseTime> empty_times;
        for(const auto& [name,old]:before.course_times) {
            const auto match=after.course_times.find(name);
            const auto& next=match==after.course_times.end()?empty_times:match->second;
            if(old==next)continue;
            const u64 code=(u64(0x22)<<32)|book.course_ids.at(name);
            constexpr size_t start=0x90b0,stride=0x238,stop=start+128*stride;
            size_t unit=start;
            while(unit<stop && rd64(data,unit)!=code)unit+=stride;
            check(unit<stop && next.size()<=old.size(),"Unexpected change to PS2 lap times.");
            size_t src=0;
            for(size_t j=0;j<old.size();++j) {
                const size_t at=unit+8+j*0x30;
                if(j<next.size()) {
                    while(src<old.size() && old[src]!=next[j])++src;
                    check(src<old.size(),"Unexpected change to PS2 lap time.");
                    std::copy_n(base.payload.begin()+unit+8+0x30*(src++),0x30,data.begin()+at);
                } else {
                    std::fill_n(data.begin()+at,0x30,0);
                    word(at,no_time);
                    wide(at+8,~u64(0));
                    std::fill_n(data.begin()+at+16,8,'-');
                }
            }
        }
    }

    void results() {
        check(after.challenge.empty(),"Collect the pending Challenge prize in Tourist Trophy R-Spec first.");
        for(const auto& [key,r]:after.records) {
            const auto& race=book.event(key);
            check(race.unit<768,"Unexpected race record index.");
            const auto value=r.unit(race);
            if(before.result(key).unit(race)==value)continue;
            const auto at=0x84b0+4*race.unit;
            word(at,(rd32(data,at)&0xffff0000u)|value);
        }
        for(size_t i=0;i<book.prizes.size();++i) {
            if(before.displayed.contains(i)==after.displayed.contains(i))continue;
            const auto at=0x23260+i/8;
            data[at]^=u8(1u<<(i%8));
        }
        school();
    }

    // PS2 remembers which prizes were presented. There is no separate
    // record for eligibility before a presentation, or for empty results.
    string expected() const {
        auto p=after;
        p.received=p.displayed;
        for(auto it=p.records.begin();it!=p.records.end();) {
            if(!it->second.place && !it->second.medal && !it->second.best)it=p.records.erase(it);
            else ++it;
        }
        return p.encode();
    }

    Bytes finish() {
        career();
        gear(before.closet,after.closet,0x23430);
        gear(before.new_items,after.new_items,0x23940);
        results();
        lists();
        laps();
        update_garage(base,before,after,book,db,data,garage);
        auto image=base.image;
        const auto target=folder(book.release);
        auto replace=[&](const string& name,const Bytes& bytes) {
            string why;
            auto result=save::replace_in_card(image,target,name,bytes,&why);
            check(bool(result),why);
            image=std::move(*result);
        };
        if(garage!=base.garage)replace("garage",garage);
        if(data!=base.payload) {
            word(8,save::crc32(ByteSpan(data).subspan(16,length-16)));
            const auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
            replace(target,save::scramble(data,0,u32(stamp),save::FileKind::GameData,base.coding));
        }
        const auto result=import_card_rider(parse_image(image,book.release),book,db);
        check(result.encode()==expected(),
              "Some changes could not be transferred to the PS2 copy. Save as a native rider instead.");
        return image;
    }
};
} // namespace

string save_copy(const Rider& base,const Progress& edits,const Events& book,gt4r::db::SpecDb& db,
                 const string& directory) {
    auto bytes=Writer(base,edits,book,db).finish();
    if(!host_make_dir(directory))throw WriteError("Cannot create the PS2 export folder.");
    for(int i=1;i<=9999;++i) {
        const auto name="TT-"+book.release.zone+"-"+std::to_string(i)+".ps2";
        const auto path=(std::filesystem::path(directory)/name).string();
        if(storage::create_file(path,bytes))return name;
    }
    throw WriteError("No unused PS2 file name in the export folder.");
}
} // namespace tt::tour::ps2
