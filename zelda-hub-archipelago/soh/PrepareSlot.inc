// This member definition is included from the game's SeedContext.cpp.
void Rando::Context::PrepareArchipelagoSlot(const nlohmann::json& slotData,
                                             const std::map<int64_t, RandomizerCheck>& locations) {
    SetSeed(slotData.at("archipelago_seed").get<uint32_t>());
    Random_Init(GetSeed());
    mEntranceShuffler->UnshuffleAllEntrances();
    mDungeons->ClearAllMQ();
    for (auto* dungeon : mDungeons->GetDungeonList()) dungeon->ClearKeyRing();
    mTrials->SkipAll();
    ClearItemLocations();
    HintReset();
    ResetTrickOptions();
    overrides.clear();
    allLocations.clear();
    overworldLocations.clear();
    for (unsigned i = 1; i < RC_MAX; ++i) {
        auto rc = static_cast<RandomizerCheck>(i);
        if (StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SKULL_TOKEN)
            GetItemLocation(rc)->SetPlacedItem(RG_GOLD_SKULLTULA_TOKEN);
        GetItemLocation(rc)->SetExcludedOption(RO_GENERIC_OFF);
    }
    for (auto [id, rc] : locations) {
        AddLocation(rc);
        GetItemLocation(rc)->SetPlacedItem(RG_AP_PARCEL);
    }
    for (auto it = slotData.at("shop_vanilla_items").begin(); it != slotData.at("shop_vanilla_items").end(); ++it) {
        auto rc = StaticData::locationNameToEnum.at(it.key());
        GetItemLocation(rc)->SetPlacedItem(StaticData::itemNameToEnum.at(it.value().get<std::string>()));
    }
    for (auto it = slotData.at("shop_prices").begin(); it != slotData.at("shop_prices").end(); ++it) {
        auto rc = StaticData::locationNameToEnum.at(it.key());
        GetItemLocation(rc)->SetCustomPrice(it.value().get<uint16_t>());
    }
    if (slotData.at("enable_all_tricks") == 0) {
        for (const auto& name : slotData.at("tricks_in_logic")) {
            int trick = Settings::GetInstance()->GetRandomizerTrickByName(name.get<std::string>());
            if (trick >= 0) mTrickOptions[trick].Set(RO_GENERIC_ON);
        }
    } else {
        for (unsigned i = 0; i < RT_MAX; ++i) mTrickOptions[i].Set(RO_GENERIC_ON);
    }
#include "WorldOptions.inc"
}
