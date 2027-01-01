// support_pinata_avatar_sweet_netsync, native: a sweet's net sync: its create message, and the live messages that keep
// the other box's copy in step when a sweet is hit like a golf ball, flicked, or changes colour.

#include <bit>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/sweet_tags.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr uint32_t kFoodSourceSweet = 10;

// The modes a golf shot's message sets: flying, then resting on the ground or rolling.
constexpr int32_t kNextModeRolling = 5;
constexpr int32_t kNextModeResting = 3;

// The live messages: a golf shot (201), a colour (239) and a flick's move (247, on the unreliable channel).
constexpr uint32_t kMsgGolfShot = 201;
constexpr uint32_t kMsgColour = 239;
constexpr uint32_t kMsgFlick = 247;
constexpr uint32_t kChannelFlick = 2;
constexpr int32_t kCalloutGolfShot = 135;

constexpr float kFarAway = std::bit_cast<float>(0x4B18967Fu);  // 0x82161208, 9999999
constexpr float kThrownScaleStep = 3.0f;                       // 0x8212B3DC

// The juice's landing flags (+0x324, unknown_1C[1] of its speech events, as support_pinata_avatar_sweet.cpp names
// them): bit 0 the host has sent the landing, bit 1 the landing stops it on x and z.
uint32_t& JuiceLandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

}  // namespace

// _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize(): the size of the current create params the original
// reports, 316 bytes: the record up to the next wanted mode (the colour at +0x140 lies past it, as stage 1 has it).
uint32_t _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize() {
  return static_cast<uint32_t>(offsetof(supportPinataAvatarSweetCreateParams_s, unknown_13C));
}
DETIP_NATIVE(sub_82351F50, _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize);

// supportPinataAvatarSweetNetSyncPackCreate(avatar, sweet, buffer, bit): the sweet's mode, previous mode and next
// wanted mode packed at *bit, which moves on; a coloured sweet adds its colour (its golf par byte).
void supportPinataAvatarSweetNetSyncPackCreate([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetPack();
  net::netPackInstCompressTo(pack, buffer, &sweet->mode, 0, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->prevMode, 1, *bit);
  net::netPackInstCompressTo(pack, buffer, &sweet->nextWantedMode, 2, *bit);
  const uint32_t next = *bit + PackBits(pack);
  *bit = next;
  if (!tags::IsGolfSweet(sweet->avatar->_pinata.tag)) {
    return;
  }
  live::netPackInst_s* colourPack = net::netPackGetPinataRequirementsPack();
  const uint32_t colour = sweet->golfPar;
  net::netPackInstCompressTo(colourPack, buffer, &colour, 0, next);
  *bit += PackBits(colourPack);
}
DETIP_NATIVE(sub_8256AFF8, supportPinataAvatarSweetNetSyncPackCreate);

// supportPinataAvatarSweetNetSyncUnpackCreate(avatar, params, buffer, bit): the create message read into params, the
// colour too for a coloured sweet's tag, *bit moved on past it.
void supportPinataAvatarSweetNetSyncUnpackCreate([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweetCreateParams_s* params, const uint8_t* buffer, uint32_t* bit) {
  live::netPackInst_s* pack = net::netPackGetPinataSweetPack();
  net::netPackInstCompressFrom(pack, buffer, &params->mode, 0, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->prevMode, 1, *bit);
  net::netPackInstCompressFrom(pack, buffer, &params->nextWantedMode, 2, *bit);
  const uint32_t next = *bit + PackBits(pack);
  *bit = next;
  if (!tags::IsGolfSweet(params->tag)) {
    return;
  }
  live::netPackInst_s* colourPack = net::netPackGetPinataRequirementsPack();
  net::netPackInstCompressFrom(colourPack, buffer, &params->colour, 0, next);
  *bit += PackBits(colourPack);
}
DETIP_NATIVE(sub_8256B0C0, supportPinataAvatarSweetNetSyncUnpackCreate);

// supportPinataAvatarSweetNetSyncCreateExecute(avatar, sweet, params): the sweet set up from its create params: a food
// source in the scene of the params' state when it has none, its mode, a far away position, the thrown scale step, the
// modes and colour from the params, the colour applied.
void supportPinataAvatarSweetNetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetCreateParams_s* params) {
  if (sweet->foodSource == nullptr) {
    app::appScene_s* scene = appSceneGetSceneInState(params->sceneState);
    sweet->foodSource = scene::scenePinataFoodSourceInsert(&PinataOf(scene)->foodSource, avatar, avatar, nullptr, kFoodSourceSweet, 1);
  }
  supportPinataAvatarSweetSetMode(avatar, sweet, params->mode);
  avatar::avatarInst_s* owner = sweet->avatar;
  sweet->timer = kFarAway;
  sweet->healthyTime = kFarAway;
  sweet->rottingTime = kFarAway;
  sweet->scaleStep = kThrownScaleStep;
  sweet->prevMode = params->prevMode;
  sweet->wantedMode = params->mode;
  sweet->nextWantedMode = params->nextWantedMode;
  sweet->golfPar = static_cast<uint8_t>(params->colour);
  supportPinataAvatarSweetApplyColour(owner, sweet);
}
DETIP_NATIVE(sub_8256B178, supportPinataAvatarSweetNetSyncCreateExecute);

// supportPinataAvatarSweetNetSyncSendFlick(avatar, sweet, velocity, sessionKey, lifted): message 201 to every member of
// the session: the avatar, the velocity (packed as a position of the active scene), whether it was lifted, the session
// key and whether the sweet will roll.
void supportPinataAvatarSweetNetSyncSendFlick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t sessionKey, uint32_t lifted) {
  uint8_t* buffer = GetDataBuffer(1);
  PackGameId(buffer, avatar);
  app::appScene_s* scene = ActiveScene();
  uint32_t bit = ml::mlNetPosCompressTo(buffer, velocity, kGameIdBits, scene, 1) + kGameIdBits;
  live::netPackInst_s* boolPack = net::netPackPinataGetBoolPack();
  live::netPackInst_s* keyPack = net::netPackGetSessionKeyPack();
  uint32_t value = lifted != 0 ? 1u : 0u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bit);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(sessionKey)));
  bit += FirstEntryBits(boolPack);
  net::netPackInstCompressTo(keyPack, buffer, &value, 0, bit);
  value = sweet->nextWantedMode == kNextModeRolling ? 1u : 0u;
  bit += FirstEntryBits(keyPack);
  net::netPackInstCompressTo(boolPack, buffer, &value, 0, bit);
  const uint32_t bits = FirstEntryBits(boolPack) + bit;
  SendToSessionMembers(kMsgGolfShot, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8256B260, supportPinataAvatarSweetNetSyncSendFlick);

// supportPinataAvatarSweetNetSyncHandleGolfShot(avatar, sweet, msg, offset): message 201 received: the sweet hit as a
// golf shot from where it is: a lifted shot is moved on by its velocity for this tick's time (none while the scene's
// time stands still), one along the ground is set on the surface (and then put back where it was, as the original
// does). Its velocity and the avatar's position are set, the juice's landing flags cleared and the golf shot callout
// run.
void supportPinataAvatarSweetNetSyncHandleGolfShot(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, live::liveMsg_s* msg, uint32_t offset) {
  if (avatar->scene == nullptr) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  app::appScene_s* scene = ActiveScene();
  ml::mlVec velocity;
  uint32_t bit = ml::mlNetPosCompressFrom(buffer, &velocity, kGameIdBits, scene, 1) + kGameIdBits;
  bit += net::netPackPinataCompressBoolFrom(buffer, &sweet->isGolfChip, bit);
  bit += net::netPackCommonCompressSessionKeyFrom(buffer, &sweet->sessionKeyOfPlayerFlickingSweet, bit);
  uint32_t rolling = 0;
  net::netPackPinataCompressBoolFrom(buffer, &rolling, bit);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  sweet->initialShotPos = pos;
  supportPinataAvatarSweetSetGolfShot(avatar, sweet);
  const uint32_t golf = sweet->isGolfChip;
  sweet->wantedMode = kSweetModeFlying;
  sweet->nextWantedMode = rolling != 0 ? kNextModeRolling : kNextModeResting;
  if (golf != 0) {
    app::appScene_s* own = avatar->scene;
    float time = 0.0f;
    if (!(own->timer.pauseTimer > 0.0f)) {
      time = own->timer.scale * app::appGetDeltaTick();
    }
    pos += velocity * time;
  } else {
    velocity.y = 0.0f;
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarMtxBuild(avatar);
    supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, &pos, nullptr);
  }
  JuiceLandingFlags(JuiceOf(avatar)) &= ~3u;
  pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
  pinata->velocity = velocity;
  avatar::avatarPosSet(avatar, &pos);
  avatar::avatarMtxBuild(avatar);
  ReleaseDataBuffer(buffer);
  avatar::avatarCalloutExec(&avatar->_callout, kCalloutGolfShot, nullptr, nullptr, avatar, avatar);
}
DETIP_NATIVE(sub_8256B4A8, supportPinataAvatarSweetNetSyncHandleGolfShot);

// supportPinataAvatarSweetNetSyncSendColour(avatar, sweet): message 239, the sweet's colour (its golf par byte), to
// every member of the session.
void supportPinataAvatarSweetNetSyncSendColour(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  uint8_t* buffer = GetDataBuffer(1);
  PackGameId(buffer, avatar);
  live::netPackInst_s* colourPack = net::netPackGetPinataRequirementsPack();
  const uint32_t colour = sweet->golfPar;
  net::netPackInstCompressTo(colourPack, buffer, &colour, 0, kGameIdBits);
  SendToSessionMembers(kMsgColour, buffer, PackBits(colourPack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8256B708, supportPinataAvatarSweetNetSyncSendColour);

// supportPinataAvatarSweetNetSyncSendFlickMove(avatar): message 247, the avatar's position and velocity, to every member
// of the session on channel 2; supportPinataAvatarSweetNetSyncHandleFlick receives it.
void supportPinataAvatarSweetNetSyncSendFlickMove(avatar::avatarInst_s* avatar) {
  const ml::mlVec move = PinataAvatarOf(avatar)->velocity;
  uint8_t* buffer = GetDataBuffer(1);
  PackGameId(buffer, avatar);
  const uint32_t bit = ml::mlNetPosCompressTo(buffer, &avatar->position, kGameIdBits, avatar->scene, 0) + kGameIdBits;
  const uint32_t bits = net::netPackPinataCompressAvatarMoveVecTo(buffer, &move, bit) + bit;
  SendToSessionMembers(kMsgFlick, buffer, bits, kChannelFlick);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8256B880, supportPinataAvatarSweetNetSyncSendFlickMove);

// supportPinataAvatarSweetNetSyncHandleFlick(avatar, sweet, msg, offset): message 247 received: the sweet flying, its
// velocity and position set from the message.
void supportPinataAvatarSweetNetSyncHandleFlick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, live::liveMsg_s* msg, uint32_t offset) {
  if (avatar->scene == nullptr) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  ml::mlVec pos;
  ml::mlVec move;
  const uint32_t bit = ml::mlNetPosCompressFrom(buffer, &pos, kGameIdBits, avatar->scene, 0) + kGameIdBits;
  net::netPackPinataCompressAvatarMoveVecFrom(buffer, &move, bit);
  supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeFlying);
  PinataAvatarOf(avatar)->velocity = move;
  avatar::avatarPosSet(avatar, &pos);
  avatar::avatarMtxBuild(avatar);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8256BA10, supportPinataAvatarSweetNetSyncHandleFlick);

}  // namespace detip::native::support
