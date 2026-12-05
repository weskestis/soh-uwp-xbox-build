#include "LaunchProfile.h"
#include <string.h>

static MmLaunchMode mode = MM_LEGACY;

int MmLaunch_Select(int argc, char** argv) {
    mode = MM_LEGACY;
    for (int i = 1; i < argc; ++i) {
        if (!argv[i] || strcmp(argv[i], "--zelda-profile") != 0) continue;
        if (mode != MM_LEGACY || ++i >= argc || !argv[i]) return 0;
        if (strcmp(argv[i], "mm-normal") == 0) mode = MM_NORMAL;
        else if (strcmp(argv[i], "mm-randomizer") == 0) mode = MM_RANDOMIZER;
        else if (strcmp(argv[i], "mm-archipelago") == 0) mode = MM_ARCHIPELAGO;
        else return 0;
    }
    return 1;
}
MmLaunchMode MmLaunch_Mode(void) { return mode; }
int MmLaunch_LocalRandomizer(int legacyEnabled) {
    return mode == MM_RANDOMIZER || (mode == MM_LEGACY && legacyEnabled);
}
