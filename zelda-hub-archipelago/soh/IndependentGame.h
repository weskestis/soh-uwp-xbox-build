#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int ZeldaProfile_Select(int argc, char** argv);
const char* ZeldaProfile_Name(void);
int ZeldaProfile_Master(void);
int ZeldaProfile_Randomizer(void);
int ZeldaProfile_Archipelago(void);
#ifdef __cplusplus
}
#include <filesystem>
#include <string>
#include <vector>
bool ZeldaProfile_SetRoomBinding(const std::string& identity);
const char* ZeldaProfile_ModFolder();
std::vector<std::filesystem::path> ZeldaProfile_ModFiles(const std::filesystem::path& shared, const std::filesystem::path& individual, bool (*allowed)(std::string));
std::filesystem::path ZeldaProfile_SaveDirectory(const std::filesystem::path& root);
void ZeldaProfile_ImportExistingFiles(const std::filesystem::path& root);
#endif
