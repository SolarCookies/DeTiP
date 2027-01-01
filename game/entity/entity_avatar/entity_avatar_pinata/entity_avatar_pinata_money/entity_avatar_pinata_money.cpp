// entity_avatar_pinata_money, native: the coins pinatas and props drop: their class, their messages and the credit a
// player gets when one is collected, their construction, their modes (thrown out, on the ground, sucked up by a
// cursor, picked up), their tick (the fall, bounces and garden walls, the pick up range of the players' cursors, the
// shrink and glow as they are picked up) and their _Serialise.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_pending.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_colour.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using avatar::avatarInst_s;
using ml::mlVec;
namespace fpu = ml::fpu;

namespace {

constexpr int32_t kDefIdMoney = 46;  // objDefId_e of the class

constexpr char kAidPrefix[] = {'a', 'i', 'd', '_'};  // what an aid name starts with

// The messages the money handles.
constexpr uint32_t kMsgInserted = 44;
constexpr uint32_t kMsgCursorGone = 128;
constexpr uint32_t kMsgCollected = 173;
constexpr uint32_t kMsgFly = 279;
constexpr uint32_t kMsgCanPickUp = 352;
constexpr uint32_t kMsgCanSuck = 442;

constexpr int32_t kCalloutBounce = 12;
constexpr int32_t kCalloutCollected = 39;
constexpr uint32_t kHitMaskGround = 4;
constexpr uint32_t kCursorPlayers = 2;

constexpr float kHalfSpread = 50.0f;                                 // 0x820E74EC
constexpr float kSpread = 100.0f;                                    // 0x8215C72C
constexpr float kSpinSpeed = 3.0f;                                   // 0x8212B3DC
constexpr float kGravity = 250.0f;                                   // 0x82161734
constexpr float kDrag = std::bit_cast<float>(0x3F7D70A4u);           // 0.99, 0x82161708
constexpr float kTerminalSpeed = -800.0f;                            // 0x821619B0
constexpr float kLift = std::bit_cast<float>(0x3DCCCCCDu);           // 0.1, 0x8215C720
constexpr float kWallBounce = -1.0f;                                 // 0x820F5ABC
constexpr float kBounceSpeed = -40.0f;                               // 0x821618FC: falling faster than this bounces
constexpr float kBounceKeep = std::bit_cast<float>(0x3F266666u);     // 0.65, 0x82161190
constexpr float kShrinkStart = std::bit_cast<float>(0x3F19999Au);    // 0.6, 0x820CC430
constexpr float kShrinkEnd = std::bit_cast<float>(0x3F99999Au);      // 1.2, 0x821611E8
constexpr float kGlowRate = std::bit_cast<float>(0x41055555u);       // 8.333, 0x82161D54
constexpr float kFlareSize = std::bit_cast<float>(0x3FE66667u);      // 1.8, 0x82161D40

constexpr uint32_t kNodeVec = 1014;      // mlVec
constexpr uint32_t kNodeAssetId = 1002;  // assetId_s

// Message 128: a cursor gone, by its session key (+4), a byte that is 0 for a cursor of this kind (+5).
struct CursorGoneMsg {
  obj::objMsg_s head;
  uint8_t key;
  uint8_t kind;
  uint8_t unknown_06[2];
};

// Messages 352 and 442: an answer at +4.
struct AnswerMsg {
  obj::objMsg_s head;
  uint32_t answer;
};

void CalloutExec(avatarInst_s* money, int32_t id) {
  avatar::avatarCalloutExec(&money->_callout, id, nullptr, nullptr, money, money);
}

// Picked up: it stops, keeps its scale to shrink from, and a star flare shows over it (lifted by its model's size);
// when this box's cursor took it, its worth is credited and its collected callout runs. Its journal entry unlocks.
void StartPickedUp(avatarInst_s* money) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  float lift = 0.0f;
  part->vp = {};
  part->originalScale = money->scale.y;
  mlVec pos;
  avatar::avatarPosGet(money, &pos);
  const db::dbModel_s* model = money->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* bounds = model->runtime->unit5;
    if (bounds != nullptr) {
      lift = std::fabs((money->_model.scale.z * bounds->boundingSphereRadius) * money->scale.z);
    }
  }
  pos.y += lift;
  auto* flare = static_cast<fx::effectStarFlare*>(Allocate(sizeof(fx::effectStarFlare)));
  if (flare != nullptr) {
    fx::effectStarFlare__effectStarFlare(flare, money->scene, pos, part->flareTexture, kFlareSize, 1.0f);
  }
  cursor::cursorInst_s* collector = part->collector;
  if (collector != nullptr && obj::IsLocal(reinterpret_cast<const obj::objInst_s*>(collector))) {
    entityAvatarPinataMoney_meCreditMoney(money);
    CalloutExec(money, kCalloutCollected);
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(avatar_support::PinataAvatarOf(money)->juice.tag);
}

// Flying: the coin falls with gravity and drag, bounces off the ground (slower each time, until it settles) and off the
// garden's walls.
void TickFlying(avatarInst_s* money, float step) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  mlVec& velocity = part->vp;
  const float vy = velocity.y - step * kGravity;
  // Frame rate fix: the original keeps 0.99 of the sideways speed each frame; kept per console frame of the step.
  const float drag = frame_rate::KeepOver(kDrag, step);
  velocity = {velocity.x * drag, vy, velocity.z * drag};
  if (vy < kTerminalSpeed) {
    velocity.y = kTerminalSpeed;
  }
  mlVec from;
  avatar::avatarPosGet(money, &from);
  mlVec to = from + velocity * step;
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(&money->scene->objhit);
  const int32_t hit = scene::sceneObjHitTestMovingPoint(hits, &from, &to, kHitMaskGround, 0u);
  scene::sceneObjHitUnlock(hits);
  // Frame rate fix: the original lifts the coin 0.1 every frame. Somewhere past 120 frames a second that gives a bounce back
  // more height than it loses, so the coin never settles. In the air the lift is per console frame of the step; on the
  // ground it stays whole, to put the coin clear of what it hit.
  if (step > 0.0f) {
    to.y = to.y + (hit != 0 ? kLift : kLift * frame_rate::ConsoleFrames(step));
  }
  // The garden's walls, half its width either side: the coin is held inside and its speed turned back.
  const float half = static_cast<float>(garden::gardenMainGetHalfSize(pinatajuice::JuiceOf(money)->garden));
  const float low = -half;
  float x = to.x;
  if (x < low) {
    x = low;
    to.x = low;
    velocity.x *= kWallBounce;
  }
  float z = to.z;
  if (z < low) {
    z = low;
    to.z = low;
    velocity.z *= kWallBounce;
  }
  if (x > half) {
    velocity.x *= kWallBounce;
    to.x = half;
  }
  if (z > half) {
    velocity.z *= kWallBounce;
    to.z = half;
  }
  avatar::avatarPosSet(money, &to);
  if (hit == 0) {
    return;
  }
  if (!(velocity.y < kBounceSpeed)) {
    entityAvatarPinataMoneySetMode(money, kMoneyModeSettled);
    return;
  }
  velocity *= kBounceKeep;
  velocity.y = -velocity.y;
  CalloutExec(money, kCalloutBounce);
}

// On the ground: each of the two players' cursors in reach (its marker's tokens' longer reach, at least the coin's
// collect distance) collects it: the host starts sucking it up, a client asks the host when the cursor's player is
// past the starter stage. The loop does not stop after the first. The original reads the cursors from guest address 20
// and 24 when the coin is in no scene.
void TickOnGround(avatarInst_s* money) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  if (part->canBeCollected == 0 || part->givenToHelper != 0) {
    return;
  }
  for (uint32_t player = 0; player < kCursorPlayers; ++player) {
    app::appScene_s* scene = money->scene;
    cursor::cursorMain_s* cursors = scene != nullptr ? cursor::cursorMainGetWorkspace(scene) : nullptr;
    cursor::cursorInst_s* cursor = cursor::cursorMainGetPlayerCursor(cursors, player);
    if (cursor == nullptr) {
      continue;
    }
    const cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
    float reach = cursor::cursorMarkerGetTokenReach(marker, 0u);
    const float other = cursor::cursorMarkerGetTokenReach(marker, 1u);
    reach = std::max(other, reach);
    float range = part->tuning.collectDistance;
    range = std::max(range, reach);
    const float distance = avatar::avatarPosGetDistanceToPoint(money, cursor::cursorInstGetPos(cursor));
    if (!(range > distance)) {
      continue;
    }
    if (live::liveSessionInstIsClient(0u) == 0) {
      part->distance = distance;
      part->collector = cursor;
      part->canBeCollected = 0u;
      entityAvatarPinataMoneySetMode(money, kMoneyModeCollecting);
      continue;
    }
    player::playerInst_s* owner = player::playerInstGetFromKey(cursor::cursorInstGetPlayerKey(cursor));
    if (owner != nullptr && player::playerInstGetStage(owner) != 0) {
      entityAvatarPinataMoneyNetSyncSendCollectRequest(cursor, money);
      part->canBeCollected = 0u;
    }
  }
}

// Collecting: the coin's distance to its cursor shrinks by the collect rate and it moves along the line to it, until it
// is closer than the pick up distance.
void TickCollecting(avatarInst_s* money) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  // Frame rate fix: the original keeps the collect rate's share of the distance each frame; per console frame here.
  const float distance = frame_rate::KeepOver(part->tuning.collectRate, money->_timer.secs) * part->distance;
  part->distance = distance;
  if (part->tuning.pickUpDistance > distance) {
    entityAvatarPinataMoneySetMode(money, kMoneyModePickedUp);
    return;
  }
  mlVec pos;
  avatar::avatarPosGet(money, &pos);
  const mlVec target = *cursor::cursorInstGetPos(part->collector);
  mlVec offset = pos - target;
  ml::mlVecMeSetLength(&offset, part->distance);
  pos = offset + target;
  avatar::avatarPosSet(money, &pos);
}

// Picked up: the coin shrinks from its scale to nothing between 0.6 and 1.2 seconds, then is gone.
void TickPickedUp(avatarInst_s* money, float step) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  const float time = part->pickedUpTime + step;
  part->pickedUpTime = time;
  const float mapped = ml::mlMap(time, kShrinkStart, kShrinkEnd, 1.0f, 0.0f);
  const float share = std::min(std::max(0.0f, mapped), 1.0f);
  if (!(share > 0.0f)) {
    entityAvatarPinataMoneySetMode(money, kMoneyModeGone);
    return;
  }
  const float scale = part->originalScale * share;
  if (money->scale.x == scale && money->scale.y == scale && money->scale.z == scale) {
    return;
  }
  money->scale.x = scale;
  money->scale.y = scale;
  money->_mtx.isValid = 0;
  money->scale.z = scale;
  money->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyScale;
}

// Once picked up the coin's model glows brighter with time (the scene's ambient light colour plus 8.33 a second); before
// that it has no colour of its own.
void TickGlow(avatarInst_s* money) {
  const float time = MoneyOf(money)->pickedUpTime;
  model::modelInst_s* model = money->_model.draw;
  if (!(time > 0.0f)) {
    *gl::glModelGetUseColour(model) = 0u;
    return;
  }
  const float glow = time * kGlowRate;
  const ml::mlVec4& base = light::lightMainGetWorkspace()->ambientCol;
  float colour[4];
  colour[3] = base.w;
  colour[0] = base.x + glow;
  colour[1] = base.y + glow;
  colour[2] = base.z + glow;
  uint8_t packed[4];
  ml::mlColourPackFromV4(packed, colour);
  *gl::glModelGetUseColour(model) = 1u;
  std::memcpy(gl::glModelGetColour(model), packed, sizeof(packed));
}

// The construct slot: the guest's constructor takes the instance and its parameters.
int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataMoney_meInstConstruct(avatar_support::AsAvatar(inst), params));
}

void Tick(avatarInst_s* money) {
  entityAvatarPinataMoney_meInstTick(money);
}

}  // namespace

// entityAvatarPinataMoney_meGetSize(sizeInfo): a coin's instance and parameter sizes (3848 and 640 bytes on the guest).
void entityAvatarPinataMoney_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataMoneyInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataMoneyParams_s>();
}
DETIP_NATIVE(sub_8234E3C8, entityAvatarPinataMoney_meGetSize);

// entityAvatarPinataMoneyClassFuncGet() (IDA: entityAvatarPinataMoney_ClassFuncInit): the money's function table, the
// pinata avatar's with the money's own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataMoneyClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataMoneyInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataMoney_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataMoney_meInstMessage>;
    funcs->avatar.tickX = Tick;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataMoneyNetSyncPackCreate, _entityAvatarPinataMoneyNetSyncUnpackCreate, _entityAvatarPinataMoneyNetSyncGetCreateSize, _entityAvatarPinataMoneyNetSyncGetCreateParamsSize, _entityAvatarPinataMoneyNetSyncCreateExecute);
  });
}
DETIP_NATIVE(sub_8234E3E0, entityAvatarPinataMoneyClassFuncGet);

// entityAvatarPinataMoney_meInstMessage(money, msg): 279 sends it flying; 173 (collected) credits money that was being
// collected and ends it; 128 lets go of a collecting cursor that left; 44 (inserted) frees its A star cells while it
// flies (answering 0: the original returns what that call leaves); 352 asks whether it can be picked up (not while
// flying or picked up) and 442 whether it can be sucked up (always). Then the pinata avatar's handler, whose answer it
// returns.
uint32_t entityAvatarPinataMoney_meInstMessage(avatarInst_s* money, obj::objMsg_s* msg) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  switch (msg->id) {
    case kMsgFly:
      entityAvatarPinataMoneySetMode(money, kMoneyModeFlying);
      break;
    case kMsgCollected: {
      const int32_t mode = part->mode;
      if (mode == kMoneyModePickedUp) {
        entityAvatarPinataMoneySetMode(money, kMoneyModeGone);
      } else if (mode == kMoneyModeCollecting) {
        entityAvatarPinataMoney_meCreditMoney(money);
        entityAvatarPinataMoneySetMode(money, kMoneyModeGone);
      }
      break;
    }
    case kMsgCursorGone: {
      cursor::cursorInst_s* cursor = part->collector;
      const auto* gone = reinterpret_cast<const CursorGoneMsg*>(msg);
      if (cursor != nullptr && gone->kind == 0 && gone->key == cursor::cursorInstGetSessionKey(cursor)) {
        part->collector = nullptr;
        scene::sceneAvatarRemoveInstX(money);
      }
      break;
    }
    case kMsgInserted: {
      const uint32_t result = pinataavatar::_pinataavatarMessageHandler(money, msg);
      if (part->mode != kMoneyModeFlying) {
        return result;
      }
      pinataobj::pinataobjAffectAStar(money, 0u);
      return 0;
    }
    case kMsgCanPickUp: {
      const int32_t mode = part->mode;
      reinterpret_cast<AnswerMsg*>(msg)->answer = (mode == kMoneyModeFlying || mode == kMoneyModePickedUp) ? 0u : 1u;
      break;
    }
    case kMsgCanSuck:
      reinterpret_cast<AnswerMsg*>(msg)->answer = 1u;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(money, msg);
}
DETIP_NATIVE(sub_8234EF18, entityAvatarPinataMoney_meInstMessage);

// entityAvatarPinataMoney_meCreditMoney(money): the money's worth (times the garden's multiplier when it is on) given to
// the current player, unless it was credited already. The original reads the stats and the garden from guest address
// 0 on when there are none.
void entityAvatarPinataMoney_meCreditMoney(avatarInst_s* money) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(money);
  const garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  const uint32_t value = MoneyStats(money)->credits;
  const float multiplier = garden::gardenMainGetMoneyMultiplier(garden);
  const int32_t multiplied = garden::gardenMainGetMoneyMultiplierOn(garden);
  // The worth is read as an unsigned word and converted as a 64 bit integer.
  float worth = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(value))));
  if (multiplied > 0) {
    worth *= multiplier;
  }
  if (MoneyOf(money)->givenToHelper != 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t amount = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(worth)));
  player::playerCreditsCredit(player, amount);
}
DETIP_NATIVE(sub_8234F058, entityAvatarPinataMoney_meCreditMoney);

// entityAvatarPinataMoney_meInstConstruct(money, params): the coin takes its stats' model (named by an "aid_" asset id;
// the original sets the model from its frame's uninitialised asset id for another name, natively an empty one), no
// collector, its tuning from the params, a random spin (0 to 2 pi) and the flare texture; it can be collected and
// starts flying. Returns 1.
uint32_t entityAvatarPinataMoney_meInstConstruct(avatarInst_s* money, const obj::objParams_s* params) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  const entityAvatarPinataMoneyParams_s* own = MoneyParamsOf(params);
  const stats::statsAvatarMoney_s* stats = MoneyStats(money);
  uint8_t aid[avatar::kAidSize] = {};
  if (std::memcmp(stats->avatarCommon.common.assetFilters.defaultModel, kAidPrefix, sizeof(kAidPrefix)) == 0) {
    asset::statsCommonGetStatsAidFromTag(stats->avatarCommon.common.assetFilters.defaultModel, aid);
  }
  avatar::avatarModelSetDbModel(money, aid);
  part->collector = nullptr;
  part->distance = 0.0f;
  part->tuning = own->tuning;
  const uint32_t next = ml::NextRandomSeed();
  part->pickedUpTime = 0.0f;
  part->canBeCollected = 1u;
  part->givenToHelper = 0u;
  const float unitRandom = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
  part->rot = unitRandom * ml::kTwoPi;
  std::memcpy(part->flareTexture, own->flareTexture, sizeof(part->flareTexture));
  entityAvatarPinataMoneySetMode(money, kMoneyModeFlying);
  return 1;
}
DETIP_NATIVE(sub_8234E7D8, entityAvatarPinataMoney_meInstConstruct);

// entityAvatarPinataMoneySetMode(money, mode): leaving flight gives the coin's A star cells back. Flying throws it out
// with a random speed (50 either way sideways, 100 to 200 up); settling runs its bounce callout; being picked up stops
// it and shows its star flare (StartPickedUp); gone leaves the scene; collecting, on the host, tells the others who
// collects it; still stops it.
void entityAvatarPinataMoneySetMode(avatarInst_s* coin, uint32_t mode) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(coin);
  if (part->mode == kMoneyModeFlying) {
    pinataobj::pinataobjAffectAStar(coin, 1u);
  }
  part->mode = static_cast<int32_t>(mode);
  switch (static_cast<int32_t>(mode)) {
    case kMoneyModeFlying: {
      const float x = ml::RandomUnit();
      part->vp.x = x * kSpread - kHalfSpread;
      const float z = ml::RandomUnit();
      part->vp.z = z * kSpread - kHalfSpread;
      const float y = ml::RandomUnit();
      part->vp.y = y * kSpread + kSpread;
      break;
    }
    case kMoneyModeSettled:
      CalloutExec(coin, kCalloutBounce);
      break;
    case kMoneyModePickedUp:
      StartPickedUp(coin);
      break;
    case kMoneyModeGone:
      scene::sceneAvatarRemoveInstX(coin);
      break;
    case kMoneyModeCollecting:
      if (live::liveSessionInstIsHosting(0u) != 0) {
        entityAvatarPinataMoneyNetSyncSendCollect(coin, cursor::cursorInstGetSessionKey(part->collector));
      }
      break;
    case kMoneyModeStill:
      part->vp.x = 0.0f;
      part->vp.z = 0.0f;
      part->vp.y = 0.0f;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8234E4B8, entityAvatarPinataMoneySetMode);

// entityAvatarPinataMoney_meInstTick(money): the coin spins (3 radians a second about its yaw), then its mode's step:
// flying, settled on to the ground, on the ground, collecting, about to be picked up, picked up; then its glow and the
// pinata avatar's tick.
void entityAvatarPinataMoney_meInstTick(avatarInst_s* money) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  const float step = money->_timer.secs;
  const float rot = part->rot + step * kSpinSpeed;
  part->rot = rot;
  if (rot > ml::kTwoPi) {
    part->rot = rot - ml::kTwoPi;
  }
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(money, &pyr);
  pyr.y = part->rot;
  avatar::avatarRotSetPYR(money, &pyr);
  switch (part->mode) {
    case kMoneyModeFlying:
      TickFlying(money, step);
      break;
    case kMoneyModeSettled:
      entityAvatarPinataMoneySetMode(money, kMoneyModeOnGround);
      break;
    case kMoneyModeOnGround:
      TickOnGround(money);
      break;
    case kMoneyModePickedUp:
      TickPickedUp(money, step);
      break;
    case kMoneyModeToPickUp:
      entityAvatarPinataMoneySetMode(money, kMoneyModePickedUp);
      break;
    case kMoneyModeCollecting:
      TickCollecting(money);
      break;
    default:
      break;
  }
  TickGlow(money);
  pinataavatar::pinataavatarInstTick(money);
}
DETIP_NATIVE(sub_8234E940, entityAvatarPinataMoney_meInstTick);

// entityAvatarPinataMoneyInst_Serialise(stream, money): the coin's speed, mode, collector (cleared on a read), tuning,
// spin, pick up time, scale, flare texture and flags.
int32_t entityAvatarPinataMoneyInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* money) {
  using namespace serialise;
  entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataMoneyInst_s>());
  RWStructure(stream, &part->vp, "vp", kNodeVec, 1u, ml::mlVec_Serialise);
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  if (stream->streamType == kStreamRead) {
    part->collector = nullptr;
  }
  RWFloat(stream, &part->distance, "distance");
  RWFloat(stream, &part->tuning.collectRate, "collectRate");
  RWFloat(stream, &part->tuning.collectDistance, "collectDistance");
  RWFloat(stream, &part->tuning.pickUpDistance, "pickUpDistance");
  RWFloat(stream, &part->tuning.disappearHeight, "disappearHeight");
  RWFloat(stream, &part->rot, "rot");
  RWFloat(stream, &part->pickedUpTime, "pickedUpTime");
  RWFloat(stream, &part->originalScale, "originalScale");
  if (serialiseStreamRW_BeginStructureX(stream, part->flareTexture, "flareTexture", kNodeAssetId, 1u) != 0) {
    audio::assetId_Serialise(stream, part->flareTexture);
    if (serialiseStreamRW_EndStructureX2(stream) == 0) {
      serialiseStreamRW_Failed(stream, part->flareTexture, static_cast<uint32_t>(sizeof(part->flareTexture)));
    }
  } else {
    serialiseStreamRW_Failed(stream, part->flareTexture, static_cast<uint32_t>(sizeof(part->flareTexture)));
  }
  RWBool(stream, &part->canBeCollected, "canBeCollected");
  RWBool(stream, &part->givenToHelper, "givenToHelper");
  return 1;
}
DETIP_NATIVE(sub_8234F120, entityAvatarPinataMoneyInst_Serialise);

// The money's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first coin is made.
void entityAvatarPinataMoneyInstall() {
  obj::objDefSetClassFuncGet(kDefIdMoney, entityAvatarPinataMoneyClassFuncGet);
}

}  // namespace detip::native::entity
