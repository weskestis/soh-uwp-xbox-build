"""Apply the OoT AP integration to the recovered 6794f1e6 Fusion engine checkout."""
from pathlib import Path
import argparse
import shutil

here = Path(__file__).resolve().parent
args = argparse.ArgumentParser()
args.add_argument("checkout", type=Path)
root = args.parse_args().checkout.resolve() / "Shipwright/soh"
ap = root / "soh/Network/ZeldaArchipelago"
ap.mkdir(parents=True, exist_ok=True)

def change(relative, anchor, replacement):
    path = root / relative
    source = path.read_text(encoding="utf-8")
    if replacement in source:
        return
    if source.count(anchor) != 1:
        raise RuntimeError(f"Unexpected Fusion source in {path}: {anchor[:80]!r}")
    path.write_text(source.replace(anchor, replacement), encoding="utf-8")

for filename in ("SohAP.cpp", "SohAP.h", "WorldNames.inc", "PrepareSlot.inc", "WorldOptions.inc"):
    shutil.copyfile(here / filename, ap / filename)
for filename in ("Session.cpp", "Session.h", "Protocol.h", "SoloRoom.h"):
    shutil.copyfile(here.parent / "native" / filename, ap / filename)

rando = "soh/Enhancements/randomizer/"
apheader = '#include "soh/Network/ZeldaArchipelago/SohAP.h"\n'
change("include/z64save.h", "} ShipSaveContextData;", """    char apBinding[1024];
    u32 apReceived;
    u8 apGoal;
} ShipSaveContextData;""")
change("soh/SaveManager.cpp", "void SaveManager::InitFile(bool isDebug) {", """void SaveManager::InitFile(bool isDebug) {
    gSaveContext.ship.apBinding[0] = 0;
    gSaveContext.ship.apReceived = 0;
    gSaveContext.ship.apGoal = 0;""")
change("soh/SaveManager.cpp", "void SaveManager::LoadBaseVersion4() {", """void SaveManager::LoadBaseVersion4() {
    auto& ship = gSaveContext.ship;
    SaveManager::Instance->LoadCharArray("apBinding", ship.apBinding, sizeof(ship.apBinding));
    SaveManager::Instance->LoadData("apReceived", ship.apReceived);
    SaveManager::Instance->LoadData("apGoal", ship.apGoal);""")
change("soh/SaveManager.cpp", "void SaveManager::SaveBase(SaveContext* saveContext, int sectionID, bool fullSave) {", """void SaveManager::SaveBase(SaveContext* saveContext, int sectionID, bool fullSave) {
    const auto& ship = saveContext->ship;
    if (ship.apBinding[0]) {
        SaveManager::Instance->SaveData("apBinding", std::string(ship.apBinding));
        SaveManager::Instance->SaveData("apReceived", ship.apReceived);
        SaveManager::Instance->SaveData("apGoal", ship.apGoal);
    }""")
change(rando + "randomizerEnums/RandomizerGet.h", "RANDO_ENUM_ITEM(RG_MAX)", "RANDO_ENUM_ITEM(RG_AP_PARCEL)\nRANDO_ENUM_ITEM(RG_MAX)")
change(rando + "item_list.cpp", "    itemTable[RG_NONE] =", """    itemTable[RG_AP_PARCEL] = Item(RG_AP_PARCEL, Text{"Archipelago Parcel", "Archipelago Parcel", "Archipelago Parcel"},
        ITEMTYPE_EVENT, RG_AP_PARCEL, false, LOGIC_NONE, RHT_NONE, RG_AP_PARCEL, OBJECT_GI_LETTER,
        GID_LETTER_ZELDA, TEXT_RANDOMIZER_CUSTOM_ITEM, 0x80, CHEST_ANIM_SHORT, ITEM_CATEGORY_LESSER, MOD_RANDOMIZER);
    itemTable[RG_NONE] =""")
change(rando + "randomizer.cpp", "    // Gameplay stats: Update the time the item was obtained", """    if (item == RG_AP_PARCEL) {
        // Complete the native location callback without granting a local inventory item.
        return Return_Item_Entry(giEntry, RG_NONE);
    }
    // Gameplay stats: Update the time the item was obtained""")
# Both the local queue and a remote delivery use the original effects for shop
# equipment, Epona, beans and heart pieces. Only a local pickup records a check.
delivery = "randomizer_item_delivery_hooks"
change(rando + delivery + ".h", "void RandomizerOnItemReceiveHandler(GetItemEntry receivedItemEntry);",
       "void RandomizerApplyReceivedItemEffects(GetItemEntry receivedItemEntry);\n"
       "void RandomizerOnItemReceiveHandler(GetItemEntry receivedItemEntry);")
path = root / (rando + delivery + ".cpp")
source = path.read_text(encoding="utf-8")
shared_effects = "void RandomizerApplyReceivedItemEffects(GetItemEntry receivedItemEntry) {"
if shared_effects not in source:
    handler = source.index("void RandomizerOnItemReceiveHandler(GetItemEntry receivedItemEntry) {")
    start = source.index("    if (receivedItemEntry.modIndex == MOD_NONE) {", handler)
    end = source.index("    if (loc->GetRandomizerCheck() == RC_SPIRIT_TEMPLE_SILVER_GAUNTLETS_CHEST", start)
    original = source[start:end].rstrip()
    for expected in ("RAND_INF_HAS_FOUND_GORON_TUNIC", "RG_MAGIC_BEAN_PACK", "EVENTCHKINF_EPONA_OBTAINED", "ITEM_HEART_PIECE"):
        if expected not in original:
            raise RuntimeError(f"Missing native item effect {expected}")
    path.write_text(source[:handler] + shared_effects + "\n" + original + "\n}\n\n" +
                    source[handler:start] + "    RandomizerApplyReceivedItemEffects(receivedItemEntry);\n\n" +
                    source[end:], encoding="utf-8")
change(rando + "option.h", "    Option() = default;", "    Option() = default;\n    uint8_t GetOptionDefault() const { return defaultOption; }")
change(rando + "SeedContext.h", "    void ParseSpoiler(const char* spoilerFileName);", """    void PrepareArchipelagoSlot(const nlohmann::json& data, const std::map<int64_t, RandomizerCheck>& locations);
    void ParseSpoiler(const char* spoilerFileName);""")
path = root / (rando + "SeedContext.cpp")
include = '#include "soh/Network/ZeldaArchipelago/PrepareSlot.inc"'
if include not in path.read_text(encoding="utf-8"):
    with path.open("a", encoding="utf-8") as stream:
        stream.write("\n" + include + "\n")

change("soh/host/item_randomizer_bridge.cpp", '#include "item_randomizer_bridge.h"', apheader + '#include "item_randomizer_bridge.h"')
change("soh/host/item_randomizer_bridge.cpp", 'extern "C" uint8_t Randomizer_GenerateRandomizer() {', '''extern "C" uint8_t Randomizer_GenerateRandomizer() {
    const int ap = SohAP_Prepare();
    if (ap >= 0) return static_cast<uint8_t>(ap);''')
change("src/code/z_sram.c", '#include "soh/Enhancements/randomizer/savefile.h"', apheader + '#include "soh/Enhancements/randomizer/savefile.h"')
change("src/code/z_sram.c", "        Randomizer_InitSaveFile();", "        SohAP_BindNewFile();\n        Randomizer_InitSaveFile();")
hooks = "soh/Enhancements/game-interactor/GameInteractor_Hooks.cpp"
change(hooks, '#include "GameInteractor_Hooks.h"', apheader + '#include "GameInteractor_Hooks.h"\n#include "variables.h"')
change(hooks, 'void GameInteractor_ExecuteOnGameFrameUpdate() {', 'void GameInteractor_ExecuteOnGameFrameUpdate() {\n    SohAP_Frame();')
change(hooks, 'void GameInteractor_ExecuteAfterSceneCommands(int16_t sceneNum) {', '''void GameInteractor_ExecuteAfterSceneCommands(int16_t sceneNum) {
    if (sceneNum == SCENE_CHAMBER_OF_THE_SAGES && gSaveContext.cutsceneIndex == 0xFFF2) {
        SohAP_Goal();
    }''')
change("CMakeLists.txt", "target_link_libraries(soh_core PRIVATE soh_settings)", """target_link_libraries(soh_core PRIVATE soh_settings)
if (WIN32)
    target_link_libraries(soh_core PRIVATE windowsapp)
    if (DEFINED ENV{ZELDA_AP_CPPWINRT})
        target_include_directories(soh_lib BEFORE PRIVATE "$ENV{ZELDA_AP_CPPWINRT}")
    endif()
    set_source_files_properties(soh/Network/ZeldaArchipelago/Session.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()""")
