// diggablesurface_monitor, native: the long grass fin vertices copied between the two fin buffers, and the avatars the
// surface monitors: the avatars whose volumes keep long grass from growing under them; the field texture pairs' locks
// and the uploaded rectangle copied between them, and the fin vertex buffers' locks, through the render device
// interface (game/draw/draw_device_pending.h).

#include <cstring>

#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/draw/draw_device_pending.h"
#include "game/ds/ds_list2.h"
#include "core/native.h"

namespace detip::native::diggablesurface {

namespace {

// The avatar type with a single exclusion sphere, kept so it can be taken away again (guess: a house), and the tag
// that never excludes.
constexpr uint32_t kSingleSphereType = 5;
constexpr int32_t kNoExclusionTag = 499;

// The volume surfaces that exclude: 0x300404 for most avatars (the beta: shield, not carried weapons, interact and
// solid), 0x200000 for the single sphere type.
constexpr uint32_t kExclusionVolumeMask = 0x300404;
constexpr uint32_t kSingleSphereVolumeMask = 0x200000;

// A volume unit's joint index for none: only volumes on no joint exclude.
constexpr int16_t kNoJoint = -1;

}  // namespace

// diggableSurfaceSwapFinBuffers(surface) (name proposed): with the changed vertex box set, the long grass fin vertices
// inside it copied from the fin buffer drawn now into the other one (through the data each was last locked at), and
// the box marked unset; then the other buffer becomes the one drawn (0 and 1). Native code leaves the copy out while
// either buffer has never been locked, where the original would copy at guest address 0.
void diggableSurfaceSwapFinBuffers(diggablesurfaceInst_s* surface) {
  const uint32_t index = surface->finIndex;
  const int32_t next = static_cast<int32_t>(index + 1u) % 2;
  if (surface->vertexBoxSet != 0) {
    const diggablesurfaceRect_s& box = surface->vertexBox;
    diggablesurfaceFinVertex_s* to = surface->finLockedData[next];
    const diggablesurfaceFinVertex_s* from = surface->finLockedData[index];
    if (to != nullptr && from != nullptr) {
      for (int32_t row = box.minZ; row <= box.maxZ; ++row) {
        for (int32_t column = box.minX; column <= box.maxX; ++column) {
          const uint32_t vertex = static_cast<uint32_t>(row) * static_cast<uint32_t>(kVertices) + static_cast<uint32_t>(column);
          to[vertex] = from[vertex];
        }
      }
      // Native only: the renderer looks at a buffer's vertices again once it was unlocked (diggablesurface_render.cpp).
      render::renderUnlockVertexBuffer(surface->finVertexBuffers[next]);
    }
    surface->vertexBoxSet = 0;
  }
  surface->finIndex = static_cast<uint32_t>(next);
}
DETIP_NATIVE(sub_82301748, diggableSurfaceSwapFinBuffers);

// diggableSurfaceMonitorAvatar(surface, avatar, monitor): an avatar of a type that keeps long grass off the ground
// (types 5, 6, 9, 12, 13, 18, 19, 24, 27, 29, 41, and 42 when its tag has no lamps) added to the surface's monitor list
// (monitor set) or taken out of it, its monitored flag set to match, and the surface told to exclude its volumes or to
// stop excluding them. An avatar not in the list is not looked at further. The list's blocks are Ptrs to avatars.
void diggableSurfaceMonitorAvatar(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, uint32_t monitor) {
  switch (avatar::avatarInstGetType(avatar)) {
    case 5:
    case 6:
    case 9:
    case 12:
    case 13:
    case 18:
    case 19:
    case 24:
    case 27:
    case 29:
    case 41:
      break;
    case 42:
      if (support::supportPinataTagGetNumberOfLamps(avatar::avatarInstGetTag(avatar)) != 0) {
        return;
      }
      break;
    default:
      return;
  }
  ds::dsList2_s* list = &surface->monitorList;
  uint32_t exclude = 0;
  if (monitor != 0) {
    auto* block = static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(list));
    *block = avatar;
    *avatar::avatarInstGetMonitoredByGround(avatar) = 1;
    exclude = 1;
  } else {
    auto* block = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->base.get());
    const auto* top = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->top.get());
    if (block >= top) {
      return;
    }
    while (!(*block == avatar)) {
      ++block;
      if (block >= top) {
        return;
      }
    }
    ds::dsList2RemoveBlockQuick(list, block);
    *avatar::avatarInstGetMonitoredByGround(avatar) = 0;
  }
  meInformDiggableSurfaceOfExclusionVolumes(surface, avatar, exclude);
}
DETIP_NATIVE(sub_82301BE0, diggableSurfaceMonitorAvatar);

// meInformDiggableSurfaceOfExclusionVolumes(surface, avatar, exclude): the avatar's matrices built, then each of its
// volumes on no joint (of the exclusion surfaces) placed in the world and its circle excluded from the surface, or no
// longer excluded. An avatar of the single sphere type excludes its first such volume only and keeps it, and gives back
// that kept sphere when no longer excluding. Tag 499 never excludes.
void meInformDiggableSurfaceOfExclusionVolumes(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, uint32_t exclude) {
  const bool singleSphere = avatar::avatarInstGetType(avatar) == kSingleSphereType;
  avatar::avatarMtxBuild(avatar);
  if (avatar::avatarInstGetTag(avatar) == kNoExclusionTag) {
    return;
  }
  const uint32_t mask = singleSphere ? kSingleSphereVolumeMask : kExclusionVolumeMask;
  mlVec centre;
  for (const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, mask, 0, 0xFFFFFFFFu, 1); volume != nullptr; volume = avatar::avatarVolumeFindNextUnit(avatar, volume, mask, 0xFFFFFFFFu)) {
    if (singleSphere && exclude == 0) {
      centre = *avatar::avatarInstGetExclusionCentre(avatar);
      diggablesurfaceInstExcludeArea(surface, avatar, &centre, *avatar::avatarInstGetExclusionRadius(avatar), 0);
      return;
    }
    if (volume->joint == kNoJoint) {
      const anim::animPose_s* pose = avatar::avatarModelGetPose(avatar);
      const float radius = avatar::avatarVolumeUnitSphereTransform(volume, avatar::avatarInstGetMtx(avatar), pose, &centre);
      diggablesurfaceInstExcludeArea(surface, avatar, &centre, radius, exclude);
      if (singleSphere) {
        *avatar::avatarInstGetExclusionCentre(avatar) = centre;
        *avatar::avatarInstGetExclusionRadius(avatar) = radius;
        return;
      }
    }
  }
}
DETIP_NATIVE(sub_82301D60, meInformDiggableSurfaceOfExclusionVolumes);

namespace {

// The inlined four byte memcpy of the texel copy: nothing when both are the same.
void CopyTexel(uint8_t* to, const uint8_t* from) {
  if (to == from) {
    return;
  }
  std::memcpy(to, from, 4);
}

}  // namespace

// diggableSurfaceCopyUploadedRect(surface, to, from) (name proposed): the texels of the rectangle the last upload wrote
// copied from the locked texels of the previous texture pair (from: A, then B) into the pair about to be written (to),
// so both buffers hold the same fields. The texels are in the console's tiled layout.
void diggableSurfaceCopyUploadedRect(diggablesurfaceInst_s* surface, const uint32_t* to, const uint32_t* from) {
  const diggablesurfaceRect_s& rect = surface->pendingRect;
  for (int32_t row = rect.minZ; row <= rect.maxZ; ++row) {
    for (int32_t column = rect.minX; column <= rect.maxX; ++column) {
      const uint32_t offset = TiledTexel(static_cast<uint32_t>(column), static_cast<uint32_t>(row)) * 4;
      uint8_t* toA = render::renderLockedTexels(to[0]) + offset;
      const uint8_t* fromA = render::renderLockedTexels(from[0]) + offset;
      uint8_t* toB = render::renderLockedTexels(to[1]) + offset;
      const uint8_t* fromB = render::renderLockedTexels(from[1]) + offset;
      CopyTexel(toA, fromA);
      CopyTexel(toB, fromB);
    }
  }
}
DETIP_NATIVE(sub_82301858, diggableSurfaceCopyUploadedRect);

// diggableSurfaceLockBufferSurfaces(surface, pair, out) (name proposed): both textures of the pair locked, their pitch
// and locked texels written to out, which UploadFields and SwapBuffers reach the texels through.
void diggableSurfaceLockBufferSurfaces(diggablesurfaceInst_s* surface, uint32_t pair, diggablesurfaceLockedPair_s* out) {
  int32_t pitch = 0;
  uint32_t bits = 0;
  render::renderLockTextureSurface(surface->fieldTextures[pair][0], &pitch, &bits);
  out->pitchA = pitch;
  out->bitsA = bits;
  render::renderLockTextureSurface(surface->fieldTextures[pair][1], &pitch, &bits);
  out->pitchB = pitch;
  out->bitsB = bits;
}
DETIP_NATIVE(sub_82301A30, diggableSurfaceLockBufferSurfaces);

// diggableSurfaceLockVB(surface, index, out): the fin vertex buffer locked once (its data written to out, which is
// left as it is when the buffer is locked already) and marked so.
void diggableSurfaceLockVB(diggablesurfaceInst_s* surface, uint32_t index, diggablesurfaceFinVertex_s** out) {
  if (surface->finLocked[index] != 0) {
    return;
  }
  *out = static_cast<diggablesurfaceFinVertex_s*>(render::renderLockVertexBuffer(surface->finVertexBuffers[index]));
  surface->finLocked[index] = 1;
}
DETIP_NATIVE(sub_82301AE8, diggableSurfaceLockVB);

// diggableSurfaceUnlockVB(surface, index) (name proposed): a locked fin vertex buffer unlocked and marked so.
void diggableSurfaceUnlockVB(diggablesurfaceInst_s* surface, uint32_t index) {
  if (surface->finLocked[index] == 0) {
    return;
  }
  render::renderUnlockVertexBuffer(surface->finVertexBuffers[index]);
  surface->finLocked[index] = 0;
}
DETIP_NATIVE(sub_82301B70, diggableSurfaceUnlockVB);

}  // namespace detip::native::diggablesurface
