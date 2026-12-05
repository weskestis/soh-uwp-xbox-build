#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace zelda::ap {
using Json = nlohmann::json;
struct PacketError : std::runtime_error { using std::runtime_error::runtime_error; };

inline int64_t number(const Json& value) {
    if (!value.is_number_integer() || (value.is_number_unsigned() &&
        value.get<uint64_t>() > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))) {
        throw PacketError("Invalid Archipelago integer");
    }
    return value.get<int64_t>();
}
struct Protocol {
    std::string game, url, name, password, expectedSeed, uuid, seed, binding;
    int handling = 7;
    bool authenticating = false, ready = false, awaitingSync = false;
    Json options = Json::object();
    std::set<int64_t> locations, confirmed, reported;
    std::vector<Json> items;

    void reconnect() {
        authenticating = ready = awaitingSync = false;
        options = Json::object();
        seed.clear();
        locations.clear(); confirmed.clear(); reported.clear(); items.clear();
        // Retain binding to reject an unexpected changed room after a reconnect.
    }
    void addLocations(const Json& list, std::set<int64_t>& out) {
        if (!list.is_array()) throw PacketError("Invalid location list");
        for (const auto& id : list) out.insert(number(id));
    }
    Json accept(const Json& p) {
        Json reply = Json::array();
        auto cmd = p.at("cmd").get<std::string>();
        if (cmd == "RoomInfo") {
            if (authenticating || ready) throw PacketError("Unexpected RoomInfo");
            seed = p.at("seed_name").get<std::string>();
            if (seed.empty() || (!expectedSeed.empty() && seed != expectedSeed)) throw PacketError("Room seed differs");
            authenticating = true;
            reply.push_back({{"cmd","Connect"},{"game",game},{"name",name},{"password",password},{"uuid",uuid},
                {"items_handling",handling},{"tags",{"AP"}},{"slot_data",true},
                {"version",{{"class","Version"},{"major",0},{"minor",6},{"build",0}}}});
        } else if (cmd == "ConnectionRefused" || cmd == "InvalidPacket") {
            throw PacketError("Room rejected the connection or game settings");
        } else if (cmd == "Connected") {
            if (!authenticating || ready) throw PacketError("Unexpected Connected");
            auto team = number(p.at("team")), slot = number(p.at("slot"));
            if (team < 0 || slot <= 0) throw PacketError("Invalid team or slot");
            if (p.contains("slot_info") && p.at("slot_info").contains(std::to_string(slot)) &&
                p.at("slot_info").at(std::to_string(slot)).at("game") != game) throw PacketError("Wrong slot game");
            std::string id = Json::array({url,seed,team,slot,game,name,handling}).dump();
            if (id.size() >= 1024 || (!binding.empty() && binding != id)) throw PacketError("Slot identity changed");
            addLocations(p.at("checked_locations"),confirmed);
            locations = confirmed;
            addLocations(p.at("missing_locations"),locations);
            options = p.at("slot_data");
            if (!options.is_object()) throw PacketError("Missing native randomizer settings");
            binding = id; ready = true; authenticating = false;
        } else if (cmd == "RoomUpdate" && ready) {
            if (p.contains("checked_locations")) addLocations(p.at("checked_locations"),confirmed);
        } else if (cmd == "ReceivedItems") {
            if (!ready) throw PacketError("Items before slot authentication");
            auto offset = number(p.at("index"));
            const auto& batch = p.at("items");
            if (offset < 0 || !batch.is_array() || batch.size() > 100000) throw PacketError("Invalid item batch");
            if (static_cast<uint64_t>(offset) > items.size()) {
                if (!awaitingSync) reply.push_back({{"cmd","Sync"}});
                awaitingSync = true;
                return reply;
            }
            size_t index = static_cast<size_t>(offset);
            if (index == 0 && batch.size() < items.size()) throw PacketError("Room item history rolled back");
            for (const auto& item : batch) {
                Json clean = {{"item",number(item.at("item"))},{"location",number(item.at("location"))},
                              {"player",number(item.at("player"))},{"flags",number(item.at("flags"))}};
                if (clean["player"] < 0 || clean["flags"] < 0) throw PacketError("Invalid item owner or flags");
                if (index < items.size()) {
                    if (items[index] != clean) throw PacketError("Room item history changed");
                } else {
                    if (items.size() == 100000) throw PacketError("Item history exceeds supported size");
                    items.push_back(std::move(clean));
                }
                ++index;
            }
            if (offset == 0) awaitingSync = false;
        }
        return reply;
    }
};
}
