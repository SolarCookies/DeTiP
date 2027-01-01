# The toolchain of the Switch homebrew build (docs/native_switch.md): devkitA64's GCC and libnx, used by the preset
# switch-release from an ordinary CMake and Ninja. devkitPro ships CMake files of its own, but they only run inside its msys
# shell; this one runs wherever the Windows build does.
#
# devkitPro is looked for in DETIP_DEVKITPRO, the environment's DEVKITPRO (its installer writes a path of the msys shell there,
# which is passed over), the folder of devkitPro's shell on the PATH, this project's
# drive, then the usual places.

set(CMAKE_SYSTEM_NAME NintendoSwitch)
set(CMAKE_SYSTEM_VERSION 1)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(NINTENDO_SWITCH TRUE)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES DETIP_DEVKITPRO)

if(NOT DETIP_DEVKITPRO)
    set(devkitpro_places)
    if(DEFINED ENV{DEVKITPRO})
        file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" place)
        list(APPEND devkitpro_places "${place}")
    endif()
    file(TO_CMAKE_PATH "$ENV{PATH}" on_path)
    foreach(place IN LISTS on_path)
        if(place MATCHES "^(.+)/msys2/usr/bin/?$" OR place MATCHES "^(.+)/tools/bin/?$")
            list(APPEND devkitpro_places "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    if(CMAKE_CURRENT_LIST_DIR MATCHES "^([A-Za-z]:)/")
        list(APPEND devkitpro_places "${CMAKE_MATCH_1}/devkitPro")
    endif()
    list(APPEND devkitpro_places "C:/devkitPro" "/opt/devkitpro")
    foreach(place IN LISTS devkitpro_places)
        if(EXISTS "${place}/libnx/include/switch.h")
            set(DETIP_DEVKITPRO "${place}")
            break()
        endif()
    endforeach()
endif()
if(NOT EXISTS "${DETIP_DEVKITPRO}/libnx/include/switch.h")
    message(FATAL_ERROR "The Switch build needs devkitPro with devkitA64, libnx, deko3d and uam (its package group switch-dev). Name its folder in DETIP_DEVKITPRO.")
endif()
set(DETIP_DEVKITPRO "${DETIP_DEVKITPRO}" CACHE PATH "The devkitPro folder")

if(CMAKE_HOST_WIN32)
    set(exe .exe)
endif()
set(devkita64 "${DETIP_DEVKITPRO}/devkitA64/bin/aarch64-none-elf-")
set(CMAKE_C_COMPILER "${devkita64}gcc${exe}")
set(CMAKE_CXX_COMPILER "${devkita64}g++${exe}")
set(CMAKE_ASM_COMPILER "${devkita64}gcc${exe}")
set(CMAKE_AR "${devkita64}gcc-ar${exe}" CACHE FILEPATH "")
set(CMAKE_RANLIB "${devkita64}gcc-ranlib${exe}" CACHE FILEPATH "")
set(CMAKE_FIND_ROOT_PATH "${DETIP_DEVKITPRO}/libnx" "${DETIP_DEVKITPRO}/portlibs/switch" "${DETIP_DEVKITPRO}/devkitA64/aarch64-none-elf")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# libnx's linker specs find its linker script through the environment's DEVKITPRO, so a copy naming the script's place is used.
set(DETIP_SWITCH_SPECS "${CMAKE_BINARY_DIR}/switch.specs")
file(READ "${DETIP_DEVKITPRO}/libnx/switch.specs" specs)
string(REPLACE "%:getenv(DEVKITPRO /libnx/switch.ld)" "${DETIP_DEVKITPRO}/libnx/switch.ld" specs "${specs}")
file(CONFIGURE OUTPUT "${DETIP_SWITCH_SPECS}" CONTENT "${specs}" @ONLY)

# -fno-omit-frame-pointer: the crash reports' call stacks (platform/platform_crash_switch.cpp).
# -fsigned-char: a plain char is signed on the Xbox 360 and Windows, which the game's code counts on.
# -fno-strict-aliasing: the game reads values through other types, as its compiler let it.
# -ffp-contract=off: this processor can multiply and add in one step, rounding once where the PC build rounds twice.
# -D_GNU_SOURCE: as g++ defines it on Linux; without it newlib hides its POSIX functions from strict C++.
# -Wno-unknown-pragmas: the sources' pragmas for clang.
set(switch_flags "-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -ftls-model=local-exec -fPIE -fsigned-char -fno-strict-aliasing -ffp-contract=off -fno-omit-frame-pointer -ffunction-sections -fdata-sections -D__SWITCH__ -D_GNU_SOURCE -Wno-unknown-pragmas")
set(CMAKE_C_FLAGS_INIT "${switch_flags}")
set(CMAKE_CXX_FLAGS_INIT "${switch_flags}")
set(CMAKE_ASM_FLAGS_INIT "${switch_flags} -x assembler-with-cpp")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-specs=${DETIP_SWITCH_SPECS} -fPIE -L${DETIP_DEVKITPRO}/libnx/lib -L${DETIP_DEVKITPRO}/portlibs/switch/lib")
