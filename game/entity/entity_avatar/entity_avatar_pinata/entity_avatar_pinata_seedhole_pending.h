#pragma once

// entity_avatar_pinata_seedhole, native: what the seed hole calls that has no native version yet, or whose native
// header cannot sit beside the entity avatar pending headers. Declared only, with the guest symbol each stands for.
// The pinata avatar's functions, the scene and live session calls, avatarPosGet and the garden's scene come from
// entity_avatar_pending.h (game/avatar/avatar_pending.h); the diggable surface, the support avatar and core headers
// are included as they are. support_pinata_msg.h and support_avatar.h clash with avatar_pending.h, so the functions of
// theirs the hole calls are repeated here word for word.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158): nonzero when this box hosts the session. (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in
// entity_avatar_pinata_crate_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::support {

// supportAvatarTrailRelease(actor, trail) (sub_8228A1F8, native in support_avatar.h). (As in
// entity_body_pinata_pending.h.)
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);

// meCreateEmittersCalloutCallback (0x8228A250, native in support_avatar.h): the callout step that makes a trail's
// emitters; the trail rides in the callout's "other avatar" argument. (As in entity_body_pinata_pending.h.)
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

// supportPinataTagClassify(tag) (sub_825A0818, native in support_pinata_msg.h): the class of a pinata tag.
int32_t supportPinataTagClassify(int32_t tag);

}  // namespace detip::native::support
