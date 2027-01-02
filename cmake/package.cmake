# What a player gets (docs/native_builds.md): `cmake --install <build folder> --component game --prefix <folder>` lays the game out
# as it runs, the program and its installer with their shaders, data and licences. Nothing of the player's or of the original game
# is in it.
#
# On Windows DETIP_CRT_FOLDER names the folder of Visual C++'s redistributable DLLs (Microsoft.VC*.CRT), which go beside the
# program so that it starts on a PC without them. On a Mac everything goes into an app bundle, DeTiP.app, and so it does on iOS,
# where the bundle is one flat folder with the libraries in Frameworks (docs/native_ios.md).

set(DETIP_CRT_FOLDER "" CACHE PATH "Windows: the folder of the Visual C++ redistributable DLLs to put beside the packaged program")

string(REGEX MATCH "^[0-9.]*[0-9]" DETIP_BUNDLE_VERSION "${DETIP_VERSION}")  # Apple's systems take numbers alone
if(NOT DETIP_BUNDLE_VERSION)
    set(DETIP_BUNDLE_VERSION 0)
endif()

if(IOS)
    set(detip_programs DeTiP.app)
    set(detip_files DeTiP.app)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/../app/ios/Info.plist.in" "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" @ONLY)
    file(GLOB detip_icons "${CMAKE_CURRENT_LIST_DIR}/../app/ios/AppIcon*.png")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" ${detip_icons} DESTINATION DeTiP.app COMPONENT game)
    set(detip_libraries DeTiP.app/Frameworks)
    set(detip_beside "@executable_path/Frameworks")
elseif(APPLE)
    set(detip_programs DeTiP.app/Contents/MacOS)
    set(detip_files DeTiP.app/Contents/Resources)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/../app/mac/Info.plist.in" "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" DESTINATION DeTiP.app/Contents COMPONENT game)
    set(detip_beside "@executable_path")
elseif(LINUX)
    set(detip_programs .)
    set(detip_files .)
    set(detip_beside "$ORIGIN")
    set(detip_left_out PATTERN "*.msl" EXCLUDE)  # a Mac's shaders, in a folder of ready made ones
else()
    set(detip_programs .)
    set(detip_files .)
endif()
if(NOT detip_libraries)
    set(detip_libraries "${detip_programs}")
endif()
set(detip_packaged detip_native)
if(DETIP_PC_TOOLS)
    list(APPEND detip_packaged detip_install)
endif()
install(TARGETS detip_native_xma RUNTIME DESTINATION "${detip_libraries}" COMPONENT game LIBRARY DESTINATION "${detip_libraries}" COMPONENT game NAMELINK_SKIP)
# The libraries that come with the game are found beside the programs, never the system's.
set_target_properties(${detip_packaged} PROPERTIES INSTALL_RPATH "${detip_beside}")
install(TARGETS ${detip_packaged} RUNTIME DESTINATION "${detip_programs}" COMPONENT game)
install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/shaders" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/data" DESTINATION "${detip_files}" COMPONENT game PATTERN "SmokeTile*" EXCLUDE ${detip_left_out})

# FFmpeg's libraries, each under the one name the game asks for.
foreach(library IN LISTS DETIP_FFMPEG_LIBRARIES)
    get_filename_component(name "${library}" NAME)
    file(REAL_PATH "${library}" file)
    install(PROGRAMS "${file}" DESTINATION "${detip_programs}" COMPONENT game RENAME "${name}")
endforeach()
if(DETIP_FFMPEG_LIBRARIES)
    install(FILES "${DETIP_FFMPEG_FOLDER}/COPYING.LGPLv2.1" DESTINATION "${detip_files}/licences" COMPONENT game RENAME "ffmpeg COPYING.LGPLv2.1.txt")
endif()

# Each library's licence, named after it, and the notice of what is in it from others.
file(GLOB detip_licences "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/*/LICENSE*" "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/*/COPYING*" "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/*/NOTICE*")
foreach(licence IN LISTS detip_licences)
    get_filename_component(folder "${licence}" DIRECTORY)
    get_filename_component(library "${folder}" NAME)
    get_filename_component(name "${licence}" NAME)
    if(NOT library STREQUAL "dxc")  # it builds the shaders and is not in the package
        string(REGEX REPLACE "\\.(txt|md)$" "" name "${name}")
        install(FILES "${licence}" DESTINATION "${detip_files}/licences" COMPONENT game RENAME "${library} ${name}.txt")
    endif()
endforeach()

if(WIN32 AND DETIP_CRT_FOLDER)
    file(GLOB detip_crt "${DETIP_CRT_FOLDER}/msvcp140*.dll" "${DETIP_CRT_FOLDER}/vcruntime140*.dll")
    if(NOT detip_crt)
        message(FATAL_ERROR "DETIP_CRT_FOLDER (${DETIP_CRT_FOLDER}) holds no Visual C++ DLLs")
    endif()
    install(FILES ${detip_crt} DESTINATION . COMPONENT game)
endif()
