// bif_part_group_branch_extremity, native: a branch's extremity, the joint at its tip that checks what it grows into:
// its tick, which marks it blocked when its sphere touches a house, a pinata home or the like, or the garden's diggable
// surface.
//
#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// The volumes the extremity's joint is looked for among (avatarVolumeGetFirstVolumeUnitMatching's mask, any switch, the
// switch's surfaces checked).
constexpr uint32_t kVolumeMask = 1;
constexpr uint32_t kVolumeAnySwitch = 0xFFFFFFFFu;
constexpr uint32_t kVolumeCheckSwitch = 1;

constexpr float kLeastRadius = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0, 0.001
constexpr float kSurfaceMargin = 0.5f;                             // 0x820CC70C
constexpr uint32_t kSurfaceMask = 8;

// The pinata background class (objDefId pinatabg) whose diggable surface the extremity tests.
constexpr int32_t kDefIdPinataBg = 23;

// The tags of class 5 that never block.
constexpr int32_t kTagNotBlockingA = 1099;
constexpr int32_t kTagNotBlockingB = 1096;

// Whether a hit avatar's tag class blocks a branch: classes 6, 18, 19 and 41, and class 5 except two tags.
bool Blocks(int32_t tag, int32_t tagClass) {
  switch (tagClass) {
    case 5:
      return tag != kTagNotBlockingA && tag != kTagNotBlockingB;
    case 6:
    case 18:
    case 19:
    case 41:
      return true;
    default:
      return false;
  }
}

}  // namespace

// bifPartGroupBranchExtremityTick(extremity, avatar): the extremity's sphere (its joint's volume, at least 0.001 across)
// tested against the scene's objects with the avatar's hit ignore set aside and the avatar itself ignored: it is
// blocked when one of them is of a blocking kind, or (when asked) when the sphere half again as wide touches the
// pinata background's diggable surface. The pose is the model's in the scene being drawn (glModelGetPose, which the
// original inlines with its quirk of reading guest address 196 when no scene is ticked).
void bifPartGroupBranchExtremityTick(bifPartGroupBranchExtremity_s* extremity, avatar::avatarInst_s* avatar) {
  const avatar::avatarVolumeUnit_s* unit = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumeMask, 0, kVolumeAnySwitch, kVolumeCheckSwitch);
  if (unit == nullptr) {
    return;
  }
  const int32_t jointId = static_cast<int32_t>(extremity->jointId);
  while (unit->joint != jointId) {
    unit = avatar::avatarVolumeFindNextUnit(avatar, unit, kVolumeMask, kVolumeAnySwitch);
    if (unit == nullptr) {
      return;
    }
  }
  ml::mlVec centre;
  model::modelInst_s* model = avatar::avatarInstGetModel(avatar);
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  const float radius = avatar::avatarVolumeUnitSphereTransform(unit, avatar::avatarInstGetMtx(avatar), pose, &centre);
  uint32_t* hitIgnore = avatar::avatarInstGetHitIgnore(avatar);
  const uint32_t ignored = *hitIgnore;
  *hitIgnore = 0;
  const float sphere = std::max(kLeastRadius, radius);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(avatar::avatarInstGetScene(avatar)));
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hit))) = avatar;
  int32_t hits = scene::sceneObjHitTestStaticSphereVol(hit, &centre, sphere, extremity->stuntingMask);
  bool kindBlocks = false;
  for (int32_t i = 0; i < hits; ++i) {
    const int32_t tag = avatar::avatarInstGetTag(scene::sceneObjHitWorkspaceGetContact(hit, i));
    if (Blocks(tag, support::supportPinataTagClassify(tag))) {
      kindBlocks = true;
    }
  }
  scene::sceneObjHitUnlock(hit);
  if (!kindBlocks) {
    hits = 0;
  }
  if (extremity->checkDiggableSurfaceHits != 0) {
    const garden::gardenMain_s* garden = avatar::avatarInstGetOwnJuice(avatar)->garden;
    avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
    const diggablesurface::diggablesurfaceInst_s* surface = nullptr;
    if (background != nullptr && AsObjInst(background)->defId == kDefIdPinataBg) {
      surface = avatar::avatarInstGetDiggableSurface(background);
    }
    hits += diggablesurface::diggablesurfaceHitsTestStaticSphere(surface, &centre, sphere + kSurfaceMargin, kSurfaceMask, 0, nullptr);
  }
  extremity->isBlocked = hits != 0 ? 1u : 0u;
  *hitIgnore = ignored;
}
DETIP_NATIVE(sub_822B32C8, bifPartGroupBranchExtremityTick);

// bifPartGroupBranchExtremity_Serialise(stream, extremity): an extremity (28 bytes): parentAvatar, jointRef, jointId,
// databaseModel, checkDiggableSurfaceHits, isBlocked, stuntingMask. Always 1.
int32_t bifPartGroupBranchExtremity_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchExtremity_s* extremity) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartGroupBranchExtremity_s)));
  RWPointer(stream, &extremity->parentAvatar, "parentAvatar");
  RWShort(stream, &extremity->jointRef, "jointRef");
  RWInt(stream, &extremity->jointId, "jointId");
  RWPointer(stream, &extremity->databaseModel, "databaseModel");
  RWBool(stream, &extremity->checkDiggableSurfaceHits, "checkDiggableSurfaceHits");
  RWBool(stream, &extremity->isBlocked, "isBlocked");
  RWInt(stream, &extremity->stuntingMask, "stuntingMask");
  return 1;
}
DETIP_NATIVE(sub_822B3608, bifPartGroupBranchExtremity_Serialise);

}  // namespace detip::native::bif
