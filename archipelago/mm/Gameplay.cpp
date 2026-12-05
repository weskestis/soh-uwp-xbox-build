#include "Session.h"
#include "LaunchProfile.h"
#include <memory>
#include "ArchipelagoMapping.h"
#include "ArchipelagoSlotData.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/Rando/Rando.h"
#include "gui/Notification.h"
#include "init/ShipInit.hpp"
#include <libultraship/bridge/consolevariablebridge.h>
#include <algorithm>
#include <cstring>

extern "C" {
#include "functions.h"
#include "variables.h"
}

namespace {
std::unique_ptr<zelda::ap::Session> active;
zelda::ap::Session& client() {
    if (!active) active = std::make_unique<zelda::ap::Session>("Majora's Mask Recompiled",7);
    return *active;
}
void notify(const std::string& text) {
    Notification::Emit({.message = "Archipelago", .suffix = text});
}

#include "ShopAndMapSlots.inc"

bool bound() {
    return MmLaunch_Mode() == MM_ARCHIPELAGO && IS_RANDO && client().ready() && client().binding() == gSaveContext.save.shipSaveInfo.rando.apBinding;
}
// MMRecompRando v0.9.5a reports sword, shield and all configured heart
// inventory slots as soon as a new file reaches gameplay. The room's location
// list filters out heart slots that do not exist for this seed.
constexpr int64_t kSwordLocation = 0x3469420000037;
constexpr int64_t kShieldLocation = 0x3469420000032;
constexpr int64_t kFirstHeartLocation = 0x34694200d0000;
bool startingInventory(int64_t location) {
    return location == kSwordLocation || location == kShieldLocation ||
           (location >= kFirstHeartLocation && location < kFirstHeartLocation + 8);
}
void create(s16) {
    if (MmLaunch_Mode() != MM_ARCHIPELAGO || !client().ready()) return;
    ApSlot::SlotData options;
    options.Parse(client().slotData());
    auto& save = gSaveContext.save;
    auto& rando = save.shipSaveInfo.rando;
    if (client().binding().size() >= sizeof(rando.apBinding)) return;

    save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    std::memset(&rando,0,sizeof(rando));
    std::memcpy(rando.foundDungeonKeys,save.saveInfo.inventory.dungeonKeys,sizeof(save.saveInfo.inventory.dungeonKeys));
    std::memcpy(rando.apBinding,client().binding().c_str(),client().binding().size()+1);
    save.saveInfo.playerData.healthCapacity = 0x10;
    save.saveInfo.playerData.health = 0x10;
    save.entrance = ENTRANCE(SOUTH_CLOCK_TOWN,0);
    save.cutsceneIndex = 0;
    save.hasTatl = true;
    save.playerForm = PLAYER_FORM_HUMAN;
    save.saveInfo.playerData.threeDayResetCount = 1;
    save.isFirstCycle = true;
    SET_WEEKEVENTREG(WEEKEVENTREG_59_04);
    SET_WEEKEVENTREG(WEEKEVENTREG_31_04);
    save.saveInfo.permanentSceneFlags[SCENE_INSIDETOWER].switch0 |= 1;
    SET_EQUIP_VALUE(EQUIP_TYPE_SWORD,EQUIP_VALUE_SWORD_NONE);
    SET_EQUIP_VALUE(EQUIP_TYPE_SHIELD,EQUIP_VALUE_SHIELD_NONE);
    BUTTON_ITEM_EQUIP(0,EQUIP_SLOT_B) = ITEM_NONE;
    for (const auto& [id,definition] : Rando::StaticData::Options) rando.randoSaveOptions[id] = definition.defaultValue;
    ApplySlotOptions(options);
    rando.finalSeed = options.randomSeed;
    // Initialize native vanilla rewards for checks that the room did not randomize.
    for (const auto& [id,definition] : Rando::StaticData::Checks) rando.randoSaveChecks[id].randoItemId = definition.randoItemId;
    size_t missing = 0;
    for (int64_t location : client().locations()) {
        RandoCheckId id = ApMapping::GetCheckFromApLocation(location);
        if (id == RC_UNKNOWN) { if (!startingInventory(location)) ++missing; continue; }
        auto& check = rando.randoSaveChecks[id];
        check.randoItemId = RI_ARCHIPELAGO_ITEM;
        check.shuffled = true;
        auto price = SHOP_PRICE_INDEX.find(id);
        if (price != SHOP_PRICE_INDEX.end() && price->second < options.shopPrices.size())
            check.price = static_cast<u16>(std::clamp(options.shopPrices[price->second],0,999));
    }
    for (const auto& [primary,alternate] : TINGLE_VENDOR_ALIASES) {
        auto& p = rando.randoSaveChecks[primary];
        if (p.shuffled) {
            auto& a = rando.randoSaveChecks[alternate];
            a.randoItemId = p.randoItemId;
            a.shuffled = true;
            p.price = 5;
            a.price = 40;
        }
    }
    rando.randoSaveChecks[RC_STARTING_ITEM_DEKU_MASK].eligible = true;
    rando.randoSaveChecks[RC_STARTING_ITEM_SONG_OF_HEALING].eligible = true;
    GameInteractor::Instance->ExecuteHooks<GameInteractor::OnRandoSeedGeneration>();
    if (missing) notify(std::to_string(missing) + " locations in this room have no native MM check.");
    else notify("Multiworld save created");
}

void gameplay(Actor*) {
    if (!bound()) return;
    auto& rando = gSaveContext.save.shipSaveInfo.rando;
    SyncTingleAliases();
    client().check(kSwordLocation);
    client().check(kShieldLocation);
    for (int i = 0; i < 8; ++i) client().check(kFirstHeartLocation+i);
    for (const auto& [id,location] : ApMapping::CHECK_TO_AP_LOCATION) {
        if (rando.randoSaveChecks[id].obtained) client().check(location);
    }
    if (rando.apGoal) client().goal();
    if (gPlayState == nullptr || gPlayState->transitionTrigger != TRANS_TRIGGER_OFF ||
        gPlayState->pauseCtx.state != PAUSE_STATE_OFF || !gSaveContext.save.saveInfo.playerData.health) return;
    const auto* item = client().item(rando.apItemsReceived);
    if (!item) return;
    RandoItemId id = ApMapping::GetItemFromApItem(item->at("item").get<int64_t>());
    if (id == RI_UNKNOWN) {
        static int64_t lastUnknown = -1;
        const auto bad = item->at("item").get<int64_t>();
        if (bad != lastUnknown) { lastUnknown=bad; notify("Unsupported MM item " + std::to_string(bad)); }
        return;
    }
    auto converted = Rando::ConvertItem(id);
    Rando::GiveItem(converted);
    ++rando.apItemsReceived;
    notify("Received " + Rando::StaticData::GetItemName(converted,false));
}
void init() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameStateUpdate>([] {
        if (MmLaunch_Mode() != MM_ARCHIPELAGO) return;
        const bool firstBinding = client().binding().empty();
        client().poll();
        if (firstBinding && !client().binding().empty()) MmLaunch_RefreshFileSelect();
        static std::string previous;
        if (client().enabled() && client().status() != previous) {
            previous=client().status();
            notify(previous);
        }
    });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveInit>(create);
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnActorUpdate>(ACTOR_PLAYER,gameplay);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameCompletion>([] {
        if (MmLaunch_Mode() == MM_ARCHIPELAGO && IS_RANDO && gSaveContext.save.shipSaveInfo.rando.apBinding[0]) {
            gSaveContext.save.shipSaveInfo.rando.apGoal = true;
            if (bound()) client().goal();
        }
    });
}
static RegisterShipInitFunc hooks(init);
}

extern "C" void MmLaunch_ResetSession(void) { active.reset(); }
extern "C" int MmLaunch_CanCreate(void) {
    if (MmLaunch_Mode() != MM_ARCHIPELAGO || client().ready()) return 1;
    notify("Connect this Majora’s Mask slot before creating a file.");
    return 0;
}
const std::string& MmLaunch_Binding() {
    static const std::string empty;
    return MmLaunch_Mode() == MM_ARCHIPELAGO ? client().binding() : empty;
}
std::string MmLaunch_SavePrefix() {
    switch (MmLaunch_Mode()) {
    case MM_NORMAL: return "normal-";
    case MM_RANDOMIZER: return "randomizer-";
    case MM_ARCHIPELAGO:
        if (client().binding().empty()) return "archipelago-pending-";
        return "archipelago-" + client().bindingDigest() + "-";
    default: return {};
    }
}
