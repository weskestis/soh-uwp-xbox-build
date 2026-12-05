"""Apply individual OoT and MQ launch policy after installing the native AP adapter."""
from pathlib import Path
import shutil
import sys

here = Path(__file__).resolve().parent
game = Path(sys.argv[1]).resolve() / "Shipwright/soh"
header = '#include "soh/Network/ZeldaArchipelago/IndependentGame.h"\n'
def replace(path, old, new):
    p=game/path
    text=p.read_text(encoding="utf-8")
    if old not in text and new in text: return
    if new in text and old in new: return
    if text.count(old)!=1: raise ValueError(f"Unexpected {path}: {old[:100]}")
    p.write_text(text.replace(old,new),encoding="utf-8")
for name in ("IndependentGame.h","IndependentGame.cpp"):
    shutil.copyfile(here/name,game/"soh/Network/ZeldaArchipelago"/name)
entry="src/code/core_entry.c"
replace(entry,"int Zelda3D_CoreRun(int argc, char* argv[]) {",header+"\nint Zelda3D_CoreRun(int argc, char* argv[]) {\n    if (!ZeldaProfile_Select(argc, argv)) return 78;")
otr="soh/OTRGlobals.cpp"
replace(otr,"void OTRGlobals::Initialize() {",header+"\nvoid OTRGlobals::Initialize() {")
replace(otr,"if (std::filesystem::exists(mqPath)) {","if (ZeldaProfile_Master() && std::filesystem::exists(mqPath)) {")
replace(otr,"if (std::filesystem::exists(ootPath)) {","if (!ZeldaProfile_Master() && std::filesystem::exists(ootPath)) {")
select="src/overlays/gamestates/ovl_file_choose/z_file_choose.c"
replace(select,"#define MIN_QUEST (ResourceMgr_GameHasOriginal() ? QUEST_NORMAL : QUEST_MASTER)\n#define MAX_QUEST QUEST_BOSSRUSH",header+"#define MIN_QUEST (ZeldaProfile_Randomizer() ? QUEST_RANDOMIZER : (ZeldaProfile_Master() ? QUEST_MASTER : QUEST_NORMAL))\n#define MAX_QUEST MIN_QUEST")
# The quest menu is still the transition into Name Entry or native Randomizer Setup.
# A locked choice must not permit cycling to an unrelated mode.
menu_file = game / select
menu = menu_file.read_text(encoding="utf-8")
start = menu.index("    FileChoose_UpdateRandomizer();", menu.index("void FileChoose_UpdateQuestMenu(GameState* thisx) {"))
end = menu.index("    if (CHECK_BTN_ALL(input->press.button, BTN_A))", start)
menu = menu[:start] + "    FileChoose_UpdateRandomizer();\n    this->questType[this->buttonIndex] = MIN_QUEST;\n\n" + menu[end:]
menu_file.write_text(menu,encoding="utf-8")
save="soh/SaveManager.cpp"
replace(save,"std::filesystem::path SaveManager::GetFileName(int fileNum) {",header+"\nstd::filesystem::path SaveManager::GetFileName(int fileNum) {")
for ext in ("sav","temp"):
    old='return sSavePath / ("file" + std::to_string(fileNum + 1) + ".'+ext+'");'
    replace(save,old,old.replace("return sSavePath /","return ZeldaProfile_SaveDirectory(sSavePath) /"))
replace(save, "    // If there is a lingering unversioned save, convert it", "    ZeldaProfile_ImportExistingFiles(sSavePath);\n\n    // If there is a lingering unversioned save, convert it")
# Leave an unversioned binary in place. The old importer rewrites it and has no
# per-profile metadata to decide which game's save it should create.
replace(save,"if (std::filesystem::exists(sOldSavePath)) {","if (!ZeldaProfile_Name()[0] && std::filesystem::exists(sOldSavePath)) {")
ap="soh/Network/ZeldaArchipelago/SohAP.cpp"
replace(ap,'#include "SohAP.h"',header+'#include "SohAP.h"')
replace(ap,'extern "C" int SohAP_Prepare() {','extern "C" int SohAP_Prepare() {\n    if (!ZeldaProfile_Archipelago()) return -1;')
replace(ap,'if (!room.enabled()) return -1;','if (!room.enabled()) { Notify("Choose an Archipelago room in Zelda Multiworld first."); return 0; }')
replace(ap,'extern "C" void SohAP_Frame() {','extern "C" void SohAP_Frame() {\n    if (!ZeldaProfile_Archipelago()) return;')
replace(ap,'extern "C" void SohAP_BindNewFile() {','extern "C" void SohAP_BindNewFile() {\n    if (!ZeldaProfile_Archipelago()) return;')
replace(ap,'extern "C" void SohAP_Goal() {','extern "C" void SohAP_Goal() {\n    if (!ZeldaProfile_Archipelago()) return;')

bridge="soh/host/item_randomizer_bridge.cpp"
replace(bridge, '#include "soh/Network/ZeldaArchipelago/SohAP.h"',header+'#include "soh/Network/ZeldaArchipelago/SohAP.h"')
replace(bridge,'extern "C" uint8_t Randomizer_IsSpoilerLoaded() {','extern "C" uint8_t Randomizer_IsSpoilerLoaded() {\n    if (ZeldaProfile_Archipelago()) return 0;')
replace(bridge,'extern "C" uint8_t Randomizer_IsSeedGenerated() {','extern "C" uint8_t Randomizer_IsSeedGenerated() {\n    if (ZeldaProfile_Archipelago()) return SohAP_PreparedForNewSave();')
replace("soh/Network/ZeldaArchipelago/SohAP.h", "int SohAP_Prepare(void);", "int SohAP_Prepare(void);\nint SohAP_PreparedForNewSave(void);")
replace(ap, 'extern "C" void SohAP_BindNewFile() {', 'extern "C" int SohAP_PreparedForNewSave() {\n    const auto ctx = Rando::Context::GetInstance();\n    return !pendingBinding.empty() && ctx->IsSeedGenerated() && ctx->GetSeedString() == pendingBinding;\n}\n\nextern "C" void SohAP_BindNewFile() {')
# A trusted title host has already selected the game. The old in-core chooser
# would otherwise wait indefinitely for a document the standalone app removed.
replace("src/zelda3d/launcher/zelda3d_launcher.cpp",
        '    const char* e = ShipGetEnvironmentVariable("ZELDA3D_LAUNCHER");\n    return !(e != nullptr && e[0] == \'0\');',
        '    return 0;')
launcher = game / "src/zelda3d/launcher/zelda3d_launcher.cpp"
source = launcher.read_text(encoding="utf-8")
start = source.index("int Zelda3D_LaunchMM(void) {")
end = source.index("\n}",start) + 2
launcher.write_text(source[:start] + "int Zelda3D_LaunchMM(void) { return 0; }" + source[end:],encoding="utf-8")

# Profile-specific mods are loaded via the same native archive manager as shared
# mods, after applying the stored priority order for this title.
mods = "soh/Enhancements/mod_menu.cpp"
replace(mods, '#include "mod_menu.h"', header+'#include "mod_menu.h"')
replace(mods, '#define CVAR_ENABLED_MODS_NAME CVAR_SETTING("EnabledMods")',
        '#define CVAR_ENABLED_MODS_NAME (ZeldaProfile_Master() ? CVAR_SETTING("EnabledModsMQ") : CVAR_SETTING("EnabledModsOoT"))')
replace(mods, '#define CVAR_ENABLED_MODS_DEFAULT ""',
        '#define CVAR_ENABLED_MODS_DEFAULT CVarGetString(CVAR_SETTING("EnabledMods"), "")')
modFile = game / mods
source = modFile.read_text(encoding="utf-8")
start = source.index('    std::string modsPath = ', source.index("void UpdateModFiles("))
end = source.index('\n}',start)
source = source[:start]+'''    const auto shared = Ship::Context::LocateFileAcrossAppDirs("mods", kSohAppShortName);
    const auto individual = Ship::Context::GetPathRelativeToAppDirectory(ZeldaProfile_ModFolder(), kSohAppShortName);
    const auto discovered = ZeldaProfile_ModFiles(shared, individual, IsValidExtension);
    for (const auto& path : discovered) {
        const auto name = path.stem().generic_string();
        filePaths[name] = path;
        if (std::find(enabledModFiles.begin(), enabledModFiles.end(), name) == enabledModFiles.end()) {
            enabledModFiles.push_back(name);
            changed = true;
        }
    }
    if (init) {
        for (auto it = enabledModFiles.begin(); it != enabledModFiles.end();) {
            auto file = filePaths.find(*it);
            if (file == filePaths.end()) {
                it = enabledModFiles.erase(it);
                changed = true;
            } else {
                GetArchiveManager()->AddArchive(file->second.generic_string());
                ++it;
            }
        }
    }
    if (changed) SetEnabledModsCVarValue();'''+source[end:]
modFile.write_text(source, encoding="utf-8")
moddir = "soh/host/mod_directory.cpp"
replace(moddir, '#include "mod_directory.h"', header+'#include "mod_directory.h"')
replace(moddir,'        std::string modsPath = ','        std::filesystem::create_directories(Ship::Context::GetPathRelativeToAppDirectory(ZeldaProfile_ModFolder(), kSohAppShortName));\n        std::string modsPath = ')

# First successful AP authentication activates exactly that room's three save slots.
# This happens while the user is still in file select, including on a slow network.
replace("soh/SaveManager.h", "    void SaveGlobal();", "    void SaveGlobal();\n    void RefreshProfileFiles();")
replace(save, "    // Load files to initialize metadata\n", '''    RefreshProfileFiles();
    saveBlock = nlohmann::json::object();
    OTRGlobals::Instance->gRandoContext->ClearItemLocations();
}

void SaveManager::RefreshProfileFiles() {
    const auto root = std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory("Save"));
    ZeldaProfile_ImportExistingFiles(root);
    fileMetaInfo = {};
    // Load files to initialize metadata
''')
replace(save, "    saveBlock = nlohmann::json::object();\n    OTRGlobals::Instance->gRandoContext->ClearItemLocations();\n}\n\nvoid SaveManager::StartupCheckAndInitMeta",
        "}\n\nvoid SaveManager::StartupCheckAndInitMeta")
replace(save, "    ZeldaProfile_ImportExistingFiles(sSavePath);\n", "    // Profile imports are performed with the file-select metadata refresh.\n")
replace("soh/SaveManager.h","    u8 randoSave;","    u8 randoSave;\n    char apBinding[1024];")
replace(save,"    fileMetaInfo[fileNum].randoSave = isRando;",
        '    SohUtils::CopyStringToCharArray(fileMetaInfo[fileNum].apBinding, baseBlock.value("apBinding", std::string()), sizeof(fileMetaInfo[fileNum].apBinding));\n    fileMetaInfo[fileNum].randoSave = isRando;')
replace(save,"    fileMetaInfo[fileNum].randoSave = IS_RANDO;",
        '    SohUtils::CopyStringToCharArray(fileMetaInfo[fileNum].apBinding, gSaveContext.ship.apBinding, sizeof(fileMetaInfo[fileNum].apBinding));\n    fileMetaInfo[fileNum].randoSave = IS_RANDO;')
replace("soh/Network/ZeldaArchipelago/SohAP.h", "int SohAP_PreparedForNewSave(void);","int SohAP_PreparedForNewSave(void);\nvoid SohAP_PollFileSelect(void);\nint SohAP_SaveMatches(const char* identity);")
replace(ap, '#include "SohAP.h"', '#include "soh/SaveManager.h"\n#include "SohAP.h"')
replace(ap,'extern "C" int SohAP_Prepare() {','''extern "C" void SohAP_PollFileSelect() {
    if (!ZeldaProfile_Archipelago()) return;
    auto& room = GameSession();
    room.poll();
    if (room.ready() && ZeldaProfile_SetRoomBinding(room.binding())) SaveManager::Instance->RefreshProfileFiles();
}
extern "C" int SohAP_SaveMatches(const char* identity) {
    if (!ZeldaProfile_Archipelago()) return identity && !identity[0];
    auto& room = GameSession();
    return identity && identity[0] && room.ready() && room.binding() == identity;
}

extern "C" int SohAP_Prepare() {''')
replace(select,'static int FileChoose_IsSaveCompatible(const SaveFileMetaInfo* restrict meta) {',
        '#include "soh/Network/ZeldaArchipelago/SohAP.h"\n\nstatic int FileChoose_IsSaveCompatible(const SaveFileMetaInfo* restrict meta) {\n    if (meta->valid && (meta->randoSave != ZeldaProfile_Randomizer() || !SohAP_SaveMatches(meta->apBinding))) return false;')
replace(select,'void FileChoose_Main(GameState* thisx) {','void FileChoose_Main(GameState* thisx) {\n    SohAP_PollFileSelect();')
# Validate the game's own version record as well as the filename. A mislabeled
# archive must not silently start the other title or select its dungeon layout.
replace(otr, '\n}\n\nOTRGlobals::~OTRGlobals() {', '''
    if ((ZeldaProfile_Master() && (!hasMasterQuest || hasOriginal)) ||
        (!ZeldaProfile_Master() && (!hasOriginal || hasMasterQuest))) {
        throw Zelda3D::CoreBootError(ZeldaProfile_Master()
            ? "oot-mq.o2r must contain a Master Quest game archive"
            : "oot.o2r must contain an original Ocarina of Time game archive");
    }
}

OTRGlobals::~OTRGlobals() {''')
