#pragma once
#include "LaunchProfile.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>

namespace mm_profile {
using Json = nlohmann::json;

// A regular and an owl save in a single slot must identify the same mode and AP room.
inline bool matches(const Json& document, MmLaunchMode mode, const std::string& binding) {
    if (mode == MM_LEGACY) return true;
    if (!document.is_object() || (mode == MM_ARCHIPELAGO && binding.empty())) return false;
    bool found = false;
    for (const char* section : {"newCycleSave", "owlSave"}) {
        if (!document.contains(section)) continue;
        const auto& save = document.at(section).at("save");
        const auto& info = save.at("shipSaveInfo");
        int type = info.at("saveType").get<int>();
        if (type != (mode == MM_NORMAL ? 0 : 1)) return false;
        if (type == 1) {
            const auto identity = info.at("rando").value("apBinding", std::string{});
            if (mode == MM_ARCHIPELAGO ? identity != binding : !identity.empty()) return false;
        }
        found = true;
    }
    return found;
}
}
