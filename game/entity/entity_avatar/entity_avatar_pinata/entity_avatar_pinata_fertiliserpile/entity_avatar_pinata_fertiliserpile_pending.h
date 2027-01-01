#pragma once

// entity_avatar_pinata_fertiliserpile, native: what the fertiliser pile calls that has no native version yet, or whose
// native header cannot sit beside the entity avatar pending headers. Declared only, with the guest symbol each stands
// for. The pinata avatar's functions, sceneAvatarRemoveInstX, objIdIsLocal and the net packs come from
// entity_avatar_pending.h (game/avatar/avatar_pending.h); the support avatar and sweet headers are included as they
// are. support_pinata_msg.h is not (its senders clash with avatar_pending.h), so its AbilityModify is repeated here.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_sweet.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

// cursorInstOpenToolEx(cursor, toolClass, level, a, params, paramsSize) (sub_822C9CE0). (As in
// entity_scenecontrol_pinata_show_pending.h.)
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::gl {

// A model's scene graph instance, which holds its colour displacements (glModel_s +324). (As in avatar_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::pinatajuice {

// What the juice calls to set its avatar on the ground (+436). The native pinatajuiceInst_s's onSetXZ takes words, so
// it is written through an accessor. (As in pinataactor_pending.h.)
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* xyz, const ml::mlRot_s* pyr);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc function);

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

// The fertiliser pile's create pack instance (0x83DBD820, four entries, set up by the pinata net code). Read inline.
netPackInst_s* netPackPinataGetFertiliserPilePack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

}  // namespace detip::native::support
