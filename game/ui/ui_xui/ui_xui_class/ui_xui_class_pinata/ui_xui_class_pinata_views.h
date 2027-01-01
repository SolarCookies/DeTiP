#pragma once

// ui_xui_class_pinata views, native: the Viva Pinata element classes that show things (the experience bar's beads and
// wedges, the gamer picture and tag, the scrolly list and the avatar viewer): the functions other modules call, with
// their structs in ui_xui_class_pinata_views_types.h. Functions are named after their stage 1 symbols (Class__Method
// for a C++ method, Class___MeMethod for a private one); each class's vtable comes from its GetFuncs (native only), for
// the CreateInstance functions in ui_xui_class_pinata.cpp to install.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "ml/ml_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::support {
struct supportPinataLabel_s;
}  // namespace detip::native::support

namespace detip::native::ui {

struct IngameAlertSubjectLine_s;

// ui_xui_class_pinata_experiencebar_bead.cpp: ExperienceBarBead.
const uiXuiElementFuncs_s* ExperienceBarBeadGetFuncs();
float ExperienceBarBead__GetCentreX(const ExperienceBarBead_s* self);
int32_t ExperienceBarBead__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* ExperienceBarBead__vector_deleting_dtor(void* self, uint32_t flags);
void ExperienceBarBead___MeSetSubstate(ExperienceBarBead_s* self, uint32_t state);
void ExperienceBarBead__SetPos(ExperienceBarBead_s* self);

// ui_xui_class_pinata_experiencebar_wedge.cpp: ExperienceBarWedge.
const uiXuiElementFuncs_s* ExperienceBarWedgeGetFuncs();
int32_t ExperienceBarWedge__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* ExperienceBarWedge__vector_deleting_dtor(void* self, uint32_t flags);
void ExperienceBarWedge_meScreenPoint(ExperienceBarWedge_s* self, ml::mlVec* point, const uiXuiHandle* element, uint32_t b, uint32_t both);
void ExperienceBarWedge__OnTick(ExperienceBarWedge_s* self, float seconds);
void ExperienceBarWedge___MePlaceElementAtPoint(ExperienceBarWedge_s* self, const ml::mlVec* point);
void ExperienceBarWedge___MeSetSubstate(ExperienceBarWedge_s* self, uint32_t substate);

// ui_xui_class_pinata_gamerpic.cpp: XuiClassPinataGamerPic, and the CXuiControl::AttachVisual copy the link placed there.
const uiXuiElementFuncs_s* XuiClassPinataGamerPicGetFuncs();
IngameAlertSubjectLine_s* XuiClassPinataGamerPic___MeGetAlertsBarField();
int32_t CXuiControl__AttachVisual(const uiXuiHandle* control);
int32_t XuiClassPinataGamerPic__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClassPinataGamerPic__vector_deleting_dtor(void* self, uint32_t flags);
void XuiClassPinataGamerPic__dtor(uiXuiGamerPic_s* self);

// ui_xui_class_pinata_gamertag.cpp: XuiClassPinataGamerTag.
const uiXuiElementFuncs_s* XuiClassPinataGamerTagGetFuncs();
int32_t XuiClassPinataGamerTag__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClassPinataGamerTag__vector_deleting_dtor(void* self, uint32_t flags);
void XuiClassPinataGamerTag___MeShowListButton(uiXuiGamerTag_s* self);
void XuiClassPinataGamerTag__SetShowTool(uiXuiGamerTag_s* self, uint32_t show);
void XuiClassPinataGamerTag__SetRank(uiXuiGamerTag_s* self);
void XuiClassPinataGamerTag_meSetToolState(uiXuiGamerTag_s* self, uint32_t state, uint32_t force);
int32_t XuiClassPinataGamerTag___MeOnInit(uiXuiGamerTag_s* self, void* data, uint32_t* handled);
void XuiClassPinataGamerTag__DisplayGamerTag(uiXuiGamerTag_s* self, uint32_t user, uint32_t keepName, uint32_t session, support::supportPinataLabel_s* label);

// ui_xui_class_pinata_scrollylist.cpp: XuiClassPinataScrollyList. GetEmptyText and GetField468 are also
// XuiClass_Scene_Pinata's slots +0x8C and +0x98.
const uiXuiSceneFuncs_s* XuiClassPinataScrollyListGetFuncs();
const char16_t* XuiClassPinataScrollyList__GetEmptyText(uiXuiScene_s* self);
uint32_t XuiClassPinataScrollyList__GetField468(uiXuiScene_s* self);
int32_t XuiClassPinataScrollyList__CreateInstance(uiXuiHandle object, void** out);
uiXuiScrollyList_s* XuiClassPinataScrollyList__XuiClassPinataScrollyList(uiXuiScrollyList_s* self, int32_t scene);
void XuiClassPinataScrollyList__OnDestroy(uiXuiScrollyList_s* self);
void XuiClassPinataScrollyList___MeShowLabel(uiXuiScrollyList_s* self, uint32_t show);
uint32_t XuiClassPinataScrollyList__SelectPressed(uiXuiScrollyList_s* self);
uint32_t XuiClassPinataScrollyList__BackPressed(uiXuiScrollyList_s* self);
uint32_t XuiClassPinataScrollyList__ExitPressed(uiXuiScrollyList_s* self);
uint32_t XuiClassPinataScrollyList__OnHoldEnd(uiXuiScrollyList_s* self, uiXuiHandle object, uint32_t key);
int32_t XuiClassPinataScrollyList__AddItem(uiXuiScrollyList_s* self, const void* const* images, uint32_t count, const char16_t* name, void* data, int32_t label);
void XuiClassPinataScrollyList__ClearItems(uiXuiScrollyList_s* self);
void XuiClassPinataScrollyList__MeOnConstruct(uiXuiScrollyList_s* self);
void XuiClassPinataScrollyList___MeFinishNavigate(uiXuiScrollyList_s* self);
void XuiClassPinataScrollyList___MeSetLabelText(uiXuiScrollyList_s* self, uint32_t value);
void XuiClassPinataScrollyList___MeNavigateForward(uiXuiScrollyList_s* self, uint32_t held, uint32_t force);
void XuiClassPinataScrollyList__MeNavigateBack(uiXuiScrollyList_s* self, uint32_t held, uint32_t force);
void XuiClassPinataScrollyList___MePlayNavigateAnimAndSFX(uiXuiScrollyList_s* self, uint32_t forward);
uint32_t XuiClassPinataScrollyList__OnInit(uiXuiScrollyList_s* self, const uiXuiScrollyListInit_s* init);
void XuiClassPinataScrollyList__GameMessageHandler(uiXuiScrollyList_s* self, obj::objMsg_s* msg);
void XuiClassPinataScrollyList__SetSelection(uiXuiScrollyList_s* self, uint32_t index);
void XuiClassPinataScrollyList__OnTick(uiXuiScrollyList_s* self);
uint32_t XuiClassPinataScrollyList__OnPressing(uiXuiScrollyList_s* self, uiXuiHandle object, uint32_t key);
uint32_t XuiClassPinataScrollyList__OnPress(uiXuiScrollyList_s* self, uiXuiHandle object, uint32_t key);
uint32_t XuiClassPinataScrollyList__OnHoldStart(uiXuiScrollyList_s* self, uiXuiHandle object, uint32_t key);
void XuiClassPinataScrollyList___MeRefreshListAppearance(uiXuiScrollyList_s* self, uint32_t force);

// The scrolly list's fields its owners (the avatar finder, the judge selection) read and write inline in the original:
// its state, whether the idle state has shown its entry (the list is filled and settled), the held step word they
// clear, the selection, the entry count and an entry; an entry's two first textures and its repeat word, which marks
// an entry gone (a step landing on it goes on).
int32_t uiXuiScrollyListGetState(const uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListIsFilled(const uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListPaging(uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListGetSelection(const uiXuiScrollyList_s* list);
int32_t XuiClassPinataScrollyListGetItemCount(const uiXuiScrollyList_s* list);
uiXuiScrollyListItem_s* XuiClassPinataScrollyListGetItemAt(uiXuiScrollyList_s* list, int32_t index);
void XuiClassPinataScrollyListItemSetImages(uiXuiScrollyListItem_s* item, const void* first, const void* second);
void XuiClassPinataScrollyListItemSetGone(uiXuiScrollyListItem_s* item);

// The list's scene, handle, system, user, id, arrows and text label, and its items, sound and input words, as the
// judge selection and the leaderboard read and write them inline.
uiXuiScenePinata_s* uiXuiScrollyListGetScene(uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetHandle(const uiXuiScrollyList_s* list);
uiXuiSystem_s* uiXuiScrollyListGetSystem(const uiXuiScrollyList_s* list);
uint8_t uiXuiScrollyListGetUser(const uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListGetSceneId(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetArrowUp(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetArrowDown(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetTextLabel(const uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListHasItems(uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListPlaysSound(uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListEnabled(uiXuiScrollyList_s* list);
void XuiClassPinataScrollyListItemSetFirstImage(uiXuiScrollyListItem_s* item, const void* image);

// ui_xui_class_pinata_avatarviewer.cpp: XuiClassPinataAvatarViewer_c, and the XDK helpers the link placed there.
const uiXuiAvatarViewerFuncs_s* XuiClassPinataAvatarViewer_cGetFuncs();
int32_t XuiClassPinataAvatarViewer_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClassPinataAvatarViewer_c__scalar_deleting_dtor(void* self, uint32_t flags);
uint32_t XuiClassPinataAvatarViewer_c__ViewPinataObject(uiXuiAvatarViewer_s* self, int32_t tag, int32_t subTag, uiXuiAvatarViewerCreatedFunc callback, void* user);
void XuiMessageSetSourceText_825BA1D0(uiXuiMessage_s* msg, uiXuiSourceTextData_s* data, uint32_t item, uint32_t index, uint32_t isItemData, const void* text);
int32_t CXuiControl__SetText(const uiXuiHandle* element, ml::mlMtx44* xform);
uiXuiAvatarViewer_s* XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c___MeKillAvatar(uiXuiAvatarViewer_s* self);
uint32_t XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(uiXuiAvatarViewer_s* self);
uint32_t XuiClassPinataAvatarViewer_c___MeSetAnimRandom(uiXuiAvatarViewer_s* self);
uint32_t XuiClassPinataAvatarViewer_c___MeSetAnimNext(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c___MeCreateAnimationAid(uiXuiAvatarViewer_s* self, uint8_t* aid);
void XuiClassPinataAvatarViewer_c___MeCustomDraw(uiXuiAvatarViewer_s* self, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);
void XuiClassPinataAvatarViewer_c___MeTickColourCycle(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c___MeInterpolateTowardsWantedValues(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c___MeProcessPlayerInput(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c___MeTickAnimation(uiXuiAvatarViewer_s* self);
void XuiClassPinataAvatarViewer_c__SetColourDisplacement(uiXuiAvatarViewer_s* self, uint32_t index);
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentOfAvatarFromOrigin(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre);
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingSphere(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre);
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingVolumes(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre, uint32_t a);
void XuiClassPinataAvatarViewer_c___MeGetAvatarDrawingParams(uiXuiAvatarViewer_s* self, ml::mlVec* offset, float* scale);
float XuiClassPinataAvatarViewer_c___MeGetScale(uiXuiAvatarViewer_s* self, const ml::mlVec* min, const ml::mlVec* max);
const uiXuiAvatarViewerOverrides_s* XuiClassPinataAvatarViewer_c___MeApplyDisplayParmasManualOverrides(uiXuiAvatarViewer_s* self, uint32_t reset, uint32_t a);
uint32_t XuiClassPinataAvatarViewer_c___MeCreateAvatar(uiXuiAvatarViewer_s* self, int32_t tag);

}  // namespace detip::native::ui
