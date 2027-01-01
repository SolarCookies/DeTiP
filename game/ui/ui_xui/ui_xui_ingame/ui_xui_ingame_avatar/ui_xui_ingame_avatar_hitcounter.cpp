// ui_xui_ingame_avatar_hitcounter, native: AvatarHitCounter, the hit counter shown over an avatar, the avatar finder's
// search and message handler, and the avatar name sort they use.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr float kYMargin = 20.0f;
constexpr float kHalfTurn = 3.14159274f;  // 0x40490FDB
constexpr int32_t kMaxHits = 60;
constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgGetHits = 349;  // asks an avatar its hits (a byte after the id, 60 sent)

// The tag classes whose names are their species' (their tag's stats).
constexpr int32_t kTagClassStatsNamedA = 10;
constexpr int32_t kTagClassStatsNamedB = 35;

// The finder's search: the kind of any avatar, the pinata kind (pests left out), and the camera goal it focuses by.
constexpr int32_t kTagAnyKind = 46;
constexpr int32_t kTagPinataKind = 27;
constexpr uint32_t kGoalCameraFocus = actor::actorMindGoalId_AvatarCamCouchSocial;
constexpr uint32_t kSceneScrollyList = 98;
// The search flags: pinatas of a settled owner, residents only when asked, in the garden (and its perimeter while the
// default cursor is open).
constexpr uint32_t kAttributesSettled = scene::kSearchAttributeSettledOwner;
constexpr uint32_t kAttributesResidents = scene::kSearchAttributeSettledOwner | scene::kSearchAttributeResident;
constexpr uint32_t kLocationsGarden = scene::kSearchLocationGarden;
constexpr uint32_t kLocationsGardenAndPerimeter = scene::kSearchLocationGarden | scene::kSearchLocationPerimeter;
constexpr float kReachScale = 1.17f;  // 0x3F95C28F
constexpr int32_t kMarkerModeInteractRadius = 3;  // the marker uses the cursor's interact radius

// The message 349 the hit counter sends its avatar: the most hits, answered with the hits it has taken.
struct uiObjMsgGetHits_s {
  obj::objMsg_s head;
  int8_t hits;  // +4
};

// The species a named only search keeps: 917, 173, 859, 906, 2162, 2168 and 2169.
bool IsNamedKind(int32_t tag) {
  if (tag > 917) {
    return tag == 2162 || (tag > 2167 && tag <= 2169);
  }
  return tag == 917 || tag == 173 || tag == 859 || tag == 906;
}

// The pests a pinata search leaves out: 860 to 867 and 799 to 802.
bool IsPest(int32_t tag) {
  return (tag >= 860 && tag <= 867) || (tag >= 799 && tag <= 802);
}

cursor::cursorInst_s* CursorOf(const uiAvatarFinder_s* self) {
  return reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
}

// vtbl_AvatarHitCounter: the avatar display's table with the counter's init, y offset and update.
const uiAvatarDisplayVtable_s* AvatarHitCounterVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table = *AvatarDisplay_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarHitCounter__OnInit(SceneAs<uiAvatarHitCounter_s>(scene), static_cast<const uiAvatarCountInit_s*>(params)); };
    table.getYOffset = +[](uiAvatarDisplay_s* display) { return AvatarHitCounter___MeGetYOffset(reinterpret_cast<uiAvatarHitCounter_s*>(display)); };
    table.updateDisplay = +[](uiAvatarDisplay_s* display) { AvatarHitCounter__UpdateDisplay(reinterpret_cast<uiAvatarHitCounter_s*>(display)); };
  });
}

}  // namespace

// An avatar name comparison (name proposed: AvatarHitCounter_meCompareNames)(a, b): the names of the avatars a and b
// point at in collation order: 1, -1 or 0.
int32_t AvatarHitCounter_meCompareNames(const void* a, const void* b) {
  const char16_t* nameA = AvatarHitCounter_meGetAvatarName(*static_cast<const Ptr<avatar::avatarInst_s>*>(a));
  const char16_t* nameB = AvatarHitCounter_meGetAvatarName(*static_cast<const Ptr<avatar::avatarInst_s>*>(b));
  const int32_t order = libcmt::wcscoll(nameA, nameB);
  if (order > 0) {
    return 1;
  }
  return order < 0 ? -1 : 0;
}
DETIP_NATIVE(sub_825D9B88, AvatarHitCounter_meCompareNames);

// The name of an avatar (name proposed: AvatarHitCounter_meGetAvatarName)(avatar): for tag classes 10 and 35 the name
// of its tag's stats, else its own name or its tag's.
const char16_t* AvatarHitCounter_meGetAvatarName(avatar::avatarInst_s* avatar) {
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (tagClass == kTagClassStatsNamedA || tagClass == kTagClassStatsNamedB) {
    stats::statsManagerUnit_s* unit = stats::meLoadStats(avatar->_pinata.tag);
    const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(unit != nullptr ? unit->common.get() : nullptr);
    // The stats unit is let go even when there was none (retail quirk: a store at address 8); natively a missing unit
    // is left alone.
    if (unit != nullptr) {
      --unit->refCount;
    }
    return name;
  }
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(avatar));
  if (name != nullptr) {
    return name;
  }
  return pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
}
DETIP_NATIVE(sub_825D9BF8, AvatarHitCounter_meGetAvatarName);

// AvatarHitCounter::CreateInstance(hObj, out): a new hit counter (scene 2). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarHitCounter__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarHitCounter_s>(object, out, 2, AvatarHitCounterVtable(), [](uiAvatarHitCounter_s* scene) {
    for (uiXuiHandle& block : scene->blocks) {
      block = 0;
    }
    scene->chrome = 0;
  });
}
DETIP_NATIVE(sub_825D9DD8, AvatarHitCounter__CreateInstance);

// AvatarHitCounter::_MeGetYOffset(this): the counter sits its height plus 20 above the avatar.
float AvatarHitCounter___MeGetYOffset(uiAvatarHitCounter_s* self) {
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(self->display.scene.scene.handle, &width, &height);
  return -height - kYMargin;
}
DETIP_NATIVE(sub_825DA080, AvatarHitCounter___MeGetYOffset);

// AvatarFinder::GameMessageHandler(this, msg): an avatar gone (160) marks its scrolly list item gone, gives it the
// finder's marker art and refreshes the list; once no avatar is left the finder closes. Then the pinata scene's
// handler runs.
void AvatarFinder__GameMessageHandler(uiAvatarFinder_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarGone) {
    const avatar::avatarInst_s* gone = reinterpret_cast<const uiObjMsgAvatar_s*>(msg)->avatar;
    bool anyLeft = false;
    auto* const end = reinterpret_cast<uiAvatarFinderTarget_s*>(self->found.top.get());
    int32_t index = 0;
    for (auto* target = reinterpret_cast<uiAvatarFinderTarget_s*>(self->found.base.get()); target < end; ++target, ++index) {
      avatar::avatarInst_s* avatar = target->avatar;
      if (gone != avatar) {
        if (avatar != nullptr) {
          anyLeft = true;
        }
        continue;
      }
      uiXuiScrollyList_s* list = self->list;
      if (index < XuiClassPinataScrollyListGetItemCount(list) && index >= 0) {
        XuiClassPinataScrollyListItemSetGone(XuiClassPinataScrollyListGetItemAt(list, index));
      }
      list = self->list;
      if (index < XuiClassPinataScrollyListGetItemCount(list) && index >= 0) {
        XuiClassPinataScrollyListItemSetImages(XuiClassPinataScrollyListGetItemAt(list, index), self->markerArt, target->image);
        XuiClassPinataScrollyList___MeRefreshListAppearance(list, 0);
      }
      target->avatar = nullptr;
    }
    if (!anyLeft) {
      XuiClass_Scene__Close(&self->scene.scene);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825D9648, AvatarFinder__GameMessageHandler);

// The camera focus of an avatar finder (name proposed: AvatarFinder_meGetCameraFocus)(this, out): the focus of the
// finder's cursor's camera (the camera focus goal of the camera owner's mind): the far point for a remote cursor, the
// near one otherwise, and the goal's distance; zero without a partner cursor or goal.
float AvatarFinder_meGetCameraFocus(uiAvatarFinder_s* self, ml::mlVec* out) {
  cursor::cursorInst_s* cursor = CursorOf(self);
  cursor::cursorInst_s* local = cursor::cursorInstGetPartnerCursor(cursor);
  const auto clear = [out] {
    *out = {};
    return 0.0f;
  };
  if (local == nullptr) {
    return clear();
  }
  const int32_t remote = cursor::cursorInstGetRemote(cursor);
  cursor::cursorInst_s* owner = remote != 0 ? local : cursor;
  if (cursor::cursorInstGetRemote(owner) != 0) {
    owner = cursor::cursorInstGetPartnerCursor(owner);
  }
  const actor::actorMindInst_s* mind = actor::ActorOf(cursor::cursorInstGetCameraAvatar(owner))->mind;
  ds::dsLinkedListNode_s* node = mind->_goal.sentinel.nextPtr;
  while (node != nullptr && reinterpret_cast<const actor::actorMindGoal_s*>(node)->id != kGoalCameraFocus) {
    node = node->nextPtr;
  }
  if (node == nullptr) {
    return clear();
  }
  const entity::entityMindPincamCouchFocus_s* focus = entity::CouchFocusOf(reinterpret_cast<actor::actorMindGoal_AvatarCamCouchSocial_s*>(node));
  *out = remote != 0 ? focus->focusB : focus->focusA;
  return focus->radius;
}
DETIP_NATIVE(sub_825D9750, AvatarFinder_meGetCameraFocus);

// AvatarHitCounter::OnInit(this, initData): the display's, the block count taken and no hits shown; the visual
// attached, the six blocks found (those past the count hidden) and the chrome shown only without blocks; for a local
// player's scene the counter turns half a turn and anchors at (3, 5), else at (3, 2). Then it updates. Returns 1.
uint32_t AvatarHitCounter__OnInit(uiAvatarHitCounter_s* self, const uiAvatarCountInit_s* initData) {
  AvatarDisplay__OnInit(&self->display, &initData->display);
  self->shownHits = -1;
  self->blockCount = static_cast<int32_t>(initData->count);
  CXuiControl__AttachVisual(&self->display.scene.scene.handle);
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(self->display.scene.scene.handle, &visual);
  char16_t* buffer = uiTextBuffer();
  for (uint32_t block = 0; block < kHitCounterBlocks; ++block) {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"block%u", block + 1);
    uiXuiElementGetChildById(visual, buffer, &self->blocks[block]);
    if (block >= static_cast<uint32_t>(self->blockCount)) {
      XuiElementSetShow(self->blocks[block], 0);
    }
  }
  uiXuiElementGetChildById(visual, u"chrome_blocks", &self->chrome);
  XuiElementSetShow(self->chrome, self->blockCount == 0 ? 1u : 0u);
  if (self->display.scene.localPlayer != 0) {
    ml::mlQuat rotation;
    d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, kHalfTurn, 0.0f, 0.0f);
    uiXuiElementSetRotation(self->display.scene.scene.handle, &rotation);
    self->display.heightMode = 3;
    self->display.sideMode = 5;
  } else {
    self->display.heightMode = 3;
    self->display.sideMode = 2;
  }
  self->display.scene.scene.takesFocus = 0;
  reinterpret_cast<const uiAvatarDisplayVtable_s*>(self->display.scene.scene.vtable.get())->updateDisplay(&self->display);
  return 1;
}
DETIP_NATIVE(sub_825D9E68, AvatarHitCounter__OnInit);

// AvatarHitCounter::UpdateDisplay(this): the avatar asked its hits (message 349, out of 60); when they changed, one
// block shows per 60 / count hits.
void AvatarHitCounter__UpdateDisplay(uiAvatarHitCounter_s* self) {
  const uint32_t count = static_cast<uint32_t>(self->blockCount);
  if (count == 0) {
    return;
  }
  avatar::avatarInst_s* target = self->display.avatar;
  uiObjMsgGetHits_s msg;
  obj::objMsgInit(&msg.head, kMsgGetHits);
  msg.hits = static_cast<int8_t>(kMaxHits);
  target->objectInstance.func->message(&target->objectInstance, &msg.head);
  const int32_t hits = msg.hits;
  if (hits == self->shownHits) {
    return;
  }
  self->shownHits = msg.hits;
  int32_t threshold = 0;
  const uint32_t step = static_cast<uint32_t>(kMaxHits) / count;
  for (int32_t block = 0; block < self->blockCount; ++block) {
    XuiElementSetShow(self->blocks[block], hits > threshold ? 1u : 0u);
    threshold += static_cast<int32_t>(step);
  }
}
DETIP_NATIVE(sub_825D9FC0, AvatarHitCounter__UpdateDisplay);

// The avatar finder's match (name proposed: AvatarFinder_meMatchAvatar)(context, avatar): whether the finder lists an
// avatar: no pest when pinatas are sought, never 734, only the named kinds when asked, and with a focus distance only
// when that distance is not short of the avatar's distance from the focus plus 1.17 of its interaction radius.
int32_t AvatarFinder_meMatchAvatar(void* context, avatar::avatarInst_s* avatar) {
  const auto* match = static_cast<const uiAvatarFinderMatch_s*>(context);
  const int32_t tag = avatar->_pinata.tag;
  if (match->noPests != 0 && IsPest(tag)) {
    return 0;
  }
  if (tag == 734) {
    return 0;
  }
  if (match->namedOnly != 0 && !IsNamedKind(tag)) {
    return 0;
  }
  if (match->distance == 0.0f) {
    return 1;
  }
  float radius = 0.0f;
  ml::mlVec position;
  const uint32_t useCursor = cursor::cursorMarkerGetMode(cursor::cursorInstGetMarker(match->cursor)) == kMarkerModeInteractRadius ? 1u : 0u;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &position, &radius, useCursor);
  const float dx = match->focusX - position.x;
  const float dz = match->focusZ - position.z;
  const float distance = std::sqrt(dx * dx + dz * dz);
  const float reach = distance + radius * kReachScale;
  return match->distance < reach ? 0 : 1;
}
DETIP_NATIVE(sub_825D9C90, AvatarFinder_meMatchAvatar);

// The avatar finder's search (name proposed: AvatarFinder_meFindAvatars)(this, kind, residentsOnly, namedOnly, more):
// the avatars of the kind (46 any) of a settled owner (and residents, when asked) in the garden (its perimeter too for
// `more`) near the finder's camera focus found, sorted by name and listed in a nested scrolly list (arrow keys on, no
// callbacks and no price label), each with its image and the texture of its juice's current float icon (a use
// counted); with none found the finder hides.
void AvatarFinder_meFindAvatars(uiAvatarFinder_s* self, int32_t kind, uint32_t residentsOnly, uint32_t namedOnly, uint32_t more) {
  scene::scenePinataSearchFlags_s classes;
  classes.ignore = 0;
  classes.attributes = residentsOnly != 0 ? kAttributesResidents : kAttributesSettled;
  uiAvatarFinderMatch_s context;
  context.cursor = CursorOf(self);
  classes.locations = more != 0 ? kLocationsGardenAndPerimeter : kLocationsGarden;
  ml::mlVec focus;
  const float distance = AvatarFinder_meGetCameraFocus(self, &focus);
  context.focusX = focus.x;
  context.focusY = focus.y;
  context.focusZ = focus.z;
  context.namedOnly = static_cast<int32_t>(namedOnly);
  context.distance = distance;
  int32_t matchClass = kind;
  context.noPests = kind == kTagPinataKind ? 1 : 0;
  app::appScene_s* scene = self->scene.scene.system->scene;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  // A kind of 46 matches every avatar. (The original then tests a word of its match block it has just set to 1, so its
  // tag classification branch never runs.)
  scene::scenePinataSearchMatchFunc matcher = nullptr;
  const void* matchData = nullptr;
  uint32_t sameKind = 0;
  if (matchClass != kTagAnyKind) {
    matchData = &matchClass;
    matcher = scene::meMatchPinataClass;
    sameKind = scene::scenePinataClassType(matchClass) == 1 ? 1u : 0u;
  }
  scene::meFindClose(scene, nullptr, &focus, sameKind, matcher, matchData, &classes, 0, distance, nullptr, 1, AvatarFinder_meMatchAvatar, &context, &found);
  if (found.top.get() == found.base.get()) {
    XuiElementSetShow(self->scene.scene.handle, 0);
    ds::dsList2Destruct(&found);
    return;
  }
  if (found.top.get() > found.base.get()) {
    crt::qsort(found.base, found.listSize, found.blockSize, AvatarHitCounter_meCompareNames);
  }
  // The original clears the list's 28 byte init block and sets its fifth word (arrowKeys); typed here, so the 64 bit
  // layout's wider callback fields do not move showLabel past the block.
  uiXuiScrollyListInit_s nest{};
  nest.arrowKeys = 1;
  uint32_t nested = 0;
  XuiClass_Scene___MeNestScene(&self->scene.scene, u"sceneScrollyList", kSceneScrollyList, 1, &nested, self->scene.scene.user, self->scene.scene.owner, &nest);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, nested);
  self->list = ScrollyListGetObjectFromHandle(object);
  ds::dsList2ConstructX(&self->found, static_cast<int32_t>(sizeof(uiAvatarFinderTarget_s)), found.listSize, 1);
  auto* const last = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(found.top.get());
  uint32_t index = 0;
  uint8_t image[16];
  for (auto* at = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(found.base.get()); at < last; ++at, ++index) {
    uiGameGetImageFromTag((*at)->_pinata.tag, image);
    auto* target = reinterpret_cast<uiAvatarFinderTarget_s*>(self->found.base.get() + self->found.blockSize * index);
    target->avatar = *at;
    target->image = asset::assetManOpen_821D1CD0(image);
    target->item = nullptr;
    // The texture of the juice's float icon last shown, its use counted.
    const pinatajuice::pinatajuiceFloatIcons_s& icons = pinatajuice::JuiceOf(*at)->floaticons;
    const int32_t current = icons.prevHighestPriority;
    if (current != -1 && current != 7 && current != 8) {
      const void* data = icons.units[current];
      if (data != nullptr) {
        asset::assetManUnit_s* unit = asset::meFindUnitByData(data);
        const uint16_t uses = unit->refCount;
        unit->refCount = static_cast<uint16_t>((((uses & 0xFFFEu) + 2u) & ~1u) | (uses & 1u));
        target->item = data;
      }
    }
    const char16_t* name = AvatarHitCounter_meGetAvatarName(*at);
    const void* const images[2] = {target->item, target->image};
    XuiClassPinataScrollyList__AddItem(self->list, images, 2, name, target, -1);
  }
  self->foundCount = 1;
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_825D9848, AvatarFinder_meFindAvatars);

}  // namespace detip::native::ui
