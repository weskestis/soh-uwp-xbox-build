"""Apply the native MM Archipelago overlay to the pinned original-game Fusion checkout."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
FUSION = "8d296f52b48795363fc1ab899cbd7ed694865ba8"
UPSTREAM = "6b8e5e9ad4914a06371d2da41cebbf106b885cba"
MAPPING = ("ArchipelagoMapping.cpp", "ArchipelagoMapping.h", "ArchipelagoSlotData.cpp", "ArchipelagoSlotData.h")


def git(root, *args, text=True):
    return subprocess.check_output(["git", "-C", str(root), *args], text=text)


def install(fusion, upstream):
    if git(fusion, "rev-parse", "HEAD").strip() != FUSION:
        raise ValueError("Unsupported MM Fusion source revision")
    if git(upstream, "rev-parse", "HEAD").strip() != UPSTREAM:
        raise ValueError("Unsupported 2Ship Archipelago source revision")
    target = fusion / "2ship/2s2h/Network/Archipelago"
    target.mkdir(parents=True, exist_ok=True)
    subprocess.run(["git", "-C", str(fusion), "apply", "--recount", "--check", str(HERE/"fusion-rando.patch")],check=True)
    subprocess.run(["git", "-C", str(fusion), "apply", "--recount", str(HERE/"fusion-rando.patch")],check=True)
    subprocess.run(["git", "-C", str(fusion), "apply", "--check", str(HERE/"launch-profile.patch")],check=True)
    subprocess.run(["git", "-C", str(fusion), "apply", str(HERE/"launch-profile.patch")],check=True)
    for name in MAPPING:
        (target/name).write_bytes(git(upstream, "show", f"{UPSTREAM}:mm/2s2h/Network/Archipelago/{name}", text=False))
    for name in ("Session.h","Session.cpp","Protocol.h","SoloRoom.h"):
        shutil.copy2(HERE.parent/"native"/name, target/name)
    for name in ("Gameplay.cpp","ShopAndMapSlots.inc","LaunchProfile.h","LaunchProfile.c","ProfileSaves.h"):
        shutil.copy2(HERE/name, target/name)
    # mm_lib already globs 2s2h recursively. Both C and C++ see the same
    # persistent item enum and extended save layout.
    with (fusion/"2ship/CMakeLists.txt").open("a", encoding="utf-8") as out:
        out.write("""
if(ZELDA3D_UWP_CORE)
    target_compile_definitions(mm_settings INTERFACE ENABLE_ARCHIPELAGO NOMINMAX)
    # Keep the Store target and import libraries pinned to 19041. Its bundled
    # projection predates standard C++20 coroutines, so use newer headers only.
    file(GLOB sdk_projections LIST_DIRECTORIES true
        "C:/Program Files (x86)/Windows Kits/10/Include/10.0.*/cppwinrt")
    list(SORT sdk_projections COMPARE NATURAL ORDER DESCENDING)
    set(ap_projection "")
    foreach(candidate IN LISTS sdk_projections)
        get_filename_component(sdk_dir "${candidate}" DIRECTORY)
        get_filename_component(sdk_version "${sdk_dir}" NAME)
        if(sdk_version VERSION_GREATER_EQUAL "10.0.22621.0" AND
           EXISTS "${candidate}/winrt/base.h")
            set(ap_projection "${candidate}")
            break()
        endif()
    endforeach()
    if(NOT ap_projection)
        message(FATAL_ERROR "Install Windows SDK 22621+ C++/WinRT headers alongside SDK 19041")
    endif()
    message(STATUS "Archipelago C++/WinRT headers: ${ap_projection}")
    target_include_directories(mm_lib BEFORE PRIVATE "${ap_projection}")
    set_property(SOURCE "2s2h/Network/Archipelago/Session.cpp" APPEND PROPERTY COMPILE_OPTIONS /std:c++20)

    set_source_files_properties("2s2h/Network/Archipelago/Session.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(mm_core PRIVATE WindowsApp.lib)
endif()
""")
    return hashlib.sha256((target/"ArchipelagoMapping.cpp").read_bytes()).hexdigest()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fusion",type=Path)
    parser.add_argument("upstream",type=Path)
    args = parser.parse_args()
    print("MM gameplay overlay installed; mapping SHA-256", install(args.fusion.resolve(),args.upstream.resolve()))
