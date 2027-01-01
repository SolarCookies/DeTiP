# The movie decoder on Linux and on a Mac: the small FFmpeg scripts/ffmpeg.sh makes, in the folder DETIP_FFMPEG_FOLDER names
# (docs/native_builds.md). With it there is a target, detip_ffmpeg, and DETIP_FFMPEG_LIBRARIES lists the files that go with the
# game. Without it the game is built and skips its movies.

set(DETIP_FFMPEG_FOLDER "" CACHE PATH "Linux and Mac: the folder scripts/ffmpeg.sh made, for the movies")
set(DETIP_FFMPEG_LIBRARIES "")

if(DETIP_FFMPEG_FOLDER)
    add_library(detip_ffmpeg INTERFACE)
    target_include_directories(detip_ffmpeg SYSTEM INTERFACE "${DETIP_FFMPEG_FOLDER}/include")
    foreach(library avformat avcodec swresample avutil)
        # Of the names a library has, the one with its major version alone, which is the one programs ask for.
        file(GLOB found "${DETIP_FFMPEG_FOLDER}/lib/lib${library}.*")
        list(FILTER found INCLUDE REGEX "/lib${library}\\.(so\\.[0-9]+|[0-9]+\\.dylib)$")
        if(NOT found)
            message(FATAL_ERROR "DETIP_FFMPEG_FOLDER (${DETIP_FFMPEG_FOLDER}) holds no lib${library}: scripts/ffmpeg.sh makes it")
        endif()
        target_link_libraries(detip_ffmpeg INTERFACE "${found}")
        list(APPEND DETIP_FFMPEG_LIBRARIES "${found}")
    endforeach()
elseif(LINUX OR APPLE)
    message(STATUS "DETIP_FFMPEG_FOLDER is not set (scripts/ffmpeg.sh): the movies are skipped")
endif()
