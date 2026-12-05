#include "SohAP.h"
#include "Session.h"
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/dungeon.h"
#include "soh/Enhancements/randomizer/entrance.h"
#include "gui/Notification.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <stdexcept>
#include <spdlog/spdlog.h>
extern "C" {
#include "functions/ui.h"
#include "variables.h"
extern PlayState* gPlayState;
}

namespace {
using namespace Rando;
// Generated from the Ship of Harkinian 1.4.2 APWorld's actual ID tables.
#include "WorldNames.inc"
zelda::ap::Session& GameSession() {
    static zelda::ap::Session room("Ship of Harkinian", 7);
    return room;
}
std::string pendingBinding;
std::string lastNotice;
unsigned scanCountdown = 0;
std::map<int64_t, RandomizerCheck> slotLocations;

void Notify(const std::string& message) {
    if (message == lastNotice) return;
    lastNotice = message;
    SPDLOG_INFO("Archipelago: {}", message);
    Notification::Emit({ .prefix = "Archipelago", .message = message });
}

std::map<int64_t, RandomizerCheck> ResolveLocations() {
    std::map<int64_t, RandomizerCheck> result;
    for (auto id : GameSession().locations()) {
        auto name = locationNames.find(id);
        if (name == locationNames.end()) throw std::runtime_error("Unknown SoH location " + std::to_string(id));
        auto rc = StaticData::locationNameToEnum.find(name->second);
        if (rc == StaticData::locationNameToEnum.end() || rc->second == RC_UNKNOWN_CHECK)
            throw std::runtime_error("This core cannot play the location " + std::string(name->second));
        result.emplace(id, rc->second);
    }
    if (result.empty()) throw std::runtime_error("The room supplied no SoH locations");
    return result;
}
bool Bound() {
    return GameInteractor::IsSaveLoaded() && IS_RANDO &&
           gSaveContext.ship.apBinding[0] && GameSession().ready() &&
           GameSession().binding() == gSaveContext.ship.apBinding;
}
void Receive() {
    auto& save = gSaveContext.ship;
    const auto* packet = GameSession().item(save.apReceived);
    if (!packet) return;
    const int64_t id = packet->at("item").get<int64_t>();
    auto name = itemNames.find(id);
    if (name == itemNames.end()) throw std::runtime_error("Unmapped item ID " + std::to_string(id));
    // The Fusion branch renamed two Treasure Chest Game items after the 1.4 APWorld.
    const char* nativeName = name->second;
    if (id == 113) nativeName = "Chest Game Small Key";
    if (id == 123) nativeName = "Chest Game Key Ring";
    auto resolved = StaticData::itemNameToEnum.find(nativeName);
    if (resolved == StaticData::itemNameToEnum.end() || resolved->second == RG_NONE)
        throw std::runtime_error("Unsupported item " + std::string(name->second));
    auto rg = resolved->second;
    // The official client converts redundant upgrades and unavailable consumables to blue rupees.
    if (OTRGlobals::Instance->gRandomizer->GetItemObtainabilityFromRandomizerGet(rg) != CAN_OBTAIN) rg = RG_BLUE_RUPEE;
    auto entry = StaticData::RetrieveItem(rg).GetGIEntry_Copy();
    if (entry.modIndex == MOD_NONE) {
        if (entry.getItemId == GI_SWORD_BGS) gSaveContext.bgsFlag = true;
        Item_Give(gPlayState, static_cast<u8>(entry.itemId));
    } else if (entry.modIndex == MOD_RANDOMIZER) {
        if (entry.getItemId == RG_ICE_TRAP) ++gSaveContext.ship.pendingIceTrapCount;
        else Randomizer_Item_Give(gPlayState, entry);
    } else throw std::runtime_error("Unsupported item type for " + std::string(name->second));
    if (entry.gid == GID_HEART_CONTAINER || entry.gid == GID_HEART_PIECE) {
        unsigned pieces = static_cast<uint32_t>(gSaveContext.inventory.questItems) >> 28;
        if (pieces >= 4) {
            gSaveContext.inventory.questItems = (gSaveContext.inventory.questItems & 0x0fffffffU) | ((pieces % 4) << 28);
            gSaveContext.healthCapacity += static_cast<s16>(0x10 * (pieces / 4));
        }
        gSaveContext.healthAccumulator = 0x140;
    }
    ++save.apReceived; // The inventory and cursor live in the same native save snapshot.
    Notification::Emit({ .prefix = "Archipelago", .message = name->second });
}
} // namespace

extern "C" int SohAP_Prepare() {
    auto& room = GameSession();
    room.poll();
    pendingBinding.clear();
    if (!room.enabled()) return -1;
    auto ctx = Rando::Context::GetInstance();
    ctx->SetSeedGenerated(false);
    ctx->SetSpoilerLoaded(false);
    try {
        if (!room.ready()) throw std::runtime_error(room.status());
        if (room.binding().empty() || room.binding().size() >= sizeof(gSaveContext.ship.apBinding))
            throw std::runtime_error("Unsupported room identity length");
        const auto& data = room.slotData();
        const auto version = data.at("apworld_version").get<std::string>();
        if (version != "1.4.2") throw std::runtime_error("This core needs the Ship of Harkinian 1.4.2 APWorld");
        slotLocations = ResolveLocations();
        ctx->PrepareArchipelagoSlot(data, slotLocations);
        pendingBinding = room.binding();
        ctx->SetSeedString(pendingBinding);
        ctx->SetSeedGenerated(true);
        Notify("Room seed ready. Create a new Randomizer file.");
        return 1;
    } catch (const std::exception& ex) {
        slotLocations.clear();
        Notify(ex.what());
        return 0;
    }
}

extern "C" void SohAP_BindNewFile() {
    auto& save = gSaveContext.ship;
    save.apBinding[0] = 0;
    save.apReceived = 0;
    save.apGoal = 0;
    // Bind only the seed actually prepared through the file-select Generate button.
    const auto ctx = Rando::Context::GetInstance();
    if (pendingBinding.empty() || !ctx->IsSeedGenerated() || ctx->GetSeedString() != pendingBinding) return;
    std::memcpy(save.apBinding, pendingBinding.c_str(), pendingBinding.size() + 1);
    pendingBinding.clear();
    scanCountdown = 0;
}

extern "C" void SohAP_Frame() {
    try {
        GameSession().poll();
        if (!Bound()) { scanCountdown = 0; return; }
        if (scanCountdown == 0) {
            slotLocations = ResolveLocations();
            const auto ctx = Rando::Context::GetInstance();
            for (const auto& [id, rc] : slotLocations) {
                if (ctx->GetItemLocation(rc)->HasObtained()) GameSession().check(id);
            }
            if (gSaveContext.ship.apGoal) GameSession().goal();
            scanCountdown = 90;
        } else --scanCountdown;
        if (!GameInteractor::IsGameplayPaused()) Receive();
    } catch (const std::exception& ex) { Notify(ex.what()); }
}

extern "C" void SohAP_Goal() {
    if (!IS_RANDO || !gSaveContext.ship.apBinding[0]) return;
    gSaveContext.ship.apGoal = 1;
    if (Bound()) GameSession().goal();
}
