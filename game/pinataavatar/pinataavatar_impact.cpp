// pinataavatar_impact, native: a pinata avatar being hit: the damage of a hit by the break table, the impact sound
// through the cursor that hit it, the avatar bursting when its hit points run out, and the hit points the live game
// sends.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/live/live.h"
#include "game/obj/obj.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataavatar/pinataavatar_impact_ida.h"
#include "game/pinataavatar/pinataavatar_pending.h"
#include "game/pinataavatar/pinataavatar_support.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/table/table.h"

namespace detip::native::pinataavatar {

namespace {

constexpr uint32_t kMsgHitPointsFromLive = 642;
constexpr uint32_t kBreakStrength = 60;      // shared over the break attempts
constexpr uint32_t kDefaultBreakAttempts = 5;
constexpr float kDefaultHitPoints = 10.0f;   // 0x8210A9F4

// The tag classes whose hits only make a sound (0x820E6290, four ints).
constexpr int32_t kSoundOnlyClasses[] = {5, 6, 9, 12};

// The impact kinds the handler is given: a fight (the opponent's break attempts), the heavy sound, and a kind rewarded
// like kinds 1 to 6.
constexpr int32_t kImpactFight = 7;
constexpr int32_t kImpactRewarded = 8;
constexpr int32_t kImpactHeavy = 9;
constexpr int32_t kImpactRewardedLast = 6;
constexpr uint32_t kSfxImpact = 132;
constexpr uint32_t kSfxImpactHeavy = 136;
constexpr uint32_t kClassBreakable = 28;
constexpr uint32_t kRewardBreak = 5;

// The burst's parameters.
constexpr int32_t kBurstCalloutId = 21;
constexpr float kBurstSpeed = 0.7f;    // 0x8204E438
constexpr float kBurstSpread = 1.0f;   // 0x8215C734
constexpr float kBurstGravity = 0.2f;  // 0x820C92DC
constexpr float kBurstSpin = 0.3f;     // 0x8210AA10

// The tool a cursor holds with the impact sound in its callout.
constexpr uint32_t kToolKindImpact = 2;

// The message telling the avatar its hit points came from the live game (642): the source at +4.
struct pinataavatarMsgHitPointsFromLive_s {
  obj::objMsg_s head;
  uint32_t source;
};

bool SoundOnly(int32_t tagClass) {
  for (const int32_t kind : kSoundOnlyClasses) {
    if (tagClass == kind) {
      return true;
    }
  }
  return false;
}

uint32_t ImpactSfx(int32_t kind) {
  return kind == kImpactHeavy ? kSfxImpactHeavy : kSfxImpact;
}

}  // namespace

// pinataavatarImpactHandleImpact(avatar, impact, kind, user, cursor): a hit of `kind` by the user's cursor. Avatars of
// the sound only classes just play the impact sound (heavy for kind 9). Others lose 60 shared over the break attempts
// (the break table's for the avatar's tag, or in a fight the opponent's; 5 when there is no opponent, and then no
// sound) and play the sound one lower when the table asks for attempts; one whose hit points run out is destroyed,
// after rewarding the player for breaking a breakable avatar that pays for it. The host also sends the sound.
void pinataavatarImpactHandleImpact(avatar::avatarInst_s* avatar, pinataavatarImpact_s* impact, int32_t kind, int32_t user, cursor::cursorInst_s* cursor) {
  uint32_t sfx = 0;
  if (SoundOnly(static_cast<int32_t>(avatar->_pinata.tagClass))) {
    sfx = ImpactSfx(kind);
  } else {
    uint32_t attempts = kDefaultBreakAttempts;
    bool counted = true;
    if (kind == kImpactFight) {
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(avatar);
      if (opponent == nullptr) {
        counted = false;
      } else {
        support::supportPinataFightGetBreakAtemptsForObject(&attempts, opponent, avatar);
      }
    } else {
      attempts = table::tableBreakCountGetBreakAttempts(&avatar->scene->game->tables.breakCount, avatar->_pinata.tag, kind);
      // subfc and subfe: one lower when the table asks for attempts.
      sfx = ImpactSfx(kind) - (attempts != 0 ? 1u : 0u);
    }
    const uint32_t damage = (counted && attempts == 0) ? 0u : kBreakStrength / attempts;
    if (static_cast<int32_t>(impact->hitPoints) > 0) {
      pinataavatarImpactInflictDamage(avatar, damage, 0);
      if (!(static_cast<int32_t>(impact->hitPoints) > 0)) {
        if (avatar->_pinata.tagClass == kClassBreakable) {
          // Retail quirk: an avatar without stats reads the flag from address 896; natively it is taken as clear.
          const stats::statsCommon_s* stats = StatsOf(JuiceOf(avatar));
          if (stats != nullptr && stats::StatsAs<stats::statsAvatarSeed_s>(stats)->isWeed != 0 && kind > 0 && (kind <= kImpactRewardedLast || kind == kImpactRewarded)) {
            support::supportPinataRewardPlayerForAction(kRewardBreak, static_cast<uint32_t>(user), cursor, avatar, 0);
          }
        }
        pinataavatarImpactDestroy(avatar);
      }
    }
    if (sfx == 0) {
      return;
    }
  }
  pinataavatarImpactPlayImpactSfx(avatar, sfx, user, cursor);
  if (live::liveSessionInstIsHosting(0) != 0) {
    support::supportPinataImpactNetSyncSendImpactSfx(avatar, sfx, static_cast<uint32_t>(user));
  }
}
DETIP_NATIVE(sub_82512790, pinataavatarImpactHandleImpact);

// pinataavatarImpactDestroy(avatar): the avatar bursts: into its parts when its model has any, the explosion sent to
// the other box (unless this box is the client of a running session), a loud noise where it stood, its booty dropped,
// and the avatar taken out of the scene unless something holds it.
void pinataavatarImpactDestroy(avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  // The parts it bursts into: its model's scene graph has extended joints (the runtime's scene graph, +92 of it).
  const db::dbModel_s* model = avatar->_model.model;
  const scenegraph::dbScenegraph_s* graph = model != nullptr ? static_cast<const scenegraph::dbScenegraph_s*>(model->runtime->scenegraph) : nullptr;
  if (graph != nullptr && graph->numExtendedJoints != 0) {
    entity::entityAvatarFxExplodePartsParams_s params;
    entity::entityAvatarFxExplodePartsParamsInit(&params, avatar);
    params.speed = kBurstSpeed;
    params.count = 0;
    params.calloutId = kBurstCalloutId;
    params.spread = kBurstSpread;
    params.gravity = kBurstGravity;
    params.spin = kBurstSpin;
    params.avatar.modelScale = avatar->_model.scale.z;
    obj::objFactoryNewInstX(&params.avatar.objParams);
  }
  // liveSessionInstIsHosting(0), inlined: no session, one in no mode, or one this box hosts.
  if (live::liveSessionInstIsHosting(0) != 0) {
    support::supportPinataImpactNetSyncSendExplode(avatar, &pos);
  }
  support::supportPinataMsg_Send_LoudNoise(&pos, avatar->scene);
  support::supportPinataBootyCreateForAvatar(avatar);
  // Not in the scene's delete list yet (+2336): out of its parent's tick tree (+2364, the node's first child as the
  // original passes it) and out of the scene.
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
}
DETIP_NATIVE(sub_82512978, pinataavatarImpactDestroy);

// pinataavatarImpactPlayImpactSfx(avatar, a, user, cursor): the impact sound of the cursor (the user's when none is
// given) played, when that cursor holds this avatar as its target with a tool of kind 2.
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor) {
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return;
  }
  if (cursor == nullptr) {
    cursor = cursor::cursorMainGetCursor(scene::scenePinataGetCursorMain(scene->game), static_cast<uint8_t>(user));
  }
  if (cursor == nullptr) {
    return;
  }
  if (cursor->target->info.avatar != avatar) {
    return;
  }
  const cursor::cursorTool_s* tool = cursor->tool;
  if (tool->type != kToolKindImpact) {
    return;
  }
  cursor::cursorInstRunCallout(cursor, avatar, a, tool->avatar);
}
DETIP_NATIVE(sub_82512B58, pinataavatarImpactPlayImpactSfx);

// pinataavatarImpactGetHitStrength(avatar, a): 60 shared over the hits the break table asks for the avatar's tag, 0
// when it asks for none.
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a) {
  const uint32_t attempts = table::tableBreakCountGetBreakAttempts(&avatar->scene->game->tables.breakCount, avatar->_pinata.tag, static_cast<int32_t>(a));
  if (attempts == 0) {
    return 0;
  }
  return kBreakStrength / attempts;
}
DETIP_NATIVE(sub_82512BF0, pinataavatarImpactGetHitStrength);

// pinataavatarImpactSetHitPointsFromLive(avatar, source, hitPoints): the source kept in the impact's first word and the
// hit points (the default 10 for a negative value) in its second, then the avatar told by message 642.
void pinataavatarImpactSetHitPointsFromLive(avatar::avatarInst_s* avatar, uint32_t source, float hitPoints) {
  pinataavatarImpact_s& impact = PartOf(avatar)->impact;
  impact.hitPoints = source;
  impact.successionTimer = hitPoints < 0.0f ? kDefaultHitPoints : hitPoints;
  pinataavatarMsgHitPointsFromLive_s msg;
  obj::objMsgInit(&msg.head, kMsgHitPointsFromLive);
  msg.source = source;
  SendMsg(avatar, &msg.head);
}
DETIP_NATIVE(sub_82512C48, pinataavatarImpactSetHitPointsFromLive);

// pinataavatarImpact_Serialise(stream, impact): the hit points (an int) and the succession timer. Always 1.
int32_t pinataavatarImpact_Serialise(serialise::serialiseStream_s* stream, pinataavatarImpact_s* impact) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinataavatarImpact_s)));
  serialise::RWInt(stream, &impact->hitPoints, "hitPoints");
  serialise::RWFloat(stream, &impact->successionTimer, "successionTimer");
  return 1;
}
DETIP_NATIVE(sub_82512CD0, pinataavatarImpact_Serialise);

}  // namespace detip::native::pinataavatar
