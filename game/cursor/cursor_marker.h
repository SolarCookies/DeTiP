#pragma once

// cursor_marker, native (stage 2): the functions of the cursor's marker (stage 1 game/cursor/cursor_marker.cpp), so
// other native modules call them directly. The marker's other parts declare theirs in headers beside their files:
// cursor_marker/cursor_marker_crate.h, cursor_marker_message.h, cursor_marker_netsync.h and cursor_marker_shop.h; the
// field accessors other modules declared before the marker was native are in cursor_marker_access.h.
//
// Where the cursor's pending headers declared a marker function first, the signature here is theirs word for word.
// Functions that stage 1 passes a pointer as a word to (the player and the place callback of an item to place) take
// typed pointers here; overloads with the older word signatures forward to them (cursor_marker_place.cpp).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::cursor {

// cursor_marker_token.cpp: the tokens, their targets, carrying and the small queries.
uint32_t cursorMarkerShopCheckout(cursorMarker_s* marker);
void mePlaySoundEffect(const char* cue);
void cursorMarkerSetPosRot(cursorMarker_s* marker, const ml::mlVec* pos, const ml::mlRot_s* rot);
uint32_t cursorMarkerRefocus(cursorMarker_s* marker);
void cursorMarkerSyncTarget(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void cursorMarkerMoveCursorToCarrier(cursorMarker_s* marker);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);
uint32_t cursorMarker_meSetActiveTokenTarget(cursorMarker_s* marker, avatar::avatarInst_s* target);
uint32_t cursorMarker_meSelectTargetEx(cursorMarker_s* marker, int32_t mode, uint32_t argument);
void cursorMarkerBuySquibsOfFertiliserFromShop(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t price);
void cursorMarkerDrop(cursorMarker_s* marker, uint32_t release);
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);
uint32_t cursorMarker_meShouldSendMoveOutOfWayMessageCandidate(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker);
void cursorMarkerCloseStarMenu(cursorMarker_s* marker);
void _cursorMarkerDropCrateAvatar(cursorMarker_s* marker, avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar);
void cursorMarkerTickBlockedPlacementColours(cursorMarker_s* marker);
void cursorMarker_meInitAccessory(cursorMarker_s* marker, int32_t tag, uint32_t amount, uint32_t a, int32_t value);
void cursorMarker_meCreateTokenAvatar(cursorMarker_s* marker, app::appScene_s* scene, Ptr<avatar::avatarInst_s>* out, int32_t tag, const cursorMarkerDesc_s* desc);
void cursorMarkerEndOfScene(cursorMarker_s* marker);
uint32_t cursorMarker_meSetTarget(cursorMarker_s* marker, avatar::avatarInst_s* target);
void cursorMarkerOpenRings(cursorMarker_s* marker, float size, bool start);  // native only: round a place, no target of the game's
void cursorMarkerCloseRings(cursorMarker_s* marker);                         // native only
void cursorMarkerHide(cursorMarker_s* marker, uint32_t hide, uint32_t effects, uint32_t keepWithTool);
void cursorMarker_meDrawAccessory(cursorMarker_s* marker);
void cursorMarker_meDrawCrate(cursorMarker_s* marker);
void cursorMarkerInitShopDisplayBox(cursorMarker_s* marker);
void cursorMarkerInitCrateDisplayBox(cursorMarker_s* marker);
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);
float _cursorMarkerGetPickingUpOffset(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void _cursorMarkerSetCarrySurfaceFlags(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t fallback);
uint32_t cursorMarkerGetEverythingBrentNeedsForCursorDeflection(cursorMarker_s* marker, ml::mlVec* pos, ml::mlVec* dest, float* size, float* carrySize);
void cursorMarkerSetAppearance(cursorMarker_s* marker, const cursorAppearance_s* appearance, uint32_t load);
void cursorMarkerMove(cursorMarker_s* marker, const ml::mlVec* dest, const ml::mlRot_s* rot, ml::mlVec* outDest, ml::mlRot_s* outRot, uint32_t moved);
uint32_t cursorMarker_meSetTargetAccessory(cursorMarker_s* marker, avatar::avatarInst_s* target, avatar::avatarInst_s* previous);
uint32_t _cursorMarkerSelectTarget(cursorMarker_s* marker);
void cursorMarkerCarry(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c);
void cursorMarkerAdjustAvatarColourAndTransparency(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
// The reach of one of the marker's two tokens (0 or 1): its cursor ring's current size (the token's +4148), which a coin
// on the ground compares with its collect distance. Read inline on the guest.
float cursorMarkerGetTokenReach(const cursorMarker_s* marker, uint32_t token);

// cursor_marker_place.cpp: the item to place, the delivered crate, planting, the path object and directing.
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t tag, uint32_t argument, int32_t cost, uint32_t mode, uint32_t ownSurface, uint32_t count, cursorMarkerPlaceFunc callback);
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, cursorMarkerPlaceFunc callback);
avatar::avatarInst_s* cursorMarker_meEnterPlaceItemModeAfterBundlesLoaded(cursorMarker_s* marker);
void cursorMarkerDeliverCrateFromPostOffice(cursorMarker_s* marker, void* owner, player::playerInst_s* player, uint32_t extra);
void cursorMarkerPlantAvatar(cursorMarker_s* marker, avatar::avatarInst_s* avatar, avatar::avatarInst_s* target, uint32_t place);
uint32_t cursorMarkerTargetChange(cursorMarker_s* marker, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* refill);
void cursorMarker_meSendMoveOutOfWayMessageToAllUnderneath(cursorMarker_s* marker, avatar::avatarInst_s* carried);
void cursorMarkerPickedUpAffectAStar(cursorMarker_s* marker, avatar::avatarInst_s* carried, uint32_t flagged, uint32_t on);
void cursorMarkerDropDeliveredCrate(cursorMarker_s* marker);
uint32_t _cursorMarkerDirectTowardsTarget(cursorMarker_s* marker);
void cursorMarkerHandleProcessingReply(cursorMarker_s* marker, uint32_t granted);

// cursor_marker_mode.cpp: the mode change.
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// cursor_marker_tick.cpp: the tick, and the marker made and taken apart.
void cursorMarkerTick(cursorMarker_s* marker);
void cursorMarkerInit(Ptr<cursorMarker_s>* holder, cursorInst_s* cursor, app::appScene_s* scene, const char* params);
void cursorMarkerKill(Ptr<cursorMarker_s>* holder);

}  // namespace detip::native::cursor
