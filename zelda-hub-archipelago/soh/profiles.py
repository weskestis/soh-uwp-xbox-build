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
    if new in text: return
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
