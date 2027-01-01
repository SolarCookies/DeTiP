# The toolchain of the Android build (docs/native_android.md): the NDK's clang for 64 bit ARM, used by the preset
# android-release. It finds the Android SDK and hands over to the NDK's own toolchain file.
#
# The SDK is looked for in DETIP_ANDROID_SDK, the environment's ANDROID_HOME and ANDROID_SDK_ROOT (passed over when they name
# a folder that is not there), Android Studio's usual place, then the folder AndroidSDK of each drive. Of the NDKs in it the
# newest is taken.

if(NOT DETIP_ANDROID_SDK)
    set(sdk_places)
    foreach(variable ANDROID_HOME ANDROID_SDK_ROOT)
        if(DEFINED ENV{${variable}})
            file(TO_CMAKE_PATH "$ENV{${variable}}" place)
            list(APPEND sdk_places "${place}")
        endif()
    endforeach()
    if(DEFINED ENV{LOCALAPPDATA})
        file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}/Android/Sdk" place)
        list(APPEND sdk_places "${place}")
    endif()
    foreach(drive C D E F G H U)
        list(APPEND sdk_places "${drive}:/AndroidSDK")
    endforeach()
    foreach(place IN LISTS sdk_places)
        if(IS_DIRECTORY "${place}/ndk" AND IS_DIRECTORY "${place}/platforms")
            set(DETIP_ANDROID_SDK "${place}")
            break()
        endif()
    endforeach()
endif()
file(GLOB ndks "${DETIP_ANDROID_SDK}/ndk/*/build/cmake/android.toolchain.cmake")
if(NOT DETIP_ANDROID_SDK OR NOT ndks)
    message(FATAL_ERROR "The Android build needs the Android SDK with its NDK, a platform and the build tools. Name its folder in DETIP_ANDROID_SDK.")
endif()
set(DETIP_ANDROID_SDK "${DETIP_ANDROID_SDK}" CACHE PATH "The Android SDK's folder")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES DETIP_ANDROID_SDK)
list(SORT ndks COMPARE NATURAL ORDER DESCENDING)
list(GET ndks 0 ndk)

set(ANDROID_ABI arm64-v8a)
set(ANDROID_PLATFORM android-29)  # Android 10, the first whose 64 bit devices all have Vulkan 1.1
set(ANDROID_STL c++_static)
include("${ndk}")
