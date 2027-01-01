// support_pinata_create, native: making pinatas and the other garden avatars: the avatar params' model for a tag, a
// pinata of a kind somewhere in the garden, the params of an avatar another box owns, the actor aid format, and the
// avatar and pinata creators below the general ones.
//
// The general creators (spawn_supportPinataCreateGeneral and spawn_supportPinataCreateGeneralEx) are hooked by the
// tools overlay and stay generated in stage 1; natively they are pending. The creators below them take their float
// arguments beside integer ones and the rest on the stack in the original (stage 1 support_pinata_create.h); natively
// every argument is a parameter, in the original's order.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The shadow type a model aid of the tag's own sets (the params' shadowType, +284), and the aid kind the params' second
// aid (+224) is marked with: the aid without its top 7 bits, then kind 65 there.
constexpr int32_t kShadowTypeModel = 2;
constexpr uint64_t kAidKindMask = 0x01FFFFFFFFFFFFFFull;
constexpr uint64_t kAidKindModel = 65ull << 57;

constexpr float kSpecificScale = 1.0f;   // 0x8215C734
constexpr float kSpecificBlend = 0.25f;  // 0x8212F904
constexpr float kSpecificHealth = 1.0f;  // 0x8215C734
constexpr int32_t kRegionGarden = 3;

// The class names: a class of its own for "none" (46), whose name is "Unknown" (0x8213F5FC).
constexpr int32_t kTagClassNone = 46;
constexpr char kTagClassNoneName[] = "Unknown";

// The actor aid format (0x8213B374), built in the shared buffer (0x83E9ECB0, 2048 bytes), its last part left a "%s".
constexpr uint32_t kAidFormatSize = 2048;
constexpr char kAidFormatSuffix[] = "%s";  // 0x8212E204

constexpr char kAvatarParamsFormat[] = "aid_objparams_pinata_avatar_%s";  // 0x8213DD24
constexpr char kActorParamsFormat[] = "aid_objparams_pinata_actor_%s";    // 0x8213DCD0
constexpr uint32_t kAidNameSize = 240;
constexpr uint32_t kAidTextSize = 128;  // an aid string, as statsCommonGetStatsAidFromTag writes it

// The "objDefId_" before the class name in the params' classId.
constexpr uint32_t kClassIdPrefix = 9;

// supportPinataTagClass_e: the classes meCreatePinataAvatar treats apart from the avatars.
constexpr uint32_t kClassAnimal = 0;
constexpr uint32_t kClassCamera = 1;
constexpr uint32_t kClassHelper = 2;
constexpr uint32_t kClassBackground = 3;
constexpr uint32_t kClassLast = 44;  // ZZTrickStick; the classes above it make nothing

constexpr float kHelperAge = 0.5f;      // 0x820CC70C
constexpr float kNetModelScale = 1.0f;  // 0x8215C734
constexpr uint8_t kGameIdUnowned = 255;  // a game id's key when no box owns it

constexpr ml::mlVec kOrigin{};   // mlVecConstOrigin
constexpr ml::mlRot_s kZeroRot{};  // zeroRot (0x8211A2EC)

// supportPinataTagClassifyGetClassName, inlined: the class's name.
const char* TagClassName(int32_t tagClass) {
  return tagClass == kTagClassNone ? kTagClassNoneName : supportPinataTagClassName(tagClass);
}

// The params placed: the scene, the position (the origin without one), the rotation (none without one), the model scale
// and, when one is given, the model aid.
void SetPlacement(avatar::avatarParams_s* params, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float modelScale, const uint8_t* modelAid) {
  params->objParams.scene = scene;
  params->position = pos != nullptr ? *pos : kOrigin;
  params->rotation = rot != nullptr ? *rot : kZeroRot;
  params->modelScale = modelScale;
  if (modelAid != nullptr) {
    avatar::avatarParamsSetModelAid(params, modelAid);
  }
}

// The object made from the params into out: read from the stream when there is one (out left alone, or null when the
// class name has no object definition), else a new instance.
void CreateFromParams(avatar::avatarParams_s* params, avatar::avatarInst_s** out, serialise::serialiseStream_s* stream) {
  obj::objParams_s* const objParams = &params->objParams;
  if (stream != nullptr) {
    const uint32_t defId = obj::objDefGetIdFromClassName(objParams->classId + kClassIdPrefix);
    if (defId != 0) {
      obj::objFactoryCreate(defId, objParams, reinterpret_cast<obj::objInst_s**>(out), stream);
    } else {
      *out = nullptr;
    }
    return;
  }
  *out = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(objParams));
}

}  // namespace

// supportPinataCreateSetAvatarParamsModelForTag(params, tag): the avatar params given the tag's model, its aid marked
// as a model aid (kind 65) in the params' second aid and the shadow type 2. The original reads the journal flag from
// address 624 for a unit without stats; natively that is 0.
void supportPinataCreateSetAvatarParamsModelForTag(avatar::avatarParams_s* params, int32_t tag) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return;
  }
  const stats::statsCommon_s* const stats = unit->common;
  const char* const format = meGetModelAidFormat(tag, stats != nullptr ? stats::statsCommonGetJournalModel(stats) : 0u);
  uint8_t aid[obj::kAidSize];
  if (stats::statsCommonGetAidFromStats(stats, aid, format) != 0) {
    avatar::avatarParamsSetModelAid(params, aid);
    const uint64_t value = (asset::LoadAid(aid) & kAidKindMask) | kAidKindModel;
    params->shadowType = kShadowTypeModel;
    asset::StoreAid(params->skeletonAid, value);
  }
  --unit->refCount;
}
DETIP_NATIVE(sub_82575CC0, supportPinataCreateSetAvatarParamsModelForTag);

// supportPinataCreateSpecificPinata(scene, tag, resident, a, b, c, flags): a pinata of the tag made at a random place in
// the garden region, at full health and resident or not as asked.
avatar::avatarInst_s* supportPinataCreateSpecificPinata(app::appScene_s* scene, int32_t tag, uint32_t resident, uint32_t a, uint32_t b, uint32_t c, uint32_t flags) {
  static_cast<void>(a);
  static_cast<void>(b);
  static_cast<void>(c);
  ml::mlVec pos;
  garden::gardenRegionGetRandomPosInRegionExclusive(scene->game->garden, kRegionGarden, &pos);
  avatar::avatarInst_s* const pinata = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, nullptr, tag, nullptr, flags, kSpecificScale, kSpecificBlend);
  supportPinataMsg_Send_SetHealth(pinata, kSpecificHealth, 0, 0);
  supportPinataMsg_Send_SetResident(pinata, resident, 1);
  return pinata;
}
DETIP_NATIVE(sub_82575DB8, supportPinataCreateSpecificPinata);

// meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote(params, remote, gameId): the params' id
// block set: used, made here unless remote, and the game id, when there is a game id (its id half word nonzero); else
// not used.
void meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote(avatar::avatarParams_s* params, uint32_t remote, const obj::gameIdComplete_s* gameId) {
  obj::gameIdParams_s ids{};
  if (gameId != nullptr && gameId->id != 0) {
    ids.useParams = 1;
    ids.createdLocally = remote == 0 ? 1 : 0;
    ids.id = *gameId;
  } else {
    ids.useParams = 0;
  }
  params->objParams.idParams = ids;
}
DETIP_NATIVE(sub_825760F0, meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote);

// supportPinataCreate_meGetActorAidFormat(tag): the model aid format of the tag's class ("aid_model_pinata_<object
// type>_<class>_%s_default*"), in the shared buffer, which is returned.
const char* supportPinataCreate_meGetActorAidFormat(int32_t tag) {
  static char buffer[kAidFormatSize];
  buffer[0] = 0;
  const int32_t tagClass = supportPinataTagClassify(tag);
  const char* const name = TagClassName(tagClass);
  const char* const objType = supportPinataTagClassifyGetClassObjType(tagClass);
  std::snprintf(buffer, kAidFormatSize, "aid_model_pinata_%s_%s_%s_default*", objType, name, kAidFormatSuffix);
  return buffer;
}
DETIP_NATIVE(sub_825761E0, supportPinataCreate_meGetActorAidFormat);

// meCreateAvatar(out, scene, pos, rot, gameScale, tag, owner, creationPlayedTime, age, modelScale, creator, remote,
// gameId, modelAid, stream): an avatar of the tag's class made from its "aid_objparams_pinata_avatar_<class>" params,
// placed and given its juice, into out (null when the params are missing). The params' expressions come from the
// tag's (pinatajuiceExpressionSetupParams).
void meCreateAvatar(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, int32_t owner, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, uint32_t remote, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream) {
  char aidName[kAidNameSize];
  uint8_t aid[obj::kAidSize];
  const int32_t tagClass = supportPinataTagClassify(tag);
  asset::assetIdPrintf(aidName, kAvatarParamsFormat, TagClassName(tagClass));
  asset::statsCommonGetStatsAidFromTag(aidName, aid);
  auto* const params = reinterpret_cast<avatar::avatarParams_s*>(obj::objParamsAssetOpenDuplicate(aid));
  if (params == nullptr) {
    *out = nullptr;
    return;
  }
  supportPinataCreateSetAvatarParamsModelForTag(params, tag);
  SetPlacement(params, scene, pos, rot, modelScale, modelAid);
  meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote(params, remote, gameId);
  pinatajuice::pinatajuiceCreateParams_s& juice = entity::avatar_support::PinataAvatarParamsOf(&params->objParams)->juice;
  juice.gameScale = gameScale;
  juice.tag = tag;
  juice.creationPlayedTime = creationPlayedTime;
  juice.owner = owner;
  juice.age = age;
  juice.creator = creator;
  pinatajuice::pinatajuiceExpressionSetupParams(params, tagClass, tag);
  CreateFromParams(params, out, stream);
  gl::glMemFree(params);
}
DETIP_NATIVE(sub_825758D8, meCreateAvatar);

// supportPinataCreateGeneralForNet(scene, pos, rot, gameScale, tag, creationPlayedTime, age, owner, gameId): a pinata
// made for the net, owned by the game id: none when that game id already has an avatar here, else the made pinata,
// remote when another box owns the game id. The creation played time and age go to meCreatePinataAvatar in each
// other's place, as in the original.
avatar::avatarInst_s* supportPinataCreateGeneralForNet(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, int32_t owner, const obj::gameIdComplete_s* gameId) {
  avatar::avatarInst_s* made = nullptr;
  uint32_t remote = 0;
  if (gameId != nullptr) {
    if (game::gameIdFindOwner(gameId, 0, 1) != nullptr) {
      return nullptr;
    }
    remote = gameId->key != kGameIdUnowned ? 1u : 0u;
  }
  meCreatePinataAvatar(&made, scene, pos, rot, gameScale, tag, age, creationPlayedTime, kNetModelScale, nullptr, owner, remote, gameId, nullptr, nullptr);
  return made;
}
DETIP_NATIVE(sub_82575B40, supportPinataCreateGeneralForNet);

// meCreatePinataAvatar(out, scene, pos, rot, gameScale, tag, creationPlayedTime, age, modelScale, creator, owner,
// remote, gameId, modelAid, stream): the tag's pinata made into out with its bundles loaded for the time: an actor for
// animals and helpers (a helper starts at age 0.5), nothing for backgrounds (out cleared), an avatar for the classes
// after them up to the last pinata class. One not read from a stream is then sent its age and owner.
void meCreatePinataAvatar(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, int32_t owner, uint32_t remote, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream) {
  char tagAid[kAidTextSize];
  uint8_t statsAid[obj::kAidSize];
  asset::assetDbPackageManagerLoadUnit_s loadUnit{};
  stats::statsCommonGetStatsAidFromTag(tag, tagAid);
  asset::statsCommonGetStatsAidFromTag(tagAid, statsAid);
  asset::assetDbPackageManagerLoadBundlesX(statsAid, &loadUnit, 1, 0);
  const uint32_t tagClass = static_cast<uint32_t>(supportPinataTagClassify(tag));
  if (tagClass <= kClassLast && tagClass != kClassCamera) {
    if (tagClass == kClassBackground) {
      // Retail quirk: the bundles loaded above are not freed on this path.
      *out = nullptr;
      return;
    }
    if (tagClass == kClassAnimal) {
      meCreateActor(out, scene, pos, rot, gameScale, tag, owner, creationPlayedTime, age, modelScale, creator, remote, gameId, modelAid, stream);
    } else if (tagClass == kClassHelper) {
      meCreateActor(out, scene, pos, rot, gameScale, tag, owner, creationPlayedTime, kHelperAge, modelScale, creator, remote, gameId, modelAid, stream);
    } else {
      meCreateAvatar(out, scene, pos, rot, gameScale, tag, owner, creationPlayedTime, age, modelScale, creator, remote, gameId, modelAid, stream);
    }
  }
  avatar::avatarInst_s* const made = *out;
  if (made != nullptr && stream == nullptr) {
    supportPinataMsg_Send_SetAge(made, age);
    supportPinataMsg_Send_SetOwner(made, owner);
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&loadUnit);
}
DETIP_NATIVE(sub_82575E50, meCreatePinataAvatar);

uint32_t supportPinataCreateGetDefId(int32_t tag) {
  const uint32_t tagClass = static_cast<uint32_t>(supportPinataTagClassify(tag));
  if (tagClass > kClassLast || tagClass == kClassCamera || tagClass == kClassBackground) {
    return 0;
  }
  const bool isActor = tagClass == kClassAnimal || tagClass == kClassHelper;
  char aidName[kAidNameSize];
  uint8_t aid[obj::kAidSize];
  asset::assetIdPrintf(aidName, isActor ? kActorParamsFormat : kAvatarParamsFormat, TagClassName(static_cast<int32_t>(tagClass)));
  asset::statsCommonGetStatsAidFromTag(aidName, aid);
  obj::objParams_s* const params = asset::assetDbExists(aid) != 0 ? obj::objParamsAssetOpenDuplicate(aid) : nullptr;
  if (params == nullptr) {
    return 0;
  }
  const uint32_t defId = obj::objDefGetIdFromClassName(params->classId + kClassIdPrefix);
  gl::glMemFree(params);
  return defId;
}

}  // namespace detip::native::support
