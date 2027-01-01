// support_pinata_bif, native: the growing plants and trees (bifs) of the garden: their anims and catalyst items, the
// water meter, their response to rain, the parts' save data and node lists, exploding them and the blend threshold
// the camera's distance sets.

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_list.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace world;

namespace fpu = ml::fpu;

namespace {

constexpr float kMeterSteps = 0.0625f;                               // 0x821611C8: a sixteenth of the range per step
constexpr float kRainThreshold = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1

// The part classes' branches (each has a child list).
constexpr uint32_t kPartBranches = 5;

// The explosion's parts params and the abilities a blown up bif loses.
constexpr uint32_t kAbilityGrow = 5;
constexpr uint32_t kAbilityProduce = 6;

// The tag classes of a plant and a tree.
constexpr int32_t kTagClassBifPlant = 5;
constexpr int32_t kTagClassBifTree = 6;

// A plant's or tree's stats record's bif common part (the record of either kind starts with it).
const supportPinataBifStats_s* BifStats(const stats::statsCommon_s* stats) {
  return stats::StatsAs<supportPinataBifStats_s>(stats);
}

// A part class's own table.
const bif::bifPartFunc_s* PartFuncs(const bif::bifPartInst_s* part) {
  return reinterpret_cast<const bif::bifPartFunc_s*>(part->inst.func.get());
}

}  // namespace

// supportPinataBifSpecGetNumAnims(aid): the anim items of a bif spec (its branches, vegetable boosts and heads). A spec that does not open counts none (the
// original reads guest address 0, which ends the walk at once).
uint32_t supportPinataBifSpecGetNumAnims(const uint8_t* aid) {
  const auto* spec = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(aid));
  uint32_t count = 0;
  if (spec != nullptr) {
    for (const bif::dbBifSpecItem_s* item = spec; item->common.itemEnum != bif::dbBifSpecItem_Null; item = bif::dbBifSpecItemNext(item)) {
      const bif::dbBifSpecItem_e kind = item->common.itemEnum;
      if (kind == bif::dbBifSpecItem_Branch || kind == bif::dbBifSpecItem_VegBoost || kind == bif::dbBifSpecItem_Head) {
        count = (count + 1) & 0xFFFFu;
      }
    }
  }
  asset::assetManCloseData(spec);
  return count;
}
DETIP_NATIVE(sub_82572408, supportPinataBifSpecGetNumAnims);

// supportPinataBifGetMeterValue(avatar): the avatar's water rounded up to the next sixteenth of its meter's range while
// it is below full (its sixth level), else as it is; 0 without a meter. A meter of no range stops the program, as the
// original's divide traps do.
uint32_t supportPinataBifGetMeterValue(avatar::avatarInst_s* avatar) {
  const bif::bifWatermeter_s* const meter = supportPinataMsg_Send_GetWaterMeter(avatar);
  if (meter == nullptr) {
    return 0;
  }
  const float range = meter->spec.levels[6] - meter->spec.minLevel;
  const int32_t water = fpu::ConvertToInt32TowardZero(static_cast<double>(meter->level));
  const int32_t step = fpu::ConvertToInt32TowardZero(static_cast<double>(range * kMeterSteps));
  if (step == 0 || (water == INT32_MIN && step == -1)) {
    std::abort();  // twllei on a zero divisor, twlgei on INT32_MIN / -1
  }
  const int32_t laps = water / step;
  const int32_t rest = static_cast<int32_t>(static_cast<uint32_t>(water) - static_cast<uint32_t>(laps) * static_cast<uint32_t>(step));
  if (rest <= 0) {
    return static_cast<uint32_t>(water);
  }
  if (!(static_cast<float>(water) < meter->spec.levels[5])) {
    return static_cast<uint32_t>(water);
  }
  return static_cast<uint32_t>(laps + 1) * static_cast<uint32_t>(step);
}
DETIP_NATIVE(sub_825724A0, supportPinataBifGetMeterValue);

// supportPinataBifTickResponseToRain(avatar, watermeter): while it rains (above 0.1) a bif at or below its third level
// is given water and one below its fifth level stops draining; above it, or without rain, a stopped drain restarts at
// its spec's out rate. The original reads the rain of an avatar with no scene from low guest memory; natively it reads
// as none.
//
// Frame rate fix: the original gives 1.0 water each frame, so above 30 fps the rain filled dry plants faster. With the
// fixes on it gives 1.0 per console frame of the avatar's step.
void supportPinataBifTickResponseToRain(avatar::avatarInst_s* avatar, bif::bifWatermeter_s* watermeter) {
  const app::appScene_s* const scene = avatar->scene;
  const float rain = scene != nullptr ? scene->weather.precipitationLevel.value : 0.0f;
  float drain = 0.0f;
  if (rain > kRainThreshold) {
    const float water = watermeter->level;
    if (!(water > watermeter->spec.levels[2])) {
      const float given = frame_rate::Enabled() ? frame_rate::ConsoleFrames(avatar->_timer.secs) : 1.0f;
      watermeter->waterAddedThisTickCount += given;
      return;
    }
    const bool belowHigh = water < watermeter->spec.levels[4];
    drain = watermeter->waterOutRate;
    if (belowHigh) {
      if (drain == 0.0f) {
        return;
      }
      watermeter->waterOutRate = 0.0f;
      return;
    }
  } else {
    drain = watermeter->waterOutRate;
  }
  if (!(drain == 0.0f)) {
    return;
  }
  watermeter->waterOutRate = watermeter->spec.outRate;
}
DETIP_NATIVE(sub_82572588, supportPinataBifTickResponseToRain);

// supportPinataBifGetCatalystItemsInfo(stats): the catalyst items asset of a plant's stats opened, null when it has
// none.
const void* supportPinataBifGetCatalystItemsInfo(const stats::statsCommon_s* stats) {
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, BifStats(stats)->miscAid, sizeof(aid));
  if (!asset::AidIsSet(aid)) {
    return nullptr;
  }
  return asset::assetManOpen_821D1CD0(aid);
}
DETIP_NATIVE(sub_82572620, supportPinataBifGetCatalystItemsInfo);

// meGetCatalystItemCount(stats) (name proposed): the catalyst mask of the plant's catalyst items asset (bifCatalystItems_s;
// read as an int and taken through a float, as the guest does), 0 when it has none. Before the asset had a kind of its
// own (the misc kind "plant catalysts") the loader gave its generic record, whose first word is part of a pointer, so
// every plant took the low half of an address as its mask.
uint32_t meGetCatalystItemCount(const stats::statsCommon_s* stats) {
  uint8_t aid[avatar::kAidSize];
  float count = 0.0f;
  std::memcpy(aid, BifStats(stats)->miscAid, sizeof(aid));
  if (asset::AidIsSet(aid)) {
    const auto* items = static_cast<const bif::bifCatalystItems_s*>(asset::assetManOpen_821D1CD0(aid));
    count = static_cast<float>(static_cast<int32_t>(items->catalystMask));
    asset::assetManCloseData(items);
  }
  return static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(count)));
}
DETIP_NATIVE(sub_825726C0, meGetCatalystItemCount);

// supportPinataBifSerialiseParts(part, stream): every child part of each of the part's five branches serialised as a
// "bifPart" object, and its own children after it.
void supportPinataBifSerialiseParts(bif::bifPartInst_s* part, serialise::serialiseStream_s* stream) {
  for (uint32_t branch = 0; branch < kPartBranches; ++branch) {
    obj::objInst_s* child = reinterpret_cast<obj::objInst_s*>(PartFuncs(part)->getFirstChild(part, branch));
    while (child != nullptr) {
      serialise::serialiseStreamRW_ObjectX(stream, &child, "bifPart", nullptr);
      bif::bifPartInst_s* const current = reinterpret_cast<bif::bifPartInst_s*>(child);
      supportPinataBifSerialiseParts(current, stream);
      child = reinterpret_cast<obj::objInst_s*>(PartFuncs(part)->getNextChild(part, current));
    }
  }
}
DETIP_NATIVE(sub_82572780, supportPinataBifSerialiseParts);

// supportPinataBifExplodeBifAvatar(avatar, scale): the bif blown into parts (the explosion avatar scaled by scale) and
// taken out of the scene, its growing and producing abilities cleared.
void supportPinataBifExplodeBifAvatar(avatar::avatarInst_s* avatar, float scale) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (avatar->scene != nullptr) {
    // The model's parts to blow into: its scenegraph (the runtime's type 0 unit) with extended joints.
    const db::dbModel_s* const model = avatar->_model.model;
    const scenegraph::dbScenegraph_s* const parts = model != nullptr ? model->runtime->scenegraph.get() : nullptr;
    if (parts != nullptr && parts->numExtendedJoints != 0) {
      entity::entityAvatarFxExplodePartsParams_s params;
      entity::entityAvatarFxExplodePartsParamsInit(&params, avatar);
      entity::ExplodePartsSetBurst(&params, avatar->_model.scale.z);
      auto* const explosion = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params.avatar.objParams));
      if (explosion != nullptr) {
        const float current = explosion->scale.z;
        const float scaled = current * scale;
        if (!(explosion->scale.x == scaled) || !(explosion->scale.y == scaled) || !(current == scaled)) {
          const uint32_t dirty = explosion->objectInstance._netsync.actualDirtyFlags;
          explosion->scale.x = scaled;
          explosion->scale.y = scaled;
          explosion->_mtx.isValid = 0;
          explosion->scale.z = scaled;
          explosion->objectInstance._netsync.actualDirtyFlags = dirty | avatar::kDirtyScale;
        }
        avatar::avatarMtxBuild(explosion);
      }
    }
  }
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  supportPinataMsg_Send_AbilityModify(avatar, kAbilityGrow, 0);
  supportPinataMsg_Send_AbilityModify(avatar, kAbilityProduce, 0);
}
DETIP_NATIVE(sub_82572820, supportPinataBifExplodeBifAvatar);

// supportPinataBifCheckDistFromCamera(bif): the bif's blend threshold set to half the threshold of the distance band
// the bif is in from the target of the first player's cursor's camera (the nearest band without a target). Retail
// quirk: a bif whose tag is no plant or tree reads its bands from guest address 0; natively they read as zero.
void supportPinataBifCheckDistFromCamera(avatar::avatarInst_s* bif) {
  static const supportPinataBifStats_s kNoStats{};
  const supportPinataBifStats_s* stats = &kNoStats;
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(bif);
  const int32_t kind = supportPinataTagClassify(juice->tag);
  if (kind == kTagClassBifPlant || kind == kTagClassBifTree) {
    const stats::statsCommon_s* const common = UnitStats(juice->statsUnit);
    if (common != nullptr) {
      stats = BifStats(common);
    }
  }
  const app::appScene_s* const scene = bif->scene;
  if (scene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = PinataOf(scene)->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return;
  }
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  float threshold = 0.0f;
  avatar::avatarInst_s* const target = cursor::cursorInstGetCameraAvatar(cursor);
  if (target == nullptr) {
    threshold = stats->animBlending.nearBlendThreshold;
  } else {
    ml::mlVec pos;
    avatar::avatarPosGet(target, &pos);
    const float distance = avatar::avatarPosGetDistanceToPoint(bif, &pos);
    if (!(distance > stats->animBlending.nearDist)) {
      threshold = stats->animBlending.nearBlendThreshold;
    } else if (distance > stats->animBlending.nearDist && !(distance > stats->animBlending.midDist)) {
      threshold = stats->animBlending.midBlendThreshold;
    } else if (distance > stats->animBlending.midDist && !(distance > stats->animBlending.farDist)) {
      threshold = stats->animBlending.farBlendThreshold;
    } else {
      threshold = stats->animBlending.furthestBlendThreshold;
    }
  }
  anim::animMixer_s* const mixer = bif->_anim.mixer;
  const float half = threshold * 0.5f;
  if (mixer->progressThreshold == half) {
    return;
  }
  mixer->progressThreshold = half;
  anim::meUpdateBlendThreshold(mixer);
}
DETIP_NATIVE(sub_825729A8, supportPinataBifCheckDistFromCamera);

// meSupportPinataBifPartGetListOfNodesRecursive(part, list): the part and every part under it appended to list (a
// dsList of part pointers).
void meSupportPinataBifPartGetListOfNodesRecursive(bif::bifPartInst_s* part, Ptr<ds::dsList_s>* list) {
  *static_cast<Ptr<bif::bifPartInst_s>*>(ds::dsListInsert(list)) = part;
  for (uint32_t branch = 0; branch < kPartBranches; ++branch) {
    for (bif::bifPartInst_s* child = PartFuncs(part)->getFirstChild(part, branch); child != nullptr; child = PartFuncs(part)->getNextChild(part, child)) {
      meSupportPinataBifPartGetListOfNodesRecursive(child, list);
    }
  }
}
DETIP_NATIVE(sub_82572AE8, meSupportPinataBifPartGetListOfNodesRecursive);

// supportPinataBifIndividualCatalystItem_Serialise(stream, item): the item's one int (4 bytes), "catalystMask".
int32_t supportPinataBifIndividualCatalystItem_Serialise(serialise::serialiseStream_s* stream, int32_t* item) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(int32_t));
  serialise::RWInt(stream, item, "catalystMask");
  return 1;
}
DETIP_NATIVE(sub_82572B78, supportPinataBifIndividualCatalystItem_Serialise);

}  // namespace detip::native::support
