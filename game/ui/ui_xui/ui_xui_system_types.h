#pragma once

// ui_xui_system, native: the structs of the xui system's own files (stage 1 ui_xui_system.cpp,
// ui_xui_system/ui_xui_system_wrapper.cpp and the shared video and loading scenes of ui_xui_common/ui_xui_common_shared):
// the head every asset descriptor shares, the shared video scene with its parameters, callback block and subtitles. The
// pip data the ui loads for a character (ui_xui_ds/ui_xui_ds_pip.cpp) has its own header, ui_xui_ds/ui_xui_ds_pip_types.h.
// The same fields and order as the guest; offsets in the comments are the guest's, checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// The head the scene, skin and font descriptors share (uiXuiSceneDesc_s, uiXuiFontDesc_s): what
// XuiSystem_c::_MeGetCorrectedAssetName and _MeGetURLAndFile read of any of them.
struct uiXuiAssetDesc_s {
  uint32_t kind;          // +0x000 kXuiDescScene, kXuiDescSkin or kXuiDescFont
  uint32_t package;       // +0x004
  char name[256];         // +0x008 the asset's name
  uint32_t unknown_108;   // +0x108
  uint32_t common;        // +0x10C a common asset, else a pinata one
};

static_assert(offsetof(uiXuiSceneDesc_s, package) == offsetof(uiXuiAssetDesc_s, package) && offsetof(uiXuiSceneDesc_s, common) == offsetof(uiXuiAssetDesc_s, common));
static_assert(offsetof(uiXuiFontDesc_s, package) == offsetof(uiXuiAssetDesc_s, package) && offsetof(uiXuiFontDesc_s, common) == offsetof(uiXuiAssetDesc_s, common));

// The head of a scene's or a font's descriptor.
inline const uiXuiAssetDesc_s* uiXuiAssetDescOf(const uiXuiSceneDesc_s* desc) {
  return reinterpret_cast<const uiXuiAssetDesc_s*>(desc);
}

inline const uiXuiAssetDesc_s* uiXuiAssetDescOf(const uiXuiFontDesc_s* desc) {
  return reinterpret_cast<const uiXuiAssetDesc_s*>(desc);
}

// ---------------------------------------------------------------------------------------------------------------------
// The shared video scene (CommonSharedVideo)
// ---------------------------------------------------------------------------------------------------------------------

// What the shared video calls when its video is first drawn (the opener's callback and argument); the callback block
// (uiSharedVideo_s, ui_xui_managers_types.h) keeps it, and the video player's status callback calls it when a playing
// video ends.
using sharedVideoCallbackFunc = uiSharedVideoStopFunc;

// The parameters a shared video scene is opened with (136 bytes, the init data of OpenScene): the video asset's name,
// then the callback called once the video is first drawn and its argument.
inline constexpr uint32_t kSharedVideoAidSize = 128;
struct sharedVideoParams_s {
  char aid[kSharedVideoAidSize];        // +0x00
  Fn<sharedVideoCallbackFunc> callback; // +0x80
  Ptr<void> argument;                   // +0x84
};

// sharedVideoAsset_s: the video asset a shared video opens (aid_misc_pinata_moviedescriptor_*), the data assetManOpen
// gives for it (docs/native_install.md 10.4, Misc as native records), the json's fields of the same names: the movie's
// name (128 bytes on the console), the subtitles' asset id (0 for none) and the video's own volume.
struct sharedVideoAsset_s {
  std::string movie;     // handed to the player
  uint8_t subtitles[8];  // the subtitles' asset id
  float volume;
};

// A subtitle (the json's entries[i], 64 bytes on the console): the tag of its text (60 bytes) and the video frame it
// shows at. The list ends at an entry without a frame or tag.
struct sharedVideoSubtitleEntry_s {
  std::string tag;
  uint32_t frame;
};

// sharedVideoSubtitleAsset_s: the subtitles asset (aid_misc_pinata_moviesubtitlelist_*), the data assetManOpen gives
// for it: the asset id of the text asset, then the entries.
struct sharedVideoSubtitleAsset_s {
  uint8_t textAid[8];
  std::vector<sharedVideoSubtitleEntry_s> entries;
};

// The subtitles a playing shared video shows (16 bytes from glMemAlloc).
struct sharedVideoSubtitles_s {
  Ptr<const sharedVideoSubtitleAsset_s> data;   // +0x00 the subtitles asset, open
  Ptr<const void> text;                         // +0x04 the text asset, open
  Ptr<const sharedVideoSubtitleEntry_s> entries;  // +0x08
  uint32_t count;                               // +0x0C
};

// CommonSharedVideo (652 bytes): the scene that plays a video with its subtitles, pausing the running scene around it.
struct CommonSharedVideo_s {
  uiXuiScene_s scene;                           // +0x000
  uint32_t scenePaused;                         // +0x1C8 the running scene was paused for the video
  uiXuiHandle videoElement;                     // +0x1CC the "Video" element
  Ptr<movie::moviePlayerWmv_s> player;          // +0x1D0
  uiSharedVideo_s callbacks;                    // +0x1D4 the block the player's two callbacks get
  uint32_t drawn;                               // +0x1E8 the first draw was made (or the video did not play)
  uint32_t playing;                             // +0x1EC
  sharedVideoParams_s params;                   // +0x1F0
  uiXuiHandle subtitlesLeft;                    // +0x278 "subtitlesLeft", used for language 11
  uiXuiHandle subtitlesCentre;                  // +0x27C "subtitlesCentre"
  Ptr<uiXuiHandle> subtitleElement;             // +0x280 one of the two
  Ptr<sharedVideoSubtitles_s> subtitles;        // +0x284 null without subtitles
  uint32_t subtitleNext;                        // +0x288 the next subtitle to show
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiXuiAssetDesc_s) == 0x110);
static_assert(sizeof(sharedVideoParams_s) == 136);
static_assert(sizeof(sharedVideoSubtitles_s) == 16);
static_assert(offsetof(CommonSharedVideo_s, scenePaused) == 456 && offsetof(CommonSharedVideo_s, player) == 464 && offsetof(CommonSharedVideo_s, callbacks) == 468);
static_assert(offsetof(CommonSharedVideo_s, drawn) == 488 && offsetof(CommonSharedVideo_s, params) == 496 && offsetof(CommonSharedVideo_s, subtitlesLeft) == 632);
static_assert(offsetof(CommonSharedVideo_s, subtitles) == 644 && sizeof(CommonSharedVideo_s) == 652);
#endif

}  // namespace detip::native::ui
