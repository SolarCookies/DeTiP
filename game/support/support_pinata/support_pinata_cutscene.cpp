// support_pinata_cutscene, native: what the cutscenes need of the garden: the baited traps under a cursor, whether an
// avatar is still held, the flags of a cutscene by its asset, the avatars a cutscene hides and the dug ground it
// flattens.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_garden;
namespace fpu = ml::fpu;

namespace {

// The tag classes: a trap, a held avatar (which keeps its holder) and one the garden region test never hides.
constexpr uint32_t kClassTrap = 43;
constexpr uint32_t kClassHeld = 11;
constexpr uint32_t kClassHidden = 46;
constexpr int32_t kObjTypeGardenAvatar = 1;  // ClassTypes (0x820D36F0): the classes of a garden avatar
constexpr int32_t kRegionOutsideGarden = 3;

// A holder's XUI scene word (+3656), -1 while it does nothing with what it holds.
constexpr int32_t kHolderIdle = -1;

// The cutscene flag table (0x82BA5008): a cutscene asset's name and its flags.
struct CutsceneFlags_s {
  const char* aid;
  uint32_t flags;
};

constexpr CutsceneFlags_s kCutsceneFlags[] = {
    {"aid_cutscene_pinata_startcam", 0x80},
    {"aid_cutscene_pinata_actor_helper_jardiniero_deeds", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_talkcycle", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_tool", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolbronzepond", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolbronzetreecutter", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolgoldtreecutter", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolironpond", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolironseed", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolsilvertreecutter", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_toolwoodenseed", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_totem", 0x100},
    {"aid_cutscene_pinata_actor_helper_jardiniero_upgrade", 0x100},
    {"aid_cutscene_pinata_actor_helper_seedos_appear", 0x200},
    {"aid_cutscene_pinata_actor_helper_dastardos_appear", 0x400},
    {"aid_cutscene_pinata_actor_animal_mandrillpestnew_appear", 0x400},
    {"aid_cutscene_pinata_actor_animal_wolfpestnew_appear", 0x400},
    {"aid_cutscene_pinata_actor_animal_crowpestnew_appear", 0x400},
    {"aid_cutscene_pinata_deedsappear", 0x800},
    {"aid_cutscene_pinata_grasspacketappear", 0x800},
    {"aid_cutscene_pinata_journalappear", 0x800},
    {"aid_cutscene_pinata_journalloop", 0x800},
    {"aid_cutscene_pinata_spadeappear", 0x800},
    {"aid_cutscene_pinata_spadeloop", 0x800},
    {"aid_cutscene_pinata_spadedeathheadloop", 0x800},
    {"aid_cutscene_pinata_spadeplatinumhandleloop", 0x800},
    {"aid_cutscene_pinata_playertitleappear", 0x800},
    {"aid_cutscene_pinata_wateringcanloop", 0x800},
    {"aid_cutscene_pinata_wateringwateringcanfixedoptimaxloop", 0x800},
    {"aid_cutscene_pinata_wateringcanglassloop", 0x800},
    {"aid_cutscene_pinata_wateringcangoldloop", 0x800},
    {"aid_cutscene_pinata_wateringcanironloop", 0x800},
    {"aid_cutscene_pinata_wateringcanoptimaxloop", 0x800},
};

// The cutscene's hide flags: the bit that hides every avatar, and the tags hidden by a flag mask (0x82BA610C).
constexpr uint32_t kHideAll = 0x800;

struct CutsceneHide_s {
  int32_t tag;
  uint32_t mask;
};

constexpr CutsceneHide_s kHideTable[] = {
    {644, 0x100},
    {641, 0x200},
    {643, 0x400},
};

// The ground a flatten works on: 129 by 129 vertices, the five fields from the height on (height, grass, long grass,
// dried ground and mud) cleared within 4 vertices of the avatar.
constexpr int32_t kVertices = 129;
constexpr int32_t kFlattenRadius = 4;

// The avatar a cursor holds (its target info's avatar), null when there is no cursor or nothing held.
avatar::avatarInst_s* CursorHeldAvatar(cursor::cursorInst_s* cursor) {
  if (cursor == nullptr) {
    return nullptr;
  }
  return cursor::cursorInstGetHeldAvatar(cursor);
}

}  // namespace

// meAddBaitableTrapUnderCursor(cursor, traps) (name proposed): the trap the cursor holds appended to traps (a list of
// avatar pointers) when it can be baited and is not the avatar being picked up. The original reads the held avatar
// through address 12 for a cursor without target info and the juice through address 120 for a marker with no active
// token; natively those are none.
void meAddBaitableTrapUnderCursor(cursor::cursorInst_s* cursor, ds::dsList2_s* traps) {
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  avatar::avatarInst_s* const trap = cursor::cursorInstGetHeldAvatar(cursor);
  avatar::avatarInst_s* pickingUp = nullptr;
  if (marker != nullptr) {
    avatar::avatarInst_s* const token = cursor::cursorMarkerGetActiveToken(marker);
    pinatajuice::pinatajuiceInst_s* const juice = token != nullptr ? JuiceOf(token) : nullptr;
    if (juice != nullptr) {
      pickingUp = pinatajuice::pinatajuiceGetPickingUp(juice);
    }
  }
  if (trap == nullptr || trap == pickingUp || trap->_pinata.tagClass != kClassTrap) {
    return;
  }
  if (traps::trapsManagerCanTrapBeBaited(trap) == 0) {
    return;
  }
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(traps)) = trap;
}
DETIP_NATIVE(sub_82576788, meAddBaitableTrapUnderCursor);

// meIsHolderIdle(avatar) (name proposed): 1 unless a holder of the avatar (its own while held, else the cursor of either
// player holding it) is doing something with it (its +3656 not -1). An avatar no cursor holds counts as idle. The
// original reads the cursors through low memory for a scene without a pinata workspace; natively none holds it then.
uint32_t meIsHolderIdle(avatar::avatarInst_s* avatar) {
  cursor::cursorInst_s* holder = nullptr;
  if (avatar->_pinata.tagClass == kClassHeld) {
    holder = entity::entityAvatarPinataGetHolderCursor(avatar);
  } else {
    app::appScene_s* const scene = avatar->scene;
    if (scene == nullptr || scene->game == nullptr) {
      return 1;
    }
    scene::scenePinataCursorTargets_s& cursors = scene->game->cursorTargets;
    if (avatar == CursorHeldAvatar(cursors.cursorShown)) {
      holder = cursors.cursorShown;
    } else {
      if (avatar != CursorHeldAvatar(cursors.cursorOther)) {
        return 1;
      }
      holder = cursors.cursorOther;
    }
  }
  if (holder == nullptr) {
    return 1;
  }
  return *cursor::cursorInstGetXuiScene(holder) == kHolderIdle ? 1u : 0u;
}
DETIP_NATIVE(sub_82576820, meIsHolderIdle);

// supportPinataCutsceneGetFlags(aid): the flags of the cutscene whose asset is aid, 0 for a cutscene not in the table.
uint32_t supportPinataCutsceneGetFlags(const uint8_t* aid) {
  for (const CutsceneFlags_s& entry : kCutsceneFlags) {
    uint8_t entryAid[obj::kAidSize];
    asset::statsCommonGetStatsAidFromTag(entry.aid, entryAid);
    if (std::memcmp(entryAid, aid, sizeof(entryAid)) == 0) {
      return entry.flags;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825768F8, supportPinataCutsceneGetFlags);

// supportPinataCutsceneAvatarShouldBeHidden(avatar): nonzero when the running cutscene hides the avatar: every avatar
// under the hide all flag, a garden avatar outside the garden's region 3, or a tag the hide table masks in.
int32_t supportPinataCutsceneAvatarShouldBeHidden(avatar::avatarInst_s* avatar) {
  const uint32_t flags = app::appGetCutsceneFlags();
  if ((flags & kHideAll) != 0) {
    return 1;
  }
  const uint32_t tagClass = avatar->_pinata.tagClass;
  if (tagClass != kClassHidden && supportPinataTagClassObjType(tagClass) == kObjTypeGardenAvatar) {
    ml::mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    if (garden::gardenRegionGetRegionIdFromPosition(avatar->scene->game->garden, &pos) != kRegionOutsideGarden) {
      return 1;
    }
  }
  const int32_t tag = avatar->_pinata.tag;
  for (const CutsceneHide_s& entry : kHideTable) {
    if (tag == entry.tag && (entry.mask & flags) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82576970, supportPinataCutsceneAvatarShouldBeHidden);

// meFlattenDiggableSurfaceAroundAvatar(garden, avatar) (name proposed): the garden scene's diggable surface flattened
// (its height, grass, long grass, dried ground and mud cleared) over the vertices within 4 of the avatar, and the change
// sent on to the network. The original copies from the fields of a surface at address 0 when the scene has none; natively
// nothing is flattened then.
void meFlattenDiggableSurfaceAroundAvatar(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar) {
  diggablesurface::diggablesurfaceInst_s* const surface = SceneDiggableSurface(garden::gardenMainGetScene(garden));
  if (surface == nullptr) {
    return;
  }
  auto* const fields = static_cast<diggablesurface::diggableSurfaceField_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(diggablesurface::diggableSurfaceField_s))));
  std::memcpy(fields, &surface->field, sizeof(diggablesurface::diggableSurfaceField_s));
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const int32_t x = fpu::ConvertToInt32TowardZero(pos.x);
  const int32_t z = fpu::ConvertToInt32TowardZero(pos.z);
  int32_t centreX = 0;
  int32_t centreZ = 0;
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, x, z, &centreX, &centreZ);
  const int32_t x0 = std::max(0, centreX - kFlattenRadius);
  const int32_t z0 = std::max(0, centreZ - kFlattenRadius);
  const int32_t x1 = std::min(kVertices, centreX + kFlattenRadius);
  const int32_t z1 = std::min(kVertices, centreZ + kFlattenRadius);
  for (int32_t vz = z0; vz < z1; ++vz) {
    for (int32_t vx = x0; vx < x1; ++vx) {
      const int32_t vertex = vx * kVertices + vz;
      fields->heightField[vertex] = 0.0f;
      fields->grassLengthField[vertex] = 0.0f;
      fields->longGrassLengthField[vertex] = 0.0f;
      fields->driedGroundField[vertex] = 0.0f;
      fields->mudField[vertex] = 0.0f;
    }
  }
  diggablesurface::diggableSurfaceSetHeights(surface, fields);
  gl::glMemFree(fields);
  supportPinataMsg_Send_DiggableSurface_Modified(garden::gardenMainGetScene(surface->garden), 0, 0, kVertices, kVertices);
}
DETIP_NATIVE(sub_82576A50, meFlattenDiggableSurfaceAroundAvatar);

// The word 544 past the cutscene camera (0x82C3C298) the title garden sets while it runs (native only): the dual shadow
// buffer's, whose inner buffer then stays on the focus point.
void supportCutsceneCameraSetTitleGardenActive(uint32_t active) {
  light::lightShadowGetShadowBufferDual()->ignoreCamera = active;
}

}  // namespace detip::native::support
