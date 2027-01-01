// entity_scenecontrol_pinata_fight2_interface, native: what the rest of the game asks of the running fight: whether
// an actor is in it, and the fight going on after the interface paused it.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgFightResumed = 238;  // to the cursor's camera: the two fighters

}  // namespace

// entitySceneControlPinataFight2IsActorFighting(actor): whether the actor is one of the fight controller's two fighters
// or its last fighter.
int32_t entitySceneControlPinataFight2IsActorFighting(avatar::avatarInst_s* actor) {
  auto* const fight = reinterpret_cast<entitySceneControlPinataFight2Inst_s*>(support::supportPinataSceneGetFightController());
  if (fight == nullptr) {
    return 0;
  }
  return actor == fight->fighter[0].actor.get() || actor == fight->fighter[1].actor.get() || actor == fight->loser.get() ? 1 : 0;
}
DETIP_NATIVE(sub_823C8E88, entitySceneControlPinataFight2IsActorFighting);

// entitySceneControlPinataFight2ResumeFight(inst): a fight paused by the interface (mode 20) with both fighters goes on:
// the camera of the garden's first cursor (the cursor's partner when it controls one) is told the fighters (message
// 238) and the fight goes to mode 7. The audience forgets its distraction and, while it watches it (mode 5), gathers
// again (mode 0). Retail quirk: with no scene the cursor is read from guest address 0; natively nothing is told then.
void entitySceneControlPinataFight2ResumeFight(entitySceneControlPinataFight2Inst_s* inst) {
  inst->distractionActor = nullptr;
  if (inst->mode == kFightModeDistracted) {
    if (inst->fighter[0].actor != nullptr && inst->fighter[1].actor != nullptr) {
      app::appScene_s* const scene = inst->base.scene;
      if (scene != nullptr) {
        cursor::cursorInst_s* cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
        if (cursor::cursorInstHasPartner(cursor) != 0) {
          cursor = cursor::cursorInstGetPartnerCursor(cursor);
        }
        fightMsgPair_s msg;
        avatar::avatarInst_s* const second = inst->fighter[1].actor;
        avatar::avatarInst_s* const first = inst->fighter[0].actor;
        avatar::avatarInst_s* const camera = cursor::cursorInstGetCameraAvatar(cursor);
        obj::objMsgInit(&msg.header, kMsgFightResumed);
        msg.first = first;
        msg.second = second;
        SendMsg(actor::AsObj(camera), &msg.header);
      }
    }
    entitySceneControlPinataFight2SetMode(inst, kFightModeTaunted);
  }
  entitySceneControlPinataFightAudienceInst_s* const audience = inst->audienceController;
  if (audience != nullptr) {
    audience->distractionActor = nullptr;
    if (audience->mode == kAudienceModeDistracted) {
      entitySceneControlPinataFightAudience_meSetMode(audience, kAudienceModeGather);
    }
  }
}
DETIP_NATIVE(sub_823C8DA0, entitySceneControlPinataFight2ResumeFight);

}  // namespace detip::native::entity::scenecontrol
