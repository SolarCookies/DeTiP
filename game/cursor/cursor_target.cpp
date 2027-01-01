// cursor_target, native: what the cursor targets (cursorTarget_s): its set up, its tool list, the target info, the
// distance to a target, its mode, an avatar leaving the system and an avatar exchanged for another; its tick: the
// avatars near the cursor gathered through the scene's partition, the nearest chosen, the aim line along the view, the
// sell ability and how near the tools come to each avatar; and filling the target info: the marker and the change
// callback asked, the old and new targets told (stage 1 game/cursor/cursor_target.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/sweet_tags.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
constexpr int32_t kModeTalking = kCursorTargetModeTalking;

// The node before a list's first (the list's first two words are a node's links).
cursorTargetListNode_s* FirstNode(cursorTargetList_s* list) {
  return reinterpret_cast<cursorTargetListNode_s*>(list)->next;
}

// The talking lock counted while the target is in mode 3.
void DropTalkLock(cursorInst_s* cursor) {
  if (cursor->locks.targetTalk != 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.targetTalk = 0;
    cursor->holdCount = count - 1;
  }
}

}  // namespace

// cursorTargetToolListAddAvatar(target, avatar): the avatar put at the head of the tool list, the cursor's target list
// and the scene cursors' list (+52), and its deflection surface mask cleared.
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatarInst_s* avatar) {
  cursorTargetListAddAvatarToHead(target->toolList, avatar, target->cursor);
  cursorInst_s* cursor = target->cursor;
  cursorTargetListAddAvatarToHead(cursor->targetList, avatar, cursor);
  cursorInst_s* owner = target->cursor;
  cursorTargetListAddAvatarToHead(util::SceneCursors(owner->base.scene)->ignoreLists[0], avatar, owner);
  avatar->_deflect.surfaceMask = 0;
}
DETIP_NATIVE(sub_822E6EA8, cursorTargetToolListAddAvatar);

// cursorTargetToolListClear(target): each avatar of the tool list taken out of the cursor's target list and the scene's
// ignore lists, and the tool list emptied.
void cursorTargetToolListClear(cursorTarget_s* target) {
  for (cursorTargetListNode_s* node = FirstNode(target->toolList); node != nullptr; node = node->next) {
    avatarInst_s* avatar = node->avatar;
    cursorTargetListRemoveAvatarIfInList(target->cursor->targetList, avatar);
    cursorMainRemoveAvatarFromIgnoreList(util::SceneCursors(target->cursor->base.scene), avatar);
  }
  cursorTargetListClear(target->toolList);
}
DETIP_NATIVE(sub_822E6F68, cursorTargetToolListClear);

// cursorTarget_meGetAvatarDistanceFromTarget(target, avatar, pos): the avatar's interact radius (the larger one when the
// marker's help is in mode 3), with its interact position copied to pos when asked.
float cursorTarget_meGetAvatarDistanceFromTarget(cursorTarget_s* target, avatarInst_s* avatar, ml::mlVec* pos) {
  const uint32_t large = cursorMarkerGetHelpMode(target->cursor->marker) == 3 ? 1u : 0u;
  float radius = 0.0f;
  ml::mlVec interact{};
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &interact, &radius, large);
  if (pos != nullptr) {
    *pos = interact;
  }
  return radius;
}
DETIP_NATIVE(sub_822E72F0, cursorTarget_meGetAvatarDistanceFromTarget);

// cursorTargetGetTargetInfo(target, info): the target info copied out (when asked and elsewhere). Returns whether there
// is a target.
uint32_t cursorTargetGetTargetInfo(cursorTarget_s* target, cursorTargetInfo_s* info) {
  if (info != nullptr && info != &target->info) {
    *info = target->info;
  }
  return target->info.avatar != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_822E7368, cursorTargetGetTargetInfo);

// cursorTargetSetMode(target, mode): the mode changed, the old one kept; the cursor's talking lock follows mode 3, and
// mode 0 empties the candidates. Returns 0: the original returns what it last left in r3 (the target, or the list
// clear's), which nothing reads.
uint32_t cursorTargetSetMode(cursorTarget_s* target, uint32_t mode) {
  if (target->mode == kModeTalking) {
    DropTalkLock(target->cursor);
  }
  const int32_t previous = target->mode;
  target->mode = static_cast<int32_t>(mode);
  target->previousMode = previous;
  if (mode == 0) {
    cursorTargetListClear(target->candidates);
    return 0;
  }
  if (static_cast<int32_t>(mode) != kModeTalking) {
    return 0;
  }
  cursorInst_s* cursor = target->cursor;
  if (cursor->locks.targetTalk != 0) {
    return 0;
  }
  const int32_t count = cursor->holdCount;
  cursor->locks.targetTalk = 1;
  cursor->holdCount = count + 1;
  return 0;
}
DETIP_NATIVE(sub_822E73E0, cursorTargetSetMode);

// cursorTargetHandleSystemAvatarRemove(target, avatar): an avatar that left the system forgotten: as the target (its
// info refilled while marked removing), from both lists and the scene's ignore lists. Returns 1 when it was anywhere.
uint32_t cursorTargetHandleSystemAvatarRemove(cursorTarget_s* target, avatarInst_s* avatar) {
  uint32_t found = 0;
  if (avatar == target->info.avatar.get()) {
    target->removing = 1;
    meFillTargetInfoStructureEx(target, nullptr, nullptr, 1, 1);
    target->removing = 0;
    found = 1;
  }
  if (cursorTargetListRemoveAvatarIfInList(target->candidates, avatar) != 0) {
    found = 1;
  }
  if (cursorMainRemoveAvatarFromIgnoreList(util::SceneCursors(target->cursor->base.scene), avatar) != 0) {
    found = 1;
  }
  cursorTargetListRemoveAvatarIfInList(target->excluded, avatar);
  return found;
}
DETIP_NATIVE(sub_822E7460, cursorTargetHandleSystemAvatarRemove);

namespace {

// The first node of a target list holding the avatar, or null.
cursorTargetListNode_s* FindListNode(cursorTargetList_s* list, const avatarInst_s* avatar) {
  for (cursorTargetListNode_s* node = FirstNode(list); node != nullptr; node = node->next) {
    if (avatar == node->avatar.get()) {
      return node;
    }
  }
  return nullptr;
}

}  // namespace

// cursorTargetHandleSystemAvatarExchange(target, old, replacement): an avatar the game swapped for another (a crate
// opened, a plant grown) replaced wherever the cursor kept it: the target info is filled for the new one when the old
// was the target, and the first match in each list (the candidates, the scene cursors' three ignore lists, the
// excluded) takes the new one. Returns 1 when the target or a list before the last held the old avatar.
uint32_t cursorTargetHandleSystemAvatarExchange(cursorTarget_s* target, avatarInst_s* old, avatarInst_s* replacement) {
  uint32_t changed = 0;
  if (old == target->info.avatar.get()) {
    meFillTargetInfoStructureEx(target, replacement, nullptr, 1, 1);
    changed = 1;
  }
  if (old != nullptr) {
    if (cursorTargetListNode_s* node = FindListNode(target->candidates, old); node != nullptr) {
      node->avatar = replacement;
      changed = 1;
    }
  }
  cursorMain_s* cursors = util::SceneCursors(target->cursor->base.scene);
  uint32_t found[kCursorMainIgnoreLists];
  for (int list = 0; list < kCursorMainIgnoreLists; ++list) {
    uint32_t replaced = 0;
    if (old != nullptr) {
      if (cursorTargetListNode_s* node = FindListNode(cursors->ignoreLists[list], old); node != nullptr) {
        node->avatar = replacement;
        replaced = 1;
      }
    }
    found[list] = replaced;
  }
  if (found[0] != 0 || found[2] != 0 || found[1] != 0) {
    changed = 1;
  }
  if (old != nullptr) {
    if (cursorTargetListNode_s* node = FindListNode(target->excluded, old); node != nullptr) {
      node->avatar = replacement;
    }
  }
  return changed;
}
DETIP_NATIVE(sub_822E7510, cursorTargetHandleSystemAvatarExchange);

namespace {

constexpr int32_t kSearchKindAny = 46;
constexpr int32_t kTagAny = 1;

// The default search flags (the guest's three words at 0x820DA08C, all zero), the first 2 when it is 0.
constexpr scene::scenePinataSearchFlags_s kDefaultSearchFlags{0, 0, 0};

// A new empty target list (its head allocated, no limit).
cursorTargetList_s* NewTargetList() {
  auto* list = static_cast<cursorTargetList_s*>(gl::glMemAlloc(sizeof(cursorTargetList_s)));
  list->previous = nullptr;
  list->first = nullptr;
  list->max = -1;
  return list;
}

// The search reset to its defaults: any kind, the default flags.
void ResetSearch(cursorTarget_s* target) {
  target->kinds[0] = kSearchKindAny;
  target->kindCount = 1;
  target->searchFlags = kDefaultSearchFlags;
  if (kDefaultSearchFlags.attributes == 0) {
    target->searchFlags.attributes = 2;
  }
}

}  // namespace

// cursorTargetInit(holder, cursor, params): the cursor's target allocated and cleared: its cursor, the target change
// callback, the radius from the params asset, three empty lists (the candidates, the excluded and the tool list), the
// default search flags, any kind and the base tag of tag 1, modes 1.
void cursorTargetInit(Ptr<cursorTarget_s>* holder, cursorInst_s* cursor, const char* params) {
  auto* target = static_cast<cursorTarget_s*>(gl::glMemAlloc(sizeof(cursorTarget_s)));
  *holder = target;
  std::memset(target, 0, sizeof(cursorTarget_s));
  target->cursor = cursor;
  target->changeFunc = cursor_meTargetChangeFunc;
  const auto* data = static_cast<const cursorTargetParamsRecord_s*>(asset::assetManOpen(params));
  target->radius = data->radius;
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  target->candidates = NewTargetList();
  target->excluded = NewTargetList();
  target->toolList = NewTargetList();
  target->searchFlags = kDefaultSearchFlags;
  if (kDefaultSearchFlags.attributes == 0) {
    target->searchFlags.attributes = 2;
  }
  target->kinds[0] = kSearchKindAny;
  target->kindCount = 1;
  target->wantTag = support::supportPinataAnimalGetBaseTag(kTagAny);
  target->wantExact = 0;
  target->alwaysRefill = 0;
  target->mode = kCursorTargetModeClamp;
  target->previousMode = kCursorTargetModeClamp;
  target->removing = 0;
}
DETIP_NATIVE(sub_822E5BD8, cursorTargetInit);

// cursorTargetReset(target): the tool list cleared, the target back to any kind with the default search, mode 0
// (ending any talking), the candidates emptied and the target info refilled.
void cursorTargetReset(cursorTarget_s* target) {
  cursorTargetToolListClear(target);
  ResetSearch(target);
  if (target->mode == kModeTalking) {
    DropTalkLock(target->cursor);
  }
  const int32_t previous = target->mode;
  target->mode = kCursorTargetModeNone;
  cursorTargetList_s* list = target->candidates;
  target->previousMode = previous;
  cursorTargetListClear(list);
  meFillTargetInfoStructureEx(target, nullptr, nullptr, 1, 1);
}
DETIP_NATIVE(sub_822E6DD8, cursorTargetReset);

namespace {

constexpr float kFindHeight = 50.0f;  // 0x820E74EC: how far above the cursor avatars are looked for
constexpr float kReachScale = std::bit_cast<float>(0x3F95C28Fu);  // 0x820E8A10, 1.17
constexpr float kToolNearShareFloor = 0.25f;                     // 0x8212F904
constexpr float kToolCloseShare = 255.0f;                        // 0x82161110
constexpr float kOneShare = 1.0f;                                // 0x8215C734

// The sell query: the action the target answers for the marker's help mode, and whether this box's player may sell it
// (action 94, ability 3, player stat 4632, while the first player key is 254).
constexpr uint32_t kActionSell = 94;
constexpr uint32_t kAbilitySell = 3;
constexpr uint32_t kStatCanSell = 4632;
constexpr int8_t kKeySelling = static_cast<int8_t>(254);

// The cursor's lock that holds the target.
constexpr uint32_t kLockHoldTarget = 4096;

// An avatar's target kind (its pinata tag class) and the kinds the choice knows.
constexpr int32_t kKindNone = 0;
constexpr int32_t kKindPinata = 3;
constexpr int32_t kKindLoose = 18;
constexpr int32_t kKindHeld = 24;
constexpr int32_t kTagAlwaysTarget = 1056;
constexpr int32_t kMarkerModeCarry = 10;
constexpr int32_t kNoTool = 8;
constexpr uint32_t kToolHitMask = 6;

// The pinata body's region flags (its flag bytes 99 and 100: in region 3, in region 2).
constexpr uint32_t kBodyFlagRegion3 = 99;
constexpr uint32_t kBodyFlagRegion2 = 100;

// Whether a tag class keeps away from the tools (1 in the guest's class table at 0x820D36F0); class 46 is none.
bool KindIgnoresTools(int32_t kind) {
  return kind != kSearchKindAny && util::TagClassType(kind) == 1;
}

// The garden region an avatar stands in: for a kind that ignores tools, 3 for its body's region 3 flag, else 2 with
// the region 2 flag, else 1; otherwise the closest region of its juice's garden to pos.
int32_t AvatarRegion(avatarInst_s* avatar, bool ignoresTools, const ml::mlVec* pos) {
  if (ignoresTools) {
    const auto* body = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
    if (body->flags[kBodyFlagRegion3] != 0) {
      return 3;
    }
    return (body->flags[kBodyFlagRegion2] != 0 ? 1 : 0) + 1;
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  return garden::gardenRegionGetClosestRegionId(juice != nullptr ? juice->garden.get() : nullptr, pos);
}

// How far ahead of the other cursor a cursor stands: 1 for a box's main cursor, 2 more with the deflection flag.
int32_t CursorRank(const cursorInst_s* cursor) {
  int32_t rank = cursor->couch == 0 ? 1 : 0;
  if (cursor->deflectionFlag != 0) {
    rank += 2;
  }
  return rank;
}

}  // namespace

// meRePointSuperTargetOTron5000(targets): the target's aim line through the cursor, along the view from the camera: its
// centre the cursor moved sideways (across the view, by the controls' shift times the radius) and down (by the drop
// times the radius), its ends the centre plus and minus the view direction scaled to the radius. The drop and shift
// are the controls' first two input values (+28, +48).
void meRePointSuperTargetOTron5000(cursorTarget_s* targets) {
  cursorInst_s* cursor = targets->cursor;
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  const cursorControls_s* settings = cursor->controls;
  ml::mlVec centre = cursor->position;
  const ml::mlVec eye = camera != nullptr ? camera->pos : ml::mlVec{0.0f, 0.0f, 0.0f};
  ml::mlVec view = eye - centre;
  const float radius = targets->radius;
  // across = view x (0, 1, 0) with the zero terms the original multiplies out; down = across x view.
  const float yZero = view.y * 0.0f;
  const float xZero = view.x * 0.0f;
  ml::mlVec across{yZero - view.z, view.z * 0.0f - xZero, view.x - yZero};
  ml::mlVec down = Cross(view, across);
  ml::mlVecMeSetLength(&across, -(settings->inputs[kCursorInputMoveB].value * radius));
  const float drop = settings->inputs[kCursorInputMoveA].value * radius;
  centre += across;
  ml::mlVecMeSetLength(&down, -drop);
  centre += down;
  ml::mlVecMeSetLength(&view, radius);
  targets->aimFar = view + centre;
  targets->aimNear = centre - view;
  targets->aim = targets->aimFar;
}
DETIP_NATIVE(sub_822E69E0, meRePointSuperTargetOTron5000);

namespace {

// The target asked whether this box's player may sell it, told the answer, on this box and when the marker's help mode
// makes it offer selling.
void UpdateSellAbility(cursorTarget_s* targets, avatarInst_s* target) {
  cursorInst_s* cursor = targets->cursor;
  const uint32_t trigger = static_cast<uint32_t>(cursorMarkerGetHelpMode(cursor->marker));
  if (!util::IsLocal(cursor)) {
    return;
  }
  uint32_t action[4] = {};  // the query fills all four words of the interface action
  if (support::supportPinataMsg_Send_ActionQuery(target, trigger, 1, action) == 0 || action[0] != kActionSell) {
    return;
  }
  cursorInst_s* owner = targets->cursor;
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(owner->playerKey));
  const uint32_t remote = static_cast<uint32_t>(owner->couch);
  uint32_t allowed = 0;
  player::playerInst_s* host = player::playerMainGetHost();
  if (host != nullptr && player::playerMainGetKeys()[0] == kKeySelling && support::supportPinataMsg_Send_AbilityQuery(target, kAbilitySell, remote, player) != 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanSell, host) != 0 && scene::meCanBeSold(target, remote, player) != 0) {
    allowed = 1;
  }
  support::supportPinataMsg_Send_AbilityModify(target, action[0], allowed);
}

// The node to target among those in reach (from `best`, the nearest): with the marker carrying, the first in reach of
// kind 0; for a loose item (18) without a tool, or a held one (24) with tool 2 or 6, the next node if it is in reach (a
// held one only for a next of another kind than 3 or 24). Not for a pinata (3): when a second cursor follows this one
// and outranks it (or this one is a couch cursor), the first node in reach that the other cursor's own reach (its
// token's, or the larger of its two for a tool of kind 2, plus the node's radius, times 1.17) does not cover, and for a
// couch cursor only within its tether. Returns null when that search runs out of nodes in reach.
cursorTargetListNode_s* ChooseNearest(cursorTarget_s* targets, cursorTargetListNode_s* best) {
  cursorInst_s* cursor = targets->cursor;
  cursorMarker_s* marker = cursor->marker;
  const float reach = entity::CursorAvatarOf(cursorMarkerGetActiveToken(marker))->size.current;
  if (!(reach > best->priority)) {
    return nullptr;
  }
  const int32_t kind = static_cast<int32_t>(best->avatar->_pinata.tagClass);
  bool chosen = false;
  if (cursorMarkerGetMode(marker) == kMarkerModeCarry) {
    for (cursorTargetListNode_s* node = best; node != nullptr && reach > node->priority; node = node->next) {
      if (static_cast<int32_t>(node->avatar->_pinata.tagClass) == kKindNone) {
        best = node;
        chosen = true;
        break;
      }
    }
  }
  if (!chosen) {
    cursorTargetListNode_s* next = best->next;
    bool consider = false;
    const cursorTool_s* tool = cursor->tool;
    const int32_t toolKind = tool != nullptr ? tool->type : kNoTool;
    if (kind == kKindLoose) {
      consider = toolKind == 0 && next != nullptr;
    } else if (kind == kKindHeld && (toolKind == 2 || toolKind == 6) && next != nullptr) {
      const int32_t nextKind = static_cast<int32_t>(next->avatar->_pinata.tagClass);
      consider = nextKind != kKindPinata && nextKind != kKindHeld;
    }
    if (consider && reach > next->priority) {
      best = next;
    }
  }
  if (static_cast<int32_t>(best->avatar->_pinata.tagClass) == kKindPinata) {
    return best;
  }
  cursorInst_s* other = cursorInstGetPartnerCursor(cursor);
  if (other == nullptr) {
    return best;
  }
  cursorInst_s* self = targets->cursor;
  const bool outranked = CursorRank(self) < CursorRank(other);
  const int32_t remote = self->couch;
  if (!outranked && remote == 0) {
    return best;
  }
  cursorMarker_s* otherMarker = other->marker;
  avatarInst_s* otherToken = cursorMarkerGetActiveToken(otherMarker);
  float otherReach = 0.0f;
  const cursorTool_s* otherTool = cursorMarkerGetCursor(otherMarker)->tool;
  if (otherTool != nullptr && otherTool->type == 2) {
    const float first = entity::CursorAvatarOf(cursorMarkerGetWedge(otherMarker, 0))->size.current;
    otherReach = entity::CursorAvatarOf(cursorMarkerGetWedge(otherMarker, 1))->size.current;
    otherReach = std::max(otherReach, first);
  } else {
    otherReach = entity::CursorAvatarOf(otherToken)->size.current;
  }
  const float limit = self->params.tether;
  for (cursorTargetListNode_s* node = best; node != nullptr; node = node->next) {
    if (!(reach > node->priority)) {
      return nullptr;
    }
    const float distance = DistanceXZ(node->position, other->position);
    if (outranked && !((node->distance + otherReach) * kReachScale < distance)) {
      continue;
    }
    if (remote == 0 || distance < limit) {
      return node;
    }
  }
  return nullptr;
}

}  // namespace

// cursorTarget_meTickClampToNearest(targets, clamp): the target info filled for the node ChooseNearest picks from the
// candidates (its avatar and point), or else for the first node whose avatar has tag 1056, or else for nothing.
// Returns what meFillTargetInfoStructureEx returned.
uint32_t cursorTarget_meTickClampToNearest(cursorTarget_s* targets, uint32_t clamp) {
  cursorTargetListNode_s* first = FirstNode(targets->candidates);
  cursorTargetListNode_s* node = first != nullptr ? ChooseNearest(targets, first) : nullptr;
  if (node == nullptr) {
    for (cursorTargetListNode_s* each = FirstNode(targets->candidates); each != nullptr; each = each->next) {
      if (each->avatar->_pinata.tag == kTagAlwaysTarget) {
        node = each;
        break;
      }
    }
  }
  if (node == nullptr) {
    return meFillTargetInfoStructureEx(targets, nullptr, nullptr, clamp, 0);
  }
  return meFillTargetInfoStructureEx(targets, node->avatar, &node->position, clamp, 0);
}
DETIP_NATIVE(sub_822E6728, cursorTarget_meTickClampToNearest);

// cursorTarget_meDoToolHitTests(targets): each avatar near a tool told how near it comes: the tool avatars ignored, a
// sphere test round each tool's bounding sphere, and for every avatar hit (unless its kind ignores tools) its gap to
// the sphere as a share of its hit radius, clamped to 0.25 to 1, kept as the nearest share in its juice and marked
// close below 255 (so always: retail quirk). Retail quirk: the hit slot sceneObjHitLock gives is used without a null
// check.
void cursorTarget_meDoToolHitTests(cursorTarget_s* targets) {
  app::appScene_s* scene = targets->cursor->base.scene;
  if (scene == nullptr) {
    return;
  }
  scene::sceneObjHitWorkspace_s* test = scene::sceneObjHitLock(&scene->objhit);
  ds::dsList_s* ignore = test->ignoreList;
  ignore->listSize = 0;
  ignore->top = ignore->base;
  for (cursorTargetListNode_s* node = FirstNode(targets->toolList); node != nullptr; node = node->next) {
    util::IgnoreInHitTest(test, node->avatar);
  }
  for (cursorTargetListNode_s* node = FirstNode(targets->toolList); node != nullptr; node = node->next) {
    ml::mlVec centre{};
    float radius = 0.0f;
    if (avatar::avatarExtentGetBoundingSphereTransformed(node->avatar, &centre, &radius) == 0) {
      continue;
    }
    int32_t hits = scene::sceneObjHitTestStaticSphereVol(test, &centre, radius, kToolHitMask);
    if (hits <= 0) {
      continue;
    }
    for (int32_t index = 0; hits != 0; --hits, ++index) {
      avatarInst_s* avatar = test->contacts[index].avatar;
      const auto* result = reinterpret_cast<const hit::HitResult_s*>(test->contacts[index].hitResultList->base.get());
      const prim::PrimSphere_s& shape = result->primitive.sphere;
      const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
      const float shapeRadius = shape.radius;
      const float distance = Distance(centre, shape.centre);
      if (KindIgnoresTools(kind)) {
        continue;
      }
      const float share = (distance - radius) / shapeRadius;
      const float clamped = std::min(std::max(kToolNearShareFloor, share), kOneShare);
      pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
      if (juice != nullptr && clamped < juice->colour.alpha) {
        juice->colour.alpha = clamped;
      }
      const uint32_t close = clamped < kToolCloseShare ? 1u : 0u;
      if (pinatajuice::JuiceOf(avatar) != nullptr) {
        pinatajuice::JuiceOf(avatar)->colour.useOpaqueDithering = close;
      }
    }
  }
  scene::sceneObjHitUnlock(test);
}
DETIP_NATIVE(sub_822E5D48, cursorTarget_meDoToolHitTests);

// cursorTarget_mePartitionIteratorCallback(entry, targets): an avatar the partition found near the cursor added to the
// candidates when it can be interacted with, has the tag looked for, passes the search flags, stands in the cursor's
// region (or, for the current target that ignores tools, moves between regions 2 and 3 the way the cursor allows), is
// not excluded nor ignored by the scene's cursors, and is a pinata (added as it is) or of a kind taken whose distance
// beyond its radius is within the aim's reach (added by distance). Returns the list add's result, else 1 to go on.
int32_t cursorTarget_mePartitionIteratorCallback(scene::scenePartitionInst_s* entry, void* context) {
  auto* targets = static_cast<cursorTarget_s*>(context);
  auto* avatar = static_cast<avatarInst_s*>(entry->object.get());
  if (pinataobj::pinataobjGetInteractionPossible(avatar) == 0) {
    return 1;
  }
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag);
  const int32_t wantTag = targets->wantTag;
  if (targets->wantExact != 0) {
    if (wantTag != baseTag || ((pinatajuice::JuiceOf(avatar)->props >> 2) & 1u) == 0) {
      return 1;
    }
  } else if (wantTag != kTagAny && wantTag != baseTag) {
    return 1;
  }
  cursorInst_s* cursor = targets->cursor;
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (scene::scenePinataSearchFlagsTestAvatarAgainst(avatar, &targets->searchFlags, static_cast<uint32_t>(cursor->couch), player) == 0) {
    return 1;
  }
  ml::mlVec pos{};
  const float distance = cursorTarget_meGetAvatarDistanceFromTarget(targets, avatar, &pos);
  const int32_t cursorRegion = cursorInstCanOpenTools(targets->cursor) != 0 ? 3 : 2;
  const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
  const bool ignoresTools = KindIgnoresTools(kind);
  const int32_t region = AvatarRegion(avatar, ignoresTools, &pos);
  if (region != cursorRegion) {
    if (!ignoresTools || avatar != targets->info.avatar.get()) {
      return 1;
    }
    if (cursorRegion == 2 && region == 3) {
      if (targets->cursor->targetTicking != 0) {
        return 1;
      }
    } else if (region != 2 || cursorRegion != 3) {
      return 1;
    }
  }
  for (cursorTargetListNode_s* node = FirstNode(targets->excluded); node != nullptr; node = node->next) {
    if (node->avatar.get() == avatar) {
      return 1;
    }
  }
  cursorInst_s* owner = targets->cursor;
  if (cursorMainIsAvatarInIgnoreList(util::SceneCursors(owner->base.scene), avatar, static_cast<uint32_t>(owner->couch)) != 0) {
    return 1;
  }
  const int32_t avatarKind = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (avatarKind == kKindPinata) {
    return static_cast<int32_t>(cursorTargetListAddAvatarToTail(targets->candidates, avatar, owner, &owner->position));
  }
  if (targets->kinds[0] != kSearchKindAny) {
    bool taken = false;
    for (int32_t index = 0; index < targets->kindCount; ++index) {
      if (targets->kinds[index] == avatarKind) {
        taken = true;
        break;
      }
    }
    if (!taken) {
      return 1;
    }
  }
  const float reach = targets->radius;
  const float beyond = DistanceXZ(pos, targets->aim) - distance;
  if (!(beyond < reach)) {
    return 1;
  }
  // The sorted add never sets its priority itself: it takes the caller's f2, here still how far the avatar stands
  // beyond its reach from the test above.
  return static_cast<int32_t>(cursorTargetListInsertAvatar(targets->candidates, avatar, owner, &pos, distance, beyond));
}
DETIP_NATIVE(sub_822E6FE0, cursorTarget_mePartitionIteratorCallback);

// cursorTargetTick(targets): the target's sell ability kept up to date, the aim updated for the mode (1 and 3 at the
// cursor, 2 along the view), the candidates emptied, then while the cursor holds its target only the target info
// refilled (returning 0); else the avatars near the cursor gathered and, by mode, the target info refilled (0), the
// target clamped to the nearest (1 with clamping, 3 without) or nothing (2), the tool hit tests run and the aim mapped
// to the screen. Returns what the mode's step returned.
uint32_t cursorTargetTick(cursorTarget_s* targets) {
  if (avatarInst_s* target = targets->info.avatar; target != nullptr) {
    UpdateSellAbility(targets, target);
  }
  const int32_t mode = targets->mode;
  if (mode == kCursorTargetModeClamp || mode == kModeTalking) {
    const cursorInst_s* cursor = targets->cursor;
    targets->aim = cursor->position;
  } else if (mode == kCursorTargetModeView) {
    meRePointSuperTargetOTron5000(targets);
  }
  cursorTargetListClear(targets->candidates);
  if (targets->info.avatar != nullptr) {
    cursorInst_s* cursor = targets->cursor;
    if (cursorInstLocksIsLockSet(cursor, kLockHoldTarget) != 0 || targets->cursor->locks.animal != 0 || targets->cursor->locks.talk != 0) {
      meFillTargetInfoStructureEx(targets, targets->info.avatar, nullptr, 1, 0);
      return 0;
    }
  }
  cursorTarget_meFindClosestAvatars(targets);
  uint32_t result = 0;
  switch (targets->mode) {
    case kCursorTargetModeNone:
      result = meFillTargetInfoStructureEx(targets, targets->info.avatar, nullptr, 1, 0);
      break;
    case kCursorTargetModeClamp:
      result = cursorTarget_meTickClampToNearest(targets, 1);
      break;
    case kModeTalking:
      result = cursorTarget_meTickClampToNearest(targets, 0);
      break;
    default:
      break;
  }
  cursorTarget_meDoToolHitTests(targets);
  support::supportCamMapPosToPixel(&targets->aim, targets->aimPixel, nullptr, 1);
  return result;
}
DETIP_NATIVE(sub_822E6B88, cursorTargetTick);

// cursorTarget_meFindClosestAvatars(targets): the avatars in a box around the cursor (its radius each way, and 50 up)
// passed to the partition callback, through a free iterator slot of the scene's partition (the first, uncounted, when
// none is free; its slot is cleared afterwards either way). Skipped while the cursor's scene has no garden and the
// drawn scene is not on thread 1. Retail quirk: without a scene the original reads the partition at guest 0 + 2648;
// natively there is no scene to read, so a cursor without one stops here.
void cursorTarget_meFindClosestAvatars(cursorTarget_s* targets) {
  cursorInst_s* cursor = targets->cursor;
  app::appScene_s* scene = cursor->base.scene;
  if (scene == nullptr || scene->game->garden == nullptr) {
    app::appScene_s* main = app::appSceneGetReallyActiveScene();
    if (main != nullptr && app::appSceneIsThreadId(main, 1)) {
      return;
    }
  }
  if (scene == nullptr) {
    return;
  }
  const float radius = targets->radius;
  const ml::mlVec low{cursor->position.x - radius, cursor->position.y - radius, cursor->position.z - radius};
  const ml::mlVec high{radius + cursor->position.x, cursor->position.y + kFindHeight, radius + cursor->position.z};
  scene::scenePartitionCubeWorkspace_s* partition = &scene->partition;
  int32_t* slots = partition->_common.isLocked;
  uint32_t slot = 0;
  for (uint32_t index = 0; index < 3; ++index) {
    if (slots[index] == 0) {
      slots[index] = 1;
      slot = index;
      break;
    }
  }
  ml::mlIntVec_s min{};
  ml::mlIntVec_s max{};
  scene::scenePartition_meCalculateCubeMinMax(partition, &low, &high, 0.0f, &min, &max);
  scene::scenePartition_meCommonIterator(partition, &min, &max, 1, cursorTarget_mePartitionIteratorCallback, slot, targets);
  slots[slot] = 0;
}
DETIP_NATIVE(sub_822E5F60, cursorTarget_meFindClosestAvatars);

namespace {

// An avatar that has ticked at most once is new.
constexpr uint32_t kNewTicks = 1;

// What makes the marker judge a change: a life sweet of the extra tags left, a loose item (18) taken over nothing, or a
// seed (28) bought from the shop (marker mode 9) and held over a planting spot (29).
constexpr int32_t kKindSeed = 28;
constexpr int32_t kKindPlantingSpot = 29;
constexpr int32_t kMarkerModeBuyFromShop = 9;

// The point to target from `pos` (its x and z; the height is set later), or else the cursor's position.
void FillPointFromPosOrCursor(cursorTargetInfo_s* info, const ml::mlVec* pos, const cursorTarget_s* targets) {
  if (pos != nullptr) {
    info->pos.x = pos->x;
    info->pos.z = pos->z;
    return;
  }
  const cursorInst_s* cursor = targets->cursor;
  info->pos = cursor->position;
}

// Whether the cursor stands where it was (each coordinate equal, so a NaN counts as moved).
bool CursorStill(const cursorInst_s* cursor) {
  return cursor->position.x == cursor->destination.x && cursor->position.y == cursor->destination.y && cursor->position.z == cursor->destination.z;
}

// Whether a change needs the marker's judgement when nothing forces it, with the original's working flag (`suck`, the
// word the change callback reads) left as it leaves it: not while the cursor shows help; yes when the target is lost,
// while the cursor's moved word is set, when the cursor moved away from an old target or that target is an extra life
// sweet, when a loose item replaces an untyped (kind 0) target, or with no old target when the shop's seed is held
// over a planting spot.
bool MarkerJudgesChange(const cursorInst_s* cursor, cursorMarker_s* marker, const cursorTargetInfo_s* current, const cursorTargetInfo_s* info, uint32_t* suck) {
  const uint32_t helpless = cursor->help == 0 ? 1u : 0u;
  *suck = helpless;
  if (helpless == 0) {
    return false;
  }
  const avatarInst_s* old = current->avatar;
  const avatarInst_s* target = info->avatar;
  if (old != nullptr && target == nullptr) {
    *suck = 1;
    return true;
  }
  *suck = 0;
  const uint32_t judgesAll = static_cast<uint32_t>(cursor->moved);
  *suck = judgesAll;
  if (judgesAll != 0) {
    return true;
  }
  if (old != nullptr) {
    const uint32_t moved = CursorStill(cursor) ? 0u : 1u;
    *suck = moved;
    if (moved != 0) {
      return true;
    }
    const uint32_t sweet = tags::IsGolfSweet(old->_pinata.tag) ? 1u : 0u;
    *suck = sweet;
    if (sweet != 0) {
      return true;
    }
    if (target == nullptr) {
      return false;
    }
    if (static_cast<int32_t>(old->_pinata.tagClass) == kKindNone && static_cast<int32_t>(target->_pinata.tagClass) == kKindLoose) {
      *suck = 1;
      return true;
    }
    *suck = 0;
    return false;
  }
  if (target == nullptr) {
    return false;
  }
  const avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  if (carried == nullptr) {
    return false;
  }
  if (cursorMarkerGetMode(marker) == kMarkerModeBuyFromShop && static_cast<int32_t>(carried->_pinata.tagClass) == kKindSeed && static_cast<int32_t>(info->avatar->_pinata.tagClass) == kKindPlantingSpot) {
    *suck = 1;
    return true;
  }
  *suck = 0;
  return false;
}

// The action interfaces whose new target message names the carried avatar when there is no target: 2, 5, 10, 13, 16,
// 17 and 20 (picked up, the stores, buying, the post office, accessories, unpacking a crate and the like).
bool InterfaceNamesCarried(int32_t face) {
  switch (face) {
    case 2:
    case 5:
    case 10:
    case 13:
    case 16:
    case 17:
    case 20:
      return true;
    default:
      return false;
  }
}

// The old target let go (the cursor's deflection state cleared, the avatar out of the scene cursors' ignore lists unless
// another cursor carries it, and the scene told it is no longer targeted), then the new one taken (the state set unless
// it is the tool's avatar, the avatar put at the head of the cursor's ignore list and the scene told).
void SwapTargets(cursorTarget_s* targets, const cursorTargetInfo_s* info, const cursorTargetInfo_s* previous) {
  if (previous->avatar != nullptr) {
    targets->cursor->deflect = 0;
    avatarInst_s* old = previous->avatar;
    bool release = true;
    if (pinatajuice::JuiceOf(old)->pickup.pickedUpBy.id.id != 0) {
      release = targets->cursor.get() == cursorMainGetCursorCarryingAvatar(old);
    }
    if (release) {
      cursorMainRemoveAvatarFromIgnoreList(util::SceneCursors(targets->cursor->base.scene), previous->avatar);
    }
    cursorInst_s* cursor = targets->cursor;
    support::supportPinataMsg_Send_CursorTarget(cursor->base.scene, &previous->avatar->objectInstance, cursor, 0, static_cast<uint8_t>(cursor->sessionKey));
  }
  avatarInst_s* target = info->avatar;
  if (target == nullptr) {
    return;
  }
  cursorInst_s* cursor = targets->cursor;
  const cursorTool_s* tool = cursor->tool;
  cursor->deflect = tool != nullptr && tool->avatar.get() == target ? 0 : 1;
  cursorInst_s* owner = targets->cursor;
  cursorMain_s* cursors = util::SceneCursors(owner->base.scene);
  cursorTargetList_s* list = owner->couch != 0 ? cursors->ignoreLists[1] : cursors->ignoreLists[2];
  cursorTargetListAddAvatarToHead(list, info->avatar, owner);
  cursorInst_s* again = targets->cursor;
  support::supportPinataMsg_Send_CursorTarget(again->base.scene, &info->avatar->objectInstance, again, 1, static_cast<uint8_t>(again->sessionKey));
}

}  // namespace

// meFillTargetInfoStructureEx(targets, avatar, pos, suckMarker, force): the target info rebuilt for `avatar` (none when
// it is being removed) at `pos`, or where the avatar is met, or at the cursor, always at height 0; a pinata (kind 3) is
// targeted by its point alone. When it changed or is forced: with suckMarker (not while talking) the marker judges it
// first where something calls for that, then the target's change callback; when accepted, the info replaces the old
// one, the old and new avatars are told and, with suckMarker, the cursor reports its new target for the interface. With
// suckMarker and nothing accepted, the target's point moves to the new one. Returns whether the change was accepted.
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force) {
  uint32_t suck = 0;
  uint32_t refill = 0;
  cursorTargetInfo_s info{};
  cursorTargetInfo_s previous{};
  info.pos = {0.0f, 0.0f, 0.0f};
  info.interfaceId = 0;
  suck = suckMarker != 0 && targets->mode != kModeTalking ? 1u : 0u;
  uint32_t refilling = force != 0 || targets->alwaysRefill != 0 || targets->removing != 0 ? 1u : 0u;
  refill = refilling;
  if (avatar != nullptr && avatar::IsBeingDeleted(avatar)) {
    refilling = 1;
    avatar = nullptr;
    refill = 1;
  }
  cursorTargetInfo_s* current = &targets->info;
  uint32_t result = avatar != current->avatar.get() || refilling != 0 ? 1u : 0u;
  info.avatar = avatar;
  bool fresh = false;
  if (avatar != nullptr && static_cast<int32_t>(avatar->_pinata.tagClass) == kKindPinata) {
    FillPointFromPosOrCursor(&info, pos, targets);
    info.avatar = nullptr;
  } else if (avatar != nullptr) {
    if (pos != nullptr) {
      info.pos = *pos;
    } else {
      cursorTarget_meGetAvatarDistanceFromTarget(targets, avatar, &info.pos);
    }
    fresh = static_cast<uint32_t>(info.avatar->_lifetime.ticks) <= kNewTicks;
  } else {
    FillPointFromPosOrCursor(&info, pos, targets);
  }
  info.pos.y = 0.0f;
  if (result != 0 || refilling != 0) {
    bool accepted = true;
    if (suck != 0) {
      cursorInst_s* cursor = targets->cursor;
      cursorMarker_s* marker = cursor->marker;
      if (refilling != 0 || fresh || MarkerJudgesChange(cursor, marker, current, &info, &suck) || targets->removing != 0) {
        result = cursorMarkerTargetChange(marker, &info, current, &refill);
        refilling = refill;
      } else {
        suck = 0;
        result = 0;
      }
    }
    if (result == 0 && targets->removing == 0) {
      accepted = false;
    } else {
      result = targets->changeFunc(targets->cursor, &info, current, &suck, refilling, static_cast<uint32_t>(targets->removing));
      accepted = result != 0;
    }
    if (accepted) {
      previous = *current;
      *current = info;
      SwapTargets(targets, &info, &previous);
      if (suck == 0) {
        return result;
      }
      const int32_t face = info.interfaceId;
      if (face != kCursorInterfaceNone) {
        if (InterfaceNamesCarried(face)) {
          avatarInst_s* carried = cursorMarkerGetPickedUp(targets->cursor->marker);
          if (carried != nullptr && info.avatar == nullptr) {
            info.avatar = carried;
          }
        }
        cursorInst_s* cursor = targets->cursor;
        support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, info.avatar, previous.avatar, static_cast<uint32_t>(info.interfaceId), static_cast<uint32_t>(util::AppSceneType(cursor->base.scene)));
      }
    }
  }
  if (suck != 0 && result == 0) {
    targets->info.pos = info.pos;
  }
  return result;
}
DETIP_NATIVE(sub_822E60A0, meFillTargetInfoStructureEx);

}  // namespace detip::native::cursor
