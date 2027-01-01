// entity_scenecontrol_pinata_mateminigame_play, native: the mate mini game's playing state (the romance maze): the
// player's pinata walked by the stick (or natively the mouse), the mate drawing it on, the Loathers and pickups it runs
// into, the clock and the lives.
//
// The playing state's fields are the play block of the controller (entitySceneControlPinataMateMiniGamePlay_s, the
// "game" below; meInstTick passes its address). Its maze holds the level's settings and the maze objects (Loathers,
// hearts and the other pickups); each object points at its type, whose first word is its flags (0x40 a Loather, 0x80 a
// heart, 0xB8 any pickup, 0x100 not chasing, 1 harmless unless the player charges) and keeps its state and position.
// The Loather and object functions themselves are support_pinata_mateminigame's.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_mouse.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_types.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity::scenecontrol::mateminigame {

namespace {

using ml::fpu::ConvertToInt64;
using ml::fpu::Select;
using support::supportPinataMateMiniGameLoather_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kCharacterTinker = 383;

// The pad's back button.
constexpr uint32_t kButtonBack = 0x20;

// The actor states the mini game runs (supportPinataActorStateTransition_ names by number).
constexpr uint32_t kMateStateCome = 30;
constexpr uint32_t kMateStateWait = 5;
constexpr uint32_t kMateStateCheerHurry = 86;
constexpr uint32_t kMateStateCheer = 31;
constexpr uint32_t kMateStateHurry = 22;
constexpr uint32_t kPlayerStateHurt = 51;

// The object states (supportPinataMateMiniGameLoatherSetState).
constexpr uint32_t kObjectTaken = 1;
constexpr uint32_t kObjectHazardHit = 2;
constexpr uint32_t kObjectBlown = 3;
constexpr uint32_t kObjectSetOff = 5;
constexpr uint32_t kObjectChase = 6;
constexpr int32_t kObjectArmed = 8;

// The ability buttons the back button greys.
constexpr uint32_t kBackAbilities[] = {82, 80, 79, 86, 171};

constexpr char kTransitionStand[] = "supportPinataActorStateTransition_Stand";      // 0x820D9148
constexpr char kTransitionWalk[] = "supportPinataActorStateTransition_Walk";        // 0x820D9AC8
constexpr char kTransitionTurn[] = "supportPinataActorStateTransition_Turn";        // 0x820D98C8
constexpr char kTransitionScared[] = "supportPinataActorStateTransition_Scared";    // 0x820D8B48
constexpr char kCueHeartMeterThrob[] = "XACT_CUE_MINIGAME_HEARTMETER_THROB";       // 0x821319B4
constexpr char16_t kTimelineFill[] = u"Fill";          // 0x8214ABD4
constexpr char16_t kTimelineFilled[] = u"Filled";      // 0x8215650C
constexpr char16_t kTimelineFlash[] = u"Flash";        // 0x8214AC00
constexpr char16_t kTimelineEndFlash[] = u"EndFlash";  // 0x8214D660
constexpr char kTextKey[] = "text";                    // 0x8210B468

// The results screen's labels: their element's offset in the GameResults scene and their text's name.
struct ResultsLabel {
  ui::uiXuiHandle ui::uiMateMiniGameResults_s::*element;
  const char* name;
};

constexpr float kStandBelow = 0.0500000007450580596923828125f;        // 0x820CC434
constexpr float kSmoothKeep = 0.699999988079071044921875f;            // 0x8204E438
constexpr float kSmoothTake = 0.300000011920928955078125f;            // 0x8210AA10
constexpr float kSpeedPerStick = 0.449999988079071044921875f;         // 0x82161838
constexpr double kTwoPiDouble = 6.283185482025146484375;              // 0x821612B0
constexpr float kTurnOnTheSpot = 0.17453293502330780029296875f;       // 0x821613E0, 10 degrees
constexpr float kDegrees = 0.01745329238474369049072265625f;          // 0x821611E0, pi / 180
constexpr float kFlaggedTurnLimit = 15.0f;                            // 0x82109684
constexpr float kMeterNear = 0.60000002384185791015625f;              // 0x820CC430
constexpr float kMeterFadeRate = 6.0f;                                // 0x821319B0
constexpr float kPickupReachScale = 1.5f;                             // 0x820F5AA8
constexpr float kHeartWait = 2.0f;                                    // 0x820E6F80
constexpr float kTurnToFaceTime = 10.0f;                              // 0x8210A9F4
constexpr float kThrowWait = 3.0f;                                    // 0x8212B3DC
constexpr float kResultsDelay = 0.300000011920928955078125f;          // 0x8210AA10

// The stick's zero second axis the mind's stick goal takes (0x8211A2FC).
constexpr float kZeroV2[2] = {0.0f, 0.0f};

// fsqrts: the square root rounded to float.
float SqrtS(float value) {
  return std::sqrt(value);
}

// The armed Loathers (state 8, not a pickup, not idle) within the settings' chain reach of the object, in three
// dimensions, set off (state 5): one explosion sets off the next.
void SetOffNearbyLoathers(Play* game, supportPinataMateMiniGameLoather_s* object) {
  support::supportPinataMateMiniGame_s* const maze = game->maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
  for (supportPinataMateMiniGameLoather_s* other = LoathersBegin(maze); other < end; ++other) {
    if (other == object) {
      continue;
    }
    const uint32_t flags = other->unit->flags;
    if ((flags & support::kMateMiniGameUnitPickups) != 0 || (flags & support::kMateMiniGameUnitInactive) != 0 || other->state != kObjectArmed) {
      continue;
    }
    const float reach = game->settings->chainReach;
    const float reachSq = reach * reach;
    const float distSq = DistanceSq(other->position, object->position);
    if (distSq < reachSq) {
      support::supportPinataMateMiniGameLoatherSetState(other, kObjectSetOff, game);
    }
  }
}

// Each of the A button prompts (the play's flags 10 and 11, two lines of table 383): asked once when no line is up; the
// alert's handle goes to the controller's gameEvent, the stat 4594 is set. Retail quirk: the original's
// uiGameClearAllButtonFlashes reads r3, which holds what the prompt helper left there; natively it takes nothing.
void AskToEnd(Inst* inst, uint32_t& pending, uint32_t line) {
  if (static_cast<int32_t>(inst->gameEvent) != -1 || pending == 0) {
    return;
  }
  const uint32_t handle = game::gameEventSendCharacterFromTableArgListAButton(kCharacterTinker, line, 0, inst, 0, EndMiniGameUi, inst, 0);
  inst->gameEvent = handle;
  if (static_cast<int32_t>(handle) != -1) {
    meStartScreenBlur(inst);
  }
  if (static_cast<int32_t>(inst->gameEvent) != -1) {
    ui::uiGameClearAllButtonFlashes();
    ui::uiGameFlashButton(81, 0);
  }
  pending = 0;
  support::supportPinataMsg_Send_SetClearPlayerStat(4594, 1);
}

// One of the results screen's labels set to its localised text.
void SetResultsLabel(Inst* inst, const ResultsLabel& label) {
  const char16_t* const text = ui::uiLocTextGetTextById(inst->textTable, kTextKey, label.name);
  ui::uiSetText(inst->results->*label.element, text);
}

// The results scene's close callback: the folded Folded::ChangeToState8 (0x823F1948): the line playing cleared, then
// state 8.
void ResultsClosed(void* data) {
  Inst* const inst = static_cast<Inst*>(data);
  inst->gameEvent = kNone;
  meChangeState(inst, 8);
}

}  // namespace

// entitySceneControlPinataMateMiniGameSetActorFacingActor(actor, target): the actor turned in yaw to face the target,
// its body's wanted rotation cleared, its matrix rebuilt. Two actors on one spot leave the rotation as it is.
void SetActorFacingActor(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  float yaw;
  ml::mlVec from;
  ml::mlVec to;
  avatar::avatarPosGet(actor, &from);
  avatar::avatarPosGet(target, &to);
  from = to - from;
  if (ml::mlVecGetYaw(&from, &yaw)) {
    ml::mlRot_s rot{0.0f, yaw, 0.0f};
    avatar::avatarRotSetPYR(actor, &rot);
    actor::actorBodyInst_s* const body = actor::ActorOf(actor)->body;
    if (body != nullptr) {
      actor::actorBodyRotationClearWantedRotation(body);
    }
  }
  avatar::avatarMtxBuild(actor);
}
DETIP_NATIVE(sub_823EE098, SetActorFacingActor);

// entitySceneControlPinataMateMiniGamePlayerMove(stick, actor, camera, a, level, settings): the player's pinata driven
// by the stick, through its mind: below a twentieth of a full push it stands (the smoothed push back to 1); otherwise
// the stick turned into camera space, the walk speed set from the push (at most the level's), and a turn on the spot
// asked for when the pinata faces too far from the stick (10 degrees while the smoothed push is below the settings'
// slow push, else the settings' turn limit in degrees, or 15 for a body with the turn flag, which also walks through
// every turn). The sticks go to the mind each tick. Returns 1 when the push is past the settings' charge push and the
// level allows charging. Argument a is not read.
uint32_t PlayerMove(const float* stick, avatar::avatarInst_s* actor, const cam::camVirt_s* camera, [[maybe_unused]] uint32_t a, const support::supportPinataMateMiniGameLevel_s* level, const entitySceneControlPinataMateMiniGameSettings_s* settings) {
  float sticks[2];  // mlVecGetYaw's yaw first, then the sticks handed to the mind
  ml::mlVec vec;
  const float xSq = stick[0] * stick[0];
  const float ySq = stick[1] * stick[1];
  uint32_t charging = 0;
  float push;
  if (!(SqrtS(xSq + ySq) < 0.0f)) {
    push = SqrtS(xSq + ySq) > 1.0f ? 1.0f : SqrtS(xSq + ySq);
  } else {
    push = 0.0f;
  }
  actor::actorMindInst_s* const mind = actor::ActorOf(actor)->mind;
  actor::actorMindGoalListClear(mind);
  if (!(push > kStandBelow)) {
    *entity::entityBodyPinataGetStickPush(actor::ActorOf(actor)->body) = 1.0f;
    AddTransitionGoal(mind, kTransitionStand);
    return 0;
  }

  actor::actorBodyInst_s* const body = actor::ActorOf(actor)->body;
  const float x = stick[0];
  const float y = stick[1];
  // Frame rate fix: the original keeps 0.7 of the smoothed push each frame, so above 30 fps it follows the stick sooner
  // and the pinata stops turning on the spot early. Kept per console frame over the frame's seconds instead.
  const bool timed = frame_rate::Enabled();
  const float keep = timed ? frame_rate::KeepOver(kSmoothKeep, frame_rate::FrameSeconds()) : kSmoothKeep;
  const float take = timed ? 1.0f - keep : kSmoothTake;
  const float kept = *entity::entityBodyPinataGetStickPush(body) * keep;
  *entity::entityBodyPinataGetAnimSpeed(body) = level->animSpeed;
  const float smoothed = kept + push * take;
  *entity::entityBodyPinataGetStickPush(body) = smoothed;
  float recip = ml::mlFastInvSqrt(x * x + y * y);
  float dirA = recip * y;
  float dirB = recip * x;
  if (dirA != 0.0f || dirB != 0.0f) {
    cam::camVirtGetDirVec(camera, &vec);
    ml::mlVecGetYaw(&vec, &sticks[0]);
    float heading;
    if (dirA == 0.0f && dirB == 0.0f) {
      heading = 0.0f;
    } else {
      heading = math::mathATan2(dirB, dirA);
    }
    const float aSq = dirA * dirA;
    vec = {};
    const float cameraYaw = sticks[0] - ml::kHalfPi;
    const float lengthSq = aSq + dirB * dirB;
    ml::mlVecMeAddYawDist(&vec, heading - cameraYaw, SqrtS(lengthSq));
    dirA = vec.x;
    dirB = vec.z;
    recip = ml::mlFastInvSqrt(dirB * dirB + dirA * dirA);
    dirA *= recip;
    dirB *= recip;
  }

  const float stickA = dirA * push;
  const float stickB = dirB * push;
  sticks[0] = stickA;
  sticks[1] = stickB;
  float speed = push * kSpeedPerStick + 0.5f;
  speed = std::min(speed, level->maxSpeed);
  const uint32_t flagged = entity::entityBodyPinataGetTurnFlag(body);
  *entity::entityBodyPinataGetWalkSpeed(body) = speed;
  float wanted = 0.0f;
  if (stickA != 0.0f || stickB != 0.0f) {
    wanted = math::mathATan2(stickB, stickA);
  }
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(actor, &rot);

  // The angle from the pinata's yaw to the stick, wrapped into a turn and made positive: the fraction of a turn less
  // its nearest whole (fctid, fcfid, frsp, then a double subtract and multiply), back to radians.
  const float turns = (wanted - rot.y) * ml::kInverseTwoPi;

  bool turn = false;
  if (static_cast<int32_t>(level->canTurn) != 0) {
    const float turnLimit = flagged != 0 ? kFlaggedTurnLimit : settings->turnLimit;
    const int64_t whole = ConvertToInt64(static_cast<double>(turns));
    const float wholeTurns = static_cast<float>(static_cast<double>(whole));
    const float off = std::fabs(static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPiDouble));
    if (smoothed < settings->slowPush && off > kTurnOnTheSpot) {
      turn = true;
    } else if (off > turnLimit * kDegrees) {
      turn = true;
    }
  }
  if (turn) {
    if (flagged == 0) {
      AddTransitionGoal(mind, kTransitionTurn);
      return charging;
    }
  } else {
    if (level->noCharge == 0 && push > settings->chargePush) {
      charging = 1;
    }
    if (flagged != 0) {
      AddTransitionGoal(mind, kTransitionWalk);
    }
  }
  support::supportActorMindGoalAdd_SetActorPadSticksX(mind, sticks, kZeroV2);
  return charging;
}
DETIP_NATIVE(sub_823EE158, PlayerMove);

// entitySceneControlPinataMateMiniGameTickPlaying(inst, game, camera, step, halted, loathersMove, finished): one tick of
// the maze. The heart meter fades out while the player is near it on screen; a hazard's spin turns the player, a
// Loather's stun waits out (both freeze the Loathers: *loathersMove = 0); else the A button offers to end the game (or
// while held runs the ending clock) or the stick moves the player. The clock runs down; the mate walks to its spot and
// reacts; the nearest maze object is touched (a pickup, a hazard, a Loather: HandleExplosion) or a Loather near enough
// starts to chase (state 6). A full meter throbs once and opens the mate's speech bubble; reaching the mate with a full
// meter, running out of time with no spin left, or of lives, sets *finished. The back button ends the game (state 6
// once the state's time is past the settings' wait). *halted is the Loathers' tick argument.
void TickPlaying(Inst* inst, Play* game, cam::camVirt_s* camera, float step, uint32_t* halted, uint32_t* loathersMove, uint32_t* finished) {
  ml::mlVec playerPos;
  ml::mlVec matePos;
  ml::mlVec meterPos;
  float pixel[2];
  float width;
  float height;

  float clockRate = 1.0f;
  uint32_t charging = 0;
  avatar::avatarPosGet(game->player, &playerPos);
  avatar::avatarPosGet(game->mate, &matePos);
  ui::uiMateMiniGame_s* const ui = game->ui;
  if (ui != nullptr) {
    ui::MateMiniGame__SetTimerValue(ui, game->time);
  }

  if (game->bubble != nullptr) {
    ui::uiXuiElementGetPosition(ui::uiXuiObjectGetHandle(game->bubble), &meterPos);
    ui::uiXuiElementGetBounds(ui::uiXuiObjectGetHandle(game->bubble), &width, &height);
    // Native: in canvas units, where the bubble is (support_core.h, supportCamMapPosToCanvas).
    if (support::supportCamMapPosToCanvas(&playerPos, pixel, nullptr, 1) != 0) {
      const float centreX = width * 0.5f + meterPos.x;
      const float centreY = height * 0.5f + meterPos.y;
      const float dx = (pixel[0] - centreX) / width;
      const float dy = (pixel[1] - centreY) / height;
      const float distance = SqrtS(dx * dx + dy * dy);
      if (distance < kMeterNear) {
        const float alpha = game->meterAlpha - step * kMeterFadeRate;
        game->meterAlpha = alpha;
        if (alpha < 0.0f) {
          game->meterAlpha = 0.0f;
        }
      } else {
        const float alpha = game->meterAlpha + step * kMeterFadeRate;
        game->meterAlpha = alpha;
        if (alpha > 1.0f) {
          game->meterAlpha = 1.0f;
        }
      }
      const float alpha = game->meterAlpha;
      const uint32_t element = ui::uiXuiObjectGetHandle(game->bubble);
      const ui::uiXuiClass_s* const elementClass = element != 0 ? ui::uiXuiElementClass() : nullptr;
      if (element != 0 && elementClass != nullptr) {
        const uint32_t cast = ui::uiXuiDynamicCast(element, elementClass);
        if (cast != 0) {
          void* object = nullptr;
          if (ui::uiXuiObjectFromHandle(cast, &object) >= 0 && object != nullptr) {
            ui::uiXuiElementSetOpacity(object, alpha);
          }
        }
      }
    }
  }

  if (game->spin > 0.0f) {
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(game->player, &rot);
    const float left = game->spin - step;
    game->spin = left;
    if (left > 0.0f) {
      float yaw = game->spinYaw + (game->settings->spinTime - left) * game->spinRate;
      rot.y = yaw;
      while (yaw > ml::kTwoPi) {
        yaw -= ml::kTwoPi;
      }
      rot.y = yaw;
    } else {
      game->spinDone = 1;
      rot.y = game->spinYaw;
    }
    avatar::avatarInst_s* const player = game->player;
    avatar::avatarRotSetPYR(player, &rot);
    actor::actorBodyInst_s* const body = actor::ActorOf(player)->body;
    if (body != nullptr) {
      actor::actorBodyRotationClearWantedRotation(body);
    }
    *loathersMove = 0;
  } else if (game->stun > 0.0f) {
    // Retail quirk: the stun is tested again as a word, which a positive float never makes 0.
    if (std::bit_cast<uint32_t>(game->stun) != 0) {
      const float left = game->stun - game->player->_timer.secs;
      const float stun = std::max(left, 0.0f);
      game->stun = stun;
      if (stun == 0.0f) {
        game->spinDone = 1;
      }
    }
  } else {
    bool move = true;
    if (game->canEnd != 0) {
      if (mateMiniGameLookPressed(game)) {
        if (inst != nullptr) {
          AskToEnd(inst, inst->play.flags[10], 109);
          AskToEnd(inst, inst->play.flags[11], 108);
          if (static_cast<int32_t>(inst->gameEvent) == -1) {
            *ui::uiGetMiniGameOpen() = 0;
            fx::effectScreenBlur* const blur = inst->blur;
            if (blur != nullptr) {
              fx::effectScreenBlurRelease(blur);
              ui::uiMateMiniGame_s* const scene = inst->play.ui;
              inst->blur = nullptr;
              if (scene != nullptr) {
                ui::MateMiniGame__MeShowAll(scene);
              }
            }
          } else {
            inst->uiOpen = 1;
            *ui::uiGetMiniGameOpen() = 1;
          }
        }
        const entitySceneControlPinataMateMiniGameSettings_s* settings = game->settings;
        *halted = 1;
        game->ending = settings->endingTime;
        move = false;
      } else if (mateMiniGameLookHeld(game)) {
        const entitySceneControlPinataMateMiniGameSettings_s* settings = game->settings;
        *halted = 1;
        clockRate = settings->endingClockRate;
        move = false;
      }
    }
    if (move) {
      float stick[2];
      mateMiniGameStick(game, stick);  // native: the pad's, or the mouse's
      charging = PlayerMove(stick, game->player, camera, game->followCamera, game->maze->level, game->settings);
    }
  }

  if (game->ending > 0.0f) {
    const entitySceneControlPinataMateMiniGameSettings_s* settings = game->settings;
    game->ending -= step;
    clockRate = settings->endingClockRate;
  }
  const float heartWait = game->heartWait - step;
  game->time -= clockRate * step;
  game->heartWait = heartWait;
  if (heartWait < 0.0f) {
    game->heartWait = 0.0f;
  }

  // The mate on its spot, the player's squared distance to it in the ground plane.
  const support::supportPinataMateMiniGameLevel_s* const level = game->maze->level;
  const float mateX = level->mateX;
  const float mateZ = level->mateZ;
  matePos.x = mateX;
  matePos.z = mateZ;
  actor::actorPosSet(game->mate, &matePos);
  const float playerX = playerPos.x;
  const float playerZ = playerPos.z;
  const float dx = mateX - playerX;
  const float dz = mateZ - playerZ;
  const float mateDistSq = dx * dx + dz * dz;
  meShowReactionsOfTarget(game->mate, mateDistSq, game->time, game);
  SetActorFacingActor(game->mate, game->player);

  if (game->lives > 0) {
    float nearestDistSq = 0.0f;
    support::supportPinataMateMiniGame_s* const maze = game->maze;
    supportPinataMateMiniGameLoather_s* const nearest = support::supportPinataMateMiniGameLoatherFindNearest(&maze->loathers, &playerPos, &nearestDistSq, 255, 1);
    if (nearest != nullptr) {
      const uint32_t flags = nearest->unit->flags;
      float reach;
      if ((flags & support::kMateMiniGameUnitPickups) != 0) {
        reach = maze->level->pickupReach * kPickupReachScale;
      } else {
        reach = maze->level->pickupReach;
      }
      reach *= reach;
      const float distSq = nearestDistSq;
      if (distSq < reach) {
        if (charging != 0 || (flags & support::kMateMiniGameUnitColour) == 0) {
          HandleExplosion(game, nearest);
        }
      } else {
        // A Loather is the chase candidate itself; anything else gives way to the nearest chasing Loather.
        supportPinataMateMiniGameLoather_s* chaser = nearest;
        float chaserDistSq = distSq;
        if ((flags & support::kMateMiniGameUnitOptional) == 0) {
          chaser = nullptr;
          chaserDistSq = 0.0f;
          supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
          for (supportPinataMateMiniGameLoather_s* object = LoathersBegin(maze); object < end; ++object) {
            const uint32_t objectFlags = object->unit->flags;
            if ((objectFlags & support::kMateMiniGameUnitOptional) == 0 || (objectFlags & support::kMateMiniGameUnitInactive) != 0) {
              continue;
            }
            const float ox = playerX - object->position.x;
            const float oz = playerZ - object->position.z;
            const float objectDistSq = ox * ox + oz * oz;
            if (chaser == nullptr || objectDistSq < chaserDistSq) {
              chaser = object;
              chaserDistSq = objectDistSq;
            }
          }
        }
        if (chaser != nullptr) {
          const float chase = maze->level->chaseReach;
          if (chaserDistSq < chase * chase && chaser->state != static_cast<int32_t>(kObjectChase)) {
            support::supportPinataMateMiniGameLoatherSetState(chaser, kObjectChase, game);
          }
        }
      }
    }
  }

  // The meter full: one throb, the mate's speech bubble at the time left (the time also written into the settings'
  // line wait), the pair's callouts.
  if (!(game->hearts < game->heartsNeeded) && game->meterFull == 0) {
    char cue[kMateMiniGameCueNameSize];
    std::memcpy(cue, kCueHeartMeterThrob, sizeof(kCueHeartMeterThrob));
    std::memset(cue + sizeof(kCueHeartMeterThrob), 0, sizeof(cue) - sizeof(kCueHeartMeterThrob));
    game->meterFull = 1;
    PlayUiCue(cue);
    entitySceneControlPinataMateMiniGameSettings_s* const settings = inst->play.settings;
    const float time = game->time;
    settings->lineWait = time;
    game->meterFull = 1;
    const uint32_t atMazePoint = inst->play.followCamera == 0 ? 1u : 0u;
    entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, inst->meterFullText, 0, time, 0, atMazePoint, inst->bubbleAngle);
    avatar::avatarInst_s* const player = inst->play.player;
    avatar::avatarCalloutExec(&player->_callout, 102, nullptr, nullptr, player, player);
    avatar::avatarInst_s* const mate = inst->play.mate;
    avatar::avatarCalloutExec(&mate->_callout, 102, nullptr, nullptr, mate, mate);
  }

  bool over = false;
  bool reached = false;
  if (game->meterFull != 0) {
    const float reach = game->maze->level->mateReach;
    reached = mateDistSq < reach * reach;
  }
  if (reached) {
    if (game->over == 0) {
      avatar::avatarInst_s* const player = game->player;
      if (player->scene.get() != nullptr) {
        avatar::avatarCalloutExec(&player->_callout, 102, nullptr, nullptr, player, player);
        PlayUiCue(game->settings->reachedCue.c_str());
      }
      game->over = 1;
    }
    over = true;
  } else if (game->over != 0) {
    over = true;
  } else {
    if (game->time > 0.0f || game->spin > 0.0f) {
      over = game->lives == 0 && !(game->spin > 0.0f);
    } else {
      over = true;
    }
  }
  if (over) {
    *finished = 1;
  }

  // The back button: the abilities greyed, and past the settings' wait the game ends.
  if ((pad::padInfoGetCurrentFrame(game->pad2)->buttons04 & kButtonBack) != 0) {
    garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
    ui::uiXuiSystem_s* const xuiSystem = ui::uiSystemInstGetXuiSystem();
    const uint32_t id = garden::gardenMainGetUiSceneHandle(garden);
    if (xuiSystem != nullptr) {
      void* const scene = ui::uiXuiHandleManagerGetInstance(ui::uiXuiSystemGetHandleManager(xuiSystem), id);
      if (scene != nullptr) {
        for (const uint32_t ability : kBackAbilities) {
          ui::uiScenePinataModifyAbility(scene, ability, 0);
        }
      }
    }
    const entitySceneControlPinataMateMiniGameSettings_s* settings = inst->play.settings;
    const float elapsed = inst->stateTime;
    inst->play.over = 0;
    *loathersMove = 0;
    if (elapsed > settings->stateWait) {
      meChangeState(inst, 6);
    }
  }
}
DETIP_NATIVE(sub_823F04D8, TickPlaying);

// meRollEndBonuses(inst): once the mate is reached, the two bonus chances rolled again (one draw of the game's random
// numbers each): the twin bonus when every heart wanted was taken (the hearts equal to the twin count, the level 6 or
// more), at the settings' twin chance; the wild card when the maze took no longer than the level's fast time and the
// mini game's level is at least six, at the settings' wild card chance.
void meRollEndBonuses(Inst* inst) {
  Play& play = inst->play;
  const uint32_t over = play.over;
  if (play.topLevel != 0 && play.hearts == play.twinHearts && over != 0) {
    const float random = actor::RandomUnit();
    const float chance = play.settings->twinChance;
    play.won = random > chance ? 0u : 1u;
  }
  const support::supportPinataMateMiniGameLevel_s* const level = play.maze->level;
  const float taken = level->totalTime - play.time;
  if (!(taken > level->fastTime) && over != 0 && *ui::uiGetMiniGameLevel() >= 6u) {
    const float random = actor::RandomUnit();
    const float chance = play.settings->wildCardChance;
    play.perfect = random > chance ? 0u : 1u;
  }
}
DETIP_NATIVE(sub_823F0E48, meRollEndBonuses);

// meStartResults(inst): the results screen's count up seeded (the time taken, the time left as money, the hearts
// short, the play's count, two 0.3 second delays), its labels given their text, its times, money, hearts and coins
// zeroed, the press A text set, its close callback hooked, and its rows hidden until they count up.
void meStartResults(Inst* inst) {
  static constexpr ResultsLabel kTitle = {&ui::uiMateMiniGameResults_s::titleLabel, "titleLabel"};                      // 0x821319D8
  static constexpr ResultsLabel kFinishTime = {&ui::uiMateMiniGameResults_s::finishTimeLabel, "finishTimeLabel"};            // 0x821319E4
  static constexpr ResultsLabel kTotalTime = {&ui::uiMateMiniGameResults_s::totalTimeLabel, "totalTimeLabel"};              // 0x821319F4
  static constexpr ResultsLabel kTwinBonus = {&ui::uiMateMiniGameResults_s::twinBonusLabel, "twinBonusLabel"};              // 0x82131A04
  static constexpr ResultsLabel kHeartsRemaining = {&ui::uiMateMiniGameResults_s::heartsRemainingLabel, "heartsRemainingLabel"};  // 0x82131A14
  static constexpr ResultsLabel kWildCardBonus = {&ui::uiMateMiniGameResults_s::wildCardBonusLabel, "wildCardBonusLabel"};      // 0x82131A2C
  static constexpr ResultsLabel kTimeRemaining = {&ui::uiMateMiniGameResults_s::timeRemainingLabel, "timeRemainingLabel"};      // 0x82131A40
  static constexpr ResultsLabel kCoinBonus = {&ui::uiMateMiniGameResults_s::coinBonusLabel, "coinBonusLabel"};              // 0x82131A54
  using Results = ui::uiMateMiniGameResults_s;
  static constexpr ui::uiXuiHandle Results::*kHiddenRows[] = {&Results::finishTimeLabel, &Results::finishTime, &Results::totalTimeLabel, &Results::totalTime, &Results::twinBonusLabel, &Results::wildCardBonusLabel, &Results::heartsRemainingLabel, &Results::heartsRemaining, &Results::timeRemainingLabel, &Results::timeRemaining, &Results::coinBonusLabel, &Results::coinBonus, &Results::pressButtonLabel};
  Play& play = inst->play;
  const float left = play.time;
  const float total = inst->timeLimit;
  inst->resultsStep = 0;
  inst->finishTime = total - left;
  inst->resultsWord = 0;
  inst->resultsDelay = kResultsDelay;
  inst->heartsLeft = static_cast<uint32_t>(play.twinHearts) - static_cast<uint32_t>(play.hearts);
  inst->resultsTimer = kResultsDelay;
  inst->money = left;
  inst->resultsStarted = 1;
  inst->coinBonus = static_cast<uint32_t>(play.counted);
  SetResultsLabel(inst, kTitle);
  SetResultsLabel(inst, kFinishTime);
  ui::MateMiniGameResults__SetFinishTime(inst->results, 0.0f);
  SetResultsLabel(inst, kTotalTime);
  ui::MateMiniGameResults__SetTotalTime(inst->results, 0.0f);
  SetResultsLabel(inst, kTwinBonus);
  SetResultsLabel(inst, kHeartsRemaining);
  ui::MateMiniGameResults__SetHeartsRemaining(inst->results, 0);
  SetResultsLabel(inst, kWildCardBonus);
  SetResultsLabel(inst, kTimeRemaining);
  ui::MateMiniGame__SetMoneyValue(inst->results, 0.0f);
  SetResultsLabel(inst, kCoinBonus);
  ui::MateMiniGameResults__SetCoinBonus(inst->results, 0);
  const char16_t* const pressA = ui::uiLocTextPinataGetPressAButtonText(inst->textTable);
  ui::uiTextExpandIconTokens(inst->results->html, pressA, 0, 1, 7, 1);
  inst->results->closed = ResultsClosed;
  inst->results->closedData = inst;
  for (const auto element : kHiddenRows) {
    ui::uiXuiElementSetShow(inst->results->*element, 0);
  }
}
DETIP_NATIVE(sub_823F0F88, meStartResults);

// entitySceneControlPinataMateMiniGameHandleExplosion(game, object): the player touched a maze object.
//   A pickup: taken (state 1). A heart adds to the meter (its next pip filled, all of them flashing once full), plays
//   the next pickup cue, pays the settings' credit for every heart past the meter and the twin credit for the twin
//   heart, and the mate keeps still for two seconds.
//   A Loather whose fuse is out: a life lost, the stun, the time penalty, the Loather blown (state 3) and the player
//   hurt (state 51) while lives remain.
//   Anything else (a hazard): a life lost, the spin from the player's yaw, the time penalty, the object set to state 2,
//   and the mate scared and made to stand.
// A hit sets off the armed Loathers near the object.
void HandleExplosion(Play* game, supportPinataMateMiniGameLoather_s* object) {
  const uint32_t flags = object->unit->flags;
  if ((flags & support::kMateMiniGameUnitPickups) != 0) {
    support::supportPinataMateMiniGameLoatherSetState(object, kObjectTaken, game);
    if ((object->unit->flags & support::kMateMiniGameUnitPickups) != support::kMateMiniGameUnitHeart) {
      return;
    }
    ui::uiMateMiniGame_s* const ui = game->ui;
    ++game->hearts;
    if (ui != nullptr) {
      ui::uiXuiControlPlayVisualRangeEx(ui->hearts[ui->heartsMade], kTimelineFill, nullptr, kTimelineFilled, 1);
      const uint32_t filled = ui->heartsMade + 1;
      const uint32_t pips = ui->heartsTotal;
      ui->heartsMade = filled;
      if (!(pips > filled) && filled != 0) {
        for (uint32_t i = 0; i < ui->heartsMade; ++i) {
          ui::uiXuiControlPlayVisualRangeEx(ui->hearts[i], kTimelineFlash, kTimelineFlash, kTimelineEndFlash, 1);
        }
      }
    }
    const uint32_t pickups = game->cueCount;
    game->cueCount = pickups + 1;
    // Retail quirk: the cue is the name at play +(n + 2) * 128, so past the twelfth pickup it reads on past the names.
    const char* const cueName = reinterpret_cast<const char*>(game->cueNames[0]) + pickups * kMateMiniGameCueNameSize;
    PlayUiCue(cueName);
    if (game->hearts > game->heartsNeeded) {
      player::playerInst_s* const player = TutorialOrLocalPlayer();
      player::playerCreditsCredit(player, game->settings->extraHeartCredit);
    }
    if (game->hearts == game->twinHearts) {
      player::playerInst_s* const player = TutorialOrLocalPlayer();
      player::playerCreditsCredit(player, game->settings->twinHeartCredit);
    }
    game->heartWait = kHeartWait;
    return;
  }

  if ((flags & support::kMateMiniGameUnitOptional) != 0) {
    if (object->timer > 0.0f) {
      return;
    }
    const entitySceneControlPinataMateMiniGameSettings_s* settings = game->settings;
    ui::uiMateMiniGame_s* const ui = game->ui;
    --game->lives;
    game->stun = settings->spinTime;
    if (ui != nullptr) {
      ui::MateMiniGame__DecrementLife(ui);
    }
    const float penalty = game->settings->timePenalty;
    const float time = game->time;
    game->hurt = 1;
    game->time = time - penalty;
    support::supportPinataMateMiniGameLoatherSetState(object, kObjectBlown, game);
    if (game->lives > 0) {
      meRunActorState(game->player, kPlayerStateHurt);
    }
    SetOffNearbyLoathers(game, object);
    game->spinDone = 0;
    return;
  }

  game->spin = game->settings->spinTime;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(game->player, &rotation);
  const int32_t lives = game->lives;
  ui::uiMateMiniGame_s* const ui = game->ui;
  game->spinYaw = rotation.y;
  game->lives = lives - 1;
  if (ui != nullptr) {
    ui::MateMiniGame__DecrementLife(ui);
  }
  const float penalty = game->settings->timePenalty;
  const float time = game->time;
  game->hurt = 1;
  game->time = time - penalty;
  support::supportPinataMateMiniGameLoatherSetState(object, kObjectHazardHit, game);
  actor::actorMindInst_s* const mind = actor::ActorOf(game->mate)->mind;
  AddTransitionGoal(mind, kTransitionScared);
  AddWaitForFlagGoal(mind, actor::actorBodyFlagGetName(actor::kBodyFlagIsStanding));
  SetOffNearbyLoathers(game, object);
  game->spinDone = 0;
}
DETIP_NATIVE(sub_823F1290, HandleExplosion);

// meShowReactionsOfTarget(mate, distSq, time, game): the mate's reaction to the player. With the meter not yet full and
// the player near (the level's near distance), the mate comes forward (state 30), and at most every three seconds turns
// to the player, takes it as its opponent and throws at it; the reaction goal is then queued on the next call once the
// player is away. Otherwise after a heart it waits (state 5), and while its mind is free it cheers (31, or 86 when the
// time is short: below the level's hurry time) once the meter is full, or urges the player on (22) when time is short.
void meShowReactionsOfTarget(avatar::avatarInst_s* mate, float distSq, float time, Play* game) {
  const uint32_t meterFull = game->meterFull;
  const uint32_t hurry = time < game->maze->level->hurryTime ? 1u : 0u;
  const float near = game->maze->level->nearMate;
  if (distSq < near * near && meterFull == 0) {
    if (!MindBusy(actor::ActorOf(mate)->mind)) {
      meRunActorState(mate, kMateStateCome);
    }
    if (!(game->throwWait > 0.0f)) {
      avatar::avatarInst_s* const thrower = game->mate;
      avatar::avatarInst_s* const target = game->player;
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::ActorOf(thrower)->mind, target, kTurnToFaceTime);
      support::supportPinataMsg_Send_SetOpponent(thrower, target);
      game->throwWait = kThrowWait;
      support::supportPinataFightCreateProjectile(thrower, 0, target);
    }
    if (game->followCamera == 0) {
      game->reacted = 1;
    }
    game->goalPending = 1;
    return;
  }
  if (game->goalPending != 0) {
    actor::actorMindInst_s* const mind = actor::ActorOf(mate)->mind;
    actor::actorMindGoalListClear(mind);
    PushGoal(mind, actor::actorMindGoalId_GetStandingQuick);
    game->goalPending = 0;
    return;
  }
  if (game->heartWait > 0.0f) {
    if (!MindBusy(actor::ActorOf(mate)->mind)) {
      meRunActorState(mate, kMateStateWait);
    }
    return;
  }
  const bool busy = MindBusy(actor::ActorOf(mate)->mind);
  if (meterFull != 0) {
    if (!busy) {
      meRunActorState(mate, hurry != 0 ? kMateStateCheerHurry : kMateStateCheer);
    }
    return;
  }
  if (hurry != 0 && !busy) {
    meRunActorState(mate, kMateStateHurry);
  }
}
DETIP_NATIVE(sub_823F1770, meShowReactionsOfTarget);

}  // namespace detip::native::entity::scenecontrol::mateminigame
