# The cue engine (docs/native_audio.md 4.3): the part of the game's sound XACT did, on the platform mixer. It reads the
# installed sound project (content/audio) and plays its cues by token. X3DAudio (cue_x3d) is here too: fwaudio's 3D
# voices pan with it.

add_library(detip_native_cue STATIC
    cue_engine.cpp
    cue_engine.h
    cue_project.cpp
    cue_project.h
    cue_wave_reader.cpp
    cue_wave_reader.h
    cue_x3d.cpp
    cue_x3d.h
    cue_xact.h
)
target_link_libraries(detip_native_cue PUBLIC detip_native_options detip_native_platform PRIVATE detip_native_json)
