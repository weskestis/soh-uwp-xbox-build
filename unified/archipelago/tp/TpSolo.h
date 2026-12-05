// Route Dusklight's native AP messages through the same generated room and
// transaction journal as the Hyrule and Termina native adapters.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "SoloRoom.h"
#include <chrono>
#include <deque>
#include <memory>
#ifdef _WIN32
#include <winrt/windows.storage.h>
#endif

namespace tp_solo {
using Json = zelda::ap::Json;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

inline bool validHash(const std::string& hash) {
    return hash.size() == 64 && hash.find_first_not_of("0123456789abcdef") == std::string::npos;
}
#ifdef _WIN32
inline fs::path folder() {
    return fs::path{winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path().c_str()} / L"Archipelago";
}
inline void newSave(std::string& server, std::string& name, std::string& password) {
    auto path = folder() / L"tp-solo.json";
    if (!fs::exists(path)) return;
    auto settings = Json::parse(zelda::ap::solo::readFile(path,65536));
    std::string address = settings.at("url");
    if (!settings.value("enabled", false) || address.rfind("solo://",0) != 0 || !validHash(address.substr(7))) {
        throw std::runtime_error("Twilight solo configuration is invalid");
    }
    const auto digest = address.substr(7);
    auto bytes = zelda::ap::solo::readFile(folder()/"solo"/(digest+".json"),64u<<20);
    if (zelda::ap::solo::sha256(bytes)!=digest || Json::parse(bytes).at("seed")!=settings.at("expectedSeed"))
        throw std::runtime_error("Twilight solo room and expected seed differ");
    server = "ws://zelda-solo/" + digest;
    name = settings.at("name").get<std::string>();
    password.clear();
}
#endif

class Transport {
    fs::path root;
    Json plan;
    zelda::ap::Protocol state;
    std::unique_ptr<zelda::ap::SoloRoom> room;
    std::deque<std::string> messages;
    size_t cursor = 0;
    Clock::time_point refreshAt{};
    void queue(Json packet) { messages.push_back(Json::array({std::move(packet)}).dump()); }
    void items() {
        if (cursor >= state.items.size()) return;
        Json received = Json::array();
        for (size_t i=cursor; i<state.items.size(); ++i) received.push_back(state.items[i]);
        queue({{"cmd","ReceivedItems"},{"index",cursor},{"items",std::move(received)}});
        cursor = state.items.size();
    }
public:
    Transport(fs::path folder, const std::string& path) : root(std::move(folder)) {
        if (path.empty() || path[0]!='/' || !validHash(path.substr(1))) throw std::runtime_error("Invalid Twilight solo room address");
        auto hash = path.substr(1);
        auto bytes = zelda::ap::solo::readFile(root/"solo"/(hash+".json"),64u<<20);
        if (zelda::ap::solo::sha256(bytes)!=hash) throw std::runtime_error("Solo room failed integrity check");
        plan=Json::parse(bytes);
        state.game="Twilight Princess (Dusklight)";
        state.url="solo://"+hash;
        state.expectedSeed=plan.at("seed");
        state.handling=5; // Own checks already grant their local item through the native generator.
        std::set<std::string> games;
        for (const auto& s:plan.at("slots")) games.insert(s.at("game").get<std::string>());
        queue({{"cmd","RoomInfo"},{"seed_name",state.expectedSeed},{"games",games},{"hint_cost",0}});
    }
    void send(const std::string& text) {
        auto commands=Json::parse(text);
        if (!commands.is_array()) throw std::runtime_error("Expected Archipelago commands");
        for (auto& cmd:commands) {
            const auto kind=cmd.at("cmd").get<std::string>();
            if (kind=="Connect") {
                if (room || cmd.at("game")!=state.game || cmd.at("items_handling")!=5) throw std::runtime_error("Incompatible Twilight solo slot");
                state.name=cmd.at("name");
                room=std::make_unique<zelda::ap::SoloRoom>(root,state);
                Json slotInfo=Json::object(),players=Json::array(),missing=Json::array();
                int slot=0;
                for (auto it=plan.at("slots").begin();it!=plan.at("slots").end();++it) {
                    int id=std::stoi(it.key());
                    auto& s=it.value();
                    if (s.at("game")==state.game && s.at("login")==state.name) slot=id;
                    slotInfo[it.key()]={{"name",s.at("name")},{"game",s.at("game")},{"type",1},{"group_members",Json::array()}};
                    players.push_back({{"team",0},{"slot",id},{"name",s.at("name")},{"alias",s.at("name")}});
                }
                for (auto id:state.locations) if (!state.confirmed.count(id)) missing.push_back(id);
                queue({{"cmd","Connected"},{"team",0},{"slot",slot},{"slot_info",slotInfo},{"players",players},
                       {"slot_data",state.options},{"checked_locations",state.confirmed},{"missing_locations",missing}});
                items();
            } else if (kind=="LocationChecks" && room) {
                for (auto& id:cmd.at("locations")) {
                    auto loc=zelda::ap::number(id);
                    if (!state.locations.count(loc)) throw std::runtime_error("Twilight check is outside the solo room");
                    room->commit(state,loc);
                }
                queue({{"cmd","RoomUpdate"},{"checked_locations",state.confirmed}});
                items();
            } else if (kind=="Sync" && room) {
                room->refresh(state); cursor=0; items();
            } else if (kind=="StatusUpdate" && room && cmd.value("status",0)==30) {
                room->commit(state,0,true);
            } else if (kind=="Get") {
                Json keys=Json::object();
                for (auto& key:cmd.at("keys")) keys[key.get<std::string>()]=nullptr;
                queue({{"cmd","Retrieved"},{"keys",keys}});
            } else if (kind=="GetDataPackage" && plan.contains("datapackage")) {
                queue({{"cmd","DataPackage"},{"data",{{"games",plan.at("datapackage")}}}});
            }
        }
    }
    bool poll(std::string& text) {
        if (room && Clock::now()>=refreshAt) {
            room->refresh(state);
            items();
            refreshAt=Clock::now()+std::chrono::milliseconds(500);
        }
        if (messages.empty()) return false;
        text=std::move(messages.front()); messages.pop_front(); return true;
    }
};
}
