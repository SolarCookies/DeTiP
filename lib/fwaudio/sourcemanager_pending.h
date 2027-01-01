#pragma once

// sourcemanager_pending, native: what the sound source manager calls that has no native version yet and no other
// header of the folder declares. Each declaration carries the stage 1 symbol (or the guest field or byte) it stands for
// and moves to its owner's header once that is converted; the types are forward declared (fwaudio_pending.h,
// source_types.h) and never defined here.

#include <cstdint>

#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

// audiosystem.cpp
// AudioSystem_c::GetGlobalWorkspace(self), its vtable's slot 0x30: the global workspace's id (+0x114).
int32_t AudioSystem_c__GetGlobalWorkspace(AudioSystem_c* self);  // sub_82A4DC88

// audiocueinfo.cpp: AudioCueInfo_c's word at +0x98, -1 for a cue whose sounds are not entered in the priority lists
// (the sound source manager's "instance limit"; audiocueinfo.cpp's constructors fill it from the database's priority,
// 255 becoming -1).
int32_t AudioCueInfo_c__InstanceLimit(const AudioCueInfo_c* self);  // +0x98

// fwaudio's debug switches the manager reads: bytes of the XEX.
bool AudioDebugSoundsDisabled();         // 0x82C11173: no sources or sounds are made while set
bool AudioDebugShowSourceCounts();       // 0x82C11168: DisplayDebugInfo's source and sound counts
bool AudioDebugShowTransferInfo();       // 0x82C11170: TransferSound's warning for a sound no longer playing

}  // namespace detip::native::fwaudio
