# What CMake has to know of the system named by cmake/switch.cmake: static libraries only, programs as .elf files (made into
# .nro files after linking), and libnx linked into everything.
set(CMAKE_EXECUTABLE_SUFFIX .elf)
set(CMAKE_STATIC_LIBRARY_PREFIX lib)
set(CMAKE_STATIC_LIBRARY_SUFFIX .a)
set(CMAKE_FIND_LIBRARY_PREFIXES lib)
set(CMAKE_FIND_LIBRARY_SUFFIXES .a)
set_property(GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS FALSE)
foreach(language C CXX)
    set(CMAKE_${language}_STANDARD_INCLUDE_DIRECTORIES "${DETIP_DEVKITPRO}/libnx/include")
    set(CMAKE_${language}_STANDARD_LIBRARIES "-lnx -lm")
endforeach()

# The target detip_switch_nro: `target` made into bin/<target>.nro, the one file the console's homebrew menu starts, with the
# name, author, version and picture (a 256 x 256 JPEG) the menu shows, and with the data and shaders the program reads packed
# inside (platform/platform_switch.h). The .elf stays beside it: the crash reports' addresses are read against it.
function(detip_switch_nro target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "NAME;AUTHOR;VERSION;ICON" "")
    set(tools "${DETIP_DEVKITPRO}/tools/bin")
    set(bin "$<TARGET_FILE_DIR:${target}>")
    set(nacp "${CMAKE_CURRENT_BINARY_DIR}/${target}.nacp")
    set(packed "${CMAKE_CURRENT_BINARY_DIR}/${target}_packed")
    add_custom_target(detip_switch_nro ALL
        COMMAND "${CMAKE_COMMAND}" "-DBIN=${bin}" "-DPACKED=${packed}" -P "${CMAKE_SOURCE_DIR}/cmake/switch_packed.cmake"
        COMMAND "${tools}/nacptool" --create "${arg_NAME}" "${arg_AUTHOR}" "${arg_VERSION}" "${nacp}"
        COMMAND "${tools}/elf2nro" "$<TARGET_FILE:${target}>" "${bin}/${target}.nro" "--icon=${arg_ICON}" "--nacp=${nacp}" "--romfsdir=${packed}"
        COMMENT "Packing ${target}.nro"
        VERBATIM)
    add_dependencies(detip_switch_nro ${target})
endfunction()
