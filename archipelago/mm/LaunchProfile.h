#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { MM_LEGACY, MM_NORMAL, MM_RANDOMIZER, MM_ARCHIPELAGO } MmLaunchMode;
int MmLaunch_Select(int argc, char** argv);
MmLaunchMode MmLaunch_Mode(void);
int MmLaunch_LocalRandomizer(int legacyEnabled);
void MmLaunch_ResetSession(void);
int MmLaunch_CanCreate(void);
void MmLaunch_RefreshFileSelect(void);
#ifdef __cplusplus
}
#endif
