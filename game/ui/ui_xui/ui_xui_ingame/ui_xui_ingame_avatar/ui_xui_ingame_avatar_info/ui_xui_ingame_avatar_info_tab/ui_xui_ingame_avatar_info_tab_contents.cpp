// ui_xui_ingame_avatar_info_tab_contents, native: the pages of the avatar info screen (AvatarInfoTab scenes 16 to 24):
// an animal's condition, basic info, tag, accessories, value and bonus info, a helper's basic and bonus info, and a
// plant's basic info. Each page finds its labels by id on init and fills them in ShowInfo (its table's +156) from the
// avatar it is shown for.

#include <algorithm>
#include <cstdint>
#include <format>
#include <initializer_list>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/loc/loc_detip.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/settings/settings.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr const char* kLocSheet = "avatarinfo";
constexpr float kDistanceScale = 0.01f;  // the float at 0x820E62A4 the distance travelled is scaled by for display
constexpr uint32_t kTextChars = 2048;

uiXuiClassStatics_s g_hyperListClass;        // 0x83D1F8A0, 0x83D1F89C
uiXuiClassStatics_s g_reqsListClass;         // 0x83D1F8A8, 0x83D1F8A4
uiXuiClassStatics_s g_accessoriesListClass;  // 0x83D1F7C0, 0x83D1E09C
uiXuiClassStatics_s g_pageClasses[9];        // 0x83D1F9B0 to 0x83D1F9F4

entity::entityBodyPinataInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(actor::ActorOf(avatar)->body.get());
}

// The events of `kind` in an avatar's event memory counted with meGetEventCount over a { kind, count } pair. Returns
// the count.
uint32_t CountEvents(const requirements::requirementsMemoryUnit_s* events, int32_t* block, int32_t kind) {
  block[0] = kind;
  block[1] = 0;
  ds::dsListIterateAll(events->memory, +[](void* memory, void* count) { requirements::meGetEventCount(static_cast<const requirements::requirementsMemory_s*>(memory), static_cast<int32_t*>(count)); }, block);
  return static_cast<uint32_t>(block[1]);
}

// A label's text from the formatted loc string of `key` with `value`, as an int.
void SetInt(uiAvatarInfoTab_s* self, uiXuiHandle label, const char* key, int32_t value) {
  uiSetText(label, AvatarInfoTab__GetFormattedLocString_Int(self, key, value));
}

// A label's text from the formatted loc string of `key` with `value`, unsigned.
void SetUnsigned(uiAvatarInfoTab_s* self, uiXuiHandle label, const char* key, uint32_t value) {
  uiSetText(label, AvatarInfoTab__GetFormattedLocString_Unsigned(self, key, value));
}

// A label's text from the formatted loc string of `key` with a wide string.
void SetString(uiAvatarInfoTab_s* self, uiXuiHandle label, const char* key, const char16_t* text) {
  uiSetText(label, AvatarInfoTab__GetFormattedLocString_Text(self, key, text));
}

// An int scaled by a float factor as the game does it: the int to float, the product rounded to float, then truncated
// (fctiwz).
int32_t Scale(int32_t value, float factor) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<float>(value) * factor);
}

// The avatar's age in a label under `key` (its text through "%s" into a 64 character buffer).
void ShowAge(uiAvatarInfoTab_s* self, const avatar::avatarInst_s* avatar, uiXuiHandle label, const char* key) {
  char16_t buffer[64];
  const char16_t* age = AvatarInfoTab__GetAvatarAgeFormattedYearsMonthsDays(self, avatar);
  gl::glStringUnicodePrintf(buffer, 64, u"%s", age);
  SetString(self, label, key, buffer);
}

// A pinata not yet a resident: of tag class 0 or 2 with a body whose hidden flag is clear.
bool IsVisitor(avatar::avatarInst_s* avatar) {
  const uint32_t tagClass = avatar->_pinata.tagClass;
  if (tagClass != 0 && tagClass != 2) {
    return false;
  }
  const entity::entityBodyPinataInst_s* body = BodyOf(avatar);
  return body != nullptr && entity::entityBodyGetHidden(body) == 0;
}

// One label a page finds by id on init.
struct Child {
  const char16_t* id;
  uiXuiHandle* out;
};

void GetChildren(const uiAvatarInfoTab_s* self, std::initializer_list<Child> children) {
  for (const Child& child : children) {
    uiXuiElementGetChildById(self->scene.scene.handle, child.id, child.out);
  }
}

// A hyper list of the page takes the tab's selection change callback.
void HookHyperList(uiXuiHandle handle) {
  XuiClassPinataHyperList_c___MeEnsureXuiClassPinataHyperList_c(handle)->selectionChanged = AvatarInfoTab_meSelectionChangeCallback;
}

// A page's table: the page's with its init and its ShowInfo, and for the tag page its destroy.
template <typename T, uint32_t (*OnInit)(T*), void (*ShowInfo)(T*, avatar::avatarInst_s*), bool HasDestroy = false>
const uiAvatarInfoTabVtable_s* PageVtable() {
  return ClassTable<uiAvatarInfoTabVtable_s>([](uiAvatarInfoTabVtable_s& table) {
    table = *AvatarInfoTab_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void*) { return OnInit(SceneAs<T>(scene)); };
    if constexpr (HasDestroy) {
      table.scene.onDestroy = +[](uiXuiScene_s* scene) { AvatarInfoTabAnimalTag__OnDestroy(SceneAs<uiAvatarInfoTabAnimalTag_s>(scene)); };
    }
    table.showInfo = +[](uiAvatarInfoTab_s* tab, avatar::avatarInst_s* avatar) { ShowInfo(reinterpret_cast<T*>(tab), avatar); };
  });
}

// The CreateInstance every page shares: a pinata scene for `sceneId` with its table (the allocation clears its labels).
// kXuiOk, or kXuiOutOfMemory.
template <typename T>
int32_t CreatePage(uiXuiHandle object, void** out, uint32_t sceneId, const uiAvatarInfoTabVtable_s* table) {
  return CreateSceneInstance<T>(object, out, sceneId, &table->scene);
}

}  // namespace

// XuiClassPinataHyperList_c::_MeEnsureXuiClassPinataHyperList_c(handle): the hyper list object of a handle.
uiXuiHyperList_s* XuiClassPinataHyperList_c___MeEnsureXuiClassPinataHyperList_c(uiXuiHandle handle) {
  return static_cast<uiXuiHyperList_s*>(ObjectOfClass(handle, g_hyperListClass, u"XuiClassPinataHyperList_c", u"XuiList"));
}
DETIP_NATIVE(sub_825DAA70, XuiClassPinataHyperList_c___MeEnsureXuiClassPinataHyperList_c);

// XuiClassPinataReqsList_c::GetObjectFromHandle(handle): the requirements list object of a handle.
uiXuiReqsList_s* XuiClassPinataReqsList_c__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiXuiReqsList_s*>(ObjectOfClass(handle, g_reqsListClass, u"XuiClassPinataReqsList_c", u"XuiList"));
}
DETIP_NATIVE(sub_825DAAE8, XuiClassPinataReqsList_c__GetObjectFromHandle);

// AvatarInfoTabAnimalConditionStatus::CreateInstance(hObj, out): scene 16.
int32_t AvatarInfoTabAnimalConditionStatus__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalConditionStatus_s;
  return CreatePage<T>(object, out, 16, PageVtable<T, AvatarInfoTabAnimalConditionStatus__OnInit, AvatarInfoTabAnimalConditionStatus__ShowInfo>());
}
DETIP_NATIVE(sub_825DAB68, AvatarInfoTabAnimalConditionStatus__CreateInstance);

// AvatarInfoTabAnimalBasicInfo::CreateInstance(hObj, out): scene 17.
int32_t AvatarInfoTabAnimalBasicInfo__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalBasicInfo_s;
  return CreatePage<T>(object, out, 17, PageVtable<T, AvatarInfoTabAnimalBasicInfo__OnInit, AvatarInfoTabAnimalBasicInfo__ShowInfo>());
}
DETIP_NATIVE(sub_825DABF0, AvatarInfoTabAnimalBasicInfo__CreateInstance);

// AvatarInfoTabAnimalTag::CreateInstance(hObj, out): scene 18.
int32_t AvatarInfoTabAnimalTag__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalTag_s;
  return CreatePage<T>(object, out, 18, PageVtable<T, AvatarInfoTabAnimalTag__OnInit, AvatarInfoTabAnimalTag__ShowInfo, true>());
}
DETIP_NATIVE(sub_825DAC78, AvatarInfoTabAnimalTag__CreateInstance);

// AvatarInfoTabAnimalAccessories::CreateInstance(hObj, out): scene 19.
int32_t AvatarInfoTabAnimalAccessories__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalAccessories_s;
  return CreatePage<T>(object, out, 19, PageVtable<T, AvatarInfoTabAnimalAccessories__OnInit, AvatarInfoTabAnimalAccessories__ShowInfo>());
}
DETIP_NATIVE(sub_825DAD00, AvatarInfoTabAnimalAccessories__CreateInstance);

// AvatarInfoTabAnimalValue::CreateInstance(hObj, out): scene 20.
int32_t AvatarInfoTabAnimalValue__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalValue_s;
  return CreatePage<T>(object, out, 20, PageVtable<T, AvatarInfoTabAnimalValue__OnInit, AvatarInfoTabAnimalValue__ShowInfo>());
}
DETIP_NATIVE(sub_825DAD80, AvatarInfoTabAnimalValue__CreateInstance);

// AvatarInfoTabAnimalBonusInfo::CreateInstance(hObj, out): scene 21.
int32_t AvatarInfoTabAnimalBonusInfo__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabAnimalBonusInfo_s;
  return CreatePage<T>(object, out, 21, PageVtable<T, AvatarInfoTabAnimalBonusInfo__OnInit, AvatarInfoTabAnimalBonusInfo__ShowInfo>());
}
DETIP_NATIVE(sub_825DAE18, AvatarInfoTabAnimalBonusInfo__CreateInstance);

// AvatarInfoTabHelperBasicInfo::CreateInstance(hObj, out): scene 22.
int32_t AvatarInfoTabHelperBasicInfo__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabHelperBasicInfo_s;
  return CreatePage<T>(object, out, 22, PageVtable<T, AvatarInfoTabHelperBasicInfo__OnInit, AvatarInfoTabHelperBasicInfo__ShowInfo>());
}
DETIP_NATIVE(sub_825DAEB0, AvatarInfoTabHelperBasicInfo__CreateInstance);

// AvatarInfoTabHelperBonusInfo::CreateInstance(hObj, out): scene 23.
int32_t AvatarInfoTabHelperBonusInfo__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabHelperBonusInfo_s;
  return CreatePage<T>(object, out, 23, PageVtable<T, AvatarInfoTabHelperBonusInfo__OnInit, AvatarInfoTabHelperBonusInfo__ShowInfo>());
}
DETIP_NATIVE(sub_825DAF48, AvatarInfoTabHelperBonusInfo__CreateInstance);

// AvatarInfoTabPlantBasicInfo::CreateInstance(hObj, out): scene 24.
int32_t AvatarInfoTabPlantBasicInfo__CreateInstance(uiXuiHandle object, void** out) {
  using T = uiAvatarInfoTabPlantBasicInfo_s;
  return CreatePage<T>(object, out, 24, PageVtable<T, AvatarInfoTabPlantBasicInfo__OnInit, AvatarInfoTabPlantBasicInfo__ShowInfo>());
}
DETIP_NATIVE(sub_825DAFD8, AvatarInfoTabPlantBasicInfo__CreateInstance);

// AvatarInfoTabAnimalConditionStatus::OnInit(this): the two requirement lists and their counts found, the page hidden
// while the just for fun flag is set, and both lists hooked to the tab's selection callback. Returns 1.
uint32_t AvatarInfoTabAnimalConditionStatus__OnInit(uiAvatarInfoTabAnimalConditionStatus_s* self) {
  GetChildren(&self->tab, {{u"list_mateReqs", &self->mateReqs}, {u"list_residentReqs", &self->residentReqs}, {u"label_mateReqCount", &self->mateReqCount}, {u"label_residentReqCount", &self->residentReqCount}, {u"helpBackground", &self->helpBackground}});
  if (player::playerInstGetJustForFunFlag() != 0) {
    XuiElementSetShow(self->tab.scene.scene.handle, 0);
  }
  HookHyperList(self->residentReqs);
  HookHyperList(self->mateReqs);
  return 1;
}
DETIP_NATIVE(sub_825DBE08, AvatarInfoTabAnimalConditionStatus__OnInit);

namespace {

// The requirement sets the page lists (requirementsManagerLookUp's index).
constexpr uint32_t kRequirementsVisit = 1;
constexpr uint32_t kRequirementsMate = 3;
constexpr uint32_t kRequirementsResident = 5;
constexpr uint32_t kRequirementsBait = 24;

constexpr int32_t kRegionGarden = 3;  // gardenRegionId_e

struct RequirementCount {
  int32_t met;
  int32_t total;
};

// A requirements list filled with the avatar's requirements of `kind` and its "met/total" put in the text buffer.
RequirementCount FillRequirements(uiXuiReqsList_s* list, avatar::avatarInst_s* avatar, uint32_t kind) {
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_comp_reqs_entry_check", kHyperListEntryNameChars - 1);
  XuiClassPinataReqsList_c__ParseAnimalReqs(list, avatar, avatar->_pinata.tag, kind, 0, 0);
  const int32_t met = list->metCount;
  const int32_t total = list->hyper.list.vtable->getItemCount(list) - list->alternativeCount;
  gl::glStringUnicodePrintf(uiTextBuffer(), kTextChars, u"%d/%d", met, total);
  return {met, total};
}

// Whether a species has anything to meet before it visits.
bool HasVisitRequirements(int32_t tag) {
  requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(tag);
  if (unit == nullptr) {
    return false;
  }
  const requirements::reqAnimal_Structure_s* first = requirements::requirementsManagerLookUp(unit, kRequirementsVisit);
  --unit->refCount;
  return first != nullptr && first->type != 0;
}

// Native only (Visit Requirements Outside, settings.h): whether a pinata that is no resident shows its visit
// requirements, as it stands outside the garden. One with none keeps the original's list.
bool ShowsVisitRequirements(const avatar::avatarInst_s* avatar) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr || !settings::settingsBool(settings::kVisitRequirements)) {
    return false;
  }
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  return garden::gardenRegionGetRegionIdFromPosition(garden, &position) != kRegionGarden && HasVisitRequirements(avatar->_pinata.tag);
}

}  // namespace

// AvatarInfoTabAnimalConditionStatus::ShowInfo(this, avatar): a pinata that is neither a visitor nor a pest shows its
// mate requirements (kind 3); the others show their resident requirements (kind 5), or in a sub garden their bait
// requirements (kind 24). With Visit Requirements Outside on, one outside the garden shows its visit requirements (kind
// 1) instead, under a label of our own. The help background shows once the player has player stat 9204. With the just
// for fun flag the page itself is shown.
void AvatarInfoTabAnimalConditionStatus__ShowInfo(uiAvatarInfoTabAnimalConditionStatus_s* self, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kStatRequirementsHelp = 9204;
  if (player::playerInstGetJustForFunFlag() != 0) {
    XuiElementSetShow(self->tab.scene.scene.handle, 1);
  }
  uint32_t showResident = 0;
  char16_t* text = uiTextBuffer();
  if (!IsVisitor(avatar) && support::supportPinataTagIsPest(avatar->_pinata.tag) == 0) {
    uiXuiReqsList_s* list = XuiClassPinataReqsList_c__GetObjectFromHandle(self->mateReqs);
    list->competition = 1;
    FillRequirements(list, avatar, kRequirementsMate);
    SetString(&self->tab, self->mateReqCount, "mate_requirements", text);
    XuiElementSetShow(self->mateReqCount, 1);
    XuiElementSetShow(self->mateReqs, 1);
    XuiElementSetShow(self->residentReqCount, 0);
  } else {
    uiXuiReqsList_s* list = XuiClassPinataReqsList_c__GetObjectFromHandle(self->residentReqs);
    const int32_t subGarden = support::supportSceneIsThisASubGardenScene(app::appSceneGetCurrentScene());
    list->competition = 1;
    if (subGarden == 0 && ShowsVisitRequirements(avatar)) {
      const RequirementCount count = FillRequirements(list, avatar, kRequirementsVisit);
      uiSetText(self->residentReqCount, loc::locDetipUtf16(loc::locDetipFormat("avatarinfo.visit_requirements", {std::format("{}/{}", count.met, count.total)})).c_str());
    } else {
      FillRequirements(list, avatar, subGarden != 0 ? kRequirementsBait : kRequirementsResident);
      SetString(&self->tab, self->residentReqCount, subGarden != 0 ? "bait_requirements" : "resident_requirements", text);
    }
    XuiElementSetShow(self->mateReqCount, 0);
    XuiElementSetShow(self->mateReqs, 0);
    XuiElementSetShow(self->residentReqCount, 1);
    showResident = 1;
  }
  XuiElementSetShow(self->residentReqs, showResident);
  const uint32_t helpSeen = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRequirementsHelp, player::playerInstGetCurrentPlayer());
  XuiElementSetShow(self->helpBackground, helpSeen != 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_825DBED8, AvatarInfoTabAnimalConditionStatus__ShowInfo);

// AvatarInfoTabAnimalBasicInfo::OnInit(this): the twin, age, distance and resident labels found. Returns 1.
uint32_t AvatarInfoTabAnimalBasicInfo__OnInit(uiAvatarInfoTabAnimalBasicInfo_s* self) {
  GetChildren(&self->tab, {{u"label_twin", &self->twin}, {u"label_age", &self->age}, {u"label_distance", &self->distance}, {u"label_currentResidents", &self->currentResidents}, {u"label_totalResidents", &self->totalResidents}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DB068, AvatarInfoTabAnimalBasicInfo__OnInit);

// AvatarInfoTabAnimalBasicInfo::ShowInfo(this, avatar): the twin's name (the owner of the first relation of type 2 in
// the juice's relations), the age, the distance travelled (blank when the avatar is not this box's), the species'
// residents ever (the player's auto stat 4) and now (the scene's count of the species).
void AvatarInfoTabAnimalBasicInfo__ShowInfo(uiAvatarInfoTabAnimalBasicInfo_s* self, avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* status = pinatajuice::JuiceOf(avatar);
  if (!IsVisitor(avatar)) {
    support::supportPinataTagIsPest(avatar->_pinata.tag);
  }
  const ds::dsList_s* relations = status->juiceRelations.units;
  const pinatajuice::pinatajuiceRelationsUnit_s* twin = nullptr;
  for (const uint8_t* entry = relations->base; entry < relations->top.get(); entry += sizeof(pinatajuice::pinatajuiceRelationsUnit_s)) {
    const auto* unit = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(entry);
    if (unit->type == 2) {
      twin = unit;
      break;
    }
  }
  uint32_t show = 0;
  const avatar::avatarInst_s* other = twin != nullptr ? twin->owner.get() : nullptr;
  if (other != nullptr) {
    const char16_t* name = pinatajuice::JuiceOf(other)->userDefinedName;
    if (name == nullptr) {
      name = pinataobj::pinataobjGetLocName(other->_pinata.tag);
    }
    char16_t buffer[24];
    libcmt::wcsncpy_s(buffer, 24, name, 23);
    SetString(&self->tab, self->twin, "twin", buffer);
    show = 1;
  }
  XuiElementSetShow(self->twin, show);
  ShowAge(&self->tab, avatar, self->age, "age");
  const float distance = entity::entityBodyGetDistanceTravelled(BodyOf(avatar)) * kDistanceScale;
  const char16_t* distanceText = AvatarInfoTab__GetFormattedLocString_Tenths(&self->tab, "distance_travelled", static_cast<double>(distance));
  const obj::gameIdComplete_s& id = avatar->objectInstance._id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  uiSetText(self->distance, local == -1 ? distanceText : u"");
  const int32_t tag = avatar->_pinata.tag;
  const uint32_t ever = support::supportPinataMsg_Send_QueryAutoPlayerStat(4, tag, player::playerInstGetCurrentPlayer());
  SetUnsigned(&self->tab, self->totalResidents, "total_residents", ever);
  const scene::scenePinataSearchFlags_s anything = {0, 0, 0};
  const int32_t now = scene::scenePinataCount_meCountSceneObjects(1, avatar->_pinata.tag, 46, &anything, 0, 1, 1, 0, 0, 0, 10, 1, 0, 0);
  SetUnsigned(&self->tab, self->currentResidents, "current_residents", static_cast<uint32_t>(now));
}
DETIP_NATIVE(sub_825DB100, AvatarInfoTabAnimalBasicInfo__ShowInfo);

// AvatarInfoTabAnimalTag::OnInit(this): the current and original label controls and images found, no textures yet.
// Returns 1.
uint32_t AvatarInfoTabAnimalTag__OnInit(uiAvatarInfoTabAnimalTag_s* self) {
  GetChildren(&self->tab, {{u"control_currentLabel", &self->currentText}, {u"image_currentLabel", &self->currentImage}, {u"control_originalLabel", &self->originalText}, {u"image_originalLabel", &self->originalImage}});
  self->madeTexture = nullptr;
  self->madeD3dTexture = render::TextureId{};
  self->noLabelIcon = nullptr;
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DB380, AvatarInfoTabAnimalTag__OnInit);

// AvatarInfoTabAnimalTag::OnDestroy(this): the made label texture and the no label icon released.
void AvatarInfoTabAnimalTag__OnDestroy(uiAvatarInfoTabAnimalTag_s* self) {
  if (self->madeTexture != nullptr) {
    db::dbTextureReleaseDbTexture(self->madeTexture);
    render::Release(self->madeD3dTexture);
    self->madeD3dTexture = render::TextureId{};
    self->madeTexture = nullptr;
  }
  if (self->noLabelIcon != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(self->noLabelIcon));
    self->noLabelIcon = nullptr;
  }
}
DETIP_NATIVE(sub_825DB410, AvatarInfoTabAnimalTag__OnDestroy);

namespace {

// The no label icon (opened once) on an image control.
void ShowNoLabelIcon(uiAvatarInfoTabAnimalTag_s* self, uiXuiHandle image, char* aid) {
  if (self->noLabelIcon == nullptr) {
    game::gameAssetRefGetAidString("noLabelIcon", aid);
    self->noLabelIcon = asset::assetManOpen(aid);
  }
  uiXuiSystemControlSetTexture_Obj(image, self->noLabelIcon);
}

// A database texture on an image control, through its texture url (stage 1 printed "dbtexture://%X" of its 32 bit
// address; natively the url names the whole pointer).
void ShowTexture(uiXuiHandle image, const db::dbTexture_s* texture) {
  char16_t* text = uiTextBuffer();
  uiXuiTextureUrlWrite(text, kTextChars, texture);
  uiXuiControlSetImagePath(image, text);
}

}  // namespace

// AvatarInfoTabAnimalTag::ShowInfo(this, avatar): the two captions from the avatar info loc text, the avatar's current
// label (or the no label icon), and its original label: a texture made once from the label's raw data (its own, or for
// a label marked as the player's, the player's label).
void AvatarInfoTabAnimalTag__ShowInfo(uiAvatarInfoTabAnimalTag_s* self, avatar::avatarInst_s* avatar) {
  char aid[game::kAidTextChars];
  game::gameAssetRefGetAidString("avatarinfo_loctext", aid);
  uiSetText(self->originalText, uiLocTextGetText(aid, kLocSheet, "original_label"));
  game::gameAssetRefGetAidString("avatarinfo_loctext", aid);
  uiSetText(self->currentText, uiLocTextGetText(aid, kLocSheet, "current_label"));
  const db::dbTexture_s* current = support::supportPinataLabelGetCurrentTexture(avatar);
  if (current != nullptr) {
    ShowTexture(self->currentImage, current);
  } else {
    ShowNoLabelIcon(self, self->currentImage, aid);
  }
  if (self->madeTexture == nullptr) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (garden != nullptr) {
      const pinatajuice::pinatajuiceInst_s* status = pinatajuice::JuiceOf(avatar);
      support::supportPinataLabelWorkspace_s* labels = garden->label;
      const support::supportPinataLabelRawData_s* raw = nullptr;
      if (status != nullptr) {
        const support::supportPinataLabelRawData_s* own = status->originalOwnersLabelData;
        if (own != nullptr) {
          raw = own;
        } else if (status->labelIsPlayerLabel != 0) {
          const support::supportPinataLabel_s* label = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
          raw = label != nullptr ? &label->rawData : nullptr;
        }
      }
      // Stage 1 passes a fourth argument (1) the native version does not take.
      self->madeTexture = support::supportPinataLabelCreateTextureFromRawData(&self->madeD3dTexture, raw, labels);
    }
  }
  const db::dbTexture_s* made = self->madeTexture;
  if (made != nullptr) {
    ShowTexture(self->originalImage, made);
  } else {
    ShowNoLabelIcon(self, self->originalImage, aid);
  }
}
DETIP_NATIVE(sub_825DB480, AvatarInfoTabAnimalTag__ShowInfo);

// AvatarInfoTabAnimalAccessories::OnInit(this): the accessories list and its labels found, the list hooked to the tab's
// selection callback. Returns 1.
uint32_t AvatarInfoTabAnimalAccessories__OnInit(uiAvatarInfoTabAnimalAccessories_s* self) {
  GetChildren(&self->tab, {{u"list_accessories", &self->accessories}, {u"label_count", &self->count}, {u"label_costumeValue", &self->costumeValue}});
  HookHyperList(self->accessories);
  return 1;
}
DETIP_NATIVE(sub_825DB650, AvatarInfoTabAnimalAccessories__OnInit);

// AvatarInfoTabAnimalAccessories::ShowInfo(this, avatar): the accessories list filled with the avatar's accessories,
// their count shown, and the costume value (the juice's sixth value bonus) when there is one. The page can be focused
// while the list has items.
void AvatarInfoTabAnimalAccessories__ShowInfo(uiAvatarInfoTabAnimalAccessories_s* self, avatar::avatarInst_s* avatar) {
  // Retail quirk: the list's object slot is never cleared, so a handle with no object reads what the frame held;
  // natively that is null.
  auto* list = static_cast<uiXuiAccessoriesList_s*>(ObjectOfClass(self->accessories, g_accessoriesListClass, u"XuiClassPinataAccessoriesList", u"XuiList"));
  // The accessories list's UpdateItems is the code the link folded with FrontendSearchListItems::UpdateItems
  // (sub_825B7140), which takes the avatar as its source.
  FrontendSearchListItems__UpdateItems(reinterpret_cast<uiFrontendSearchListItems_s*>(list), avatar);
  const uint32_t count = static_cast<uint32_t>(list->hyper.list.vtable->getItemCount(list));
  uiSetText(self->count, AvatarInfoTab__GetFormattedLocString_Unsigned(&self->tab, "accessories_worn", count));
  const int32_t value = pinatajuice::JuiceOf(avatar)->extraValueBreakdown.add[5];
  const char16_t* text = value > 0 ? AvatarInfoTab__GetFormattedLocString_Int(&self->tab, "costume_value", value) : u"";
  uiSetText(self->costumeValue, text);
  self->tab.scene.scene.takesFocus = count != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825DB6D0, AvatarInfoTabAnimalAccessories__ShowInfo);

// AvatarInfoTabAnimalValue::OnInit(this): the value breakdown labels found. Returns 1.
uint32_t AvatarInfoTabAnimalValue__OnInit(uiAvatarInfoTabAnimalValue_s* self) {
  GetChildren(&self->tab, {{u"label_rawValue", &self->rawValue}, {u"label_twinValue", &self->twinValue}, {u"label_bonusValue", &self->bonusValue}, {u"label_sweetsValue", &self->sweetsValue}, {u"label_ageValue", &self->ageValue}, {u"label_accessoriesValue", &self->accessoriesValue}, {u"label_trickValue", &self->trickValue}, {u"label_totalValue", &self->totalValue}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DB7C8, AvatarInfoTabAnimalValue__OnInit);

// AvatarInfoTabAnimalValue::ShowInfo(this, avatar): the value breakdown. The basic value is scaled in turn by the
// juice's multipliers (its fourth and fifth, then the twin's third, the overjoyed second and the trick ninth), each
// label showing what its step adds; the worth of the accessories not just tried on, the sweets and age bonuses and the
// total value.
void AvatarInfoTabAnimalValue__ShowInfo(uiAvatarInfoTabAnimalValue_s* self, avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* status = pinatajuice::JuiceOf(avatar);
  const pinatajuice::pinatajuiceValueExtra_s& extra = status->extraValueBreakdown;
  const int32_t raw = Scale(Scale(status->basicValue, extra.multiply[3]), extra.multiply[4]);
  SetInt(&self->tab, self->rawValue, "raw_value", raw);
  const int32_t twin = Scale(raw, extra.multiply[2]);
  SetInt(&self->tab, self->twinValue, "twin_value", twin - raw);
  const int32_t overjoyed = Scale(twin, extra.multiply[1]);
  SetInt(&self->tab, self->bonusValue, "overjoyed_value", overjoyed - twin);
  int32_t accessories = 0;
  const ds::dsList_s* list = pinataactor::pinataactorGetAccessoryList(avatar);
  if (list != nullptr) {
    const uint32_t count = list->listSize;
    const uint32_t stride = list->blockSize;
    const uint8_t* item = list->base;
    for (uint32_t i = 0; i < count; ++i) {
      const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(item);
      if (accessory->temporary == 0) {
        accessories += accessory->value;
      }
      item += stride;
    }
  }
  SetInt(&self->tab, self->accessoriesValue, "accessories_value", accessories);
  SetInt(&self->tab, self->sweetsValue, "sweets_value", extra.add[3]);
  SetInt(&self->tab, self->ageValue, "age_value", extra.add[1]);
  const int32_t trick = Scale(overjoyed, extra.multiply[8]);
  SetInt(&self->tab, self->trickValue, "trick_value", trick - overjoyed);
  SetInt(&self->tab, self->totalValue, "total_value", support::supportPinataMsg_Send_CalculateValue(avatar, 0, 0));
}
DETIP_NATIVE(sub_825DB8A0, AvatarInfoTabAnimalValue__ShowInfo);

// AvatarInfoTabAnimalBonusInfo::OnInit(this): the animal's counters' labels found. Returns 1.
uint32_t AvatarInfoTabAnimalBonusInfo__OnInit(uiAvatarInfoTabAnimalBonusInfo_s* self) {
  GetChildren(&self->tab, {{u"label_offspringCount", &self->offspringCount}, {u"label_healedCount", &self->healedCount}, {u"label_injuredCount", &self->injuredCount}, {u"label_poisonedCount", &self->poisonedCount}, {u"label_shovelHits", &self->shovelHits}, {u"label_fightsWon", &self->fightsWon}, {u"label_partyCount", &self->partyCount}, {u"label_tricksLearnt", &self->tricksLearnt}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DBAE0, AvatarInfoTabAnimalBonusInfo__OnInit);

// AvatarInfoTabAnimalBonusInfo::ShowInfo(this, animal): the animal's counters from its event memory: healed (3),
// injured (4), shovel hits (0), fights won (7 of 6), tricks learnt (its body's two tricks), poisoned (17), offspring
// (18) and parties (19).
void AvatarInfoTabAnimalBonusInfo__ShowInfo(uiAvatarInfoTabAnimalBonusInfo_s* self, avatar::avatarInst_s* animal) {
  int32_t block[2];
  int32_t second[2];
  const requirements::requirementsMemoryUnit_s* events = pinatajuice::JuiceOf(animal)->memoryRequirements;
  SetUnsigned(&self->tab, self->healedCount, "times_healed", CountEvents(events, block, 3));
  SetUnsigned(&self->tab, self->injuredCount, "times_injured", CountEvents(events, block, 4));
  SetUnsigned(&self->tab, self->shovelHits, "shovel_hits", CountEvents(events, block, 0));
  const uint32_t won = CountEvents(events, second, 7);
  const uint32_t fought = CountEvents(events, block, 6);
  uiSetText(self->fightsWon, AvatarInfoTab__GetFormattedLocString_TwoUnsigned(&self->tab, "fights_won", won, fought));
  const entity::entityBodyPinataInst_s* body = BodyOf(animal);
  const uint32_t tricks = (entity::entityBodyGetTrickLearnt(body, 1) == 1 ? 1u : 0u) + (entity::entityBodyGetTrickLearnt(body, 0) == 1 ? 1u : 0u);
  uiSetText(self->tricksLearnt, AvatarInfoTab__GetFormattedLocString_TwoUnsigned(&self->tab, "tricks_learnt", tricks, 2));
  SetUnsigned(&self->tab, self->poisonedCount, "times_poisoned", CountEvents(events, second, 17));
  SetUnsigned(&self->tab, self->offspringCount, "total_offspring", CountEvents(events, second, 18));
  SetUnsigned(&self->tab, self->partyCount, "attended_parties", CountEvents(events, second, 19));
}
DETIP_NATIVE(sub_825DBBB8, AvatarInfoTabAnimalBonusInfo__ShowInfo);

// AvatarInfoTabHelperBasicInfo::OnInit(this): the helper's time, wage, value, jobs and hours labels found. Returns 1.
uint32_t AvatarInfoTabHelperBasicInfo__OnInit(uiAvatarInfoTabHelperBasicInfo_s* self) {
  GetChildren(&self->tab, {{u"label_time", &self->time}, {u"label_wage", &self->wage}, {u"label_totalValue", &self->totalValue}, {u"label_completedCount", &self->completedCount}, {u"label_completedCount1", &self->completedCount1}, {u"label_workingHours", &self->workingHours}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DC1E0, AvatarInfoTabHelperBasicInfo__OnInit);

namespace {

// A helper's job (its tag from 382) picks its two achievement tags: 382 a job of 4, 386 3, 389 2, 397 1, any other 0.
uint32_t HelperJob(int32_t species) {
  switch (species - 382) {
    case 0:
      return 4;
    case 4:
      return 3;
    case 7:
      return 2;
    case 15:
      return 1;
    default:
      return 0;
  }
}

// Per job its two achievement tag names (0x82BF7F04), and per job the suffix table (0x82BF7F2C): the word the first
// achievement checks and the second achievement's suffix name.
constexpr const char* kJobTags[5][2] = {
    {"helper_pinata_scared", "helper_times_around_garden"},
    {"helper_items_harvested", "helper_total_value"},
    {"helper_items_mined", "helper_total_value"},
    {"helper_plants_watered", "helper_water_used"},
    {"helper_weeds_removed", "helper_plants_removed"},
};
constexpr const char* kJobSuffixes[5][2] = {
    {nullptr, nullptr},
    {nullptr, "helper_coins"},
    {nullptr, "helper_coins"},
    {nullptr, "helper_pinolitres"},
    {nullptr, nullptr},
};

// The two achievement texts the helper page builds (2048 characters each in the original's frame).
char16_t g_achievementFirst[kTextChars];
char16_t g_achievementSecond[kTextChars];

}  // namespace

// AvatarInfoTabHelperBasicInfo::ShowInfo(this, helper): the time it has worked (hidden on a session client), its hiring
// fee (its stats' wage scaled, at least 1), its value in tenths, its two job achievements (events 21 and 22, each with
// its tag's text, the second text and its suffix only when the job has one) and its working hours (from its body's
// time control, as "h:mm am - h:mm pm").
void AvatarInfoTabHelperBasicInfo__ShowInfo(uiAvatarInfoTabHelperBasicInfo_s* self, avatar::avatarInst_s* helper) {
  constexpr float kHoursPerDay = 24.0f;
  constexpr float kMinutesPerDay = 1440.0f;
  char tag[256];
  char16_t* first = g_achievementFirst;
  char16_t* second = g_achievementSecond;
  for (uint32_t i = 0; i < kTextChars; ++i) {
    first[i] = 0;
  }
  const pinatajuice::pinatajuiceInst_s* status = pinatajuice::JuiceOf(helper);
  const requirements::requirementsMemoryUnit_s* events = status->memoryRequirements;
  if (live::liveSessionInstIsClient(0) != 0) {
    XuiElementSetShow(self->time, 0);
  } else {
    ShowAge(&self->tab, helper, self->time, "time");
  }
  const stats::statsManagerUnit_s* stats = status->statsUnit;
  const stats::statsCommon_s* wages = stats != nullptr ? stats->common.get() : nullptr;
  int32_t fee = Scale(stats::statsCommonGetHelperWage(wages), stats::statsCommonGetHelperWageScale(wages));
  fee = std::max(fee, 1);
  SetInt(&self->tab, self->wage, "hiring_fee", fee);
  const int32_t value = support::supportPinataMsg_Send_CalculateValue(helper, 0, 0);
  uiSetText(self->totalValue, AvatarInfoTab__GetFormattedLocString_Tenths(&self->tab, "total_value", static_cast<double>(static_cast<float>(value))));
  const uint32_t job = HelperJob(helper->_pinata.tag);
  char16_t* text = uiTextBuffer();
  const auto printTag = [&](const char* name, char16_t* out) {
    loc::meMangleTagName(kLocSheet, name, tag, 256);
    loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(self->tab.locText.get()), tag, text, kTextChars, 0);
    gl::glStringUnicodePrintf(out, kTextChars, u"%s", text);
  };
  printTag(kJobTags[job][0], first);
  const char* key = "helper_work_achivements_no_suf";
  // Retail quirk: the first achievement checks the suffix table's first word but prints its second.
  if (kJobSuffixes[job][0] != nullptr) {
    printTag(kJobSuffixes[job][1], second);
    key = "helper_work_achivements";
  }
  int32_t block[2];
  const uint32_t firstCount = CountEvents(events, block, 21);
  uiSetText(self->completedCount, AvatarInfoTab__GetFormattedLocString_TextNumberText(&self->tab, key, first, static_cast<int32_t>(firstCount), second));
  printTag(kJobTags[job][1], first);
  key = "helper_work_achivements_no_suf";
  const char* suffix = kJobSuffixes[job][1];
  if (suffix != nullptr) {
    printTag(suffix, second);
    key = "helper_work_achivements";
  } else {
    second[0] = 0;
  }
  const uint32_t secondCount = CountEvents(events, block, 22);
  uiSetText(self->completedCount1, AvatarInfoTab__GetFormattedLocString_TextNumberText(&self->tab, key, first, static_cast<int32_t>(secondCount), second));
  support::supportPinataTimeCtrl_s* times = entity::entityBodyGetTimeCtrl(BodyOf(helper));
  float start = 0.0f;
  float end = 0.0f;
  support::supportPinataTimeCtrl_meGetEventTime(times, 0, 0, &start);
  support::supportPinataTimeCtrl_meGetEventTime(times, 0, 1, &end);
  const uint32_t startHour = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(start * kHoursPerDay));
  const uint32_t startMinute = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(start * kMinutesPerDay));
  const uint32_t endMinute = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(end * kMinutesPerDay));
  const uint32_t endHour = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(end * kHoursPerDay));
  // 'a' or 'p' for the hour's half of the day.
  const uint32_t startHalf = startHour >= 12 ? uint32_t{'p'} : uint32_t{'a'};
  const uint32_t endHalf = endHour >= 12 ? uint32_t{'p'} : uint32_t{'a'};
  gl::glStringUnicodePrintf(text, kTextChars, u"%d:%02d%cm - %d:%02d%cm", startHour % 12, startMinute % 60, startHalf, endHour % 12, endMinute % 60, endHalf);
  uiSetText(self->workingHours, text);
}
DETIP_NATIVE(sub_825DC290, AvatarInfoTabHelperBasicInfo__ShowInfo);

// AvatarInfoTabHelperBonusInfo::OnInit(this): the helper's counters' labels found. Returns 1.
uint32_t AvatarInfoTabHelperBonusInfo__OnInit(uiAvatarInfoTabHelperBonusInfo_s* self) {
  GetChildren(&self->tab, {{u"label_healedCount", &self->healedCount}, {u"label_injuredCount", &self->injuredCount}, {u"label_wateredCount", &self->wateredCount}, {u"label_shovelHits", &self->shovelHits}, {u"label_fightsCount", &self->fightsCount}, {u"label_distance", &self->distance}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DC7C0, AvatarInfoTabHelperBonusInfo__OnInit);

// AvatarInfoTabHelperBonusInfo::ShowInfo(this, helper): the heal and injure counters hidden, the times watered, shovel
// hits and fights shown, and the distance travelled, hidden on a session client.
void AvatarInfoTabHelperBonusInfo__ShowInfo(uiAvatarInfoTabHelperBonusInfo_s* self, avatar::avatarInst_s* helper) {
  int32_t block[2];
  const requirements::requirementsMemoryUnit_s* events = pinatajuice::JuiceOf(helper)->memoryRequirements;
  XuiElementSetShow(self->healedCount, 0);
  XuiElementSetShow(self->injuredCount, 0);
  SetUnsigned(&self->tab, self->wateredCount, "times_watered", CountEvents(events, block, 2));
  SetUnsigned(&self->tab, self->shovelHits, "shovel_hits", CountEvents(events, block, 0));
  SetUnsigned(&self->tab, self->fightsCount, "fights_had", CountEvents(events, block, 6));
  if (live::liveSessionInstIsClient(0) != 0) {
    XuiElementSetShow(self->distance, 0);
    return;
  }
  const float distance = entity::entityBodyGetDistanceTravelled(BodyOf(helper)) * kDistanceScale;
  uiSetText(self->distance, AvatarInfoTab__GetFormattedLocString_Tenths(&self->tab, "distance_travelled", static_cast<double>(distance)));
}
DETIP_NATIVE(sub_825DC870, AvatarInfoTabHelperBonusInfo__ShowInfo);

// AvatarInfoTabPlantBasicInfo::OnInit(this): the plant's fruit, age, value and growth labels found. Returns 1.
uint32_t AvatarInfoTabPlantBasicInfo__OnInit(uiAvatarInfoTabPlantBasicInfo_s* self) {
  GetChildren(&self->tab, {{u"label_fruitPoints", &self->fruitPoints}, {u"label_age", &self->age}, {u"label_fruitProduced", &self->fruitProduced}, {u"label_totalValue", &self->totalValue}, {u"label_rawValue", &self->rawValue}, {u"label_growthValue", &self->growthValue}});
  self->tab.scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825DC9C8, AvatarInfoTabPlantBasicInfo__OnInit);

namespace {

// The message 419 a plant is asked the fruit it has produced with: the answer after the id.
struct uiObjMsgFruitProduced_s {
  obj::objMsg_s head;
  uint32_t produced;  // +4
};

// The fruit a plant has produced, asked with message 419 through its class's message function.
uint32_t FruitProduced(avatar::avatarInst_s* plant) {
  constexpr uint32_t kMsgFruitProduced = 419;
  uiObjMsgFruitProduced_s msg;
  obj::objMsgInit(&msg.head, kMsgFruitProduced);
  msg.produced = 0;
  plant->objectInstance.func->message(&plant->objectInstance, &msg.head);
  return msg.produced;
}

}  // namespace

// AvatarInfoTabPlantBasicInfo::ShowInfo(this, plant): a fruiting plant (tag class 6) shows its active fruit points
// ("points/max") and fruit produced, unless this box is a session client, which hides both; then its age, the fruit
// produced again, its raw value (the basic value by the juice's first multiplier), its total value and its growth value
// (the juice's second value bonus).
void AvatarInfoTabPlantBasicInfo__ShowInfo(uiAvatarInfoTabPlantBasicInfo_s* self, avatar::avatarInst_s* plant) {
  const pinatajuice::pinatajuiceInst_s* status = pinatajuice::JuiceOf(plant);
  if (plant->_pinata.tagClass == 6 && live::liveSessionInstIsClient(0) == 0) {
    uint32_t points = 0;
    uint32_t maximum = 0;
    support::supportPinataMsg_Send_GetNumProdPoints(plant, &maximum, &points);
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodePrintf(text, kTextChars, u"%d/%d", points, maximum);
    SetString(&self->tab, self->fruitPoints, "active_fruit_points", text);
    SetInt(&self->tab, self->fruitProduced, "fruit_produced", static_cast<int32_t>(FruitProduced(plant)));
  } else {
    XuiElementSetShow(self->fruitPoints, 0);
    XuiElementSetShow(self->fruitProduced, 0);
  }
  ShowAge(&self->tab, plant, self->age, "age");
  SetInt(&self->tab, self->fruitProduced, "fruit_produced", static_cast<int32_t>(FruitProduced(plant)));
  SetInt(&self->tab, self->rawValue, "raw_value", Scale(status->basicValue, status->extraValueBreakdown.multiply[0]));
  SetInt(&self->tab, self->totalValue, "total_value", support::supportPinataMsg_Send_CalculateValue(plant, 0, 0));
  SetInt(&self->tab, self->growthValue, "growth_value", status->extraValueBreakdown.add[1]);
}
DETIP_NATIVE(sub_825DCA78, AvatarInfoTabPlantBasicInfo__ShowInfo);

// AvatarInfoTab_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the page that owns the
// list passes the change to its screen's callback, when it has one.
void AvatarInfoTab_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  uiAvatarInfoTab_s* tab = AvatarInfoTab__GetObjectFromHandle(parent);
  const uiAvatarInfoSetCursorFunc callback = tab->setCursor;
  if (callback == nullptr) {
    return;
  }
  callback(tab->owner, item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_825DD158, AvatarInfoTab_meSelectionChangeCallback);

// uiXuiIngameAvatarInfoTabContentsRegisterClasses(): the nine pages registered over XuiScene.
void uiXuiIngameAvatarInfoTabContentsRegisterClasses() {
  const uiXuiClassRegistration_s pages[] = {
      {u"AvatarInfoTabAnimalConditionStatus", u"XuiScene", AvatarInfoTabAnimalConditionStatus__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[8]},
      {u"AvatarInfoTabAnimalBasicInfo", u"XuiScene", AvatarInfoTabAnimalBasicInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[7]},
      {u"AvatarInfoTabAnimalTag", u"XuiScene", AvatarInfoTabAnimalTag__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[6]},
      {u"AvatarInfoTabAnimalAccessories", u"XuiScene", AvatarInfoTabAnimalAccessories__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[5]},
      {u"AvatarInfoTabAnimalValue", u"XuiScene", AvatarInfoTabAnimalValue__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[4]},
      {u"AvatarInfoTabAnimalBonusInfo", u"XuiScene", AvatarInfoTabAnimalBonusInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[3]},
      {u"AvatarInfoTabHelperBasicInfo", u"XuiScene", AvatarInfoTabHelperBasicInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[2]},
      {u"AvatarInfoTabHelperBonusInfo", u"XuiScene", AvatarInfoTabHelperBonusInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[1]},
      {u"AvatarInfoTabPlantBasicInfo", u"XuiScene", AvatarInfoTabPlantBasicInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pageClasses[0]},
  };
  RegisterClasses(pages);
}
DETIP_NATIVE(sub_825DCC98, uiXuiIngameAvatarInfoTabContentsRegisterClasses);

}  // namespace detip::native::ui
