#pragma once

// ui_xui_ingame_competition_lobby, native: the competition lobby's and its slots' functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_types.h"

namespace detip::native::live {
struct liveNetworkAddress_s;
struct liveSessionUser_s;
}  // namespace detip::native::live

namespace detip::native::support {
struct supportPinataLabel_s;         // a label and its texture (support_pinata_label_types.h)
struct supportPinataLabelRawData_s;  // a label's raw data (support_pinata_label_types.h)
}  // namespace detip::native::support

namespace detip::native::ui {

struct uiCompetitionBorder_s;
struct uiCompetitionHolder_s;

// ui_xui_ingame_competition_lobby_slot.cpp: the lobby's slot, its local user (+488) and the slot fields the original reads inline elsewhere:
// its player's session key (+160, below 0 for none), its pad (+161), its pinata (+164), its item picture's texture
// (+104), its label's texture (+492's texture, null without a label), its player's name (its name html text's source),
// its record's words from its tag on (+268, what the credits' stats index), its tag, its value (+136) and its xuid.
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t index);
uint8_t CompetitionLobbyGetLocalUser(const uiCompetitionLobby_s* lobby);
int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot);
uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot);
avatar::avatarInst_s* CompetitionLobbySlotGetAvatar(const uiCompetitionLobbySlot_s* slot);
const void* CompetitionLobbySlotGetTexture(const uiCompetitionLobbySlot_s* slot);
const void* CompetitionLobbySlotGetLabelTexture(const uiCompetitionLobbySlot_s* slot);
const char16_t* CompetitionLobbySlotGetPlayerName(const uiCompetitionLobbySlot_s* slot);
const uint32_t* CompetitionLobbySlotGetRecord(const uiCompetitionLobbySlot_s* slot);
int32_t CompetitionLobbySlotGetTag(const uiCompetitionLobbySlot_s* slot);
uint32_t CompetitionLobbySlotGetValue(const uiCompetitionLobbySlot_s* slot);
uint64_t CompetitionLobbySlotGetXuid(const uiCompetitionLobbySlot_s* slot);
support::supportPinataLabel_s* CompetitionLobbySlotGetGamerTagData(const uiCompetitionLobbySlot_s* slot);

// ui_xui_ingame_competition_lobby_slot.cpp: the slot, and the XuiElementSetShow copies.
void XuiElementSetShow(uiXuiHandle element, uint32_t show);
int32_t XuiElementSetShowShown(uiXuiHandle element);
int32_t XuiElementSetShowHidden(uiXuiHandle element);
void XuiCompetitionLobbySlot__SetTexture(uiCompetitionLobbySlot_s* self, const uiCompetitionHolder_s* holder);
void XuiCompetitionLobbySlot__SetLabel(uiCompetitionLobbySlot_s* self, const support::supportPinataLabelRawData_s* rawData);
void XuiCompetitionLobbySlot___MeSetupHtmlText(uiCompetitionLobbySlot_s* self, uiXuiHandle parent);
void XuiCompetitionLobbySlot__Destruct(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot___MeCleanupHtmlText(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__ReleaseListTextures(ds::dsList2_s* list);
uiCompetitionLobbySlot_s* XuiCompetitionLobbySlot__XuiCompetitionLobbySlot(uiCompetitionLobbySlot_s* self, uiCompetitionLobby_s* lobby, uint32_t index);
int32_t XuiCompetitionLobbySlot__GetAvatarType(const uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__ApplyAvatarData(uiCompetitionLobbySlot_s* self, avatar::avatarInst_s* avatar);
void XuiCompetitionLobbySlot__MakeRandomAvatarData(uiCompetitionLobbySlot_s* self, uiCompetitionAvatarData_s* data);
void XuiCompetitionLobbySlot__SetSlotToEmpty(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__SetSlotToAi(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__SetSlotToHost(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__SetSlotToFriend(uiCompetitionLobbySlot_s* self, uint64_t xuid, uint32_t inviteSlot);
void XuiCompetitionLobbySlot__SetSlotToOffline(uiCompetitionLobbySlot_s* self, uint64_t xuid, uint32_t pad, uint32_t inviteSlot, uint32_t key);
void XuiCompetitionLobbySlot__SetSlotToOpen(uiCompetitionLobbySlot_s* self);
void XuiCompetitionLobbySlot__SetSlotToSendingInvite(uiCompetitionLobbySlot_s* self, uint64_t xuid, const char* name);
void XuiCompetitionLobbySlot__SetSlotToSearchResult(uiCompetitionLobbySlot_s* self, const char16_t* name, uint32_t kind);

// ui_xui_ingame_competition_lobby.cpp: the class plumbing, the textures and texts, the callbacks, the set up and tear
// down, the presses and the navigation.
uiXuiMessage_s* XuiMessageSetShowstate(uiXuiMessage_s* msg, uint32_t* data, uint32_t show);
uiXuiMessage_s* XuiMessageSetShowstateShown(uiXuiMessage_s* msg, uint32_t* data);
uiXuiMessage_s* XuiMessageSetShowstateHidden(uiXuiMessage_s* msg, uint32_t* data);
int32_t XuiElementSetShow_825F0F90(uiXuiHandle element, uint32_t show);
int32_t XuiClass_Scene_Pinata__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataHyperList_c__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataAccessoriesList__CreateInstance(uiXuiHandle object, void** out);
void CompetitionLobby__SetPinataForSlot(uiCompetitionLobbySlot_s* slot, uint32_t random);
int32_t CompetitionScrollyList__CreateInstance(uiXuiHandle object, void** out);
uiCompetitionBorder_s* CompetitionBorder__GetObjectFromHandle(uiXuiHandle handle);
uint32_t CompetitionScrollyList__OnInit(uiXuiScrollyList_s* self, void* initData);
void CompetitionLobby_meReleaseSearch(uiCompetitionLobby_s* self);
void CompetitionLobby___MeFreeSlotTextures(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* slot);
void CompetitionLobby___MeSetTextureFromAid(uiCompetitionLobby_s* self, const uiXuiHandle* element, Ptr<const void>* holder, const uint8_t* aid);
uint32_t CompetitionLobby__OnHoldStart(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t CompetitionLobby_meHostIsLocal();
uint32_t CompetitionLobby__AllSlotsUpToDate(uiCompetitionLobby_s* self);
void CompetitionLobby_meLeaveCallback(uiCompetitionLobby_s* self, uint32_t a, uint32_t cancelled);
int32_t CompetitionLobby_meCanJoin(void* context, avatar::avatarInst_s* avatar);
uint32_t meScrollyListSelChangedPlayer(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uiCompetitionLobbyListEntry_s* data, uint32_t* out);
void CompetitionLobby_meCloseByHandle(uint32_t handle);
void CompetitionLobby_meShowAgain(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby_meShowGamerCard(uint32_t a, uiCompetitionLobbyListEntry_s* entry);
void CompetitionLobby_meQuitClosed(uint32_t handle);
const void* CompetitionLobby_meSlotLabelTexture(uiCompetitionLobby_s* self, int32_t slot);
const char16_t* CompetitionLobby__GetJudgeNameText(uiCompetitionLobby_s* self, uint32_t judge);
const char16_t* CompetitionLobby__GetJudgeDescriptionText(uiCompetitionLobby_s* self, uint32_t judge);
const char16_t* CompetitionLobby__GetJudgeCommentText(uiCompetitionLobby_s* self, uint32_t judge, uint32_t a, uint32_t b);
void CompetitionLobby_meSpinWheel(uiCompetitionWheel_s* self, float turn);
uint32_t CompetitionLobby_meSendSharedNumbers();
uint32_t CompetitionLobby__GetNextEmptySlot(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby__HostMigrated(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby_meFindJoinablePinatas(uiCompetitionLobby_s* self, ds::dsList2_s* list);
uint32_t CompetitionLobby_meGamerCanTakePinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer);
void CompetitionLobby___MeCleanUpSlot(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer);
uint32_t CompetitionLobby___MeSyncTweakNumber(uiCompetitionLobby_s* self, uint32_t member);
uint32_t CompetitionLobby_meSendLeaveEvent(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby_meCloseOrLeaveByHandle(uint32_t handle);
uint32_t meKickedByHostCallback(uint32_t handle);
uint32_t CompetitionLobby_meHostIsRemote();
uint32_t CompetitionLobby___MeSetShowGamercardText(uiCompetitionLobby_s* self, uiXuiHtmlText_s* gamer, uint64_t show);
uint32_t CompetitionLobby__ScrollyListSelChangedPinata(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uiCompetitionLobbyListEntry_s* data, uint32_t* out);
uint32_t CompetitionLobby__ScrollyListFinishedPlayer(uint32_t reason, uint32_t a, uiCompetitionLobbyListEntry_s* data);
uint32_t CompetitionLobby__ScrollyListFinishedPinata(uint32_t reason, uint32_t a, uiCompetitionLobbyListEntry_s* data);
uint32_t CompetitionLobby_meSetUserValue(uiCompetitionLobby_s* self, uint32_t user, uint32_t value);
uint32_t CompetitionLobby_meMakeOpenPlacesPrivate();
uint32_t CompetitionLobby___MeIsMySlot(const uiCompetitionLobbySlot_s* gamer);
uint32_t CompetitionLobby_meSendLaunch(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby__SendCompetitorData(uiCompetitionLobby_s* self);
void CompetitionLobby__HandleReceivedCompetitorData(uiCompetitionLobby_s* self, uint32_t a, const uint8_t* msg);
uint32_t CompetitionLobby__HandleRecievedSlotAvatarData(uiCompetitionLobby_s* self);
void CompetitionLobby___MeSlotChanged(uiCompetitionLobby_s* self, uint32_t slot, uint32_t changed);
int32_t CompetitionLobby__CreateInstance(uiXuiHandle object, void** out);
void CompetitionLobby__InitialiseSlots(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby__OnPressing(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
void CompetitionLobby_meConfirmMemberJoined(const live::liveNetworkAddress_s* address, uint32_t announce);
avatar::avatarInst_s* CompetitionLobby___MeGetClosestPinataToCursor(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer);
void CompetitionLobby__SetSlotToSendingInvite(uiCompetitionLobby_s* self, uint32_t slot, uint64_t xuid, const char* name);
void CompetitionLobby___MeSetSlotConfirmingQuit(uiCompetitionLobby_s* self, uint32_t on);
int32_t CompetitionLobby_meChooseSlot(uiCompetitionLobby_s* self, uint32_t invited);
void uiXuiIngameCompetitionLobbyRegisterClasses();
void CompetitionLobby__OnNotifySelChanged(uiCompetitionLobby_s* self, uiCompetitionLobbyCursor_s* cursor, uiXuiHandle element);
void CompetitionLobby___MeAddNewFriendsToAnyScrollyLists(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby___MeSyncSlot(uiCompetitionLobby_s* self, uint32_t slot, uint32_t member);
uint32_t CompetitionLobby__OnOpenShow(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby___MeGenerateRandomAiCharacter(uiCompetitionLobby_s* self, uint32_t slot);
void CompetitionLobby___MeSetLobbyMode(uiCompetitionLobby_s* self, uint32_t mode);
void CompetitionLobby___MeTickSearchMode(uiCompetitionLobby_s* self, float seconds);
void CompetitionLobby___MeHandleSelectAtSlot(uiCompetitionLobby_s* self);
void CompetitionLobby___MeCloseScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user, uint32_t pinata, int32_t selection);
uint32_t CompetitionLobby__OnPress(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
void CompetitionLobby__OnDestroy(uiCompetitionLobby_s* self);
void CompetitionLobby___MeJoinGame(uiCompetitionLobby_s* self, uint32_t session);
void CompetitionLobby___MeSetSearchMode(uiCompetitionLobby_s* self);
void CompetitionLobby__SetSlotToAi(uiCompetitionLobby_s* self, uint32_t slot);
uint32_t CompetitionLobby___MeSyncAvatarData(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t member);
void CompetitionLobby___MeSetConfirmBoot(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t on);
uint32_t CompetitionLobby__ScrollyListSelChangedPlayer(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t kind, uint32_t index, uint32_t* out);
void CompetitionLobby__SetSlotToFriend(uiCompetitionLobby_s* self, uint32_t slot, uint64_t xuid, uint32_t inviteSlot);
void XuiCompetitionLobbySlot__SetRandomPinata(uiCompetitionLobbySlot_s* slot);
void CompetitionLobby_meDropDisconnectedPlayers(uiCompetitionLobby_s* self);
int32_t CompetitionLobby__DispatchMessageMap(uiCompetitionLobby_s* self, uiXuiMessage_s* msg);
uint32_t CompetitionLobby__OnInit(uiCompetitionLobby_s* self, const uiCompetitionLobbyInit_s* init);
void CompetitionLobby__Close(uiCompetitionLobby_s* self, uint32_t leave);
void CompetitionLobby___MeFreeLobby(uiCompetitionLobby_s* self);
uint32_t CompetitionLobby__OnHoldEnd(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
void CompetitionLobby_meRestoreFocus(uiCompetitionLobby_s* self);
void CompetitionLobby___MeProcessOfflinePlayerDirectionPress(uiCompetitionLobby_s* self, uint32_t slot, uint32_t key);
void CompetitionLobby__SetSlotToOffline(uiCompetitionLobby_s* self, uint32_t user, uint32_t slot);
void CompetitionLobby___MeAskHostToAddPlayer(uiCompetitionLobby_s* self, uint32_t user);
void CompetitionLobby___MeSearchTick(uiCompetitionLobby_s* self, float seconds);
void CompetitionLobby___MeSetTopSearchResult(uiCompetitionLobby_s* self, uint32_t first);
void CompetitionLobby___MeOpenScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, const uiCompetitionListCallbacks_s* callbacks, ds::dsList2_s* entries, uint32_t user, int32_t selection);
void CompetitionLobby___MeOpenScrollyListPlayer(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user);
void CompetitionLobby___MeOpenScrollyListPinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user);
void CompetitionLobby___MeSetSlotTypeFromScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t kind, uint32_t index);
void CompetitionLobby___MeHandleSelectAtTop(uiCompetitionLobby_s* self);
void CompetitionLobby___MeUpdateLocalPinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, avatar::avatarInst_s* pinata);
void CompetitionLobby__SetPinataForSlotWithoutIndex(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, int32_t tag, const char16_t* name, const uiCompetitionAvatarData_s* avatarData);
void CompetitionLobby___MeSetConfirmQuit(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uiCompetitionLobbyCursor_s* cursor, uint32_t on);
void CompetitionLobby__SetSlotReady(uiCompetitionLobby_s* self, uint32_t slot, uint32_t state, uint32_t send);
void CompetitionLobby___MeSetCompetitionType(uiCompetitionLobby_s* self, uint32_t type);
void CompetitionLobby__SetPinataForSlot_825F7530(uiCompetitionLobby_s* self, uint32_t slot, avatar::avatarInst_s* pinata);
uint32_t CompetitionLobby___MeSelectSlotAndObject(uiCompetitionLobby_s* self, uiXuiHandle focus);
void CompetitionLobby__HandleReceivedSlotChanged(uiCompetitionLobby_s* self, uint32_t a, const uint8_t* msg);
int32_t CompetitionLobby___MeIsCharacterUnavailable(uiCompetitionLobby_s* self, uint32_t tag);
void CompetitionLobby___MeProcessOfflinePlayerButtonPress(uiCompetitionLobby_s* self, uint32_t slot, uint32_t key);
uiXuiHandle CompetitionLobby__OnControlNavigate(uiCompetitionLobby_s* self, uiXuiHandle from, uiXuiHandle to);
void CompetitionLobby__OnTick(uiCompetitionLobby_s* self, float seconds);
void CompetitionLobby___MeTickLobbyMode(uiCompetitionLobby_s* self, float seconds);
void CompetitionLobby___MeLaunchCompetition(uiCompetitionLobby_s* self);
uint32_t meLobbyLiveMessageHandler(live::liveSessionUser_s* member, const uint8_t* msg, uint32_t offset, const live::liveNetworkAddress_s* address, void* self);
uint32_t CompetitionLobby___MeInitialiseLobby(uiCompetitionLobby_s* self, uint32_t a);
void CompetitionLobby__GameMessageHandler(uiCompetitionLobby_s* self, obj::objMsg_s* msg);

// The lobby's class table, built on first use (native only: the guest's vtbl_CompetitionLobby is constant data).
const uiXuiSceneFuncs_s* CompetitionLobby_GetVtable();

}  // namespace detip::native::ui
