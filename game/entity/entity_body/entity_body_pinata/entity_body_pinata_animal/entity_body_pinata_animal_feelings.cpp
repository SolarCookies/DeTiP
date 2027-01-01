// entity_body_pinata_animal_feelings, native: an animal's feelings (sixteen, each with a timer): setting and clearing
// them, the body flags and halo each one shows, its icon, and its expiry; and how an animal takes an impact (a hit, a
// whack, a spade).

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"

#include <cstddef>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings_netsync.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_impact.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/garden/garden_types.h"
#include "game/pinataactor/pinataactor.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/table/table.h"
#include "game/tags/ruffian_tags.h"
#include "game/ui/ui_system.h"

namespace detip::native::entity {

using namespace animal;

namespace {

// The feeling table (datas, 0x82BD4B08), as the executable holds it: the body flag bytes, icon, halo name, whether
// timed, whether the icon shows only when asked. The halo aids are filled at run time from the names.
constexpr const char* kFeelingNone = "feeling_none";

entityBodyPinataAnimalFeeling_s g_feelings[kAnimalFeelings] = {
    {35, kFeelingNoFlag, kFeelingNoFlag, 2, "feeling_dizzy", {}, 1, 0, nullptr},
    {8, 26, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 0, 0, nullptr},
    {23, kFeelingNoFlag, kFeelingNoFlag, 1, "feeling_angry", {}, 1, 0, nullptr},
    {14, 16, 15, kFeelingNoIcon, kFeelingNone, {}, 1, 0, nullptr},
    {17, kFeelingNoFlag, kFeelingNoFlag, 0, kFeelingNone, {}, 1, 0, nullptr},
    {29, 29, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 1, 0, nullptr},
    {25, 25, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 1, 0, nullptr},
    {125, kFeelingNoFlag, kFeelingNoFlag, 10, kFeelingNone, {}, 0, 1, nullptr},
    {47, kFeelingNoFlag, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 1, 0, nullptr},
    {111, 111, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 1, 0, nullptr},
    {122, kFeelingNoFlag, kFeelingNoFlag, 12, kFeelingNone, {}, 1, 0, nullptr},
    {3, kFeelingNoFlag, kFeelingNoFlag, kFeelingNoIcon, "feeling_inlove", {}, 0, 1, nullptr},
    {127, kFeelingNoFlag, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 0, 0, nullptr},
    {139, kFeelingNoFlag, kFeelingNoFlag, 14, kFeelingNone, {}, 0, 0, nullptr},
    {146, kFeelingNoFlag, kFeelingNoFlag, 11, kFeelingNone, {}, 0, 0, nullptr},
    {127, kFeelingNoFlag, kFeelingNoFlag, kFeelingNoIcon, kFeelingNone, {}, 0, 0, nullptr},
};

constexpr uint32_t kFeelingPetted = 11;  // the feeling with a halo even untimed
constexpr float kPathTime = 6.0f;

// The vertex path node kinds that hide the feeling icon while the body is on them (the node's kind less 2).
bool HidesIcon(uint32_t kind) {
  return kind <= 11 && (kind == 0 || kind == 2 || kind == 10 || kind == 11);
}

}  // namespace

// meUnitExpire(body, unit, feeling, arg): the feeling's expiry call (when it has one) and its three body flags
// cleared. The pinata actor's net sync expires a feeling with it too.
void meUnitExpire(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t feeling, uint32_t arg) {
  const entityBodyPinataAnimalFeeling_s& row = g_feelings[feeling];
  if (row.expire != nullptr) {
    row.expire(body, unit, arg);
  }
  for (const uint32_t flag : {row.flag, row.firstFlag, row.otherFlag}) {
    if (flag != kFeelingNoFlag) {
      Flags(body)[flag] = 0;
    }
  }
}
DETIP_NATIVE(sub_8237E310, meUnitExpire);

namespace {

// meShouldntDrawAnIcon(actor, timer): 1 when the animal's feeling icon should not show: it is not drawn, or (while its
// body shows icons and stands on a path node of one of the kinds that hide them) the timer has run out. Otherwise the
// timer starts again at 6 and 0 comes back.
uint32_t meShouldntDrawAnIcon(avatar::avatarInst_s* actor, float* timer) {
  entityBodyPinataAnimalInst_s* body = BodyOfActor(actor);
  const ds::dsList2_s& paths = body->pinataBody.pathList;
  const entityBodyPinataPath_s* last = paths.top != paths.base ? reinterpret_cast<const entityBodyPinataPath_s*>(paths.top - paths.blockSize) : nullptr;
  uint32_t result = 0;
  if (avatar::avatarDrawIsInDrawListAndNotHidden(actor) == 0) {
    result = 1;
  } else if (Flags(body)[kFlagShowIcon] != 0 && last != nullptr && last->pathAvatar != nullptr && last->currentNodeIdx != -1) {
    const uint32_t kind = last->pathAvatar->_vertexPath.vertexPath->vertexNodeList[last->currentNodeIdx].pathType - 2;
    if (HidesIcon(kind)) {
      if (IsSet(*timer)) {
        RunDown(*timer, actor);
      }
      if (!(*timer > 0.0f)) {
        return 1;
      }
      return 0;
    }
  }
  *timer = kPathTime;
  return result;
}
DETIP_NATIVE(sub_8237E3A8, meShouldntDrawAnIcon);

}  // namespace

// The feeling table's row of a feeling.
entityBodyPinataAnimalFeeling_s* entityBodyPinataAnimalFeelingRow(uint32_t feeling) {
  return &g_feelings[feeling];
}

// meUnitPreAnimUpdate(body, actor, unit, feeling, showIcon): a timed feeling's timer run down (expiring it at 0); while
// it runs its icon is asked of the juice (an icon the caller does not ask for shows when the feeling always shows it).
// An untimed feeling shows its icon unless the icon should not draw, and its expired mark goes.
void entityBodyPinataAnimalFeelings_meUnitPreAnimUpdate(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t feeling, uint32_t showIcon) {
  const entityBodyPinataAnimalFeeling_s& row = g_feelings[feeling];
  if (row.iconOnlyWhenAsked == 0) {
    showIcon = 1;
  }
  auto askIcon = [actor](uint32_t icon) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    if (static_cast<int32_t>(icon) > juice->floaticons.highestPriority) {
      juice->floaticons.highestPriority = static_cast<int32_t>(icon);
    }
  };
  if (row.timed != 0) {
    if (IsSet(unit->timer)) {
      if (RunDown(unit->timer, actor) == 0.0f) {
        meUnitExpire(body, unit, feeling, 0);
      }
    }
    if (showIcon == 0) {
      return;
    }
    if (!(unit->timer > 0.0f)) {
      return;
    }
    if (row.icon != kFeelingNoIcon) {
      askIcon(row.icon);
    }
    return;
  }
  if (showIcon == 0 || !(unit->timer > 0.0f)) {
    return;
  }
  if (row.icon != kFeelingNoIcon && meShouldntDrawAnIcon(actor, &unit->pathTimer) == 0) {
    askIcon(row.icon);
  }
  if (unit->hasExpired != 0) {
    unit->hasExpired = 0;
  }
}
DETIP_NATIVE(sub_8237E508, entityBodyPinataAnimalFeelings_meUnitPreAnimUpdate);

// entityBodyPinataAnimalFeelingsSet(body, feelings, feeling, time, scene): the feeling set for time (an untimed
// feeling for 1) unless a timed one already runs longer: its body flags set, its halo shown in the scene (null for the
// actor's) for the time or for good when untimed, its path timer at 6, and the other boxes told when the actor is
// this box's.
void entityBodyPinataAnimalFeelingsSet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float time, app::appScene_s* scene) {
  avatar::avatarInst_s* actor = Actor(body);
  entityBodyPinataAnimalFeeling_s& row = g_feelings[feeling];
  entityBodyPinataAnimalFeelingsUnit_s* unit = &feelings->units[feeling];
  if (!(time > unit->timer) && row.timed != 0) {
    return;
  }
  uint8_t* flags = Flags(body);
  if (row.firstFlag != kFeelingNoFlag) {
    if (row.flag != kFeelingNoFlag && flags[row.flag] == 0) {
      flags[row.firstFlag] = 1;
    }
  }
  if (row.flag != kFeelingNoFlag) {
    flags[row.flag] = 1;
  }
  if (row.otherFlag != kFeelingNoFlag) {
    flags[row.otherFlag] = 1;
  }
  if (row.timed != 0 || feeling == kFeelingPetted) {
    // The asset id is set when it starts "aid_".
    if (IsAid(row.haloAid)) {
      const float haloTime = row.timed == 0 ? -1.0f : time;
      entityBodyPinataHalo_s* halo = &body->pinataBody._halo;
      entityBodyPinataHaloDestruct(halo, scene);
      entityBodyPinataHaloShow(halo, row.haloAid, haloTime, scene);
    }
  }
  if (row.timed == 0) {
    time = 1.0f;
  }
  unit->timer = time;
  unit->pathTimer = kPathTime;
  if (IsLocal(actor)) {
    entityBodyPinataFeelingsNetSyncSendFeelingAndTime(actor, feeling, time);
  }
}
DETIP_NATIVE(sub_8237E668, entityBodyPinataAnimalFeelingsSet);

// entityBodyPinataAnimalFeelingsClear(body, feelings, feeling, endHalo): the feeling ended (the other boxes told when
// the actor is this box's): it expires and its unit is marked so, its timer 0; the halo goes too when asked.
void entityBodyPinataAnimalFeelingsClear(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, uint32_t endHalo) {
  entityBodyPinataAnimalFeelingsUnit_s* unit = &feelings->units[feeling];
  avatar::avatarInst_s* actor = Actor(body);
  if (IsLocal(actor)) {
    entityBodyPinataFeelingsNetSyncSendClearFeeling(actor, feeling);
  }
  meUnitExpire(body, unit, feeling, 1);
  unit->hasExpired = 1;
  unit->timer = 0.0f;
  if (endHalo != 0) {
    entityBodyPinataHaloDestruct(&body->pinataBody._halo, nullptr);
  }
}
DETIP_NATIVE(sub_8237E820, entityBodyPinataAnimalFeelingsClear);

// entityBodyPinataAnimalFeelingsClearAll(body): every feeling ended as entityBodyPinataAnimalFeelingsClear does, with
// the halo taken down each time. The original inlines entityBodyPinataHaloDestruct for the actor's scene (its effects
// ended and killed, its sfx released, its time cleared); natively it is called.
void entityBodyPinataAnimalFeelingsClearAll(entityBodyPinataAnimalInst_s* body) {
  for (uint32_t feeling = 0; feeling < kAnimalFeelings; ++feeling) {
    entityBodyPinataAnimalFeelingsUnit_s* unit = &body->_feelings.units[feeling];
    avatar::avatarInst_s* actor = Actor(body);
    if (IsLocal(actor)) {
      entityBodyPinataFeelingsNetSyncSendClearFeeling(actor, feeling);
    }
    meUnitExpire(body, unit, feeling, 1);
    unit->timer = 0.0f;
    unit->hasExpired = 1;
    entityBodyPinataHaloDestruct(&body->pinataBody._halo, nullptr);
  }
}
DETIP_NATIVE(sub_8237E8B8, entityBodyPinataAnimalFeelingsClearAll);

// entityBodyPinataAnimalFeelingsGet(body, feelings, feeling, time): whether the animal has the feeling (its body flag
// byte); time, when asked for, gets its timer (0 when it has not).
uint32_t entityBodyPinataAnimalFeelingsGet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float* time) {
  const uint32_t has = Flags(body)[g_feelings[feeling].flag];
  if (time == nullptr) {
    return has;
  }
  *time = has != 0 ? feelings->units[feeling].timer : 0.0f;
  return has;
}
DETIP_NATIVE(sub_8237EA48, entityBodyPinataAnimalFeelingsGet);

// entityBodyPinataAnimalFeelingsUnit_Serialise(stream, feelingsUnit): the feelingsUnit (12 bytes): timer, hasExpired,
// pathTimer.
int32_t entityBodyPinataAnimalFeelingsUnit_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalFeelingsUnit_s* feelingsUnit) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalFeelingsUnit_s>(stream);
  RWFloat(stream, &feelingsUnit->timer, "timer");
  RWBool(stream, &feelingsUnit->hasExpired, "hasExpired");
  RWFloat(stream, &feelingsUnit->pathTimer, "pathTimer");
  return 1;
}
DETIP_NATIVE(sub_8237EAA0, entityBodyPinataAnimalFeelingsUnit_Serialise);

// entityBodyPinataAnimalFeelings_Serialise(stream, feelings): the feelings (192 bytes): units, each a registered
// structure of the stream's loop.
int32_t entityBodyPinataAnimalFeelings_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalFeelings_s* feelings) {
  using namespace serialise;
  constexpr uint32_t kNodeUnit = 0xFFFF84D3u;
  SetSize<entityBodyPinataAnimalFeelings_s>(stream);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < kAnimalFeelings; ++i) {
    SerialiseMember(stream, &feelings->units[i], "units", kNodeUnit, 1, entityBodyPinataAnimalFeelingsUnit_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_8237EBE0, entityBodyPinataAnimalFeelings_Serialise);

namespace {

// The impact kinds (entityBodyPinataAnimalImpactHandleImpact): 1 to 6 hits, 8 a whack, 9 a spade.
constexpr uint32_t kImpactWhack = 8;
constexpr uint32_t kImpactSpade = 9;

constexpr uint32_t kDefIdSpade = 42;        // entityAvatarPinataSpade: an impact from it keeps the session key
constexpr int32_t kTagSeedos = 387;      // Seedos: his controller keeps the kind of the last hit
constexpr int32_t kTagFirstHelper = 402;
constexpr int32_t kHappyMeterHit = 32000;
constexpr uint32_t kCalloutHit = 131;
constexpr uint32_t kCalloutSpade = 135;
constexpr uint32_t kMsgDiggerHit = 618;
constexpr uint32_t kMsgHelperQuery = 444;
constexpr uint32_t kMsgSpadeKnock = 490;
constexpr float kWhacked = 1.0f;    // 0x8215C734
constexpr float kKnockSpeed = 4.0f;  // 0x8216118C
constexpr float kAngerRepeat = 10.0f;  // 0x8210A9F4 (the timers' +8): the time until the next spade hit counts

// The hired help strategies in which a spade hit counts against the happy meter.
bool IsHelperWorking(uint32_t strategy) {
  return strategy == 1215 || strategy == 1189 || strategy == 1235;
}

// The impact's callout: through the cursor (and its sound sent to the session) when a cursor made it, else run on the
// avatar and synced.
void ImpactCallout(avatar::avatarInst_s* actor, cursor::cursorInst_s* cursor, uint32_t callout, avatar::avatarInst_s* other) {
  if (cursor != nullptr) {
    cursor::cursorInstRunCallout(cursor, actor, callout, other);
    support::supportPinataImpactNetSyncSendImpactSfx(actor, callout, cursor::cursorInstGetSessionKey(cursor));
    return;
  }
  avatar::avatarCalloutExec(&actor->_callout, static_cast<int32_t>(callout), nullptr, nullptr, actor, other);
  support::supportPinataAvatarNetSyncCalloutExec(actor, callout);
}

}  // namespace

// entityBodyPinataAnimalImpactHandleImpact(body, impact, kind, other, player, cursor): the animal takes an impact. The
// session key of the impact is noted (unless `other` is a spade). A hit is remembered, counted in the player's stats,
// and felt: a hired helper and a digger handle it themselves (the diggers' garden tells its scene controllers and the
// UI), a wild animal breaks after enough hits (its whack, spade hit and happy meter event), a resident is whacked (the
// first helper asks first and rewards the player); then its hit callout. A whack is whacked; a spade hit knocks a
// helper back (its happy meter told in some strategies) and makes a wild animal angry after enough of them; then its
// spade callout.
void entityBodyPinataAnimalImpactHandleImpact(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalImpact_s* impact, uint32_t kind, avatar::avatarInst_s* other, uint32_t player, cursor::cursorInst_s* cursor) {
  avatar::avatarInst_s* actor = Actor(body);
  if (AsObj(other)->defId != kDefIdSpade) {
    const uint32_t user = ui::uiSystemInstGetUserIndex();
    const uint32_t key = live::liveUserGroupIsUserSet(user) != 0 ? live::liveUserGroupGetSessionKey(user, 0) : 0xFFFFFFFFu;
    PinataActorPart(actor)->talkToPlayerData.sessionKey = static_cast<uint8_t>(key);
  }
  avatar::avatarInst_s* self = Actor(body);
  if (self->_pinata.tag == kTagSeedos) {
    scene::sceneControlObjInst_s* const seedos = PinataActorPart(self)->juice.garden->seedos;
    if (seedos != nullptr) {
      reinterpret_cast<scenecontrol::entitySceneControlPinataSeedosInst_s*>(seedos)->runtime.lastHitType = kind;
    }
  }
  if (kind - 1 > 8 || kind == 7) {
    return;
  }

  if (kind == kImpactWhack) {
    requirements::requirementsMemoryRememberEvent(0, actor, actor, 1);
    support::supportPinataMsg_Send_SetWhacked(actor, kWhacked);
    ImpactCallout(actor, cursor, kCalloutHit, other);
    return;
  }

  if (kind == kImpactSpade) {
    requirements::requirementsMemoryRememberEvent(1, actor, actor, 1);
    if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) != 0) {
      if (IsHelperWorking(ActorPart(actor)->strategy->strategyId)) {
        entityBodyPinataInst_s* pinata = EntityPinataBodyOf(ActorPart(actor)->body.get());
        entityBodyPinataAddHappyMeterEvent(pinata, &pinata->_happyMeter, 64, kHappyMeterHit);
      }
      entityMsgSpadeImpact_s knock = MakeMsg<entityMsgSpadeImpact_s>(kMsgSpadeKnock);
      avatar::avatarPosGet(actor, &knock.position);
      knock.keep = 1;
      knock.scarer = nullptr;
      knock.time = kKnockSpeed;
      SendMsg(actor, &knock.msg);
    } else if (actor->_pinata.tagClass == kTagClassWild) {
      avatar::avatarInst_s* animal = Actor(body);
      const stats::statsCommon_s* stats = JuiceStats(animal);
      scene::sceneMainPinataWorkspace_s* pinataScene = PinataOf(animal->scene);
      if (impact->successivePokesRequired == 0) {
        const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(animal);
        impact->successivePokesRequired = static_cast<int32_t>(table::tableAnimalImpactGetPokesRequired(&pinataScene->tables.animalImpact, aggression));
      }
      const int32_t left = impact->successivePokesRequired;
      if (left != 0) {
        impact->successivePokesRequired = left - 1;
        impact->successionTimer = kAngerRepeat;
        if (left - 1 == 0) {
          support::supportPinataMsg_Send_SetAngry(animal, stats::statsAnimalGetAngryTime(stats));
        }
      }
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9269);
    }
    ImpactCallout(actor, cursor, kCalloutSpade, other);
    return;
  }

  // A hit (kinds 1 to 6).
  const int32_t tag = actor->_pinata.tag;
  bool felt = false;
  requirements::requirementsMemoryRememberEvent(0, actor, actor, 1);
  uint32_t stat = 0;
  if (tags::IsRuffianTag(tag)) {
    stat = 9268;
  } else {
    const int32_t kindOfTag = support::supportPinataTagClassify(tag);
    stat = kindOfTag == 2 ? 9267u : (kindOfTag == 0 ? 9266u : 0u);
  }
  if (stat != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  }
  if (support::supportPinataTagIsHiredHelp(tag) != 0) {
    entityBodyPinataAnimal_meHandleHiredHelpSpadeHit(body, impact, kind, actor);
    entityBodyPinataAddHappyMeterEvent(&body->pinataBody, &body->pinataBody._happyMeter, 0, kHappyMeterHit);
    felt = true;
  }
  if (tags::IsRuffianTag(tag)) {
    app::appScene_s* scene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
    entityMsgDiggerHit_s msg = MakeMsg<entityMsgDiggerHit_s>(kMsgDiggerHit);
    msg.actor = actor;
    msg.kind = kind;
    msg.player = static_cast<uint8_t>(player);
    msg.cursor = cursor;
    // Every scene controller, along the list's next links until one is null (the original's walk).
    for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
      auto* control = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
      link = link->nextPtr;
      SendMsg(&control->objInstance, &msg.msg);
    }
    ui::uiSystemMessageHandler(&msg);
    felt = true;
  }
  const int32_t classified = support::supportPinataTagClassify(tag);
  if (classified == 0 && !felt) {
    if (ui::uiTutorialGetReleased() == 0) {
      avatar::avatarInst_s* animal = Actor(body);
      const uint32_t attempts = table::tableBreakCountGetBreakAttempts(&PinataOf(animal->scene)->tables.breakCount, animal->_pinata.tag, static_cast<int32_t>(kind));
      if (attempts != 0 && 60u / attempts != 0) {
        support::supportPinataMsg_Send_SetWhacked(actor, kWhacked);
        entityBodyPinataAnimal_meHandleSpadeHit(body, impact, kind, player, cursor);
        entityBodyPinataAddHappyMeterEvent(&body->pinataBody, &body->pinataBody._happyMeter, 0, kHappyMeterHit);
      }
    }
    felt = true;
  }
  if (actor->_pinata.tagClass == kTagClassResident && !felt) {
    if (tag == kTagFirstHelper) {
      entityMsgFloat_s query = MakeMsg<entityMsgFloat_s>(kMsgHelperQuery);
      query.flag = 0;
      SendMsg(actor, &query.msg);
      if (!(query.value > 0.0f)) {
        support::supportPinataRewardPlayerForAction(9, player, cursor, actor, 0);
      }
    }
    support::supportPinataMsg_Send_SetWhacked(actor, kWhacked);
  }
  ImpactCallout(actor, cursor, kCalloutHit, other);
}
DETIP_NATIVE(sub_8237ECB0, entityBodyPinataAnimalImpactHandleImpact);

}  // namespace detip::native::entity
