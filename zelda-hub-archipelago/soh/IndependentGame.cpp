#include "IndependentGame.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <sstream>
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
std::string binding;
std::string roomFolder;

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
        const auto identity = base.value("apBinding", std::string());
        const bool ap = !identity.empty();
        if (ap && (binding.empty() || identity != binding)) return false;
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
    binding.clear();
    roomFolder.clear();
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
const char* ZeldaProfile_ModFolder() { return ZeldaProfile_Master() ? "mq-mods" : "oot-mods"; }

std::vector<fs::path> ZeldaProfile_ModFiles(const fs::path& shared, const fs::path& individual,
                                          bool (*allowed)(std::string)) {
    std::vector<fs::path> found;
    for (const auto& root : {shared, individual}) {
        std::error_code ec;
        if (root.empty() || !fs::is_directory(root, ec)) continue;
        std::vector<fs::path> paths;
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        while (!ec && it != end) {
            const auto& node = *it;
            if (node.is_regular_file(ec) && allowed(node.path().extension().string())) paths.push_back(node.path());
            it.increment(ec);
        }
        std::sort(paths.begin(), paths.end());
        found.insert(found.end(), paths.begin(), paths.end());
    }
    return found;
}
bool ZeldaProfile_SetRoomBinding(const std::string& identity) {
    if (!ZeldaProfile_Archipelago() || identity.empty() || !binding.empty()) return false;
    binding = identity;
    // The index keeps paths short; file loading also requires the full authenticated identity.
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : identity) { hash ^= c; hash *= 1099511628211ULL; }
    std::ostringstream out;
    out << std::hex << hash;
    roomFolder = out.str();
    return true;
}
fs::path ZeldaProfile_SaveDirectory(const fs::path& root) {
    const auto dir = root / "Profiles" / ZeldaProfile_Name();
    return ZeldaProfile_Archipelago() ? dir / (roomFolder.empty() ? "pending" : roomFolder) : dir;
}

void ZeldaProfile_ImportExistingFiles(const fs::path& root) {
    const auto dir = ZeldaProfile_SaveDirectory(root);
    if (ZeldaProfile_Archipelago() && binding.empty()) return;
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
