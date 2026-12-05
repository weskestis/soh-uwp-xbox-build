#include "IndependentGame.h"
#include <cstring>
#include <fstream>
#include <string>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
namespace {
struct Profile { const char* name; bool master, randomizer, ap; };
constexpr Profile profiles[] = {
    {"oot-normal", false, false, false}, {"oot-randomizer", false, true, false},
    {"oot-archipelago", false, true, true}, {"mq-normal", true, false, false},
    {"mq-randomizer", true, true, false}
};
const Profile* selected = nullptr;

bool belongs(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    auto data = nlohmann::json::parse(file, nullptr, false);
    if (data.is_discarded() || !data.is_object()) return false;
    try {
        const auto& sections = data.at("sections");
        const auto& base = sections.at("base").at("data");
        int type = data.value("fileType", 0);
        if (type != 0 && type != 1) return false;
        bool randomized = type == 1;
        if (!randomized && sections.contains("randomizer")) return false;
        bool ap = !base.value("apBinding", std::string()).empty();
        if (randomized != selected->randomizer || ap != selected->ap) return false;
        if (randomized) {
            const int mq = sections.at("randomizer").at("data").at("masterQuestDungeonCount").get<int>();
            return mq == (selected->master ? 12 : 0);
        }
        auto mq = base.value("isMasterQuest", nlohmann::json(false));
        return (mq.is_boolean() ? mq.get<bool>() : mq.get<int>() != 0) == selected->master;
    } catch (const nlohmann::json::exception&) { return false; }
}
}
int ZeldaProfile_Select(int argc, char** argv) {
    selected = nullptr;
    if (!argv || argc<2 || !argv[argc-2] || !argv[argc-1] || std::strcmp(argv[argc-2], "--zelda-profile")) return 0;
    for (const auto& profile : profiles) {
        if (!std::strcmp(profile.name, argv[argc-1])) { selected=&profile; return 1; }
    }
    return 0;
}
const char* ZeldaProfile_Name() { return selected ? selected->name : ""; }
int ZeldaProfile_Master() { return selected && selected->master; }
int ZeldaProfile_Randomizer() { return selected && selected->randomizer; }
int ZeldaProfile_Archipelago() { return selected && selected->ap; }
fs::path ZeldaProfile_SaveDirectory(const fs::path& root) { return root / "Profiles" / ZeldaProfile_Name(); }

void ZeldaProfile_ImportExistingFiles(const fs::path& root) {
    const auto dir = ZeldaProfile_SaveDirectory(root);
    fs::create_directories(dir);
    for (int slot=1; slot<=3; ++slot) {
        std::string filename = "file" + std::to_string(slot) + ".sav";
        const auto source = root / filename, target = dir / filename;
        const auto imported = dir / (filename + ".imported");
        if (fs::exists(imported) || !fs::is_regular_file(source) || !belongs(source)) continue;
        if (!fs::exists(target)) {
            const auto temp=dir/(filename + ".importing");
            fs::copy_file(source, temp, fs::copy_options::overwrite_existing);
            fs::rename(temp, target);
        }
        std::ofstream marker(imported, std::ios::binary);
        if (!(marker << "1\n")) throw std::runtime_error("Cannot record imported save");
    }
}
