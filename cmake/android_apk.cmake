# The target detip_android_apk: `target`, a shared library, packed with the app's Java side (app/android), SDL's (thirdparty/
# SDL3/android-project), and the program's data and shaders into <build folder>/<target>.apk, signed with the key in
# DETIP_ANDROID_KEYSTORE (this PC's own unless it is given, made the first time), which installs on a device set up for development.
# A device takes a newer package over an older one only when both have the same key. No Gradle: the
# steps are the SDK's own tools, run by android_apk_build.cmake.
set(DETIP_ANDROID_KEYSTORE "${CMAKE_SOURCE_DIR}/out/native/android.keystore" CACHE FILEPATH "The key the Android package is signed with")
function(detip_android_apk target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "PACKAGE;VERSION_CODE;VERSION_NAME" "")
    file(GLOB build_tools "${DETIP_ANDROID_SDK}/build-tools/*")
    file(GLOB platforms "${DETIP_ANDROID_SDK}/platforms/android-*")
    if(NOT build_tools OR NOT platforms)
        message(FATAL_ERROR "The Android SDK in ${DETIP_ANDROID_SDK} has no build-tools or no platform")
    endif()
    list(SORT build_tools COMPARE NATURAL ORDER DESCENDING)
    list(SORT platforms COMPARE NATURAL ORDER DESCENDING)
    list(GET build_tools 0 build_tools)
    list(GET platforms 0 platform)
    # The Java kit: one kept in the SDK, else the environment's.
    file(GLOB jdks "${DETIP_ANDROID_SDK}/jdk/*" "${DETIP_ANDROID_SDK}/jdk")
    file(TO_CMAKE_PATH "$ENV{JAVA_HOME}" java_home)
    find_program(DETIP_JAVAC javac PATHS ${jdks} "${java_home}" PATH_SUFFIXES bin NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    if(NOT DETIP_JAVAC)
        message(FATAL_ERROR "The Android build needs a Java kit (JDK 17 or later): name its javac in DETIP_JAVAC")
    endif()
    cmake_path(GET DETIP_JAVAC PARENT_PATH java_bin)

    file(GLOB_RECURSE java_sources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/app/android/java/*.java" "${CMAKE_SOURCE_DIR}/thirdparty/SDL3/android-project/*.java")
    file(GLOB_RECURSE resources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/app/android/res/*")
    set(script "${CMAKE_SOURCE_DIR}/cmake/android_apk_build.cmake")
    set(manifest "${CMAKE_SOURCE_DIR}/app/android/AndroidManifest.xml")
    add_custom_target(detip_android_apk
        COMMAND "${CMAKE_COMMAND}" "-DLIBRARIES=$<TARGET_FILE:${target}>,$<TARGET_FILE:detip_native_xma>" "-DBIN=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}" "-DWORK=${CMAKE_BINARY_DIR}/apk" "-DAPK=${CMAKE_BINARY_DIR}/${target}.apk"
            "-DSOURCE=${CMAKE_SOURCE_DIR}" "-DBUILD_TOOLS=${build_tools}" "-DANDROID_JAR=${platform}/android.jar" "-DJAVA_BIN=${java_bin}" "-DSTRIP=${CMAKE_STRIP}" "-DABI=${ANDROID_ABI}"
            "-DPACKAGE=${arg_PACKAGE}" "-DVERSION_CODE=${arg_VERSION_CODE}" "-DVERSION_NAME=${arg_VERSION_NAME}" "-DKEYSTORE=${DETIP_ANDROID_KEYSTORE}" -P "${script}"
        DEPENDS "${script}" "${manifest}" ${java_sources} ${resources}
        COMMENT "Packing ${target}.apk"
        VERBATIM)
    add_dependencies(detip_android_apk ${target} detip_native_xma)
endfunction()
