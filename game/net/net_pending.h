#pragma once

// net, native: what the net module calls that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native. Signatures repeat the ones other pending headers
// already have, word for word.

#include <cstdint>

#include "game/net/net_types.h"
#include "platform/platform_win32.h"

namespace detip::native::live {

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30): the user's key in the session. (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// Whether the user group's slot of a user holds a user (the word at +16 of its 72 bytes from 0x82C4AC70). (As in
// asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);

// The local user group (the word at 0x82C4AC70 +4, -1 for none). Read inline. (As in cursor_pending.h.)
int32_t liveGetLocalUserGroup();

}  // namespace detip::native::live

namespace detip::native::ui {

// The index of the ui system's signed in user (MeUiSystemInst, 0x83DBD4C0 +0x2C). (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): the key made local, -1 (as a byte) when it is this box's. (As in
// actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::game {

// The game id pack (the game id workspace's instance at 0x83D28F24, gameIdMasterInit 82221D58 sets it up): a game id's
// four fields, the one at +3 first, then the id, the key and the one at +4.
net::netPackInst_s* gameIdGetPack();

}  // namespace detip::native::game

// ---------------------------------------------------------------------------------------------------------------------
// The movie player (net_deadreckoning.cpp)
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::audio {

// audioVolumeSetMute(mute) (stage 1 guest audioVolumeSetMute): the game's sound muted while a movie plays.
void audioVolumeSetMute(uint32_t mute);

// The audio settings' movie volume (the float at 0x82BF73EC +12). Read inline.
float audioSettingsGetMovieVolume();

}  // namespace detip::native::audio

namespace detip::native::video {

// The video settings (0x83A560A8): the back buffer's width (+180) and height (+184), and whether the output is
// widescreen (+328). Read inline.
int32_t videoSettingsGetWidth();
int32_t videoSettingsGetHeight();
uint32_t videoSettingsGetWidescreen();

}  // namespace detip::native::video

namespace detip::native::movie {

// meGetFileNameForMovie(tag) (stage 1 guest meGetFileNameForMovie): the file name of a movie's tag.
const char* meGetFileNameForMovie(const char* tag);

}  // namespace detip::native::movie
