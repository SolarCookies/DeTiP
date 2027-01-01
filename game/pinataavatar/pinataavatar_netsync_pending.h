#pragma once

// pinataavatar net sync, native: what the pinata avatar's net sync files call that has no native version yet, or whose
// native header they cannot include. Declared only, with the guest symbol each stands for; the signatures repeat other
// pending headers word for word.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

namespace netsync {

struct avatarNetSyncScene_s;  // a scene's record of creates put off (game/avatar)

}  // namespace netsync

}  // namespace detip::native::avatar

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::obj {

struct gameIdComplete_s;
struct objNetSyncCreateParams_s;

}  // namespace detip::native::obj

namespace detip::native::pinataavatar {

// pinataavatarImpactSetHitPointsFromLive(avatar, hitPoints, successionTimer) (sub_82512C48, stage 1
// pinataavatar_impact.cpp): the hit points another box sent, the default for a negative count.
void pinataavatarImpactSetHitPointsFromLive(avatar::avatarInst_s* avatar, uint32_t hitPoints, float successionTimer);

}  // namespace detip::native::pinataavatar

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists,
// dropped. (As in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::live {

// Whether the user group's slot of a user holds a user (the word at 0x82C4AC80 + user * 72). Read inline. (As in
// asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::ui {

// The index of the ui system's signed in user (MeUiSystemInst, 0x83DBD4C0 +0x2C). (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataCreateGeneralForNet(scene, pos, rot, gameScale, tag, creationPlayedTime, age, owner, gameId)
// (sub_82575B40): a pinata made for the net, owned by the create params' game id when given. (As in
// support_pinata_garden.h.)
avatar::avatarInst_s* supportPinataCreateGeneralForNet(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, int32_t owner, const obj::gameIdComplete_s* gameId);

}  // namespace detip::native::support
