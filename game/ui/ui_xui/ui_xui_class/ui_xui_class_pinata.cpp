// ui_xui_class_pinata, native: the Viva Pinata XUI classes (award lists, experience bar, gamer pictures and tags, the
// pinata lists): their CreateInstance and DestroyInstance, and their registration with the UI.

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

// The award list's or the reqs list's entry visual as every one sets it (32 wide characters).
void SetEntryScene(uiXuiHyperList_s* list, const char16_t* name) {
  libcmt::wcsncpy_s(list->entryName, kHyperListEntryNameChars, name, kHyperListEntryNameChars - 1);
}

// The start of every CreateInstance: the out pointer cleared and the instance allocated cleared (its size asked for,
// the answer unused), as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h). Null
// when out of memory.
template <typename T>
T* AllocInstance(void** out) {
  *out = nullptr;
  T* instance = static_cast<T*>(gl::glMemAllocCleared(sizeof(T)));
  gl::glMemGetAllocSize(instance);
  return instance;
}

// An award list of one kind: an AwardList with its own vtable and entry visual, its textures made.
int32_t CreateAwardList(uiXuiHandle object, void** out, const uiAwardListFuncs_s* funcs, const char16_t* entryScene) {
  uiAwardList_s* list = AllocInstance<uiAwardList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  AwardList__AwardList(list);
  list->hyper.list.vtable = &funcs->hyper.list;
  SetEntryScene(&list->hyper, entryScene);
  AwardList___MeInitTextures(list);
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}

// A list class built on XuiClassList_c with a dsList2_s of entries of `blockSize` bytes.
int32_t CreateListOfBlocks(uiXuiHandle object, void** out, const uiXuiListFuncs_s* funcs, uint32_t blockSize) {
  uiXuiBlockList_s* list = AllocInstance<uiXuiBlockList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->list);
  list->count = 0;
  list->list.vtable = funcs;
  ds::dsList2ConstructX(&list->entries, static_cast<int32_t>(blockSize), 10, 0);
  list->list.handle = object;
  *out = list;
  return kXuiOk;
}

// The statics the registration fills (0x83D1F7C0 to 0x83D1F8B8): each class and its base, as their _MeEnsure would.
uiXuiClass_s* g_classStatics[16][2];

// One class of the registration: the class info's fields and the statics XuiFindClass fills afterwards (a retail slip
// looks up another class's names there).
struct ClassRegistration {
  const char16_t* name;
  const char16_t* baseName;
  uiXuiCreateInstanceFunc createInstance;
  uiXuiDestroyInstanceFunc destroyInstance;
  uiXuiClass_s** classStatic;
  const char16_t* className;
  uiXuiClass_s** baseClassStatic;
  const char16_t* baseClassName;
};

int32_t AvatarViewerDestroy(void* instance) {
  return XuiClassPinataAvatarViewer_c__DestroyInstance(instance);
}

const ClassRegistration kPinataClasses[] = {
    {u"XuiClass_Scene_Pinata", u"XuiScene", XuiClass_Scene_Pinata__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_classStatics[0][0], u"XuiClass_Scene_Pinata", &g_classStatics[0][1], u"XuiScene"},
    {u"XuiClassPinataAvatarViewer_c", u"XuiControl", XuiClassPinataAvatarViewer_c__CreateInstance, AvatarViewerDestroy, &g_classStatics[1][0], u"XuiClassPinataAvatarViewer_c", &g_classStatics[1][1], u"XuiControl"},
    {u"XuiClassPinataHyperList_c", u"XuiList", XuiClassPinataHyperList_c__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[2][0], u"XuiClassPinataHyperList_c", &g_classStatics[2][1], u"XuiList"},
    {u"XuiClassPinataReqsList_c", u"XuiList", XuiClassPinataReqsList_c__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[3][0], u"XuiClassPinataReqsList_c", &g_classStatics[3][1], u"XuiList"},
    {u"XuiClassPinataAccessoriesList", u"XuiList", XuiClassPinataAccessoriesList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[4][0], u"XuiClassPinataAccessoriesList", &g_classStatics[4][1], u"XuiList"},
    {u"ExperienceBarBead", u"XuiControl", ExperienceBarBead__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_classStatics[5][0], u"ExperienceBarBead", &g_classStatics[5][1], u"XuiControl"},
    {u"ExperienceBarWedge", u"XuiControl", ExperienceBarWedge__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_classStatics[6][0], u"ExperienceBarWedge", &g_classStatics[6][1], u"XuiControl"},
    {u"AwardList", u"XuiList", AwardList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[7][0], u"AwardList", &g_classStatics[7][1], u"XuiList"},
    {u"AwardListAnimal", u"XuiList", AwardListAnimal__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[8][0], u"AwardListAnimal", &g_classStatics[8][1], u"XuiList"},
    // Retail slip: after AwardListPlant the lookups repeat AwardListAnimal's (the plant's name never reaches them).
    {u"AwardListPlant", u"XuiList", AwardListPlant__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[8][0], u"AwardListAnimal", &g_classStatics[8][1], u"XuiList"},
    {u"AwardListTool", u"XuiList", AwardListTool__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[10][0], u"AwardListTool", &g_classStatics[10][1], u"XuiList"},
    {u"XuiClassPinataGamertagList", u"XuiList", XuiClassPinataGamertagList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[11][0], u"XuiClassPinataGamertagList", &g_classStatics[11][1], u"XuiList"},
    {u"XuiClassPinataCompetitionList", u"XuiList", XuiClassPinataCompetitionList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_classStatics[12][0], u"XuiClassPinataCompetitionList", &g_classStatics[12][1], u"XuiList"},
    {u"XuiClassPinataGamerPic", u"XuiControl", XuiClassPinataGamerPic__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_classStatics[13][0], u"XuiClassPinataGamerPic", &g_classStatics[13][1], u"XuiControl"},
    {u"XuiClassPinataGamerTag", u"XuiControl", XuiClassPinataGamerTag__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_classStatics[14][0], u"XuiClassPinataGamerTag", &g_classStatics[14][1], u"XuiControl"},
    {u"XuiClassPinataScrollyList", u"XuiScene", XuiClassPinataScrollyList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_classStatics[15][0], u"XuiClassPinataScrollyList", &g_classStatics[15][1], u"XuiScene"},
};

}  // namespace

// AwardList::CreateInstance(hObj, out): a new award list. S_OK, or E_OUTOFMEMORY.
int32_t AwardList__CreateInstance(uiXuiHandle object, void** out) {
  uiAwardList_s* memory = AllocInstance<uiAwardList_s>(out);
  if (memory == nullptr) {
    return kXuiOutOfMemory;
  }
  uiAwardList_s* list = AwardList__AwardList(memory);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C42D8, AwardList__CreateInstance);

// AwardListAnimal::CreateInstance(hObj, out): a new animal award list. S_OK, or E_OUTOFMEMORY.
int32_t AwardListAnimal__CreateInstance(uiXuiHandle object, void** out) {
  return CreateAwardList(object, out, AwardListAnimalGetFuncs(), u"NEW_journal_animalaward_entry");
}
DETIP_NATIVE(sub_825C4348, AwardListAnimal__CreateInstance);

// AwardListPlant::CreateInstance(hObj, out): a new plant award list. S_OK, or E_OUTOFMEMORY.
int32_t AwardListPlant__CreateInstance(uiXuiHandle object, void** out) {
  return CreateAwardList(object, out, AwardListPlantGetFuncs(), u"NEW_journal_plantaward_entry");
}
DETIP_NATIVE(sub_825C43D8, AwardListPlant__CreateInstance);

// AwardListTool::CreateInstance(hObj, out): a new tool award list. S_OK, or E_OUTOFMEMORY.
int32_t AwardListTool__CreateInstance(uiXuiHandle object, void** out) {
  return CreateAwardList(object, out, AwardListToolGetFuncs(), u"NEW_journal_toolaward_entry");
}
DETIP_NATIVE(sub_825C4468, AwardListTool__CreateInstance);

// XuiClassPinataCompetitionList::CreateInstance(hObj, out): a new competition list of its entries. S_OK, or
// E_OUTOFMEMORY.
int32_t XuiClassPinataCompetitionList__CreateInstance(uiXuiHandle object, void** out) {
  return CreateListOfBlocks(object, out, XuiClassPinataCompetitionListGetFuncs(), sizeof(uiXuiCompetitionListEntry_s));
}
DETIP_NATIVE(sub_825C44F8, XuiClassPinataCompetitionList__CreateInstance);

// ExperienceBarBead::CreateInstance(hObj, out): a new experience bar bead, its callbacks and angles cleared, no state
// pending (3). S_OK, or E_OUTOFMEMORY.
int32_t ExperienceBarBead__CreateInstance(uiXuiHandle object, void** out) {
  ExperienceBarBead_s* bead = AllocInstance<ExperienceBarBead_s>(out);
  if (bead == nullptr) {
    return kXuiOutOfMemory;
  }
  bead->impl.handle = 0;
  bead->state = 0;
  bead->appeared = nullptr;
  bead->appearedUser = nullptr;
  bead->popped = nullptr;
  bead->impl.vtable = &ExperienceBarBeadGetFuncs()->impl;
  bead->poppedUser = nullptr;
  bead->spinning = 0;
  bead->targetAngle = 0.0f;
  bead->angle = 0.0f;
  bead->turn = 0.0f;
  bead->radius = 0.0f;
  bead->centre = {};
  bead->pendingState = 3;
  bead->impl.handle = object;
  *out = bead;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4580, ExperienceBarBead__CreateInstance);

// ExperienceBarWedge::CreateInstance(hObj, out): a new experience bar wedge, no substate wanted (5). S_OK, or
// E_OUTOFMEMORY.
int32_t ExperienceBarWedge__CreateInstance(uiXuiHandle object, void** out) {
  ExperienceBarWedge_s* wedge = AllocInstance<ExperienceBarWedge_s>(out);
  if (wedge == nullptr) {
    return kXuiOutOfMemory;
  }
  wedge->impl.handle = 0;
  wedge->impl.vtable = &ExperienceBarWedgeGetFuncs()->impl;
  wedge->particle = 0;
  wedge->state = 0;
  wedge->filled = nullptr;
  wedge->filledUser = nullptr;
  wedge->flashed = nullptr;
  wedge->flashedUser = nullptr;
  wedge->flightTime = 0.0f;
  wedge->wantedSubstate = 5;
  wedge->impl.handle = object;
  *out = wedge;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4630, ExperienceBarWedge__CreateInstance);

// XuiClassPinataGamerPic::CreateInstance(hObj, out): a new gamer picture on the XUI system, for no user (255). S_OK, or
// E_OUTOFMEMORY.
int32_t XuiClassPinataGamerPic__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiGamerPic_s* picture = AllocInstance<uiXuiGamerPic_s>(out);
  if (picture == nullptr) {
    return kXuiOutOfMemory;
  }
  picture->impl.handle = 0;
  picture->impl.vtable = &XuiClassPinataGamerPicGetFuncs()->impl;
  picture->tool = 0;
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  picture->brush = 0;
  picture->texture = render::TextureId{};
  picture->unknown_24 = 0;
  picture->unknown_28 = 0;
  picture->system = system;
  picture->user = 0xFF;
  picture->impl.handle = object;
  *out = picture;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C46C8, XuiClassPinataGamerPic__CreateInstance);

// XuiClassPinataGamerTag::CreateInstance(hObj, out): a new gamer tag for no user (-1). S_OK, or E_OUTOFMEMORY.
int32_t XuiClassPinataGamerTag__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiGamerTag_s* tag = AllocInstance<uiXuiGamerTag_s>(out);
  if (tag == nullptr) {
    return kXuiOutOfMemory;
  }
  tag->impl.handle = 0;
  tag->impl.vtable = &XuiClassPinataGamerTagGetFuncs()->impl;
  tag->rankText = 0;
  tag->microphone = 0;
  tag->soundwaves = 0;
  tag->privateChat = 0;
  tag->couch = 0;
  tag->muted = 0;
  tag->rankSlide = 0;
  tag->user = -1;
  tag->impl.handle = object;
  *out = tag;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4760, XuiClassPinataGamerTag__CreateInstance);

// XuiClassPinataReqsList_c::CreateInstance(hObj, out): a new requirements list with its unit list, 26 as its mode,
// and the journal's entry visual (the competition's is chosen by its competition flag, which it has just cleared).
// S_OK, or E_OUTOFMEMORY.
int32_t XuiClassPinataReqsList_c__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiReqsList_s* list = AllocInstance<uiXuiReqsList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &XuiClassPinataReqsList_cGetFuncs()->list;
  list->unitCount = 0;
  list->mode = 26;
  list->metCount = 0;
  list->alternativeCount = 0;
  list->miscTexts = nullptr;
  list->competition = 0;
  ds::dsList2ConstructX(&list->units, static_cast<int32_t>(sizeof(uiXuiReqsListUnit_s)), 4, 0);
  SetEntryScene(&list->hyper, list->competition != 0 ? u"NEW_comp_reqs_entry_check" : u"NEW_journal_reqs_entry_check");
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C47F0, XuiClassPinataReqsList_c__CreateInstance);

// XuiClassPinataGamertagList::CreateInstance(hObj, out): a new gamer tag list of its entries. S_OK, or E_OUTOFMEMORY.
int32_t XuiClassPinataGamertagList__CreateInstance(uiXuiHandle object, void** out) {
  return CreateListOfBlocks(object, out, XuiClassPinataGamertagListGetFuncs(), sizeof(uiXuiGamertagListEntry_s));
}
DETIP_NATIVE(sub_825C48D0, XuiClassPinataGamertagList__CreateInstance);

// uiXuiClassPinataRegisterBaseClasses(): the sixteen Viva Pinata classes registered with the UI, each class and its
// base looked up into their statics afterwards.
void uiXuiClassPinataRegisterBaseClasses() {
  for (const ClassRegistration& registration : kPinataClasses) {
    uiXuiClassInfo_s info{};
    info.name = registration.name;
    info.baseName = registration.baseName;
    info.objectProc = CXuiElementImplBase___ObjectProc;
    info.createInstance = registration.createInstance;
    info.destroyInstance = registration.destroyInstance;
    uiXuiClass_s* handle = nullptr;
    uiXuiRegisterClass(&info, &handle);
    *registration.classStatic = uiXuiFindClass(registration.className);
    *registration.baseClassStatic = uiXuiFindClass(registration.baseClassName);
  }
}
DETIP_NATIVE(sub_825C4958, uiXuiClassPinataRegisterBaseClasses);

// uiXuiClassPinataUnRegisterBaseClasses(): the sixteen classes unregistered, in registration order. The last result.
int32_t uiXuiClassPinataUnRegisterBaseClasses() {
  int32_t result = 0;
  for (const ClassRegistration& registration : kPinataClasses) {
    result = uiXuiUnregisterClass(registration.name);
  }
  return result;
}
DETIP_NATIVE(sub_825C51C0, uiXuiClassPinataUnRegisterBaseClasses);

// XuiClassPinataGamerTag::DestroyInstance(instance): the instance deleted through its deleting destructor (with 1).
// S_OK. The guest shares it with every element class whose third vtable slot is its deleting destructor.
int32_t XuiClassPinataGamerTag__DestroyInstance(void* instance) {
  if (instance != nullptr) {
    const uiXuiElementFuncs_s* funcs = reinterpret_cast<const uiXuiElementFuncs_s*>(static_cast<uiXuiElementImpl_s*>(instance)->vtable.get());
    funcs->deletingDestructor(instance, 1);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82603B38, XuiClassPinataGamerTag__DestroyInstance);

}  // namespace detip::native::ui
