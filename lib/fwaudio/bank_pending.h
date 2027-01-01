#pragma once

// bank_pending, native: what fwaudio's sound and wave banks call that has no native version yet.
//
// fwaudio's own functions are declared with the stage 1 symbol each stands for and move to their class's header once
// converted. What the banks ask of XACT is the cue engine's (cue_engine.h).

#include <cstdint>

#include "lib/fwaudio/fwaudio_std.h"
#include "platform/platform_win32.h"

namespace detip::native::fwaudio {

struct AudioSystem_c;
struct AudioSoundbank_c;
struct audioDatabaseCue_s;

// audiosystem.cpp
// AudioSystem_c::PrintError(self, format, ...): an error formatted, tagged "[AUDIO ERROR] " and handed to the game's
// message callback.
void AudioSystem_c__PrintError(AudioSystem_c* self, const char* format, ...);                                            // sub_82A4CA60
// AudioSystem_c::RegisterCueInfo(self, cue, bank, owner): an AudioCueInfo_c made for a cue of a sound bank from its
// record and entered in the cue map (the guest's operator new of 360 bytes and the constructor
// AudioCueInfo_c(audioDatabaseCue*, AudioSoundbank_c*, int), its last argument the owning project).
void AudioSystem_c__RegisterCueInfo_audioDatabaseCue(AudioSystem_c* self, const audioDatabaseCue_s* cue, AudioSoundbank_c* bank, uint32_t owner);  // sub_82A4E7B8 (AudioSystem_c__RegisterCueInfo_4)

}  // namespace detip::native::fwaudio

namespace detip::native::msstd {

// std::string::append(self, text, count): count characters of text appended (audiosystem.cpp). Returns self.
msString_s* std__basic_string_char__append_charPtr_uint(msString_s* self, const char* text, uint32_t count);  // sub_82A4BE00

}  // namespace detip::native::msstd

