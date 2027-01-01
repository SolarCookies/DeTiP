#pragma once

// ui_xui_class_pinata_lists, native: the game's pinata list classes and the html text they show (stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/: the hyper list, the html text, the requirements, accessories,
// competition, gamer tag and award lists): the functions other modules call, by the file each is defined in. The
// structs are in ui_xui_class_pinata_lists_types.h.
//
// Each class's vtable is an arena object built on first use (the <Class>GetFuncs functions, native only): the class
// registration (ui_xui_class_pinata.cpp) makes an instance, runs its constructor and sets the vtable to the class's
// table, as the guest's CreateInstance functions do.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::live {

struct liveFriendsListInst_s;  // a friends list (game/live/live_types.h, its liveFriendsList_s)

}  // namespace detip::native::live

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

// ui_xui_class_pinata_htmltext.cpp: XuiHTMLText and the source text messages.
uiXuiHtmlText_s* XuiHTMLText__XuiHTMLText(uiXuiHtmlText_s* self);
void XuiHTMLText__dtor(uiXuiHtmlText_s* self);
int32_t XuiHTMLText__ClearXuiElementText(uiXuiHandle object, const void* text);
void XuiMessageSetSourceText(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data, int32_t item, int32_t index, uint32_t isItemData, const void* text);
int32_t XuiHtmlSetText(uiXuiHandle object);
void XuiMessageSetSourceTextEmpty(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data);
uint32_t uiTextExpandIconTokens(uiXuiHtmlText_s* html, const char16_t* text, uint32_t a, uint32_t b, uint32_t iconSize, uint32_t d);
uint32_t XuiHTMLText___MeAppendHTMLArg(uiXuiHtmlText_s* self, const char16_t* argument, char16_t* html, uint32_t size);
int32_t XuiHTMLText___MeGetEncodedWCHARForHTMLArg(const char16_t* argument);
void XuiHTMLText___MeGetAidForGlyph(uiXuiHtmlText_s* self, int32_t glyph, uint8_t* aid);
void XuiHTMLText___MeClearTextureCache(uiXuiHtmlText_s* self);
void XuiHTMLText___MeInitGlyphSubs();
// Native only: an html text made (operator new and the constructor, as every list item's text is made) and deleted
// (the destructor and operator delete); the element showing an html text; the icon glyphs in use
// (g_uiTextIconList, 0x83DC25FC, uiTextIcon_s blocks) and the flag _MeInitGlyphSubs sets (0x83DC25F4).
uiXuiHtmlText_s* uiXuiHtmlTextCreate();
void uiXuiHtmlTextDestroy(uiXuiHtmlText_s* text);
void uiXuiHtmlTextSetControl(uiXuiHtmlText_s* html, uiXuiHandle control);
// The same two fields under the names other modules read them by: the element showing an html text (its +4116, written
// inline) and its html (its first field, read inline).
void XuiHTMLTextSetElement(uiXuiHtmlText_s* html, uiXuiHandle element);
const char16_t* uiXuiHtmlTextGetText(const uiXuiHtmlText_s* html);
ds::dsList2_s* uiTextIconListGet();
uint32_t* uiTextIconListGetReady();

// ui_xui_class_pinata_hyperlist.cpp: XuiClassPinataHyperList_c and its units.
const uiXuiHyperListFuncs_s* XuiClassPinataHyperList_cGetFuncs();
uiXuiHyperList_s* XuiClassPinataHyperList_c__XuiClassPinataHyperList_c(uiXuiHyperList_s* self);
int32_t XuiClassPinataHyperList_c__InitListItem(void* self, uint32_t index, uiXuiListItem_s* item);
int32_t XuiClassPinataHyperList_c__KillListItem(void* self, uint32_t index, uiXuiListItem_s* item);
void XuiClassPinataHyperList_c__OnTick(void* self);
int32_t XuiClassPinataHyperList_c__OnSetFocus(void* self, uint32_t other);
void XuiClassPinataHyperList_c__OnItemNavigate(void* self, uiXuiListItem_s* item, int32_t index, uiXuiListItem_s* oldItem, int32_t old);
int32_t XuiClassPinataHyperList_c__OnSetCurrentSelection(void* self, uint32_t selection);
void XuiClassPinataHyperList_c__OnRender(void* self);
uint32_t XuiClassPinataHyperList_c__OnKeyDown(void* self, uint32_t key, uint32_t user);
void XuiClassPinataHyperList_c__MeHandleSelectionChanged(uiXuiHyperList_s* self);
uiXuiMessage_s* XuiMessageSourceText(uiXuiMessage_s* msg);
void XuiMessageExtra40(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data);
void uiXuiHyperListUnitSetLinkData(uiXuiHyperListUnit_s* unit, uint32_t link, int32_t kind, int32_t data, const obj::gameIdComplete_s* gameId, uint32_t shown);
uint32_t uiXuiHyperListUnitGetSelectedLinkData(uiXuiHyperListUnit_s* unit, int32_t* data, obj::gameIdComplete_s* gameId);
void uiXuiHyperListUnitSetVisual(uiXuiHyperListUnit_s* unit, const char16_t* name);
// Native only: a list item's hyper list unit (the word at +40 of the item, uiXuiListItem_s::unknown_28, which holds an
// id the unit is looked up by, as a word cannot hold a pointer in 64 bit).
uiXuiHyperListUnit_s* uiXuiListItemGetHyperUnit(const uiXuiListItem_s* item);
void uiXuiListItemSetHyperUnit(uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit);

// ui_xui_class_pinata_reqslist.cpp: XuiClassPinataReqsList_c.
const uiXuiHyperListFuncs_s* XuiClassPinataReqsList_cGetFuncs();
void* XuiClassPinataReqsList_c__scalar_deleting_dtor(void* self, uint32_t flags);
void XuiClassPinataReqsList_c__OnInit(void* self);
void XuiClassPinataReqsList_c__OnDestroy(void* self);
void XuiClassPinataReqsList_c___MeFreeReqsListContents(uiXuiReqsList_s* self);
void XuiClassPinataReqsList_c___MeClearReqs(uiXuiReqsList_s* self);
void XuiClassPinataReqsList_c__ParseOpenReqs(uiXuiReqsList_s* self, const requirements::reqAnimal_Structure_s* reqs, const uint8_t* textAid, const char16_t* entryName);
void XuiClassPinataReqsList_c__ParseAnimalReqs(uiXuiReqsList_s* self, avatar::avatarInst_s* query, int32_t tag, uint32_t mode, uint32_t set, uint32_t flags);
void XuiClassPinataReqsList_c__AddManualRequirement(uiXuiReqsList_s* self, uint32_t unused, const char16_t* text, const uint8_t* icon);
void XuiClassPinataReqsList_c__ParseShopReqs(uiXuiReqsList_s* self, uint32_t shop);
void XuiClassPinataReqsList_c___MeParseBifThingPreferredSurfaces(uiXuiReqsList_s* self, uint32_t mask, uint32_t isTree);
void XuiClassPinataReqsList_c___MeParseBifThingCatalystMask(uiXuiReqsList_s* self, uint32_t mask, uint32_t isTree);
void XuiClassPinataReqsList_c___MeParseBifTreeProduce(uiXuiReqsList_s* self, int32_t tag, uint32_t clear, uint32_t refresh);
void XuiClassPinataReqsList_c__ParseProduceFromBifTreeInst(uiXuiReqsList_s* self, avatar::avatarInst_s* tree);
void XuiClassPinataReqsList_c__ParseProduceFromBifTreeTag(uiXuiReqsList_s* self, int32_t tag);
uint32_t XuiClassPinataReqsList_c___MeInitHyperListUnit(void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row);
void XuiClassPinataReqsList_c___MeParseAnimalReqs(uiXuiReqsList_s* self, const requirements::reqAnimal_Structure_s* reqs, uint32_t mode, uint32_t set, int32_t tag, avatar::avatarInst_s* query, uint32_t flags, const uint8_t* textAid);
void XuiClassPinataReqsList_c___MeParseAnimalMVPList(uiXuiReqsList_s* self, int32_t tag);
void meSetIconFromTag(uiXuiReqsListUnit_s* unit, int32_t tag);
void meSetReqsListUnitLink(uiXuiReqsListUnit_s* unit, int32_t requirement);
uiXuiReqsListUnit_s* meAddNewUnitToReqsList(ds::dsList2_s* list, int32_t kind, int32_t met, uint32_t reuse);
void meGetRequirementText(const requirements::reqAnimal_Structure_s* req, uiXuiReqsListUnit_s* unit, int32_t tag, uint32_t mode, uint32_t amount, uint8_t amountByte, int32_t subIndex, const uint8_t* textAid);

// ui_xui_class_pinata_accessorieslist.cpp: XuiClassPinataAccessoriesList.
const uiXuiHyperListFuncs_s* XuiClassPinataAccessoriesListGetFuncs();
void* XuiClassPinataAccessoriesList__scalar_deleting_dtor(void* self, uint32_t flags);
uint32_t XuiClassPinataAccessoriesList___MeInitHyperListUnit(void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);

// ui_xui_class_pinata_competitionlist.cpp: XuiClassPinataCompetitionList.
const uiXuiListFuncs_s* XuiClassPinataCompetitionListGetFuncs();
void* XuiClassPinataCompetitionList__scalar_deleting_dtor(void* self, uint32_t flags);
int32_t XuiClassPinataCompetitionList__InitListItem(void* self, uint32_t index, uiXuiListItem_s* item);

// ui_xui_class_pinata_gamertaglist.cpp: XuiClassPinataGamertagList.
const uiXuiListFuncs_s* XuiClassPinataGamertagListGetFuncs();
void* XuiClassPinataGamertagList__vector_deleting_dtor(void* self, uint32_t flags);
int32_t XuiClassPinataGamertagList__InitListItem(void* self, uint32_t index, uiXuiListItem_s* item);
uiXuiGamertagListEntry_s* XuiClassPinataGamertagList__GetSelectedGamertag(uiXuiBlockList_s* self);
void XuiClassPinataGamertagList__PopulateList(uiXuiBlockList_s* self, const live::liveFriendsListInst_s* friends);

// ui_xui_class_pinata_awardlist.cpp: AwardList, the base of the three award lists.
const uiAwardListFuncs_s* AwardListGetFuncs();
uiAwardList_s* AwardList__AwardList(uiAwardList_s* self);
void* AwardList__vector_deleting_dtor(void* self, uint32_t flags);
void AwardList__dtor(uiAwardList_s* self);
void AwardList___MeInitTextures(uiAwardList_s* self);
void AwardList___MeReleaseTextures(uiAwardList_s* self);
void AwardList__FillList(uiAwardList_s* self, uint32_t unused, int32_t firstRow);
int32_t AwardList__GetItemCount(void* self);
int32_t AwardList___MeOnGetSourceDataImage(void* self, uiXuiSourceData_s* data, uint32_t* handled);
void AwardList___MeSortList(void* self);
int32_t AwardList_meQuickSortFn(const void* a, const void* b);
uint32_t AwardList___MeInitHyperListUnit(void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row);
int32_t awardListEntry_Serialise(serialise::serialiseStream_s* stream, uiAwardListEntry_s* entry);
// Native only: the award entries every award list shares (0x83DC35F4), made on first use.
ds::dsList2_s* AwardListGetSharedEntries();

// ui_xui_class_pinata_awardlist/ui_xui_class_pinata_awardlist_animal.cpp: AwardListAnimal.
const uiAwardListFuncs_s* AwardListAnimalGetFuncs();
void* AwardListAnimal__vector_deleting_dtor(void* self, uint32_t flags);
void AwardListAnimal___MeFillList(void* self);
uint32_t AwardListAnimal___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column);
const char* AwardListAnimal___MeGetColumnIconGameAssetRef(void* self, uint32_t column);
uint32_t AwardListAnimal___MeGetColumnCount(void* self);
uint32_t AwardListAnimal___MeGetCanDoColumn(void* self, int32_t tag, uint32_t column);

// ui_xui_class_pinata_awardlist/ui_xui_class_pinata_awardlist_plant.cpp: AwardListPlant.
const uiAwardListFuncs_s* AwardListPlantGetFuncs();
uint32_t AwardListPlant___MeGetRowCount(void* self);
uint32_t AwardListPlant___MeGetColumnCount(void* self);
void* AwardListPlant__vector_deleting_dtor(void* self, uint32_t flags);
void AwardListPlant___MeFillList(void* self);
uint32_t AwardListPlant___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column);
uint32_t AwardListPlant___MeGetCanDoColumn(void* self, int32_t tag, uint32_t column);
const char* AwardListPlant___MeGetColumnIconGameAssetRef(void* self, uint32_t column);
uint32_t AwardListPlant___MeAddTag(uiAwardList_s* self, int32_t tag);

// ui_xui_class_pinata_awardlist/ui_xui_class_pinata_awardlist_tool.cpp: AwardListTool, and the message map the three
// award lists share (AwardListPlant::DispatchMessageMap).
const uiAwardListFuncs_s* AwardListToolGetFuncs();
int32_t AwardListPlant__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* AwardListTool__scalar_deleting_dtor(void* self, uint32_t flags);
void AwardListTool___MeSortList(void* self);
const char* AwardListTool___MeGetColumnIconGameAssetRef(void* self, uint32_t column);
void AwardListTool___MeFillList(void* self);
uint32_t AwardListTool___MeAddTag(uiAwardList_s* self, int32_t tag);
uint32_t AwardListTool___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column);
int32_t AwardListTool_meQuickSortFn(const void* a, const void* b);

}  // namespace detip::native::ui
