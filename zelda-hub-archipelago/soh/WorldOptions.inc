// Ported from jeromkiller/Shipwright_archipellago aff37bfd, Context::ParseArchipelagoOptions.
    // Set all options to their default before parsing them from Archipelago. This gives us
    // a thin layer of future proofing for when Ship adds new settings down the line.
    const auto ctx = Rando::Context::GetInstance();
    auto& optionGroups = Rando::Settings::GetInstance()->GetOptionGroups();
    for (size_t i = 0; i < RSG_MAX; i++) {
        auto& optionGroup = optionGroups[i];
        // don't go through non-menus
        if (optionGroup.GetContainsType() == Rando::OptionGroupType::SUBGROUP) {
            continue;
        }

        for (Rando::Option* option : optionGroup.GetOptions()) {
            RandomizerSettingKey key = option->GetKey();
            if (option->IsCategory(Rando::OptionCategory::Setting) && key < RSK_MAX) {
                ctx->GetOption(key).Set(option->GetOptionDefault());
            }
        }
    }

    // Set options to what Archipelago expects. Need to slowly convert these to options in apworld and
    // load those in instead.
    
    mOptions[RSK_LOGIC_RULES].Set(slotData.at("no_logic"));
    mOptions[RSK_FOREST].Set(slotData.at("closed_forest"));
    mOptions[RSK_KAK_GATE].Set(slotData.at("kakariko_gate"));
    mOptions[RSK_DOOR_OF_TIME].Set(slotData.at("door_of_time"));
    mOptions[RSK_ZORAS_FOUNTAIN].Set(slotData.at("zoras_fountain"));
    mOptions[RSK_SLEEPING_WATERFALL].Set(slotData.at("sleeping_waterfall"));
    mOptions[RSK_JABU_OPEN].Set(slotData.at("jabu_jabu"));
    mOptions[RSK_STARTING_AGE].Set(slotData.at("starting_age"));
    mOptions[RSK_SELECTED_STARTING_AGE].Set(slotData.at("starting_age"));
    mOptions[RSK_GERUDO_FORTRESS].Set(slotData.at("fortress_carpenters"));
    mOptions[RSK_RAINBOW_BRIDGE].Set(slotData.at("rainbow_bridge"));
    mOptions[RSK_RAINBOW_BRIDGE_STONE_COUNT].Set(slotData.at("rainbow_bridge_stones_required"));
    mOptions[RSK_RAINBOW_BRIDGE_MEDALLION_COUNT].Set(slotData.at("rainbow_bridge_medallions_required"));
    mOptions[RSK_RAINBOW_BRIDGE_REWARD_COUNT].Set(slotData.at("rainbow_bridge_dungeon_rewards_required"));
    mOptions[RSK_RAINBOW_BRIDGE_DUNGEON_COUNT].Set(slotData.at("rainbow_bridge_dungeons_required"));
    mOptions[RSK_RAINBOW_BRIDGE_TOKEN_COUNT].Set(slotData.at("rainbow_bridge_skull_tokens_required"));
    mOptions[RSK_BRIDGE_OPTIONS].Set(slotData.at("rainbow_bridge_greg_modifier"));
    if (slotData.at("skip_ganons_trials") == 0) {
        mOptions[RSK_GANONS_TRIALS].Set(RO_GANONS_TRIALS_SKIP);
        mOptions[RSK_TRIAL_COUNT].Set(0);
        mTrials->SkipAll();
    } else {
        mOptions[RSK_GANONS_TRIALS].Set(RO_GANONS_TRIALS_SET_NUMBER);
        mOptions[RSK_TRIAL_COUNT].Set(slotData.at("ganons_trials_count"));
        std::vector<TrialKey> requiredTrials;
        for (const nlohmann::basic_json<>& trialString : slotData.at("required_trials")) {
            if (trialString == "Forest Trial") {
                requiredTrials.emplace_back(TrialKey::TK_FOREST_TRIAL);
            } else if (trialString == "Fire Trial") {
                requiredTrials.emplace_back(TrialKey::TK_FIRE_TRIAL);
            } else if (trialString == "Water Trial") {
                requiredTrials.emplace_back(TrialKey::TK_WATER_TRIAL);
            } else if (trialString == "Shadow Trial") {
                requiredTrials.emplace_back(TrialKey::TK_SHADOW_TRIAL);
            } else if (trialString == "Spirit Trial") {
                requiredTrials.emplace_back(TrialKey::TK_SPIRIT_TRIAL);
            } else if (trialString == "Light Trial") {
                requiredTrials.emplace_back(TrialKey::TK_LIGHT_TRIAL);
            }
        }

        for (auto& trial : mTrials->GetTrialList()) {
            trial->SetAsSkipped();
            if (std::find(requiredTrials.begin(), requiredTrials.end(), trial->GetTrialKey()) != requiredTrials.end()) {
                trial->SetAsRequired();
            }
        }
    }

    mOptions[RSK_MEDALLION_LOCKED_TRIALS].Set(slotData.at("medallion_locked_trials"));
    if (slotData.at("start_with_ocarina") == 0) {
        mOptions[RSK_STARTING_OCARINA].Set(RO_STARTING_OCARINA_OFF);
    } else if (slotData.at("start_with_ocarina") == 1) {
        mOptions[RSK_STARTING_OCARINA].Set(RO_STARTING_OCARINA_FAIRY);
    } else if (slotData.at("start_with_ocarina") == 2) {
        mOptions[RSK_STARTING_OCARINA].Set(RO_STARTING_OCARINA_TIME);
    }
    mOptions[RSK_SHUFFLE_OCARINA].Set(slotData.at("shuffle_ocarinas"));
    mOptions[RSK_SHUFFLE_OCARINA_BUTTONS].Set(slotData.at("shuffle_ocarina_buttons"));
    mOptions[RSK_SHUFFLE_SWIM].Set(slotData.at("shuffle_swim"));
    mOptions[RSK_STARTING_DEKU_SHIELD].Set(slotData.at("start_with_deku_shield"));
    mOptions[RSK_STARTING_KOKIRI_SWORD].Set(slotData.at("start_with_kokiri_sword"));
    mOptions[RSK_STARTING_MASTER_SWORD].Set(slotData.at("start_with_master_sword"));
    mOptions[RSK_STARTING_ZELDAS_LULLABY].Set(slotData.at("start_with_zeldas_lullaby"));
    mOptions[RSK_STARTING_EPONAS_SONG].Set(slotData.at("start_with_eponas_song"));
    mOptions[RSK_STARTING_SARIAS_SONG].Set(slotData.at("start_with_sarias_song"));
    mOptions[RSK_STARTING_SUNS_SONG].Set(slotData.at("start_with_suns_song"));
    mOptions[RSK_STARTING_SONG_OF_TIME].Set(slotData.at("start_with_song_of_time"));
    mOptions[RSK_STARTING_SONG_OF_STORMS].Set(slotData.at("start_with_song_of_storms"));
    mOptions[RSK_STARTING_MINUET_OF_FOREST].Set(slotData.at("start_with_minuet"));
    mOptions[RSK_STARTING_BOLERO_OF_FIRE].Set(slotData.at("start_with_bolero"));
    mOptions[RSK_STARTING_SERENADE_OF_WATER].Set(slotData.at("start_with_serenade"));
    mOptions[RSK_STARTING_REQUIEM_OF_SPIRIT].Set(slotData.at("start_with_requiem"));
    mOptions[RSK_STARTING_NOCTURNE_OF_SHADOW].Set(slotData.at("start_with_nocturne"));
    mOptions[RSK_STARTING_PRELUDE_OF_LIGHT].Set(slotData.at("start_with_prelude"));
    mOptions[RSK_SHUFFLE_KOKIRI_SWORD].Set(slotData.at("shuffle_kokiri_sword"));
    mOptions[RSK_SHUFFLE_MASTER_SWORD].Set(slotData.at("shuffle_master_sword"));
    mOptions[RSK_SHUFFLE_CHILD_WALLET].Set(slotData.at("shuffle_childs_wallet"));
    mOptions[RSK_INCLUDE_TYCOON_WALLET].Set(slotData.at("shuffle_tycoon_wallet"));
    if (slotData.at("shuffle_dungeon_rewards") == 0) {
        mOptions[RSK_SHUFFLE_DUNGEON_REWARDS].Set(RO_DUNGEON_REWARDS_VANILLA);
    } else if (slotData.at("shuffle_dungeon_rewards") == 1) {
        mOptions[RSK_SHUFFLE_DUNGEON_REWARDS].Set(RO_DUNGEON_REWARDS_END_OF_DUNGEON);
    } else if (slotData.at("shuffle_dungeon_rewards") == 2) {
        mOptions[RSK_SHUFFLE_DUNGEON_REWARDS].Set(RO_DUNGEON_REWARDS_ANY_DUNGEON);
    } else if (slotData.at("shuffle_dungeon_rewards") == 3) {
        mOptions[RSK_SHUFFLE_DUNGEON_REWARDS].Set(RO_DUNGEON_REWARDS_OVERWORLD);
    } else if (slotData.at("shuffle_dungeon_rewards") == 4) {
        mOptions[RSK_SHUFFLE_DUNGEON_REWARDS].Set(RO_DUNGEON_REWARDS_ANYWHERE);
    }
    if (slotData.at("shuffle_songs") == 0) {
        mOptions[RSK_SHUFFLE_SONGS].Set(RO_SONG_SHUFFLE_OFF);
    } else if (slotData.at("shuffle_songs") == 1) {
        mOptions[RSK_SHUFFLE_SONGS].Set(RO_SONG_SHUFFLE_SONG_LOCATIONS);
    } else if (slotData.at("shuffle_songs") == 2) {
        mOptions[RSK_SHUFFLE_SONGS].Set(RO_SONG_SHUFFLE_DUNGEON_REWARDS);
    } else if (slotData.at("shuffle_songs") == 3) {
        mOptions[RSK_SHUFFLE_SONGS].Set(RO_SONG_SHUFFLE_ANYWHERE);
    }
    if (slotData.at("shuffle_skull_tokens") == 3) {
        mOptions[RSK_SHUFFLE_TOKENS].Set(RO_TOKENSANITY_ALL);
    } else if (slotData.at("shuffle_skull_tokens") == 2) {
        mOptions[RSK_SHUFFLE_TOKENS].Set(RO_TOKENSANITY_OVERWORLD);
    } else if (slotData.at("shuffle_skull_tokens") == 1) {
        mOptions[RSK_SHUFFLE_TOKENS].Set(RO_TOKENSANITY_DUNGEONS);
    } else {
        mOptions[RSK_SHUFFLE_TOKENS].Set(RO_TOKENSANITY_OFF);
    }
    mOptions[RSK_SHOPSANITY].Set(slotData.at("shuffle_shops"));
    mOptions[RSK_SHOPSANITY_COUNT].Set(slotData.at("shuffle_shops_item_amount"));
    mOptions[RSK_SHOPSANITY_PRICES].Set(RO_PRICE_FIXED);
    mOptions[RSK_SHOPSANITY_PRICES_FIXED_PRICE].Set(1);
    mOptions[RSK_SHOPSANITY_PRICES_RANGE_1].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_RANGE_2].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_NO_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_CHILD_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_ADULT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_GIANT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_TYCOON_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SHOPSANITY_PRICES_AFFORDABLE].Set(0);
    if (slotData.at("shuffle_scrubs") == 2) {
        mOptions[RSK_SHUFFLE_SCRUBS].Set(RO_SCRUBS_ALL);
    } else if (slotData.at("shuffle_scrubs") == 1) {
        mOptions[RSK_SHUFFLE_SCRUBS].Set(RO_SCRUBS_ONE_TIME_ONLY);
    } else {
        mOptions[RSK_SHUFFLE_SCRUBS].Set(RO_SCRUBS_OFF);
    }
    mOptions[RSK_SCRUBS_PRICES].Set(RO_PRICE_FIXED);
    mOptions[RSK_SCRUBS_PRICES_FIXED_PRICE].Set(1);
    mOptions[RSK_SCRUBS_PRICES_RANGE_1].Set(0);
    mOptions[RSK_SCRUBS_PRICES_RANGE_2].Set(0);
    mOptions[RSK_SCRUBS_PRICES_NO_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SCRUBS_PRICES_CHILD_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SCRUBS_PRICES_ADULT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SCRUBS_PRICES_GIANT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SCRUBS_PRICES_TYCOON_WALLET_WEIGHT].Set(0);
    mOptions[RSK_SCRUBS_PRICES_AFFORDABLE].Set(0);
    mOptions[RSK_SHUFFLE_BEEHIVES].Set(slotData.at("shuffle_beehives"));
    mOptions[RSK_SHUFFLE_COWS].Set(slotData.at("shuffle_cows"));
    // Ship shows Malon Egg location if weird egg is shuffled even with "Skip Child Zelda" on
    // So manually set this to off.
    if (slotData.at("skip_child_zelda") == 0) {
        mOptions[RSK_SHUFFLE_WEIRD_EGG].Set(slotData.at("shuffle_weird_egg"));
    } else {
        mOptions[RSK_SHUFFLE_WEIRD_EGG].Set(RO_GENERIC_NO);
    }
    mOptions[RSK_SHUFFLE_GERUDO_MEMBERSHIP_CARD].Set(slotData.at("shuffle_gerudo_membership_card"));
    mOptions[RSK_SHUFFLE_POTS].Set(slotData.at("shuffle_pots"));
    mOptions[RSK_SHUFFLE_CRATES].Set(slotData.at("shuffle_crates"));
    mOptions[RSK_SHUFFLE_TREES].Set(slotData.at("shuffle_trees"));
    mOptions[RSK_SHUFFLE_BUSHES].Set(RO_GENERIC_NO);
    mOptions[RSK_SHUFFLE_FROG_SONG_RUPEES].Set(slotData.at("shuffle_frog_song_rupees"));
    mOptions[RSK_ITEM_POOL].Set(0);
    mOptions[RSK_BASE_ICE_TRAPS].Set(0);
    mOptions[RSK_ADDITIONAL_ICE_TRAPS].Set(0);
    mOptions[RSK_ICE_TRAP_PERCENT].Set(0);
    mOptions[RSK_GOSSIP_STONE_HINTS].Set(slotData.at("gossip_stone_hints"));
    mOptions[RSK_TOT_ALTAR_HINT].Set(slotData.at("tot_altar_hint"));
    mOptions[RSK_GANONDORF_HINT].Set(slotData.at("ganondorf_hint"));
    mOptions[RSK_SHEIK_LA_HINT].Set(slotData.at("sheik_la_hint"));
    mOptions[RSK_BOSS_KEY_HINT].Set(slotData.at("boss_key_hint"));
    mOptions[RSK_DAMPES_DIARY_HINT].Set(slotData.at("dampe_diary_hint"));
    mOptions[RSK_GREG_HINT].Set(slotData.at("greg_hint"));
    // Loach not currently enabled in AP
    mOptions[RSK_LOACH_HINT].Set(RO_GENERIC_OFF); // slotData.at("hyrule_loach_hint"));
    mOptions[RSK_SARIA_HINT].Set(slotData.at("saria_hint"));
    mOptions[RSK_MIDO_HINT].Set(slotData.at("mido_hint"));
    mOptions[RSK_FROGS_HINT].Set(slotData.at("frog_game_hint"));
    mOptions[RSK_OOT_HINT].Set(slotData.at("ocarina_of_time_hint"));
    mOptions[RSK_KAK_10_SKULLS_HINT].Set(slotData.at("gs_10_hint"));
    mOptions[RSK_KAK_20_SKULLS_HINT].Set(slotData.at("gs_20_hint"));
    mOptions[RSK_KAK_30_SKULLS_HINT].Set(slotData.at("gs_30_hint"));
    mOptions[RSK_KAK_40_SKULLS_HINT].Set(slotData.at("gs_40_hint"));
    mOptions[RSK_KAK_50_SKULLS_HINT].Set(slotData.at("gs_50_hint"));
    mOptions[RSK_KAK_100_SKULLS_HINT].Set(slotData.at("gs_100_hint"));
    mOptions[RSK_MASK_SHOP_HINT].Set(slotData.at("mask_shop_hint"));
    mOptions[RSK_BIGGORON_HINT].Set(slotData.at("big_goron_hint"));
    mOptions[RSK_BIG_POES_HINT].Set(slotData.at("big_poe_hint"));
    mOptions[RSK_CHICKENS_HINT].Set(slotData.at("chicken_hint"));
    mOptions[RSK_MALON_HINT].Set(slotData.at("malon_hint"));
    mOptions[RSK_HBA_HINT].Set(slotData.at("horseback_archery_hint"));
    mOptions[RSK_WARP_SONG_HINTS].Set(RO_GENERIC_OFF); // Todo Implement when
    mOptions[RSK_SCRUB_TEXT_HINT].Set(slotData.at("scrub_hints"));
    mOptions[RSK_MERCHANT_TEXT_HINT].Set(slotData.at("merchant_hints"));
    mOptions[RSK_FISHING_POLE_HINT].Set(slotData.at("fishing_pole_hint"));
    if (slotData.at("hint_clarity") == 0) {
        mOptions[RSK_HINT_CLARITY].Set(RO_HINT_CLARITY_OBSCURE);
    } else if (slotData.at("hint_clarity") == 1) {
        mOptions[RSK_HINT_CLARITY].Set(RO_HINT_CLARITY_AMBIGUOUS);
    } else if (slotData.at("hint_clarity") == 2) {
        mOptions[RSK_HINT_CLARITY].Set(RO_HINT_CLARITY_CLEAR);
    }
    mOptions[RSK_HINT_DISTRIBUTION].Set(RO_HINT_DIST_USELESS);
    if (slotData.at("maps_and_compasses") == 0) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_STARTWITH);
    } else if (slotData.at("maps_and_compasses") == 1) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_VANILLA);
    } else if (slotData.at("maps_and_compasses") == 2) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON);
    } else if (slotData.at("maps_and_compasses") == 3) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON);
    } else if (slotData.at("maps_and_compasses") == 4) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_OVERWORLD);
    } else if (slotData.at("maps_and_compasses") == 5) {
        mOptions[RSK_SHUFFLE_MAPANDCOMPASS].Set(RO_DUNGEON_ITEM_LOC_ANYWHERE);
    }
    if (slotData.at("small_key_shuffle") == 0) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_STARTWITH);
    } else if (slotData.at("small_key_shuffle") == 1) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_VANILLA);
    } else if (slotData.at("small_key_shuffle") == 2) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON);
    } else if (slotData.at("small_key_shuffle") == 3) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON);
    } else if (slotData.at("small_key_shuffle") == 4) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_OVERWORLD);
    } else if (slotData.at("small_key_shuffle") == 5) {
        mOptions[RSK_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_ANYWHERE);
    }
    if (slotData.at("gerudo_fortress_key_shuffle") == 0) {
        mOptions[RSK_GERUDO_KEYS].Set(RO_GERUDO_KEYS_VANILLA);
    } else if (slotData.at("gerudo_fortress_key_shuffle") == 1) {
        mOptions[RSK_GERUDO_KEYS].Set(RO_GERUDO_KEYS_ANY_DUNGEON);
    } else if (slotData.at("gerudo_fortress_key_shuffle") == 2) {
        mOptions[RSK_GERUDO_KEYS].Set(RO_GERUDO_KEYS_OVERWORLD);
    } else if (slotData.at("gerudo_fortress_key_shuffle") == 3) {
        mOptions[RSK_GERUDO_KEYS].Set(RO_GERUDO_KEYS_ANYWHERE);
    }
    if (slotData.at("boss_key_shuffle") == 0) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_STARTWITH);
    } else if (slotData.at("boss_key_shuffle") == 1) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_VANILLA);
    } else if (slotData.at("boss_key_shuffle") == 2) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON);
    } else if (slotData.at("boss_key_shuffle") == 3) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON);
    } else if (slotData.at("boss_key_shuffle") == 4) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_OVERWORLD);
    } else if (slotData.at("boss_key_shuffle") == 5) {
        mOptions[RSK_BOSS_KEYSANITY].Set(RO_DUNGEON_ITEM_LOC_ANYWHERE);
    }
    if (slotData.at("ganons_castle_boss_key") == 0) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_VANILLA);
    } else if (slotData.at("ganons_castle_boss_key") == 1) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_ANYWHERE);
    } else if (slotData.at("ganons_castle_boss_key") == 2) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_VANILLA);
    } else if (slotData.at("ganons_castle_boss_key") == 3) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_STONES);
    } else if (slotData.at("ganons_castle_boss_key") == 4) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_MEDALLIONS);
    } else if (slotData.at("ganons_castle_boss_key") == 5) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_REWARDS);
    } else if (slotData.at("ganons_castle_boss_key") == 6) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_DUNGEONS);
    } else if (slotData.at("ganons_castle_boss_key") == 7) {
        mOptions[RSK_GANONS_BOSS_KEY].Set(RO_GANON_BOSS_KEY_LACS_TOKENS);
    }
    mOptions[RSK_SKIP_CHILD_STEALTH].Set(RO_GENERIC_NO);
    mOptions[RSK_SKIP_CHILD_ZELDA].Set(slotData.at("skip_child_zelda"));
    mOptions[RSK_STARTING_STICKS].Set(slotData.at("start_with_stick_ammo"));
    mOptions[RSK_STARTING_NUTS].Set(slotData.at("start_with_nut_ammo"));
    mOptions[RSK_STARTING_BEANS].Set(slotData.at("start_with_magic_beans"));
    mOptions[RSK_FULL_WALLETS].Set(slotData.at("full_wallets"));
    mOptions[RSK_SHUFFLE_CHEST_MINIGAME].Set(RO_GENERIC_NO);
    mOptions[RSK_BIG_POE_COUNT].Set(slotData.at("big_poe_target_count"));
    mOptions[RSK_SKIP_EPONA_RACE].Set(slotData.at("skip_epona_race"));
    mOptions[RSK_MASK_QUEST].Set(slotData.at("complete_mask_quest"));
    mOptions[RSK_SKIP_SCARECROWS_SONG].Set(slotData.at("skip_scarecrows_song"));
    mOptions[RSK_SKIP_PLANTING_BEANS].Set(RO_GENERIC_NO);
    mOptions[RSK_SKULLS_SUNS_SONG].Set(slotData.at("skulls_sun_song"));
    mOptions[RSK_SHUFFLE_ADULT_TRADE].Set(slotData.at("shuffle_adult_trade_items"));
    mOptions[RSK_SHUFFLE_MERCHANTS].Set(slotData.at("shuffle_merchants"));
    mOptions[RSK_MERCHANT_PRICES].Set(0);
    mOptions[RSK_MERCHANT_PRICES_FIXED_PRICE].Set(0);
    mOptions[RSK_MERCHANT_PRICES_RANGE_1].Set(0);
    mOptions[RSK_MERCHANT_PRICES_RANGE_2].Set(0);
    mOptions[RSK_MERCHANT_PRICES_NO_WALLET_WEIGHT].Set(0);
    mOptions[RSK_MERCHANT_PRICES_CHILD_WALLET_WEIGHT].Set(0);
    mOptions[RSK_MERCHANT_PRICES_ADULT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_MERCHANT_PRICES_GIANT_WALLET_WEIGHT].Set(0);
    mOptions[RSK_MERCHANT_PRICES_TYCOON_WALLET_WEIGHT].Set(0);
    mOptions[RSK_MERCHANT_PRICES_AFFORDABLE].Set(0);
    mOptions[RSK_BLUE_FIRE_ARROWS].Set(slotData.at("blue_fire_arrows"));
    mOptions[RSK_SUNLIGHT_ARROWS].Set(slotData.at("sunlight_arrows"));
    mOptions[RSK_SLINGBOW_BREAK_BEEHIVES].Set(slotData.at("slingbow_break_beehives"));
    mOptions[RSK_ENABLE_BOMBCHU_DROPS].Set(slotData.at("bombchu_drops"));
    mOptions[RSK_BOMBCHU_BAG].Set(slotData.at("bombchu_bag"));
    if (slotData.at("start_with_links_pocket") == 0) {
        mOptions[RSK_LINKS_POCKET].Set(RO_LINKS_POCKET_DUNGEON_REWARD);
    } else if (slotData.at("start_with_links_pocket") == 1) {
        mOptions[RSK_LINKS_POCKET].Set(RO_LINKS_POCKET_ADVANCEMENT);
    } else if (slotData.at("start_with_links_pocket") == 2) {
        mOptions[RSK_LINKS_POCKET].Set(RO_LINKS_POCKET_ANYTHING);
    } else if (slotData.at("start_with_links_pocket") == 3) {
        mOptions[RSK_LINKS_POCKET].Set(RO_LINKS_POCKET_NOTHING);
    }
    mOptions[RSK_MQ_DUNGEON_RANDOM].Set(0);
    mOptions[RSK_MQ_DUNGEON_COUNT].Set(0);
    mOptions[RSK_MQ_DUNGEON_SET].Set(0);
    mOptions[RSK_MQ_DEKU_TREE].Set(0);
    mOptions[RSK_MQ_DODONGOS_CAVERN].Set(0);
    mOptions[RSK_MQ_JABU_JABU].Set(0);
    mOptions[RSK_MQ_FOREST_TEMPLE].Set(0);
    mOptions[RSK_MQ_FIRE_TEMPLE].Set(0);
    mOptions[RSK_MQ_WATER_TEMPLE].Set(0);
    mOptions[RSK_MQ_SPIRIT_TEMPLE].Set(0);
    mOptions[RSK_MQ_SHADOW_TEMPLE].Set(0);
    mOptions[RSK_MQ_BOTTOM_OF_THE_WELL].Set(0);
    mOptions[RSK_MQ_ICE_CAVERN].Set(0);
    mOptions[RSK_MQ_GTG].Set(0);
    mOptions[RSK_MQ_GANONS_CASTLE].Set(0);
    mOptions[RSK_LACS_STONE_COUNT].Set(slotData.at("ganons_castle_boss_key_stones_required"));
    mOptions[RSK_LACS_MEDALLION_COUNT].Set(slotData.at("ganons_castle_boss_key_medallions_required"));
    mOptions[RSK_LACS_REWARD_COUNT].Set(slotData.at("ganons_castle_boss_key_dungeon_rewards_required"));
    mOptions[RSK_LACS_DUNGEON_COUNT].Set(slotData.at("ganons_castle_boss_key_dungeons_required"));
    mOptions[RSK_LACS_TOKEN_COUNT].Set(slotData.at("ganons_castle_boss_key_skull_tokens_required"));
    mOptions[RSK_LACS_OPTIONS].Set(slotData.at("ganons_castle_boss_key_greg_modifier"));
    if (slotData.at("key_rings") == 0) {
        mOptions[RSK_KEYRINGS].Set(RO_KEYRINGS_OFF);
    } else if (slotData.at("key_rings") == 1) {
        mOptions[RSK_KEYRINGS].Set(RO_KEYRINGS_COUNT);
    } else if (slotData.at("key_rings") == 2) {
        mOptions[RSK_KEYRINGS].Set(RO_KEYRINGS_SELECTION);
    }
    mOptions[RSK_KEYRINGS_RANDOM_COUNT].Set(slotData.at("key_rings_count"));
    mOptions[RSK_KEYRINGS_GERUDO_FORTRESS].Set(slotData.at("gerudo_fortress_key_ring"));
    mOptions[RSK_KEYRINGS_FOREST_TEMPLE].Set(slotData.at("forest_temple_key_ring"));
    mOptions[RSK_KEYRINGS_FIRE_TEMPLE].Set(slotData.at("fire_temple_key_ring"));
    mOptions[RSK_KEYRINGS_WATER_TEMPLE].Set(slotData.at("water_temple_key_ring"));
    mOptions[RSK_KEYRINGS_SPIRIT_TEMPLE].Set(slotData.at("spirit_temple_key_ring"));
    mOptions[RSK_KEYRINGS_SHADOW_TEMPLE].Set(slotData.at("shadow_temple_key_ring"));
    mOptions[RSK_KEYRINGS_BOTTOM_OF_THE_WELL].Set(slotData.at("bottom_of_the_well_key_ring"));
    mOptions[RSK_KEYRINGS_GTG].Set(slotData.at("gerudo_training_ground_key_ring"));
    mOptions[RSK_KEYRINGS_GANONS_CASTLE].Set(slotData.at("ganons_castle_key_ring"));
    mOptions[RSK_SHUFFLE_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_DUNGEON_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_OVERWORLD_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_INTERIOR_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_THIEVES_HIDEOUT_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_GROTTO_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_OWL_DROPS].Set(0);
    mOptions[RSK_SHUFFLE_WARP_SONGS].Set(0);
    mOptions[RSK_SHUFFLE_OVERWORLD_SPAWNS].Set(0);
    mOptions[RSK_MIXED_ENTRANCE_POOLS].Set(0);
    mOptions[RSK_MIX_DUNGEON_ENTRANCES].Set(0);
    mOptions[RSK_MIX_BOSS_ENTRANCES].Set(0);
    mOptions[RSK_MIX_OVERWORLD_ENTRANCES].Set(0);
    mOptions[RSK_MIX_INTERIOR_ENTRANCES].Set(0);
    mOptions[RSK_MIX_THIEVES_HIDEOUT_ENTRANCES].Set(0);
    mOptions[RSK_MIX_GROTTO_ENTRANCES].Set(0);
    mOptions[RSK_DECOUPLED_ENTRANCES].Set(0);
    mOptions[RSK_STARTING_SKULLTULA_TOKEN].Set(0);
    uint8_t slotDataStartingHearts = slotData.at("starting_hearts");
    mOptions[RSK_STARTING_HEARTS].Set(slotDataStartingHearts - 1);
    mOptions[RSK_DAMAGE_MULTIPLIER].Set(0);
    mOptions[RSK_ALL_LOCATIONS_REACHABLE].Set(0);
    mOptions[RSK_SHUFFLE_BOSS_ENTRANCES].Set(0);
    mOptions[RSK_SHUFFLE_100_GS_REWARD].Set(slotData.at("shuffle_100_gs_reward"));
    mOptions[RSK_TRIFORCE_HUNT].Set(slotData.at("triforce_hunt"));
    // For some reason, ship adds 1 after the option is parsed in normal rando, so we subtract 1 here.
    uint8_t triforcePieceTotal = slotData.at("triforce_hunt_pieces_total");
    uint8_t triforcePieceRequired = slotData.at("triforce_hunt_pieces_required");
    mOptions[RSK_TRIFORCE_HUNT_PIECES_TOTAL].Set((triforcePieceTotal - 1));
    mOptions[RSK_TRIFORCE_HUNT_PIECES_REQUIRED].Set((triforcePieceRequired - 1));
    mOptions[RSK_SHUFFLE_BEAN_SOULS].Set(RO_GENERIC_NO);
    mOptions[RSK_SHUFFLE_BOSS_SOULS].Set(slotData.at("shuffle_boss_souls"));
    if (slotData.at("shuffle_fish") == 0) {
        mOptions[RSK_FISHSANITY].Set(RO_FISHSANITY_OFF);
    } else if (slotData.at("shuffle_fish") == 1) {
        mOptions[RSK_FISHSANITY].Set(RO_FISHSANITY_POND);
    } else if (slotData.at("shuffle_fish") == 2) {
        mOptions[RSK_FISHSANITY].Set(RO_FISHSANITY_OVERWORLD);
    } else if (slotData.at("shuffle_fish") == 3) {
        mOptions[RSK_FISHSANITY].Set(RO_FISHSANITY_BOTH);
    }
    mOptions[RSK_FISHSANITY_POND_COUNT].Set(15);
    mOptions[RSK_FISHSANITY_AGE_SPLIT].Set(1);
    mOptions[RSK_SHUFFLE_FISHING_POLE].Set(slotData.at("shuffle_fishing_pole"));
    mOptions[RSK_INFINITE_UPGRADES].Set(slotData.at("infinite_upgrades"));
    mOptions[RSK_SKELETON_KEY].Set(slotData.at("skeleton_key"));
    mOptions[RSK_SHUFFLE_DEKU_STICK_BAG].Set(slotData.at("shuffle_deku_stick_bag"));
    mOptions[RSK_SHUFFLE_DEKU_NUT_BAG].Set(slotData.at("shuffle_deku_nut_bag"));
    mOptions[RSK_SHUFFLE_FREESTANDING].Set(slotData.at("shuffle_freestanding_items"));
    mOptions[RSK_SHUFFLE_FOUNTAIN_FAIRIES].Set(slotData.at("shuffle_fountain_fairies"));
    mOptions[RSK_SHUFFLE_STONE_FAIRIES].Set(slotData.at("shuffle_stone_fairies"));
    mOptions[RSK_SHUFFLE_BEAN_FAIRIES].Set(slotData.at("shuffle_bean_fairies"));
    mOptions[RSK_SHUFFLE_SONG_FAIRIES].Set(slotData.at("shuffle_song_fairies"));
    mOptions[RSK_LOCK_OVERWORLD_DOORS].Set(slotData.at("lock_overworld_doors"));
    mOptions[RSK_SHUFFLE_GRASS].Set(slotData.at("shuffle_grass"));
    mOptions[RSK_ROCS_FEATHER].Set(slotData.at("rocs_feather"));
