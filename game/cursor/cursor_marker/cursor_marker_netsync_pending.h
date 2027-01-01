#pragma once

// cursor_marker_netsync, native: what the marker's net sync calls that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. Signatures repeat the ones
// other pending headers already have, word for word (the header each is copied from is named).
//
// It is included beside game/cursor/cursor_netsync_pending.h (the net packs and live sessions in platform::online, the
// game id patch ups and avatarPosGet), whose declarations the marker's net sync uses as they are; like that header it
// must not be included beside game/avatar/avatar_pending.h.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveSessionInstIsUserLocal(uint32_t sessionKey, uint32_t userKey);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The yaw pack of the maths library's net code (0x83D3CAB4 + 16). Read inline. (As in avatar_pending.h.)
netPackInst_s* mlNetRotGetYawPack();

// The common avatar packs' first (0x83D3CB08, an avatar with its position: the game id, then the position): the bit
// its position entry starts at (the entries' +64) and its bits (the word at 0x83D3CB10). Read inline.
netPackInst_s* netPackCommonGetAvatarPosPack();

// A session's word at +484 (set on the box that hosts it). Read inline. (As in avatar_pending.h.)
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionSendMessage(a, group, target, b, id, kind, c, buffer, size) (sub_822340F8): a message sent to the session.
// (As in diggablesurface_pending.h, which declares it in namespace live.)
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t target, uint32_t b, uint32_t id, uint32_t kind, uint32_t c, const void* buffer, uint32_t size);

// A live user's box key (the signed byte at +56104 of the user a message handler is given). Read inline. (As in
// ui_xui_ingame_competition_lobby_pending.h, which declares it in namespace live.)
int8_t liveSessionUserGetBoxKey(const liveSessionUser_s* user);

// The marker's own pack entries, constant data of the original (netPackEntry_s, 52 bytes each): the first pack's 3
// (0x82BDA580), the mode pack's one (0x82BDA284) and the word pack's one (0x82BDA54C).
enum class netPackMarkerEntries : uint32_t {
  kMain,
  kMode,
  kWord,
};

netPackEntry_s* netPackGetMarkerEntries(netPackMarkerEntries table);

}  // namespace detip::native::platform::online

namespace detip::native::pinataobj {

// pinataobjSetInteractionPossible(avatar, possible) (sub_82523790). (As in entity_avatar_pinata_crate_pending.h.)
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in
// entity_avatar_pinata_crate_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataavatar {

// The pinata avatar's target group handle (pinataavatarInst_s +0x960, a scenePinataTargetHandle_s). Read inline. (As
// in entity_avatar_pinata_home_pending.h.)
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::cursor {

// The shop lists (0x83DC1FA8, a dsList2_s of 20 bytes per shop player) of the marker's shop checkout. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h; stage 1 cursor_marker_shop.cpp owns the data.)
ds::dsList2_s* cursorMarkerShopGetList(int32_t shop);

}  // namespace detip::native::cursor
