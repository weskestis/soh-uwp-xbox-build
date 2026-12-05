const std::unordered_map<RandoCheckId, size_t> SHOP_PRICE_INDEX = {
    { RC_TRADING_POST_SHOP_ITEM_01, 0x0A }, { RC_TRADING_POST_SHOP_ITEM_02, 0x05 },
    { RC_TRADING_POST_SHOP_ITEM_03, 0x06 }, { RC_TRADING_POST_SHOP_ITEM_04, 0x03 },
    { RC_TRADING_POST_SHOP_ITEM_05, 0x07 }, { RC_TRADING_POST_SHOP_ITEM_06, 0x08 },
    { RC_TRADING_POST_SHOP_ITEM_07, 0x09 }, { RC_TRADING_POST_SHOP_ITEM_08, 0x04 },
    { RC_BOMB_SHOP_ITEM_01, 0x1A },         { RC_BOMB_SHOP_ITEM_02, 0x19 },
    { RC_BOMB_SHOP_ITEM_03, 0x17 },         { RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM, 0x15 },
    { RC_CURIOSITY_SHOP_SPECIAL_ITEM, 0x13 },
    { RC_HAGS_POTION_SHOP_ITEM_01, 0x02 },  { RC_HAGS_POTION_SHOP_ITEM_02, 0x01 },
    { RC_HAGS_POTION_SHOP_ITEM_03, 0x00 },
    { RC_ZORA_SHOP_ITEM_01, 0x1B },         { RC_ZORA_SHOP_ITEM_02, 0x1C },
    { RC_ZORA_SHOP_ITEM_03, 0x1D },
    { RC_GORON_SHOP_ITEM_01, 0x1E },        { RC_GORON_SHOP_ITEM_02, 0x1F },
    { RC_GORON_SHOP_ITEM_03, 0x20 },
};

// AP shuffles each Tingle map as ONE location, but 2S2H has TWO vendor slots
// per map. The alternate slot mirrors the primary (same item/price), and
// collecting either reports the same AP location.
const std::pair<RandoCheckId, RandoCheckId> TINGLE_VENDOR_ALIASES[] = {
    // { primary (mapped to AP), alternate (same map, other vendor) }
    { RC_CLOCK_TOWN_NORTH_TINGLE_MAP_01, RC_IKANA_CANYON_TINGLE_MAP_02 },         // Clock Town
    { RC_ROAD_TO_SOUTHERN_SWAMP_TINGLE_MAP_01, RC_CLOCK_TOWN_NORTH_TINGLE_MAP_02 },  // Woodfall
    { RC_TWIN_ISLANDS_TINGLE_MAP_01, RC_ROAD_TO_SOUTHERN_SWAMP_TINGLE_MAP_02 },      // Snowhead
    { RC_MILK_ROAD_TINGLE_MAP_01, RC_TWIN_ISLANDS_TINGLE_MAP_02 },                   // Romani Ranch
    { RC_GREAT_BAY_COAST_TINGLE_MAP_01, RC_MILK_ROAD_TINGLE_MAP_02 },                // Great Bay
    { RC_IKANA_CANYON_TINGLE_MAP_01, RC_GREAT_BAY_COAST_TINGLE_MAP_02 },             // Stone Tower
};

// Keep aliased Tingle slots in lockstep: buying from either vendor obtains
// both (so the map can't be bought twice and either purchase reports the
// shared AP location through the primary's mapping).
void SyncTingleAliases() {
    for (const auto& [primary, alternate] : TINGLE_VENDOR_ALIASES) {
        auto& p = RANDO_SAVE_CHECKS[primary];
        auto& a = RANDO_SAVE_CHECKS[alternate];
        if (p.shuffled && a.shuffled && p.obtained != a.obtained) {
            p.obtained = a.obtained = true;
            p.cycleObtained = a.cycleObtained = true;
            p.eligible = a.eligible = false;
        }
    }
}

// Translates slot_data options into the native RANDO_SAVE_OPTIONS the logic
// and actor behaviors already read (persisted with the save).
void ApplySlotOptions(const ApSlot::SlotData& options) {
    RANDO_SAVE_OPTIONS[RO_ACCESS_MOON_REMAINS_COUNT] = options.moonRemainsRequired;
    RANDO_SAVE_OPTIONS[RO_ACCESS_MAJORA_REMAINS_COUNT] = options.majoraRemainsRequired;
    if (options.shopsanity != ApSlot::Shopsanity::Vanilla) {
        RANDO_SAVE_OPTIONS[RO_SHUFFLE_SHOPS] = 1;
    }
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_GOLD_SKULLTULAS] = (options.skullsanity == ApSlot::Skullsanity::Anything) ? 1 : 0;
    RANDO_SAVE_OPTIONS[RO_SKULLTULA_TOKENS_REQUIRED] = options.requiredSkullTokens;
    RANDO_SAVE_OPTIONS[RO_STRAY_FAIRIES_REQUIRED] = options.requiredStrayFairies;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_COWS] = options.cowsanity ? 1 : 0;
    if (options.shuffleRegionalMaps == ApSlot::ShuffleRegionalMaps::Anywhere) {
        RANDO_SAVE_OPTIONS[RO_SHUFFLE_TINGLE_SHOPS] = 1;
    }
}

