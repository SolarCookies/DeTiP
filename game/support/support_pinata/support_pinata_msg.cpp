// support_pinata_msg, native: the supportPinataMsg_Send_* messages the gameplay code sends to the scene's objects, the
// player, the cursors and the journal, and the helpers the file keeps beside them (the player stat setters built on the
// stat messages, the journal section unlocks, the live error shown once, two XUI element setters).
//
// Each sender builds its message (support_pinata_msg_types.h) cleared to its size, objMsgInit clearing the guest's
// part and setting the id, fills it and hands it to its receivers: an object's message handler, the player's
// playerInstSendMessage, the listeners of a scene (its controllers), the cursors, the journal, the XUI scenes. Some
// receivers write their answer back into the message, which the sender then returns. Senders return what the original
// leaves in r3 whenever that is a single value.

#include <cassert>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list.h"
#include "game/garden/garden_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::support {

namespace {

// Message ids (the retail numbering).
constexpr uint32_t kMsgGetAge = 255;
constexpr uint32_t kMsgSetAge = 256;
constexpr uint32_t kMsgGetOwner = 259;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgWater = 264;
constexpr uint32_t kMsgOpen = 265;
constexpr uint32_t kMsgGetIsOpen = 266;
constexpr uint32_t kMsgClose = 267;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgTurnOn = 270;
constexpr uint32_t kMsgTurnOff = 271;
constexpr uint32_t kMsgGetTurnedOn = 272;
constexpr uint32_t kMsgSetParentalProducePoint = 273;
constexpr uint32_t kMsgCheckVacancies = 289;
constexpr uint32_t kMsgValueChanged = 290;
constexpr uint32_t kMsgAbilityQuery = 292;
constexpr uint32_t kMsgAbilityModify = 293;
constexpr uint32_t kMsgActionPreExecute = 294;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgActionModify = 297;
constexpr uint32_t kMsgActionCancelled = 298;
constexpr uint32_t kMsgCursorTarget = 299;
constexpr uint32_t kMsgCursorSelect = 300;
constexpr uint32_t kMsgCursorHasNewTargetEx = 301;
constexpr uint32_t kMsgCursorHotSwapTool = 302;
constexpr uint32_t kMsgCursorSetToolConfiscated = 306;
constexpr uint32_t kMsgCursorSetToolDownGraded = 307;
constexpr uint32_t kMsgCursorItemMenuHasClosed = 308;
constexpr uint32_t kMsgCursorRefreshBagDisplay = 312;
constexpr uint32_t kMsgCursorToolStopTasks = 313;
constexpr uint32_t kMsgAvatarSmashed = 316;
constexpr uint32_t kMsgAvatarPacked = 317;
constexpr uint32_t kMsgAvatarUnmarked = 320;
constexpr uint32_t kMsgSceneTriggerActivated = 323;
constexpr uint32_t kMsgFightEnded = 332;
constexpr uint32_t kMsgLeavingCompetition = 338;
constexpr uint32_t kMsgStartHarvesting = 344;
constexpr uint32_t kMsgForceDropFruitAvatarFromSlot = 351;
constexpr uint32_t kMsgGetSweetData = 353;
constexpr uint32_t kMsgForceAvatarUnSquashAndLand = 355;
constexpr uint32_t kMsgGetEntrance = 360;
constexpr uint32_t kMsgGetQueue = 361;
constexpr uint32_t kMsgHideProduce = 365;
constexpr uint32_t kMsgStoreMark = 371;
constexpr uint32_t kMsgBifPartBudFinishedSprouting = 372;
constexpr uint32_t kMsgGetNumFlowerHeads = 377;
constexpr uint32_t kMsgWilt = 380;
constexpr uint32_t kMsgDie = 381;
constexpr uint32_t kMsgGetBifBranchFromAnim = 382;
constexpr uint32_t kMsgGetWaterMeter = 395;
constexpr uint32_t kMsgGetBifSpecAid = 397;
constexpr uint32_t kMsgCatalyst = 398;
constexpr uint32_t kMsgGetCurrentGrowthStage = 401;
constexpr uint32_t kMsgAddToOwnersValue = 405;
constexpr uint32_t kMsgNotifyOwnerToExposePerchPath = 406;
constexpr uint32_t kMsgGetNumWantedSeeds = 409;
constexpr uint32_t kMsgGetNumProdPoints = 412;
constexpr uint32_t kMsgIsPastGrowthSpurt = 413;
constexpr uint32_t kMsgSetAnimDuration = 416;
constexpr uint32_t kMsgWaterMeterInDangerLevels = 417;
constexpr uint32_t kMsgKnockProduceOff = 422;
constexpr uint32_t kMsgGetParentAttachedTo = 423;
constexpr uint32_t kMsgSetProduceWillFallNext = 424;
constexpr uint32_t kMsgBifGetSafeApproachDistance = 425;
constexpr uint32_t kMsgGetBifPartByUid = 428;
constexpr uint32_t kMsgSetFullyGrown = 429;
constexpr uint32_t kMsgPauseProduce = 435;
constexpr uint32_t kMsgReversingGrowth = 437;
constexpr uint32_t kMsgWaterFromRemote = 439;
constexpr uint32_t kMsgSetDizzy = 443;
constexpr uint32_t kMsgGetDizzy = 444;
constexpr uint32_t kMsgSetAngry = 445;
constexpr uint32_t kMsgGetAngry = 446;
constexpr uint32_t kMsgSetCheered = 449;
constexpr uint32_t kMsgGetSick = 452;
constexpr uint32_t kMsgSetWhacked = 453;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgImpactInstantDestruction = 456;
constexpr uint32_t kMsgSetHealth = 457;
constexpr uint32_t kMsgSetXZ = 460;
constexpr uint32_t kMsgIsHappy = 461;
constexpr uint32_t kMsgGetBifTrunk = 463;
constexpr uint32_t kMsgProjectileHit = 467;
constexpr uint32_t kMsgSetFightState = 469;
constexpr uint32_t kMsgGetFightState = 470;
constexpr uint32_t kMsgAdjustAttackProb = 472;
constexpr uint32_t kMsgSetResident = 476;
constexpr uint32_t kMsgSetVisited = 478;
constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint32_t kMsgGameEvent = 482;
constexpr uint32_t kMsgCanTrample = 487;
constexpr uint32_t kMsgCanBeTrampled = 488;
constexpr uint32_t kMsgGetScared = 489;
constexpr uint32_t kMsgSetScared = 490;
constexpr uint32_t kMsgSetBurning = 491;
constexpr uint32_t kMsgIsActorMyChild = 494;
constexpr uint32_t kMsgGetLogicalSize = 497;
constexpr uint32_t kMsgAddColouredAccessory = 498;
constexpr uint32_t kMsgRemoveAccessory = 499;
constexpr uint32_t kMsgSetOpponent = 502;
constexpr uint32_t kMsgGetOpponent = 503;
constexpr uint32_t kMsgGetDistressedMask = 509;
constexpr uint32_t kMsgLoudNoise = 512;
constexpr uint32_t kMsgShakeAttachedObject = 513;
constexpr uint32_t kMsgDirectedTowards = 515;
constexpr uint32_t kMsgIsAvailableToMeet = 521;
constexpr uint32_t kMsgTalkToPlayerStart = 522;
constexpr uint32_t kMsgTalkToPlayerStop = 523;
constexpr uint32_t kMsgGetBabyCount = 525;
constexpr uint32_t kMsgIsActorFighting = 535;
constexpr uint32_t kMsgGetTargetHome = 536;
constexpr uint32_t kMsgLeaveGarden = 544;
constexpr uint32_t kMsgFinishedTalking = 550;
constexpr uint32_t kMsgIsPestSour = 554;
constexpr uint32_t kMsgCountActiveFeelings = 555;
constexpr uint32_t kMsgGiveMoney = 556;
constexpr uint32_t kMsgTryScareRuffian = 558;
constexpr uint32_t kMsgHelperBeingGivenMoney = 562;
constexpr uint32_t kMsgPlayerFocused = 563;
constexpr uint32_t kMsgWasTamedFromPest = 564;
constexpr uint32_t kMsgGetHeartbroken = 565;
constexpr uint32_t kMsgSetHeartbroken = 566;
constexpr uint32_t kMsgCanHunterFetchDragon = 570;
constexpr uint32_t kMsgSetIsUnavailableForInteractionExtra = 572;
constexpr uint32_t kMsgActorGetOutOfMyWay = 573;
constexpr uint32_t kMsgGetTrappedWalkOutPosition = 578;
constexpr uint32_t kMsgParalyse = 579;
constexpr uint32_t kMsgPlayMessage = 586;
constexpr uint32_t kMsgInteractionStatus = 590;
constexpr uint32_t kMsgQueryCanCancelCallout = 603;
constexpr uint32_t kMsgBuilderHBUnreachable = 606;
constexpr uint32_t kMsgSickStateNotifyDastardos = 609;
constexpr uint32_t kMsgActorInteruptDastardos = 611;
constexpr uint32_t kMsgHelperTrapped = 616;
constexpr uint32_t kMsgGetTargetGroup = 622;
constexpr uint32_t kMsgIsAvailableForInteraction = 624;
constexpr uint32_t kMsgIsAvailableForCursorInteraction = 625;
constexpr uint32_t kMsgEggHatched = 627;
constexpr uint32_t kMsgHasCocoonAndCanBeDestroyed = 632;
constexpr uint32_t kMsgCreatedByTransmute = 637;
constexpr uint32_t kMsgSetSubjectOfSpecialAbility = 639;
constexpr uint32_t kMsgSetClearPlayerStatForPlayer = 645;
constexpr uint32_t kMsgSetClearPlayerStat = 647;
constexpr uint32_t kMsgCheekilySetPlayerStat = 648;
constexpr uint32_t kMsgCheekilySetAutoPlayerStat = 649;
constexpr uint32_t kMsgSetPlayerActivity = 650;
constexpr uint32_t kMsgQueryPlayerActivity = 651;
constexpr uint32_t kMsgIncDecAutoPlayerStat = 652;
constexpr uint32_t kMsgQueryAutoPlayerStat = 653;
constexpr uint32_t kMsgRunScriptEx = 655;
constexpr uint32_t kMsgWeatherSetTime = 656;
constexpr uint32_t kMsgAlertViewed = 658;
constexpr uint32_t kMsgProposeAlertsBarSwitch = 660;
constexpr uint32_t kMsgActorMarkedForHeal = 678;
constexpr uint32_t kMsgHouseBlockBought = 680;
constexpr uint32_t kMsgSendHelperFromShopToGarden = 681;
constexpr uint32_t kMsgTrapBought = 684;
constexpr uint32_t kMsgJournalOpen = 686;
constexpr uint32_t kMsgJournalNavigateBack = 689;
constexpr uint32_t kMsgCrateSent = 698;
constexpr uint32_t kMsgStartLiveController = 700;
constexpr uint32_t kMsgDiggableSurfaceModified = 701;
constexpr uint32_t kMsgCompetitionStart = 707;

// Constants the senders load.
constexpr ml::mlVec kVecOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760
constexpr const char* kFrontendGardenName = "aid_script_pinata_game_newfrontend_garden";  // 0x82112088
constexpr const char16_t* kNumberFormat = u"%d";  // 0x82119BF4
constexpr uint32_t kTextBufferSize = 2048;

// appSceneId_e values the senders look scenes up by.
constexpr int32_t kSceneIdGarden = 1;
constexpr int32_t kSceneIdJournal = 18;
constexpr int32_t kSceneIdFirstPlayerSlot = 36;  // the scene of player slot n has the id 36 + n
constexpr int32_t kSceneIdNone = 29;             // what supportPinataMsg_Send_CursorTarget reports without a scene unit
constexpr uint32_t kSceneUnits = 5;

// The class a cursor carrying a pinata is of (supportPinataTagClass_e).
constexpr uint32_t kTagClassCursor = 11;

// The bif routing of a growth stage query: no particular part, keep passing it on, and the stage written back.
constexpr supportPinataMsgBifRouting_s kStageQuery = {-1, 1, 0};
// The routing every other bif message carries: any growth stage.
constexpr supportPinataMsgBifRouting_s kBifRouting = {-1, 1, -1};

// A message of type T for id: cleared to its native size, then objMsgInit clears the guest's part and sets the id.
template <typename T>
T NewMsg(uint32_t id) {
  T msg{};
  assert(obj::objMsgGetSize(id) <= sizeof(T));
  obj::objMsgInit(&msg.head, id);
  return msg;
}

template <typename T>
uint32_t SendTo(avatar::avatarInst_s* target, T& msg) {
  return obj::SendMsg(avatar::AsObj(target), &msg.head);
}

template <typename T>
uint32_t SendTo(obj::objInst_s* target, T& msg) {
  return obj::SendMsg(target, &msg.head);
}

template <typename T>
uint32_t SendTo(cursor::cursorInst_s* cursor, T& msg) {
  return obj::SendMsg(reinterpret_cast<obj::objInst_s*>(cursor), &msg.head);
}

// The message handed to each listener of `scene` (its controllers) in turn, each link's next read before its listener
// runs. Without a scene the original reads the list head from guest address 240, which holds no link; natively there
// are no listeners then.
void SendToListeners(app::appScene_s* scene, obj::objMsg_s* msg) {
  if (scene == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
    auto* const listener = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
    link = link->nextPtr;
    obj::SendMsg(&listener->objInstance, msg);
  }
}

// uiSystemMessageHandler: the XUI scenes see the message too.
uint32_t SendToUi(obj::objMsg_s* msg) {
  return ui::uiSystemMessageHandler(msg);
}

// The scene's effects (sceneEffectsBroadcastMessage). The original's result is left as the effect workspace's call
// leaves r3; the native call returns nothing.
void SendToEffects(app::appScene_s* scene, obj::objMsg_s* msg) {
  scene::sceneEffectsBroadcastMessage(&scene->effect, msg);
}

// The cursor in the first or the second slot of a scene's pinata workspace, null without a scene. The workspace is
// read without a check, as the original does.
cursor::cursorInst_s* SceneCursor(app::appScene_s* scene, bool second) {
  if (scene == nullptr) {
    return nullptr;
  }
  const scene::scenePinataCursorTargets_s& cursors = scene->game->cursorTargets;
  return second ? cursors.cursorOther.get() : cursors.cursorShown.get();
}

// The id of the scene unit holding `scene`, or `fallback` when none does or there is no scene.
int32_t SceneIdOf(const app::appScene_s* scene, int32_t fallback) {
  if (scene == nullptr) {
    return fallback;
  }
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return app::appSceneWorkspaceGetUnitType(unit);
    }
  }
  return fallback;
}

// The message passed to every object, listener, XUI scene and effect of a scene.
void BroadcastToScene(app::appScene_s* scene, obj::objMsg_s* msg) {
  scene::sceneObjMsgSendToAllInScene(scene, msg);
  SendToListeners(scene, msg);
  SendToUi(msg);
  SendToEffects(scene, msg);
}

// slw: 1 shifted left by the low six bits of `shift`, 0 from 32 up.
uint32_t BitAt(uint32_t shift) {
  const uint32_t amount = shift & 63;
  return amount < 32 ? 1u << amount : 0u;
}

// The garden's scene, read without a check that there is a garden.
app::appScene_s* GardenScene() {
  return garden::gardenMainGetScene(garden::gardenMainGetGarden());
}

// A float written out through a pointer the caller may leave null.
void StoreFloat(float* out, float value) {
  if (out != nullptr) {
    *out = value;
  }
}

// A word written out through a pointer the caller may leave null.
template <typename T>
void StoreWord(T* out, T value) {
  if (out != nullptr) {
    *out = value;
  }
}

// The journal's open request (message 686): the screen in +4, then six words the openers fill. Most leave +8 at
// kNoSection (the journal's section count, which uiXuiIngameJournalGetSectionParent walks stop at), +12 at 39 and +16
// at 4, and set +24.
constexpr uint32_t kJournalMenu = 0;
constexpr uint32_t kJournalContents = 1;
constexpr uint32_t kJournalForTag = 2;
constexpr uint32_t kJournalHowTo = 3;
constexpr uint32_t kJournalAwards = 4;
constexpr uint32_t kJournalPlayerLog = 5;
constexpr uint32_t kJournalPlayerStatus = 9;
constexpr uint32_t kJournalSpace = 10;
constexpr uint32_t kJournalLeaderboards = 11;
constexpr uint32_t kJournalResidentsList = 13;
constexpr uint32_t kJournalComputerRecords = 16;
constexpr uint32_t kJournalPage17 = 17;
constexpr uint32_t kNoSection = 63;
constexpr uint32_t kJournalUnset12 = 39;
constexpr uint32_t kJournalUnset16 = 4;
constexpr uint32_t kComputerRecordsSection = 57;

// The open request built and handed to the journal: no avatar (none of these openers gives one).
uint32_t OpenJournal(uint32_t kind, uint32_t item, uint32_t layout12, uint32_t layout16, uint32_t index, uint32_t topItem, uint32_t scroll) {
  auto msg = NewMsg<supportPinataMsgJournalOpen_s>(kMsgJournalOpen);
  msg.kind = kind;
  msg.item = item;
  msg.layout12 = layout12;
  msg.layout16 = layout16;
  msg.avatar = nullptr;
  msg.index = index;
  msg.topItem = topItem;
  msg.scroll = scroll;
  return _meSendMessageToJournal(&msg.head);
}

// The player stats the journal unlocks keep.
constexpr uint32_t kAutoStatJournalTag = 21;        // the auto stat marking each tag the journal has an entry for
constexpr uint32_t kStatJournalSectionBase = 4701;  // the stat marking journal section n unlocked is 4701 + n
constexpr uint32_t kStatAnimalEntry = 9254;         // set whenever an animal's entry unlocks
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassAccessory = 4;           // unlocks its entry even when the tag is not usable
constexpr int32_t kTagClassRange = 37;              // unlocks the entries of the tags from 930 up to it
constexpr int32_t kFirstRangeTag = 930;

// A word message sent with one value and its answer read back from the same word.
uint32_t SendWordAsk(avatar::avatarInst_s* target, uint32_t id, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWord_s>(id);
  msg.value = value;
  SendTo(target, msg);
  return msg.value;
}

// A word message whose answer the receiver writes, the word left as objMsgInit cleared it.
uint32_t SendWordAnswer(avatar::avatarInst_s* target, uint32_t id) {
  auto msg = NewMsg<supportPinataMsgWord_s>(id);
  SendTo(target, msg);
  return msg.value;
}

// A word message sent with one value, its handler's result returned.
uint32_t SendWord(avatar::avatarInst_s* target, uint32_t id, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWord_s>(id);
  msg.value = value;
  return SendTo(target, msg);
}

// A float message sent with one value, its handler's result returned.
uint32_t SendFloat(avatar::avatarInst_s* target, uint32_t id, float value) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(id);
  msg.value = value;
  return SendTo(target, msg);
}

// A message with nothing to fill, its handler's result returned.
uint32_t SendPlain(avatar::avatarInst_s* target, uint32_t id) {
  auto msg = NewMsg<supportPinataMsgWord_s>(id);
  return SendTo(target, msg);
}

// A bif message with one word after the routing, its handler's result returned.
uint32_t SendBifWord(avatar::avatarInst_s* target, uint32_t id, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgBif_s>(id);
  msg.words[0] = value;
  msg.routing = kBifRouting;
  return SendTo(target, msg);
}

}  // namespace

// supportPinataMsg_Send_EggHatched(target, value): 627 with +4 value.
uint32_t supportPinataMsg_Send_EggHatched(avatar::avatarInst_s* target, uint32_t value) {
  return SendWord(target, kMsgEggHatched, value);
}
DETIP_NATIVE(sub_825875C8, supportPinataMsg_Send_EggHatched);

// supportPinataMsg_Send_LeaveGarden(actor, tag): 544 sent when there is no tag or the actor's tag is it (a
// scenePinataForEachAvatarOfDefinition callback, the tag its data).
void supportPinataMsg_Send_LeaveGarden(avatar::avatarInst_s* actor, const int32_t* tag) {
  if (tag != nullptr && actor->_pinata.tag != *tag) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgLeaveGarden);
  SendTo(actor, msg);
}
DETIP_NATIVE(sub_82587628, supportPinataMsg_Send_LeaveGarden);

// supportPinataMsg_Send_SetParentalProducePoint(target, point): 273 with +4 point.
uint32_t supportPinataMsg_Send_SetParentalProducePoint(avatar::avatarInst_s* target, supportPinataAvatarProducePoint_s* point) {
  auto msg = NewMsg<supportPinataMsgSetParentalProducePoint_s>(kMsgSetParentalProducePoint);
  msg.point = point;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82587690, supportPinataMsg_Send_SetParentalProducePoint);

// supportPinataMsg_Send_GetParentAttachedTo(target, value): 423 with +8 value; the parent in +4.
avatar::avatarInst_s* supportPinataMsg_Send_GetParentAttachedTo(avatar::avatarInst_s* target, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgGetParentAttachedTo_s>(kMsgGetParentAttachedTo);
  msg.value = value;
  msg.parent = nullptr;
  SendTo(target, msg);
  return msg.parent;
}
DETIP_NATIVE(sub_825876F0, supportPinataMsg_Send_GetParentAttachedTo);

// supportPinataMsg_Send_GetCurrentGrowthStage(target): 401 to the bif parts; the stage in +12.
int32_t supportPinataMsg_Send_GetCurrentGrowthStage(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgGetCurrentGrowthStage);
  msg.routing = kStageQuery;
  SendTo(target, msg);
  return msg.routing.stage;
}
DETIP_NATIVE(sub_82587758, supportPinataMsg_Send_GetCurrentGrowthStage);

// supportPinataMsg_Send_BifPartBudFinishedSprouting(part, a, b): 372 to the bif parts with +16 a, +20 b.
uint32_t supportPinataMsg_Send_BifPartBudFinishedSprouting(bif::bifPartInst_s* part, uint32_t a, uint32_t b) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgBifPartBudFinishedSprouting);
  msg.words[0] = a;
  msg.words[1] = b;
  msg.routing = kBifRouting;
  return SendTo(reinterpret_cast<obj::objInst_s*>(part), msg);
}
DETIP_NATIVE(sub_825877C0, supportPinataMsg_Send_BifPartBudFinishedSprouting);

// supportPinataMsg_Send_IsHappy(target): 461; the answer in +4.
int32_t supportPinataMsg_Send_IsHappy(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAnswer(target, kMsgIsHappy));
}
DETIP_NATIVE(sub_82587820, supportPinataMsg_Send_IsHappy);

// supportPinataMsg_Send_IsPestSour(target): 554 with +4 0; the answer in +4.
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAsk(target, kMsgIsPestSour, 0));
}
DETIP_NATIVE(sub_82587870, supportPinataMsg_Send_IsPestSour);

// supportPinataMsg_Send_GiveMoney(target, amount): 556 with +4 the target and +8 the amount, to the target, its
// scene's listeners and the XUI scenes; the answer in +12. The scene is read without a check.
uint32_t supportPinataMsg_Send_GiveMoney(avatar::avatarInst_s* target, uint32_t amount) {
  auto msg = NewMsg<supportPinataMsgGiveMoney_s>(kMsgGiveMoney);
  msg.target = target;
  msg.amount = amount;
  msg.taken = 0;
  SendTo(target, msg);
  SendToListeners(target->scene, &msg.head);
  SendToUi(&msg.head);
  return msg.taken;
}
DETIP_NATIVE(sub_825878C8, supportPinataMsg_Send_GiveMoney);

// supportPinataMsg_Send_QueryCanCancelCallout(target, avatar): 603 with +4 the avatar the target's callout is about;
// the answer in +8.
uint32_t supportPinataMsg_Send_QueryCanCancelCallout(avatar::avatarInst_s* target, avatar::avatarInst_s* avatar) {
  auto msg = NewMsg<supportPinataMsgQueryCanCancelCallout_s>(kMsgQueryCanCancelCallout);
  msg.avatar = avatar;
  SendTo(target, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_82587970, supportPinataMsg_Send_QueryCanCancelCallout);

// supportPinataMsg_Send_GetBifTrunk(target): 463; the trunk in +4.
bif::bifPartInst_s* supportPinataMsg_Send_GetBifTrunk(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgGetBifTrunk_s>(kMsgGetBifTrunk);
  msg.trunk = nullptr;
  SendTo(target, msg);
  return msg.trunk;
}
DETIP_NATIVE(sub_825879D0, supportPinataMsg_Send_GetBifTrunk);

// supportPinataMsg_Send_GetBifBranchFromAnim(target, aid): 382 to the bif parts with the anim's assetId_s at +16; the
// branch in +24.
bif::bifPartInst_s* supportPinataMsg_Send_GetBifBranchFromAnim(avatar::avatarInst_s* target, const uint8_t* aid) {
  auto msg = NewMsg<supportPinataMsgGetBifBranchFromAnim_s>(kMsgGetBifBranchFromAnim);
  msg.routing = kBifRouting;
  for (uint32_t i = 0; i < obj::kAidSize; ++i) {
    msg.aid[i] = aid[i];
  }
  msg.branch = nullptr;
  SendTo(target, msg);
  return msg.branch;
}
DETIP_NATIVE(sub_82587A28, supportPinataMsg_Send_GetBifBranchFromAnim);

// supportPinataMsg_Send_GetNumFlowerHeads(target, heads, other): 377 to the bif parts; +16 and +20 copied out.
uint32_t supportPinataMsg_Send_GetNumFlowerHeads(avatar::avatarInst_s* target, uint32_t* heads, uint32_t* other) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgGetNumFlowerHeads);
  msg.words[2] = 0;
  msg.routing = kBifRouting;
  msg.words[0] = 0;
  msg.words[1] = 0;
  const uint32_t result = SendTo(target, msg);
  StoreWord(heads, msg.words[0]);
  StoreWord(other, msg.words[1]);
  return result;
}
DETIP_NATIVE(sub_82587AF8, supportPinataMsg_Send_GetNumFlowerHeads);

// supportPinataMsg_Send_Wilt(target, amount): 380 to the bif parts with +16 amount.
uint32_t supportPinataMsg_Send_Wilt(avatar::avatarInst_s* target, float amount) {
  auto msg = NewMsg<supportPinataMsgWilt_s>(kMsgWilt);
  msg.amount = amount;
  msg.routing = kBifRouting;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82587B80, supportPinataMsg_Send_Wilt);

// supportPinataMsg_Send_Die(target, cause, delay): 381 to the bif parts with +16 cause and +20 delay.
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* target, uint32_t cause, float delay) {
  auto msg = NewMsg<supportPinataMsgDie_s>(kMsgDie);
  msg.delay = delay;
  msg.cause = cause;
  msg.routing = kBifRouting;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82587BF0, supportPinataMsg_Send_Die);

// supportPinataMsg_Send_Catalyst(target, catalyst, a, scene, stage): 398 to the bif parts with +16 to +28 the catalyst,
// a, the scene and the stage; the answer in +32.
uint32_t supportPinataMsg_Send_Catalyst(avatar::avatarInst_s* target, uint32_t catalyst, uint32_t a, app::appScene_s* scene, int32_t stage) {
  auto msg = NewMsg<supportPinataMsgCatalyst_s>(kMsgCatalyst);
  msg.a = a;
  msg.routing = kBifRouting;
  msg.catalyst = catalyst;
  msg.scene = scene;
  msg.stage = stage;
  msg.answer = 0;
  SendTo(target, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_82587C70, supportPinataMsg_Send_Catalyst);

// supportPinataMsg_Send_GetWaterMeter(target): 395 with +4 cleared; the meter in +4.
bif::bifWatermeter_s* supportPinataMsg_Send_GetWaterMeter(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgPointer_s>(kMsgGetWaterMeter);
  msg.pointer = nullptr;
  SendTo(target, msg);
  return static_cast<bif::bifWatermeter_s*>(msg.pointer.get());
}
DETIP_NATIVE(sub_82587CF0, supportPinataMsg_Send_GetWaterMeter);

// supportPinataMsg_Send_GetBifSpecAid(target, aid): 397; the spec's assetId_s at +8 copied out to aid (nothing when aid
// is the message's own).
void supportPinataMsg_Send_GetBifSpecAid(avatar::avatarInst_s* target, uint8_t* aid) {
  auto msg = NewMsg<supportPinataMsgGetBifSpecAid_s>(kMsgGetBifSpecAid);
  SendTo(target, msg);
  if (aid == msg.aid) {
    return;
  }
  for (uint32_t i = 0; i < obj::kAidSize; ++i) {
    aid[i] = msg.aid[i];
  }
}
DETIP_NATIVE(sub_82587D48, supportPinataMsg_Send_GetBifSpecAid);

// supportPinataMsg_Send_AddToOwnersValue(target, value): 405 with +4 value.
uint32_t supportPinataMsg_Send_AddToOwnersValue(avatar::avatarInst_s* target, int32_t value) {
  return SendWord(target, kMsgAddToOwnersValue, static_cast<uint32_t>(value));
}
DETIP_NATIVE(sub_82587DF8, supportPinataMsg_Send_AddToOwnersValue);

// supportPinataMsg_Send_NotifyOwnerToExposePerchPath(target, uid): 406 with +4 the path's uid and +8 1.
uint32_t supportPinataMsg_Send_NotifyOwnerToExposePerchPath(avatar::avatarInst_s* target, int32_t uid) {
  auto msg = NewMsg<supportPinataMsgNotifyOwnerToExposePerchPath_s>(kMsgNotifyOwnerToExposePerchPath);
  msg.uid = uid;
  msg.expose = 1;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82587E58, supportPinataMsg_Send_NotifyOwnerToExposePerchPath);

// supportPinataMsg_Send_GetNumWantedSeeds(target, wanted, other): 409; +4 and +8 copied out.
uint32_t supportPinataMsg_Send_GetNumWantedSeeds(avatar::avatarInst_s* target, int32_t* wanted, int32_t* other) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgGetNumWantedSeeds);
  msg.first = 0;
  msg.second = 0;
  const uint32_t result = SendTo(target, msg);
  StoreWord(wanted, static_cast<int32_t>(msg.first));
  StoreWord(other, static_cast<int32_t>(msg.second));
  return result;
}
DETIP_NATIVE(sub_82587EC0, supportPinataMsg_Send_GetNumWantedSeeds);

// supportPinataMsg_Send_GetNumProdPoints(target, points, other): 412 to the bif parts; +16 and +20 copied out.
uint32_t supportPinataMsg_Send_GetNumProdPoints(avatar::avatarInst_s* target, uint32_t* points, uint32_t* other) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgGetNumProdPoints);
  msg.routing = kBifRouting;
  msg.words[0] = 0;
  msg.words[1] = 0;
  const uint32_t result = SendTo(target, msg);
  StoreWord(points, msg.words[0]);
  StoreWord(other, msg.words[1]);
  return result;
}
DETIP_NATIVE(sub_82587F30, supportPinataMsg_Send_GetNumProdPoints);

// supportPinataMsg_Send_IsPastGrowthSpurt(target, value): 413 with +4 value.
uint32_t supportPinataMsg_Send_IsPastGrowthSpurt(avatar::avatarInst_s* target, uint32_t value) {
  return SendWord(target, kMsgIsPastGrowthSpurt, value);
}
DETIP_NATIVE(sub_82587FB8, supportPinataMsg_Send_IsPastGrowthSpurt);

// supportPinataMsg_Send_SetAnimDuration(target, duration, anim): 416 to the bif parts with +16 duration, +20 anim.
uint32_t supportPinataMsg_Send_SetAnimDuration(avatar::avatarInst_s* target, float duration, uint32_t anim) {
  auto msg = NewMsg<supportPinataMsgSetAnimDuration_s>(kMsgSetAnimDuration);
  msg.duration = duration;
  msg.anim = anim;
  msg.routing = kBifRouting;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82588018, supportPinataMsg_Send_SetAnimDuration);

// supportPinataMsg_Send_WaterMeterInDangerLevels(target, value): 417 to the bif parts with +16 value.
uint32_t supportPinataMsg_Send_WaterMeterInDangerLevels(avatar::avatarInst_s* target, uint32_t value) {
  return SendBifWord(target, kMsgWaterMeterInDangerLevels, value);
}
DETIP_NATIVE(sub_82588098, supportPinataMsg_Send_WaterMeterInDangerLevels);

// supportPinataMsg_Send_BifGetSafeApproachDistance(target): 425 with +4 0.0; the distance in +4.
float supportPinataMsg_Send_BifGetSafeApproachDistance(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgBifGetSafeApproachDistance);
  msg.value = 0.0f;
  SendTo(target, msg);
  return msg.value;
}
DETIP_NATIVE(sub_82588108, supportPinataMsg_Send_BifGetSafeApproachDistance);

// supportPinataMsg_Send_KnockProduceOff(target, a, b): 422 to the bif parts with +16 a, +20 b.
uint32_t supportPinataMsg_Send_KnockProduceOff(avatar::avatarInst_s* target, uint32_t a, uint32_t b) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgKnockProduceOff);
  msg.words[0] = a;
  msg.words[1] = b;
  msg.routing = kBifRouting;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82588168, supportPinataMsg_Send_KnockProduceOff);

// supportPinataMsg_Send_SetProduceWillFallNext(parent, produce): 424 to the bif parts with +16 produce.
uint32_t supportPinataMsg_Send_SetProduceWillFallNext(avatar::avatarInst_s* parent, scene::scenePinataFoodSource_s* produce) {
  auto msg = NewMsg<supportPinataMsgSetProduceWillFallNext_s>(kMsgSetProduceWillFallNext);
  msg.produce = produce;
  msg.routing = kBifRouting;
  return SendTo(parent, msg);
}
DETIP_NATIVE(sub_825881C8, supportPinataMsg_Send_SetProduceWillFallNext);

// supportPinataMsg_Send_GetBifPartByUid(target, uid): 428 to the bif parts with +16 uid; the part in +20.
bif::bifPartInst_s* supportPinataMsg_Send_GetBifPartByUid(avatar::avatarInst_s* target, uint32_t uid) {
  auto msg = NewMsg<supportPinataMsgGetBifPartByUid_s>(kMsgGetBifPartByUid);
  msg.uid = static_cast<int32_t>(uid);
  msg.routing = kBifRouting;
  msg.part = nullptr;
  SendTo(target, msg);
  return msg.part;
}
DETIP_NATIVE(sub_82588238, supportPinataMsg_Send_GetBifPartByUid);

// supportPinataMsg_Send_SetFullyGrown(target, value): 429 to the bif parts with +16 value.
uint32_t supportPinataMsg_Send_SetFullyGrown(avatar::avatarInst_s* target, uint32_t value) {
  return SendBifWord(target, kMsgSetFullyGrown, value);
}
DETIP_NATIVE(sub_825882B8, supportPinataMsg_Send_SetFullyGrown);

// supportPinataMsg_Send_PauseProduce(item, pause): 435 to the bif parts with +16 pause.
uint32_t supportPinataMsg_Send_PauseProduce(obj::objInst_s* item, uint32_t pause) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgPauseProduce);
  msg.words[0] = pause;
  msg.routing = kBifRouting;
  return SendTo(item, msg);
}
DETIP_NATIVE(sub_82588328, supportPinataMsg_Send_PauseProduce);

// supportPinataMsg_Send_ReversingGrowth(manager): 437 to the bif parts with +16 1.
uint32_t supportPinataMsg_Send_ReversingGrowth(obj::objInst_s* manager) {
  auto msg = NewMsg<supportPinataMsgBif_s>(kMsgReversingGrowth);
  msg.routing = kBifRouting;
  msg.words[0] = 1;
  return SendTo(manager, msg);
}
DETIP_NATIVE(sub_82588398, supportPinataMsg_Send_ReversingGrowth);

// supportPinataMsg_Send_WaterFromRemote(target, amount, a, b, flag, cursor): 439 with +4 amount, +8 a, +12 b, the byte
// +16 flag and +20 cursor.
uint32_t supportPinataMsg_Send_WaterFromRemote(avatar::avatarInst_s* target, float amount, uint32_t a, uint32_t b, uint32_t flag, cursor::cursorInst_s* cursor) {
  auto msg = NewMsg<supportPinataMsgWaterFromRemote_s>(kMsgWaterFromRemote);
  msg.amount = amount;
  msg.a = a;
  msg.b = b;
  msg.flag = static_cast<uint8_t>(flag);
  msg.cursor = cursor;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82588400, supportPinataMsg_Send_WaterFromRemote);

// supportPinataMsg_Send_SetAge(target, age): 256 with +4 age.
uint32_t supportPinataMsg_Send_SetAge(avatar::avatarInst_s* target, float age) {
  return SendFloat(target, kMsgSetAge, age);
}
DETIP_NATIVE(sub_82588470, supportPinataMsg_Send_SetAge);

// supportPinataMsg_Send_GetAge(target): 255 with +4 1.0; the age in +4.
float supportPinataMsg_Send_GetAge(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgGetAge);
  msg.value = 1.0f;
  SendTo(target, msg);
  return msg.value;
}
DETIP_NATIVE(sub_825884D0, supportPinataMsg_Send_GetAge);

// supportPinataMsg_Send_WasTamedFromPest(target, out): 564 with +8 1; the answer in +4, +8 copied out.
uint32_t supportPinataMsg_Send_WasTamedFromPest(avatar::avatarInst_s* target, uint32_t* out) {
  auto msg = NewMsg<supportPinataMsgWasTamedFromPest_s>(kMsgWasTamedFromPest);
  msg.tamed = 0;
  msg.value = 1;
  SendTo(target, msg);
  StoreWord(out, msg.value);
  return msg.tamed;
}
DETIP_NATIVE(sub_82588530, supportPinataMsg_Send_WasTamedFromPest);

// supportPinataMsg_Send_SetOwner(target, owner): 260 with +4 owner.
uint32_t supportPinataMsg_Send_SetOwner(avatar::avatarInst_s* target, int32_t owner) {
  return SendWord(target, kMsgSetOwner, static_cast<uint32_t>(owner));
}
DETIP_NATIVE(sub_825885B0, supportPinataMsg_Send_SetOwner);

// supportPinataMsg_Send_GetOwner(target): 259; the owner in +4.
int32_t supportPinataMsg_Send_GetOwner(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAnswer(target, kMsgGetOwner));
}
DETIP_NATIVE(sub_82588610, supportPinataMsg_Send_GetOwner);

// supportPinataMsg_Send_StartHarvesting(target, harvester): 344 with +4 harvester and the half word +8 19.
uint32_t supportPinataMsg_Send_StartHarvesting(avatar::avatarInst_s* target, avatar::avatarInst_s* harvester) {
  auto msg = NewMsg<supportPinataMsgStartHarvesting_s>(kMsgStartHarvesting);
  msg.harvester = harvester;
  msg.kind = 19;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82588660, supportPinataMsg_Send_StartHarvesting);

// supportPinataMsg_Send_Water(target, pos, unused, kind, player): 264 with the position at +4, +16 1.0, +20 kind, +24
// the player and +28 0.
uint32_t supportPinataMsg_Send_Water(avatar::avatarInst_s* target, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused, uint32_t kind, player::playerInst_s* player) {
  auto msg = NewMsg<supportPinataMsgWater_s>(kMsgWater);
  msg.kind = kind;
  msg.player = player;
  msg.cursor = nullptr;
  msg.pos = *pos;
  msg.amount = 1.0f;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_825886C8, supportPinataMsg_Send_Water);

// supportPinataMsg_Send_GetFoodSource(target): 269; the source in +4.
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgGetFoodSource_s>(kMsgGetFoodSource);
  SendTo(target, msg);
  return msg.source;
}
DETIP_NATIVE(sub_82588748, supportPinataMsg_Send_GetFoodSource);

// supportPinataMsg_Send_SetHealth(target, health, a, b): 457 with +4 health, +8 a, +12 0 and +16 b.
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* target, float health, uint32_t a, uint32_t b) {
  if (cheats::cheatsImmuneRefusesHealth(target, health)) {  // native only: the cheat Immune Pinatas (game/cheats)
    return 0;
  }
  auto msg = NewMsg<supportPinataMsgSetHealth_s>(kMsgSetHealth);
  msg.health = health;
  msg.a = a;
  msg.unknown_0C = 0;
  msg.b = b;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82588798, supportPinataMsg_Send_SetHealth);

// supportPinataMsg_Send_SetResident(actor, resident, value): 476 with +4 resident and +8 value; a local actor in a
// scene then tells the other boxes (pinataactorNetSyncSendResidency).
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* actor, uint32_t resident, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgSetResident);
  msg.first = resident;
  msg.second = value;
  SendTo(actor, msg);
  if (actor->scene != nullptr && obj::IsLocal(avatar::AsObj(actor))) {
    pinataactor::pinataactorNetSyncSendResidency(actor, resident);
  }
}
DETIP_NATIVE(sub_82588800, supportPinataMsg_Send_SetResident);

// supportPinataMsg_Send_SetVisited(target): 478 with +4 1.
uint32_t supportPinataMsg_Send_SetVisited(avatar::avatarInst_s* target) {
  return SendWord(target, kMsgSetVisited, 1);
}
DETIP_NATIVE(sub_82588880, supportPinataMsg_Send_SetVisited);

// supportPinataMsg_Send_TurnOn(target): 270.
uint32_t supportPinataMsg_Send_TurnOn(avatar::avatarInst_s* target) {
  return SendPlain(target, kMsgTurnOn);
}
DETIP_NATIVE(sub_825888D8, supportPinataMsg_Send_TurnOn);

// supportPinataMsg_Send_TurnOff(target): 271.
uint32_t supportPinataMsg_Send_TurnOff(avatar::avatarInst_s* target) {
  return SendPlain(target, kMsgTurnOff);
}
DETIP_NATIVE(sub_82588928, supportPinataMsg_Send_TurnOff);

// supportPinataMsg_Send_GetTurnedOn(target): 272; the answer in +4. A prop also answers the range it reaches in +8, which
// nobody asks for here but needs its room.
uint32_t supportPinataMsg_Send_GetTurnedOn(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgGetTurnedOn);
  SendTo(target, msg);
  return msg.first;
}
DETIP_NATIVE(sub_82588978, supportPinataMsg_Send_GetTurnedOn);

// supportPinataMsg_Send_Open(target, value): 265 with +4 value. A home and a house block mark it taken in +8.
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* target, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgOpen);
  msg.first = value;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_825889D0, supportPinataMsg_Send_Open);

// supportPinataMsg_Send_Close(target): 267.
uint32_t supportPinataMsg_Send_Close(avatar::avatarInst_s* target) {
  return SendPlain(target, kMsgClose);
}
DETIP_NATIVE(sub_82588A30, supportPinataMsg_Send_Close);

// supportPinataMsg_Send_GetIsOpen(target, out): 266; the answer in +4, +12 copied out.
int32_t supportPinataMsg_Send_GetIsOpen(avatar::avatarInst_s* target, uint32_t* out) {
  auto msg = NewMsg<supportPinataMsgGetIsOpen_s>(kMsgGetIsOpen);
  SendTo(target, msg);
  StoreWord(out, msg.value);
  return static_cast<int32_t>(msg.open);
}
DETIP_NATIVE(sub_82588A80, supportPinataMsg_Send_GetIsOpen);

// supportPinataMsg_Send_CanBePlaced(target, scene, first, second, notify, blockers, ignore, budgetChecked): 479 with the
// scene and the rest from +20 on; the answer in +8, +12 copied out to first and +16 to second.
uint32_t supportPinataMsg_Send_CanBePlaced(avatar::avatarInst_s* target, app::appScene_s* scene, uint32_t* first, uint32_t* second, uint32_t notify, ds::dsList2_s* blockers, const ds::dsList2_s* ignore, uint32_t budgetChecked) {
  auto msg = NewMsg<supportPinataMsgCanBePlaced_s>(kMsgCanBePlaced);
  msg.scene = scene;
  msg.notify = notify;
  msg.placeable = 1;
  msg.first = 1;
  msg.decided = 0;
  msg.second = 0;
  msg.blockers = blockers;
  msg.ignore = ignore;
  msg.budgetChecked = budgetChecked;
  SendTo(target, msg);
  StoreWord(first, msg.first);
  StoreWord(second, msg.second);
  return msg.placeable;
}
DETIP_NATIVE(sub_82588AF0, supportPinataMsg_Send_CanBePlaced);

// supportPinataMsg_Send_AbilityQuery(target, ability, a, player): 292 with +4 ability, +16 a and +20 the player; the
// answer in +8.
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* target, uint32_t ability, uint32_t a, player::playerInst_s* player) {
  auto msg = NewMsg<supportPinataMsgAbilityQuery_s>(kMsgAbilityQuery);
  msg.ability = ability;
  msg.answered = 0;
  msg.a = a;
  msg.player = player;
  SendTo(target, msg);
  return static_cast<int32_t>(msg.answer);
}
DETIP_NATIVE(sub_82588B98, supportPinataMsg_Send_AbilityQuery);

// supportPinataMsg_Send_AbilityModify(target, ability, state): 293 with +4 the target, +8 ability and +12 state; once
// the target takes it (+16 set), both players' cursors and the XUI scenes see it too. Returns +16.
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state) {
  auto msg = NewMsg<supportPinataMsgAbilityModify_s>(kMsgAbilityModify);
  msg.target = target;
  msg.ability = ability;
  msg.taken = 0;
  msg.state = state;
  SendTo(target, msg);
  if (msg.taken == 0) {
    return 0;
  }
  app::appScene_s* const scene = target->scene;
  if (scene != nullptr) {
    if (cursor::cursorInst_s* cursor = SceneCursor(scene, false); cursor != nullptr) {
      SendTo(cursor, msg);
    }
    if (cursor::cursorInst_s* cursor = SceneCursor(scene, true); cursor != nullptr) {
      SendTo(cursor, msg);
    }
  }
  SendToUi(&msg.head);
  return msg.taken;
}
DETIP_NATIVE(sub_82588BF8, supportPinataMsg_Send_AbilityModify);

namespace {

// What the action senders share once the target answered: unless told not to (`targetOnly`) or the answer is in, the
// acting player's cursor and then the XUI scenes get their turn while +12 stays 0. Returns +12.
uint32_t SendActionOn(supportPinataMsgAction_s& msg, avatar::avatarInst_s* target, uint32_t targetOnly, uint32_t secondPlayer) {
  if (targetOnly != 0 || msg.answer != 0) {
    return msg.answer;
  }
  if (cursor::cursorInst_s* cursor = SceneCursor(target->scene, secondPlayer != 0); cursor != nullptr) {
    SendTo(cursor, msg);
    if (msg.answer != 0) {
      return msg.answer;
    }
  }
  SendToUi(&msg.head);
  return msg.answer;
}

}  // namespace

// supportPinataMsg_Send_ActionPreExecute(target, action, targetOnly, flag, secondPlayer): 294 with +4 action, the byte
// +16 flag and +20 secondPlayer (the action's +12 cleared); the answer in +12.
uint32_t supportPinataMsg_Send_ActionPreExecute(avatar::avatarInst_s* target, supportPinataActionExec_s* action, uint32_t targetOnly, uint32_t flag, uint32_t secondPlayer) {
  auto msg = NewMsg<supportPinataMsgAction_s>(kMsgActionPreExecute);
  msg.action = action;
  msg.flag = static_cast<uint8_t>(flag);
  action->unknown_0C = 0;
  msg.secondPlayer = secondPlayer;
  msg.answer = 0;
  SendTo(target, msg);
  return SendActionOn(msg, target, targetOnly, secondPlayer);
}
DETIP_NATIVE(sub_82588CD0, supportPinataMsg_Send_ActionPreExecute);

// meSendActionExecuteMessageWithTrigger(target, action, trigger, targetOnly, flag, secondPlayer): 295 with +4 action,
// +8 trigger, the byte +16 flag and +20 secondPlayer (the action's +12 cleared); the answer in +12.
uint32_t meSendActionExecuteMessageWithTrigger(avatar::avatarInst_s* target, supportPinataActionExec_s* action, avatar::avatarInst_s* trigger, uint32_t targetOnly, uint32_t flag, uint32_t secondPlayer) {
  auto msg = NewMsg<supportPinataMsgAction_s>(kMsgActionExecute);
  msg.action = action;
  msg.trigger = trigger;
  action->unknown_0C = 0;
  msg.answer = 0;
  msg.flag = static_cast<uint8_t>(flag);
  msg.secondPlayer = secondPlayer;
  SendTo(target, msg);
  return SendActionOn(msg, target, targetOnly, secondPlayer);
}
DETIP_NATIVE(sub_82588DB0, meSendActionExecuteMessageWithTrigger);

// supportPinataMsg_Send_ActionCancelled(target, action, trigger, targetOnly, secondPlayer): 298 with +4 action, +8
// trigger and +20 secondPlayer (the action's +12 cleared); the answer in +12.
uint32_t supportPinataMsg_Send_ActionCancelled(avatar::avatarInst_s* target, supportPinataActionExec_s* action, avatar::avatarInst_s* trigger, uint32_t targetOnly, uint32_t secondPlayer) {
  auto msg = NewMsg<supportPinataMsgAction_s>(kMsgActionCancelled);
  msg.action = action;
  msg.trigger = trigger;
  action->unknown_0C = 0;
  msg.answer = 0;
  msg.secondPlayer = secondPlayer;
  SendTo(target, msg);
  return SendActionOn(msg, target, targetOnly, secondPlayer);
}
DETIP_NATIVE(sub_82588EB8, supportPinataMsg_Send_ActionCancelled);

// supportPinataMsg_Send_ActionQuery(target, group, slot, action): 296 with +4 to +12 group, slot and the action; the
// answer in +16.
int32_t supportPinataMsg_Send_ActionQuery(avatar::avatarInst_s* target, uint32_t group, uint32_t slot, uint32_t* action) {
  auto msg = NewMsg<supportPinataMsgActionQuery_s>(kMsgActionQuery);
  msg.group = group;
  msg.slot = slot;
  msg.action = action;
  msg.answer = 0;
  SendTo(target, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_82588FB8, supportPinataMsg_Send_ActionQuery);

// supportPinataMsg_Send_ActionModify(target, group, slot, action): 297 with +4 the target, +8 group, +12 slot and +16
// the action; when the target takes it (+20 set, +24 its action in the table) the XUI scenes see it too. Returns +20.
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* target, uint32_t group, uint32_t slot, const uint32_t* action) {
  auto msg = NewMsg<supportPinataMsgActionModify_s>(kMsgActionModify);
  msg.target = target;
  msg.group = group;
  msg.changed = nullptr;
  msg.taken = 0;
  msg.slot = slot;
  msg.action = action;
  SendTo(target, msg);
  if (msg.taken == 0) {
    return 0;
  }
  SendToUi(&msg.head);
  return msg.taken;
}
DETIP_NATIVE(sub_82589018, supportPinataMsg_Send_ActionModify);

// supportPinataMsg_Send_CursorHasNewTargetEx(cursor, target, previous, interfaceId, sceneType): 301 with them and the
// cursor's remote word; a local cursor shows the XUI scenes first.
uint32_t supportPinataMsg_Send_CursorHasNewTargetEx(cursor::cursorInst_s* cursor, avatar::avatarInst_s* target, avatar::avatarInst_s* previous, uint32_t interfaceId, uint32_t sceneType) {
  auto msg = NewMsg<supportPinataMsgCursorHasNewTarget_s>(kMsgCursorHasNewTargetEx);
  const int32_t remote = cursor::cursorInstGetRemote(cursor);
  msg.target = target;
  msg.previous = previous;
  msg.interfaceId = interfaceId;
  msg.unknown_10 = 0;
  msg.sceneType = sceneType;
  msg.remote = static_cast<uint32_t>(remote);
  if (obj::IsLocal(reinterpret_cast<obj::objInst_s*>(cursor))) {
    SendToUi(&msg.head);
  }
  return SendTo(cursor, msg);
}
DETIP_NATIVE(sub_82589098, supportPinataMsg_Send_CursorHasNewTargetEx);

// supportPinataMsg_Send_CursorHotSwapTool(scene, tool, secondPlayer): 302 with +4 tool and +8 60 to the player's
// cursor; the answer in +12, 0 without a cursor.
uint32_t supportPinataMsg_Send_CursorHotSwapTool(app::appScene_s* scene, uint32_t tool, uint32_t secondPlayer) {
  auto msg = NewMsg<supportPinataMsgCursorHotSwapTool_s>(kMsgCursorHotSwapTool);
  msg.tool = tool;
  msg.level = 60;
  msg.answer = 0;
  cursor::cursorInst_s* const cursor = SceneCursor(scene, secondPlayer != 0);
  if (cursor == nullptr) {
    return 0;
  }
  SendTo(cursor, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_82589128, supportPinataMsg_Send_CursorHotSwapTool);

// supportPinataMsg_Send_CursorHotSwapToolLevel(scene, tool, level): 302 with +4 tool and +8 level to the first
// player's cursor; the answer in +12, 0 without a cursor.
uint32_t supportPinataMsg_Send_CursorHotSwapToolLevel(app::appScene_s* scene, uint32_t tool, uint32_t level) {
  auto msg = NewMsg<supportPinataMsgCursorHotSwapTool_s>(kMsgCursorHotSwapTool);
  msg.tool = tool;
  msg.answer = 0;
  msg.level = level;
  cursor::cursorInst_s* const cursor = SceneCursor(scene, false);
  if (cursor == nullptr) {
    return 0;
  }
  SendTo(cursor, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_825891D8, supportPinataMsg_Send_CursorHotSwapToolLevel);

// supportPinataMsg_Send_CursorSelect(target, selected, cursor): 300 with +4 selected and +8 the cursor.
uint32_t supportPinataMsg_Send_CursorSelect(obj::objInst_s* target, uint32_t selected, cursor::cursorInst_s* cursor) {
  auto msg = NewMsg<supportPinataMsgCursorSelect_s>(kMsgCursorSelect);
  msg.selected = selected;
  msg.cursor = cursor;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589260, supportPinataMsg_Send_CursorSelect);

// supportPinataMsg_Send_CursorTarget(scene, target, cursor, shown, flag): 299 with +4 shown, +8 the cursor, the byte +12
// flag and +16 the scene's app scene id (29 without one).
uint32_t supportPinataMsg_Send_CursorTarget(app::appScene_s* scene, obj::objInst_s* target, cursor::cursorInst_s* cursor, uint32_t shown, uint32_t flag) {
  auto msg = NewMsg<supportPinataMsgCursorTarget_s>(kMsgCursorTarget);
  msg.cursor = cursor;
  msg.shown = shown;
  msg.flag = static_cast<uint8_t>(flag);
  msg.sceneId = SceneIdOf(scene, kSceneIdNone);
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_825892B0, supportPinataMsg_Send_CursorTarget);

namespace {

// The cursor tool messages: +4 tool and +8 value to the scene's cursor `which` (cursorMainGetCursor), then to the XUI
// scenes.
uint32_t SendToCursorTool(app::appScene_s* scene, uint32_t which, uint32_t id, uint32_t tool, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(id);
  msg.first = tool;
  msg.second = value;
  cursor::cursorMain_s* const cursors = scene != nullptr ? reinterpret_cast<cursor::cursorMain_s*>(&scene->game->cursorTargets) : nullptr;
  if (cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(which)); cursor != nullptr) {
    SendTo(cursor, msg);
  }
  return SendToUi(&msg.head);
}

}  // namespace

// supportPinataMsg_Send_CursorSetToolConfiscated(scene, which, tool, value): 306.
uint32_t supportPinataMsg_Send_CursorSetToolConfiscated(app::appScene_s* scene, uint32_t which, uint32_t tool, uint32_t value) {
  return SendToCursorTool(scene, which, kMsgCursorSetToolConfiscated, tool, value);
}
DETIP_NATIVE(sub_82589348, supportPinataMsg_Send_CursorSetToolConfiscated);

// supportPinataMsg_Send_CursorSetToolDownGraded(scene, which, tool, value): 307.
uint32_t supportPinataMsg_Send_CursorSetToolDownGraded(app::appScene_s* scene, uint32_t which, uint32_t tool, uint32_t value) {
  return SendToCursorTool(scene, which, kMsgCursorSetToolDownGraded, tool, value);
}
DETIP_NATIVE(sub_825893C8, supportPinataMsg_Send_CursorSetToolDownGraded);

// supportPinataMsg_Send_CursorItemMenuHasClosed(item, menu): 308 with +4 item and +8 menu to the drawn scene's first
// cursor, or the top most garden's when the drawn scene has none.
void supportPinataMsg_Send_CursorItemMenuHasClosed(avatar::avatarInst_s* item, uint32_t menu) {
  auto msg = NewMsg<supportPinataMsgCursorItemMenuHasClosed_s>(kMsgCursorItemMenuHasClosed);
  msg.item = item;
  msg.menu = menu;
  cursor::cursorInst_s* cursor = SceneCursor(app::appSceneGetReallyActiveScene(), false);
  if (cursor == nullptr) {
    cursor = SceneCursor(garden::gardenMainGetTopMostGardenScene(), false);
  }
  if (cursor != nullptr) {
    SendTo(cursor, msg);
  }
}
DETIP_NATIVE(sub_82589448, supportPinataMsg_Send_CursorItemMenuHasClosed);

// supportPinataMsg_Send_CursorRefreshBagDisplay(): 312 to the drawn scene's first cursor, when there is one.
void supportPinataMsg_Send_CursorRefreshBagDisplay() {
  cursor::cursorInst_s* const cursor = SceneCursor(app::appSceneGetReallyActiveScene(), false);
  if (cursor == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgCursorRefreshBagDisplay);
  SendTo(cursor, msg);
}
DETIP_NATIVE(sub_82589508, supportPinataMsg_Send_CursorRefreshBagDisplay);

// supportPinataMsg_Send_CursorToolStopTasks(first, second): 313 to the drawn scene's first player's cursor when `first`
// is set and its second player's when `second` is.
void supportPinataMsg_Send_CursorToolStopTasks(uint32_t first, uint32_t second) {
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgCursorToolStopTasks);
  if (first != 0) {
    if (cursor::cursorInst_s* cursor = SceneCursor(app::appSceneGetReallyActiveScene(), false); cursor != nullptr) {
      SendTo(cursor, msg);
    }
  }
  if (second != 0) {
    if (cursor::cursorInst_s* cursor = SceneCursor(app::appSceneGetReallyActiveScene(), true); cursor != nullptr) {
      SendTo(cursor, msg);
    }
  }
}
DETIP_NATIVE(sub_82589590, supportPinataMsg_Send_CursorToolStopTasks);

// supportPinataMsg_Send_CreatedByTransmute(target, tag): 637 with +4 the tag it was made from.
uint32_t supportPinataMsg_Send_CreatedByTransmute(avatar::avatarInst_s* target, int32_t tag) {
  return SendWord(target, kMsgCreatedByTransmute, static_cast<uint32_t>(tag));
}
DETIP_NATIVE(sub_82589678, supportPinataMsg_Send_CreatedByTransmute);

// supportPinataMsg_Send_SetSubjectOfSpecialAbility(target, subject): 639 with +4 subject.
uint32_t supportPinataMsg_Send_SetSubjectOfSpecialAbility(avatar::avatarInst_s* target, uint32_t subject) {
  return SendWord(target, kMsgSetSubjectOfSpecialAbility, subject);
}
DETIP_NATIVE(sub_825896D8, supportPinataMsg_Send_SetSubjectOfSpecialAbility);

// supportPinataMsg_Send_DirectedTowardsAvatar(target, avatar, flag): 515 with +4 the target, +8 avatar, its position
// at +12, +24 6 (towards an avatar) and the byte +28 flag.
uint32_t supportPinataMsg_Send_DirectedTowardsAvatar(avatar::avatarInst_s* target, avatar::avatarInst_s* avatar, uint32_t flag) {
  auto msg = NewMsg<supportPinataMsgDirected_s>(kMsgDirectedTowards);
  msg.avatar = avatar;
  avatar::avatarPosGet(avatar, &msg.pos);
  msg.target = target;
  msg.flag = static_cast<uint8_t>(flag);
  msg.kind = 6;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589738, supportPinataMsg_Send_DirectedTowardsAvatar);

// supportPinataMsg_Send_DirectedTowardsPosition(target, pos, flag): 515 with +4 the target, no avatar, the position at
// +12, +24 5 (towards a position) and the byte +28 flag.
uint32_t supportPinataMsg_Send_DirectedTowardsPosition(avatar::avatarInst_s* target, const ml::mlVec* pos, uint32_t flag) {
  auto msg = NewMsg<supportPinataMsgDirected_s>(kMsgDirectedTowards);
  msg.target = target;
  msg.pos = *pos;
  msg.kind = 5;
  msg.flag = static_cast<uint8_t>(flag);
  msg.avatar = nullptr;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_825897A0, supportPinataMsg_Send_DirectedTowardsPosition);

// supportPinataMsg_Send_SetScared(target, pos, source, kind, amount): 490 with the position at +4 (the target's own
// without one), +16 source, +20 kind and +24 amount.
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* target, const ml::mlVec* pos, avatar::avatarInst_s* source, uint32_t kind, float amount) {
  auto msg = NewMsg<supportPinataMsgScared_s>(kMsgSetScared);
  if (pos != nullptr) {
    msg.pos = *pos;
  } else {
    avatar::avatarPosGet(target, &msg.pos);
  }
  msg.amount = amount;
  msg.kind = kind;
  msg.source = source;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589818, supportPinataMsg_Send_SetScared);

// supportPinataMsg_Send_GetScared(target, pos): 489; the position at +4 copied out, and whether +20 is above 0.
uint32_t supportPinataMsg_Send_GetScared(avatar::avatarInst_s* target, ml::mlVec* pos) {
  auto msg = NewMsg<supportPinataMsgGetScared_s>(kMsgGetScared);
  SendTo(target, msg);
  if (pos != nullptr) {
    *pos = msg.pos;
  }
  return msg.amount > 0.0f ? 1u : 0u;
}
DETIP_NATIVE(sub_825898A8, supportPinataMsg_Send_GetScared);

// supportPinataMsg_Send_SetBurning(target, pos): 491 with the position at +4 (the target's own without one).
uint32_t supportPinataMsg_Send_SetBurning(avatar::avatarInst_s* target, const ml::mlVec* pos) {
  auto msg = NewMsg<supportPinataMsgSetBurning_s>(kMsgSetBurning);
  if (pos != nullptr) {
    msg.pos = *pos;
  } else {
    avatar::avatarPosGet(target, &msg.pos);
  }
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589940, supportPinataMsg_Send_SetBurning);

namespace {

// A feeling's float answer at +4 copied out, and whether it is above 0.
int32_t FeelingAnswer(float level, float* out) {
  StoreFloat(out, level);
  return level > 0.0f ? 1 : 0;
}

}  // namespace

// supportPinataMsg_Send_SetAngry(target, amount): 445 with +4 amount.
uint32_t supportPinataMsg_Send_SetAngry(avatar::avatarInst_s* target, float amount) {
  return SendFloat(target, kMsgSetAngry, amount);
}
DETIP_NATIVE(sub_825899C8, supportPinataMsg_Send_SetAngry);

// supportPinataMsg_Send_GetAngry(target, out): 446; the anger at +4.
int32_t supportPinataMsg_Send_GetAngry(avatar::avatarInst_s* target, float* out) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgGetAngry);
  SendTo(target, msg);
  return FeelingAnswer(msg.value, out);
}
DETIP_NATIVE(sub_82589A28, supportPinataMsg_Send_GetAngry);

// supportPinataMsg_Send_SetDizzy(target, amount): 443 with +4 amount.
uint32_t supportPinataMsg_Send_SetDizzy(avatar::avatarInst_s* target, float amount) {
  return SendFloat(target, kMsgSetDizzy, amount);
}
DETIP_NATIVE(sub_82589AA8, supportPinataMsg_Send_SetDizzy);

// supportPinataMsg_Send_GetDizzy(target, out): 444 with +8 0; the dizziness at +4.
int32_t supportPinataMsg_Send_GetDizzy(avatar::avatarInst_s* target, float* out) {
  auto msg = NewMsg<supportPinataMsgFloatWord_s>(kMsgGetDizzy);
  msg.word = 0;
  SendTo(target, msg);
  return FeelingAnswer(msg.value, out);
}
DETIP_NATIVE(sub_82589B08, supportPinataMsg_Send_GetDizzy);

// supportPinataMsg_Send_SetCheered(target, amount, source): 449 with +4 amount and +8 source.
uint32_t supportPinataMsg_Send_SetCheered(avatar::avatarInst_s* target, float amount, avatar::avatarInst_s* source) {
  auto msg = NewMsg<supportPinataMsgSetCheered_s>(kMsgSetCheered);
  msg.amount = amount;
  msg.source = source;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589B90, supportPinataMsg_Send_SetCheered);

// supportPinataMsg_Send_GetSick(target, out): 452; the sickness at +4.
int32_t supportPinataMsg_Send_GetSick(avatar::avatarInst_s* target, float* out) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgGetSick);
  SendTo(target, msg);
  return FeelingAnswer(msg.value, out);
}
DETIP_NATIVE(sub_82589C00, supportPinataMsg_Send_GetSick);

// supportPinataMsg_Send_SetWhacked(target, amount): 453 with +4 amount.
uint32_t supportPinataMsg_Send_SetWhacked(avatar::avatarInst_s* target, float amount) {
  return SendFloat(target, kMsgSetWhacked, amount);
}
DETIP_NATIVE(sub_82589C80, supportPinataMsg_Send_SetWhacked);

// supportPinataMsg_Send_SetHeartbroken(target, amount): 566 with +4 amount.
uint32_t supportPinataMsg_Send_SetHeartbroken(avatar::avatarInst_s* target, float amount) {
  return SendFloat(target, kMsgSetHeartbroken, amount);
}
DETIP_NATIVE(sub_82589CE0, supportPinataMsg_Send_SetHeartbroken);

// supportPinataMsg_Send_GetHeartbroken(target): 565; whether +4 is above 0.
int32_t supportPinataMsg_Send_GetHeartbroken(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgGetHeartbroken);
  SendTo(target, msg);
  return msg.value > 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_82589D40, supportPinataMsg_Send_GetHeartbroken);

// supportPinataMsg_Send_CanHunterFetchDragon(target): 570 with +4 0; the answer in +4.
int32_t supportPinataMsg_Send_CanHunterFetchDragon(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAsk(target, kMsgCanHunterFetchDragon, 0));
}
DETIP_NATIVE(sub_82589DA8, supportPinataMsg_Send_CanHunterFetchDragon);

// supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(target, value): 572 with +4 value.
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* target, uint32_t value) {
  return SendWord(target, kMsgSetIsUnavailableForInteractionExtra, value);
}
DETIP_NATIVE(sub_82589E00, supportPinataMsg_Send_SetIsUnavailableForInteractionExtra);

// supportPinataMsg_Send_SetXZ(target, pos, rot): 460 with +4 the target, +8 pos (the origin without one) and +12 the
// rotation (null to keep its own).
uint32_t supportPinataMsg_Send_SetXZ(avatar::avatarInst_s* target, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  auto msg = NewMsg<supportPinataMsgSetXZ_s>(kMsgSetXZ);
  msg.target = target;
  msg.pos = pos != nullptr ? pos : &kVecOrigin;
  msg.rot = rot;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_82589E60, supportPinataMsg_Send_SetXZ);

// supportPinataMsg_Send_ProjectileHit(target, projectile, damages, position, normal, strength): 467 with +4 damages,
// +8 the avatar hit, +12 the projectile, +16 and +20 where and along which normal it hit and +24 the strength, to
// everything in the target's scene, its listeners and the XUI scenes.
void supportPinataMsg_Send_ProjectileHit(avatar::avatarInst_s* target, avatar::avatarInst_s* projectile, uint32_t damages, const ml::mlVec* position, const ml::mlVec* normal, uint32_t strength) {
  app::appScene_s* const scene = target->scene;
  auto msg = NewMsg<supportPinataMsgProjectileHit_s>(kMsgProjectileHit);
  msg.damages = damages;
  msg.target = target;
  msg.projectile = projectile;
  msg.strength = strength;
  msg.position = position;
  msg.normal = normal;
  if (scene == nullptr) {
    return;
  }
  scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
  SendToListeners(scene, &msg.head);
  SendToUi(&msg.head);
}
DETIP_NATIVE(sub_82589EC8, supportPinataMsg_Send_ProjectileHit);

// supportPinataMsg_Send_SetFightState(target, state): 469 with +4 state.
uint32_t supportPinataMsg_Send_SetFightState(avatar::avatarInst_s* target, uint32_t state) {
  return SendWord(target, kMsgSetFightState, state);
}
DETIP_NATIVE(sub_82589F68, supportPinataMsg_Send_SetFightState);

// supportPinataMsg_Send_GetFightState(target): 470 with +4 0; the state in +4.
int32_t supportPinataMsg_Send_GetFightState(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAsk(target, kMsgGetFightState, 0));
}
DETIP_NATIVE(sub_82589FC8, supportPinataMsg_Send_GetFightState);

// supportPinataMsg_Send_AdjustAttackProb(target, amount): 472 with +4 amount.
uint32_t supportPinataMsg_Send_AdjustAttackProb(avatar::avatarInst_s* target, float amount) {
  return SendFloat(target, kMsgAdjustAttackProb, amount);
}
DETIP_NATIVE(sub_8258A020, supportPinataMsg_Send_AdjustAttackProb);

// supportPinataMsg_Send_Impact(target, from, pos, unused, c, d, flag, cursor): 455 with +4 from, +8 pos, +16 c, +24 d, the
// byte +28 flag and +32 cursor (+12 and +20 cleared).
uint32_t supportPinataMsg_Send_Impact(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused, uint32_t c, uint32_t d, uint32_t flag, cursor::cursorInst_s* cursor) {
  auto msg = NewMsg<supportPinataMsgImpact_s>(kMsgImpact);
  msg.from = from;
  msg.pos = pos;
  msg.part = nullptr;
  msg.unknown_14 = 0;
  msg.c = c;
  msg.d = d;
  msg.flag = static_cast<uint8_t>(flag);
  msg.cursor = cursor;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_8258A080, supportPinataMsg_Send_Impact);

// supportPinataMsg_Send_ImpactInstantDestruction(target, from, pos): 456 with +4 from, +8 pos and +16 8.
uint32_t supportPinataMsg_Send_ImpactInstantDestruction(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos) {
  auto msg = NewMsg<supportPinataMsgImpactInstantDestruction_s>(kMsgImpactInstantDestruction);
  msg.from = from;
  msg.pos = pos;
  msg.dir = nullptr;
  msg.kind = 8;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_8258A0F8, supportPinataMsg_Send_ImpactInstantDestruction);

// supportPinataMsg_Send_IsActorMyChild(target, actor): 494 with +4 actor; the answer in +8.
int32_t supportPinataMsg_Send_IsActorMyChild(avatar::avatarInst_s* target, avatar::avatarInst_s* actor) {
  auto msg = NewMsg<supportPinataMsgIsActorMyChild_s>(kMsgIsActorMyChild);
  msg.actor = actor;
  msg.answer = 0;
  SendTo(target, msg);
  return static_cast<int32_t>(msg.answer);
}
DETIP_NATIVE(sub_8258A158, supportPinataMsg_Send_IsActorMyChild);

namespace {

// The first avatar of the scene's avatar list from `link` on that is not to be deleted (its delete link's first word
// clear), or null.
avatar::avatarInst_s* FirstValued(ds::dsLinkedListNode_s* link) {
  while (link != nullptr) {
    auto* const avatar = reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(avatar::avatarInst_s, avatarListNode));
    if (avatar->deleteListNode.prevPtr == nullptr) {
      return avatar;
    }
    link = link->nextPtr;
  }
  return nullptr;
}

}  // namespace

// supportPinataMsg_Send_CalculateValue(object, a, b): the value of one object, or with none the garden's (the sum over
// its scene's avatars that are not being deleted, cached per scene tick when a and b are 0). The front end's garden has
// no value.
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* object, uint32_t a, uint32_t b) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (object == nullptr && garden == nullptr) {
    return 0;
  }
  app::appScene_s* const scene = object != nullptr ? object->scene.get() : garden::gardenMainGetScene(garden);
  if (scene != nullptr && gl::glStringCompare(scene->sceneName, kFrontendGardenName) == 0) {
    return 0;
  }
  if (object != nullptr) {
    return supportPinataObjGetWorth(object, a, b);
  }
  const bool cached = a == 0 && b == 0;
  if (cached && *garden::gardenMainGetCachedValueTick(garden) == garden::gardenMainGetScene(garden)->timer.elapsedTicks) {
    return *garden::gardenMainGetCachedValue(garden);
  }
  int32_t total = 0;
  for (avatar::avatarInst_s* avatar = FirstValued(scene->obj.avatarListSentinel.nextPtr); avatar != nullptr;) {
    avatar::avatarInst_s* const next = FirstValued(avatar->avatarListNode.nextPtr);
    total += supportPinataObjGetWorth(avatar, a, b);
    avatar = next;
  }
  if (cached) {
    const uint32_t tick = garden::gardenMainGetScene(garden)->timer.elapsedTicks;
    *garden::gardenMainGetCachedValue(garden) = total;
    *garden::gardenMainGetCachedValueTick(garden) = tick;
  }
  return total;
}
DETIP_NATIVE(sub_8258A1C0, supportPinataMsg_Send_CalculateValue);

// supportPinataMsg_Send_GetLogicalSize(target): 497 with +4 1; the size in +4.
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgGetLogicalSize, 1);
}
DETIP_NATIVE(sub_8258A330, supportPinataMsg_Send_GetLogicalSize);

// supportPinataMsg_Send_AddColouredAccessory(target, accessory, colour): 498 with +4 accessory and +8 colour; the
// answer in +12.
uint32_t supportPinataMsg_Send_AddColouredAccessory(avatar::avatarInst_s* target, int32_t accessory, uint32_t colour) {
  auto msg = NewMsg<supportPinataMsgAccessory_s>(kMsgAddColouredAccessory);
  msg.accessory = accessory;
  msg.colour = colour;
  msg.answer = 0;
  SendTo(target, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_8258A388, supportPinataMsg_Send_AddColouredAccessory);

// supportPinataMsg_Send_RemoveAccessory(target, accessory): 499 with +4 accessory; the answer in +8.
uint32_t supportPinataMsg_Send_RemoveAccessory(avatar::avatarInst_s* target, int32_t accessory) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgRemoveAccessory);
  msg.first = static_cast<uint32_t>(accessory);
  msg.second = 0;
  SendTo(target, msg);
  return msg.second;
}
DETIP_NATIVE(sub_8258A3E0, supportPinataMsg_Send_RemoveAccessory);

// supportPinataMsg_Send_SetOpponent(target, opponent): 502 with +4 opponent.
uint32_t supportPinataMsg_Send_SetOpponent(avatar::avatarInst_s* target, avatar::avatarInst_s* opponent) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgSetOpponent);
  msg.avatar = opponent;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_8258A448, supportPinataMsg_Send_SetOpponent);

// supportPinataMsg_Send_GetOpponent(target): 503 with +4 cleared; the opponent in +4.
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgGetOpponent);
  msg.avatar = nullptr;
  SendTo(target, msg);
  return msg.avatar;
}
DETIP_NATIVE(sub_8258A4A8, supportPinataMsg_Send_GetOpponent);

// supportPinataMsg_Send_GetDistressedMask(target): 509 with +4 0; the mask in +4.
uint32_t supportPinataMsg_Send_GetDistressedMask(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgGetDistressedMask, 0);
}
DETIP_NATIVE(sub_8258A500, supportPinataMsg_Send_GetDistressedMask);

// supportPinataMsg_Send_GameEvent(event): 482 with +4 event to everything in the active scene, then the XUI scenes.
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event) {
  auto msg = NewMsg<supportPinataMsgGameEvent_s>(kMsgGameEvent);
  msg.event = event;
  if (app::appScene_s* scene = app::appSceneGetActiveScene(); scene != nullptr) {
    scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
  }
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258A558, supportPinataMsg_Send_GameEvent);

// supportPinataMsg_Send_CanBeTrampledByActor(target, actor): 488 asks the actor whether it tramples at all (+4); if it
// does, 487 with +8 the actor asks the target, whose answer is in its +4.
uint32_t supportPinataMsg_Send_CanBeTrampledByActor(avatar::avatarInst_s* target, avatar::avatarInst_s* actor) {
  if (SendWordAsk(actor, kMsgCanBeTrampled, 0) == 0) {
    return 0;
  }
  auto msg = NewMsg<supportPinataMsgCanTrample_s>(kMsgCanTrample);
  msg.actor = actor;
  msg.answer = 0;
  SendTo(target, msg);
  return msg.answer;
}
DETIP_NATIVE(sub_8258A5C0, supportPinataMsg_Send_CanBeTrampledByActor);

// supportPinataMsg_Send_LoudNoise(pos, scene): 512 with the position at +4 to everything in the scene.
void supportPinataMsg_Send_LoudNoise(const ml::mlVec* pos, app::appScene_s* scene) {
  auto msg = NewMsg<supportPinataMsgLoudNoise_s>(kMsgLoudNoise);
  msg.pos = *pos;
  if (scene != nullptr) {
    scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
  }
}
DETIP_NATIVE(sub_8258A650, supportPinataMsg_Send_LoudNoise);

// supportPinataMsg_Send_ShakeAttachedObject(object, begin, end): 513 to each object of the array from begin to end, or
// of the object's attached list without one; whether any got it.
//
// Retail quirk: an empty slot is meant to be removed from the attached list, but the test is on the start pointer,
// which by then holds the list's data, so a slot is only removed (and the walk steps back over it) when that is null.
uint32_t supportPinataMsg_Send_ShakeAttachedObject(avatar::avatarInst_s* object, Ptr<avatar::avatarInst_s>* begin, Ptr<avatar::avatarInst_s>* end) {
  ds::dsList_s* list = nullptr;
  if (begin == nullptr) {
    list = avatar::avatarInstGetChildren(object);
    if (list == nullptr) {
      return 0;
    }
    begin = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->base.get());
    end = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(list->top.get());
  }
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgShakeAttachedObject);
  uint32_t sent = 0;
  for (Ptr<avatar::avatarInst_s>* slot = begin; slot < end; ++slot) {
    if (avatar::avatarInst_s* attached = slot->get(); attached != nullptr) {
      SendTo(attached, msg);
      sent = 1;
    } else if (begin == nullptr) {
      ds::dsListRemoveBlockQuick(list, slot);
      --slot;
    }
  }
  return sent;
}
DETIP_NATIVE(sub_8258A6C0, supportPinataMsg_Send_ShakeAttachedObject);

// supportPinataMsg_Send_IsAvailableToMeet(target): 521 with +4 1; the answer in +4.
int32_t supportPinataMsg_Send_IsAvailableToMeet(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAsk(target, kMsgIsAvailableToMeet, 1));
}
DETIP_NATIVE(sub_8258A778, supportPinataMsg_Send_IsAvailableToMeet);

// supportPinataMsg_Send_GetTargetGroup(target): 622; the group in +4.
ds::dsHandleUnit_s* supportPinataMsg_Send_GetTargetGroup(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgPointer_s>(kMsgGetTargetGroup);
  SendTo(target, msg);
  return static_cast<ds::dsHandleUnit_s*>(msg.pointer.get());
}
DETIP_NATIVE(sub_8258A7D0, supportPinataMsg_Send_GetTargetGroup);

// supportPinataMsg_Send_DiggableSurface_Modified(scene, x0, z0, x1, z1): 701 with the changed vertex box sent to both
// players' cursors, so they look at the ground under them again. Nothing without a scene.
void supportPinataMsg_Send_DiggableSurface_Modified(app::appScene_s* scene, int32_t x0, int32_t z0, int32_t x1, int32_t z1) {
  auto msg = NewMsg<supportPinataMsgDiggableSurfaceModified_s>(kMsgDiggableSurfaceModified);
  msg.x0 = x0;
  msg.z0 = z0;
  msg.x1 = x1;
  msg.z1 = z1;
  if (scene == nullptr) {
    return;
  }
  if (cursor::cursorInst_s* cursor = SceneCursor(scene, false); cursor != nullptr) {
    SendTo(cursor, msg);
  }
  if (cursor::cursorInst_s* cursor = SceneCursor(scene, true); cursor != nullptr) {
    SendTo(cursor, msg);
  }
}
DETIP_NATIVE(sub_8258A820, supportPinataMsg_Send_DiggableSurface_Modified);

// supportPinataMsg_Send_ActorGetOutOfMyWay(target, actor, pos, radius, out): 573 with +4 actor, the position at +8 and
// +20 radius; the answer in +24, +28 copied out.
uint32_t supportPinataMsg_Send_ActorGetOutOfMyWay(avatar::avatarInst_s* target, avatar::avatarInst_s* actor, const ml::mlVec* pos, float radius, uint32_t* out) {
  auto msg = NewMsg<supportPinataMsgGetOutOfMyWay_s>(kMsgActorGetOutOfMyWay);
  msg.actor = actor;
  msg.moved = 0;
  msg.radius = radius;
  msg.pos = *pos;
  SendTo(target, msg);
  StoreWord(out, msg.value);
  return msg.moved;
}
DETIP_NATIVE(sub_8258A8C8, supportPinataMsg_Send_ActorGetOutOfMyWay);

// supportPinataMsg_Send_TalkToPlayerStart(target, speech, wanted, a, b, marker): 522 with +4 the target, +8 the phrase
// (null for the target's own), +12 wanted, +16 b, +20 a and +24 marker. A wanted talk the target takes (+28) goes on
// to the cursor marker: on a client box the marker waits for the host's reply instead.
uint32_t supportPinataMsg_Send_TalkToPlayerStart(avatar::avatarInst_s* target, const char* speech, uint32_t wanted, uint32_t a, uint32_t b, cursor::cursorInst_s* marker) {
  auto msg = NewMsg<supportPinataMsgTalkToPlayerStart_s>(kMsgTalkToPlayerStart);
  msg.target = target;
  msg.speech = speech;
  msg.wanted = wanted;
  msg.talking = 0;
  msg.b = b;
  msg.a = a;
  msg.marker = reinterpret_cast<obj::objInst_s*>(marker);
  SendTo(target, msg);
  const uint32_t talking = msg.talking;
  if (talking == 0 || wanted == 0) {
    return talking;
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(marker), 1, 0);
    return msg.talking;
  }
  if (marker == nullptr) {
    return talking;
  }
  SendTo(marker, msg);
  return msg.talking;
}
DETIP_NATIVE(sub_8258A958, supportPinataMsg_Send_TalkToPlayerStart);

// supportPinataMsg_Send_TalkToPlayerStop(target, other): 523 with +4 the target and +8 other; when the target takes it
// (+12) other and the XUI scenes see it too. Returns +12.
uint32_t supportPinataMsg_Send_TalkToPlayerStop(avatar::avatarInst_s* target, obj::objInst_s* other) {
  auto msg = NewMsg<supportPinataMsgTalkToPlayerStop_s>(kMsgTalkToPlayerStop);
  msg.target = target;
  msg.other = other;
  msg.taken = 0;
  SendTo(target, msg);
  if (msg.taken == 0) {
    return 0;
  }
  if (other != nullptr) {
    SendTo(other, msg);
  }
  SendToUi(&msg.head);
  return msg.taken;
}
DETIP_NATIVE(sub_8258AA38, supportPinataMsg_Send_TalkToPlayerStop);

// supportPinataMsg_Send_GetBabyCount(target): 525 with +4 0; the count in +4.
int32_t supportPinataMsg_Send_GetBabyCount(avatar::avatarInst_s* target) {
  return static_cast<int32_t>(SendWordAsk(target, kMsgGetBabyCount, 0));
}
DETIP_NATIVE(sub_8258AAD8, supportPinataMsg_Send_GetBabyCount);

// supportPinataMsg_Send_IsAvailableForInteraction(target): 624 with +4 1 and +8 0; the answer in +4.
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgIsAvailableForInteraction);
  msg.first = 1;
  msg.second = 0;
  SendTo(target, msg);
  return static_cast<int32_t>(msg.first);
}
DETIP_NATIVE(sub_8258AB30, supportPinataMsg_Send_IsAvailableForInteraction);

// supportPinataMsg_Send_IsAvailableForCursorInteraction(target): 625 with +4 1; the answer in +4.
uint32_t supportPinataMsg_Send_IsAvailableForCursorInteraction(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgIsAvailableForCursorInteraction, 1);
}
DETIP_NATIVE(sub_8258AB90, supportPinataMsg_Send_IsAvailableForCursorInteraction);

// supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat): 645 with +4 stat and +8 1 to the active player.
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgStat_s>(kMsgSetClearPlayerStatForPlayer);
  msg.stat = stat;
  msg.value = 1;
  player::playerInstSendMessage(player, &msg.head);
}
DETIP_NATIVE(sub_8258AC58, supportPinataMsg_Send_SetClearPlayerStatForPlayer);

// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player): 653 with +4 stat and +8 the key; the value in +12, 0
// without a player.
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player) {
  if (player == nullptr) {
    return 0;
  }
  auto msg = NewMsg<supportPinataMsgAutoStat_s>(kMsgQueryAutoPlayerStat);
  msg.stat = stat;
  msg.key = tag;
  msg.value = 0;
  player::playerInstSendMessage(player, &msg.head);
  return msg.value;
}
DETIP_NATIVE(sub_8258ACE8, supportPinataMsg_Send_QueryAutoPlayerStat);

namespace {

// A player stat message (the stat and a value) to the active player, when there is one.
void SendStatToPlayer(uint32_t id, uint32_t stat, uint32_t value) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgStat_s>(id);
  msg.stat = stat;
  msg.value = value;
  player::playerInstSendMessage(player, &msg.head);
}

// An auto player stat message (the stat, its key and a value) to the active player, when there is one.
void SendAutoStatToPlayer(uint32_t id, uint32_t stat, int32_t key, uint32_t value) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgAutoStat_s>(id);
  msg.stat = stat;
  msg.key = key;
  msg.value = value;
  player::playerInstSendMessage(player, &msg.head);
}

}  // namespace

// supportPinataMsg_Send_IncDecAutoPlayerStat(stat, tag, increment): 652.
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t increment) {
  SendAutoStatToPlayer(kMsgIncDecAutoPlayerStat, stat, tag, static_cast<uint32_t>(increment));
}
DETIP_NATIVE(sub_8258AD48, supportPinataMsg_Send_IncDecAutoPlayerStat);

// supportPinataMsg_Send_SetClearPlayerStat(stat, set): 647.
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set) {
  SendStatToPlayer(kMsgSetClearPlayerStat, stat, set);
}
DETIP_NATIVE(sub_8258ADC8, supportPinataMsg_Send_SetClearPlayerStat);

// supportPinataMsg_Send_CheekilySetPlayerStat(stat, value): 648.
void supportPinataMsg_Send_CheekilySetPlayerStat(uint32_t stat, uint32_t value) {
  SendStatToPlayer(kMsgCheekilySetPlayerStat, stat, value);
}
DETIP_NATIVE(sub_8258AE40, supportPinataMsg_Send_CheekilySetPlayerStat);

// supportPinataMsg_IncPlayerStat(stat, amount): the active player's stat raised by amount.
void supportPinataMsg_IncPlayerStat(uint32_t stat, uint32_t amount) {
  const uint32_t value = supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
  supportPinataMsg_Send_CheekilySetPlayerStat(stat, value + amount);
}
DETIP_NATIVE(sub_8258AEB8, supportPinataMsg_IncPlayerStat);

// supportPinataMsg_RaisePlayerStat(stat, value): the active player's stat set to value when that is higher; whether it
// was.
uint32_t supportPinataMsg_RaisePlayerStat(uint32_t stat, uint32_t value) {
  if (value <= supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer())) {
    return 0;
  }
  supportPinataMsg_Send_CheekilySetPlayerStat(stat, value);
  return 1;
}
DETIP_NATIVE(sub_8258AF38, supportPinataMsg_RaisePlayerStat);

// supportPinataMsg_Send_CheekilySetAutoPlayerStat(stat, tag, value): 649.
void supportPinataMsg_Send_CheekilySetAutoPlayerStat(uint32_t stat, int32_t tag, uint32_t value) {
  SendAutoStatToPlayer(kMsgCheekilySetAutoPlayerStat, stat, tag, value);
}
DETIP_NATIVE(sub_8258AFC8, supportPinataMsg_Send_CheekilySetAutoPlayerStat);

// supportPinataMsg_meReqsAwareStat(type): the auto stat that records the requirements of a type the player knows about
// (the original's jump table at 0x8258B068); 37 for the others.
int32_t supportPinataMsg_meReqsAwareStat(uint32_t type) {
  switch (type) {
    case 25:
      return 38;
    case 1:
      return 39;
    case 24:
      return 40;
    case 5:
      return 41;
    case 3:
      return 42;
    case 16:
      return 43;
    case 13:
      return 44;
    case 14:
      return 45;
    case 15:
      return 46;
    case 10:
      return 47;
    default:
      return 37;
  }
}
DETIP_NATIVE(sub_8258B048, supportPinataMsg_meReqsAwareStat);

// supportPinataMsg_Send_ReqsAwareSet(tag, type, bit): the bit of the type's requirements set in the active player's
// auto stat for the tag, when it is not already.
void supportPinataMsg_Send_ReqsAwareSet(int32_t tag, uint32_t type, uint32_t bit) {
  const uint32_t stat = static_cast<uint32_t>(supportPinataMsg_meReqsAwareStat(type));
  const uint32_t mask = supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player::playerInstGetCurrentPlayer());
  const uint32_t flag = BitAt(bit);
  if ((flag & mask) == 0) {
    supportPinataMsg_Send_CheekilySetAutoPlayerStat(stat, tag, mask | flag);
  }
}
DETIP_NATIVE(sub_8258B128, supportPinataMsg_Send_ReqsAwareSet);

// supportPinataMsg_meUnlockJournalSection(section): the active player's stat for the section (4701 + section) set, when
// it was not; whether it was newly unlocked.
uint32_t supportPinataMsg_meUnlockJournalSection(int32_t section) {
  const uint32_t stat = static_cast<uint32_t>(section) + kStatJournalSectionBase;
  if (supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
    return 0;
  }
  supportPinataMsg_Send_CheekilySetPlayerStat(stat, 1);
  return 1;
}
DETIP_NATIVE(sub_8258B1B0, supportPinataMsg_meUnlockJournalSection);

// supportPinataMsg_Send_JournalEntryUnlock(tag): the journal entry of a tag unlocked for the active player (when it is
// usable, or an accessory): its auto stat bit, the sections up from the tag's that were still locked, and for an animal
// the animal entry and computer records stats, for a range tag the tags below it from 930.
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const bool accessory = supportPinataTagClassify(tag) == kTagClassAccessory;
  if (supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatJournalTag, tag, player) != 0) {
    return;
  }
  if (supportPinataTagIsUsable(tag) == 0 && !accessory) {
    return;
  }
  supportPinataMsg_Send_CheekilySetAutoPlayerStat(kAutoStatJournalTag, tag, 1);
  const int32_t tagClass = supportPinataTagClassify(tag);
  for (int32_t section = ui::uiXuiIngameJournalGetSectionForTag(tag, tagClass); section < static_cast<int32_t>(kNoSection); section = ui::uiXuiIngameJournalGetSectionParent(section)) {
    if (supportPinataMsg_meUnlockJournalSection(section) == 0) {
      break;
    }
  }
  const int32_t finalClass = supportPinataTagClassify(tag);
  if (finalClass == kTagClassAnimal) {
    // The original passes a second word (1), which the one word setter never reads.
    supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatAnimalEntry);
    const uint32_t computerRecords = kStatJournalSectionBase + kComputerRecordsSection;
    if (supportPinataMsg_Send_QueryPlayerStatForPlayer(computerRecords, player::playerInstGetCurrentPlayer()) == 0) {
      supportPinataMsg_Send_CheekilySetPlayerStat(computerRecords, 1);
    }
    return;
  }
  if (finalClass != kTagClassRange) {
    return;
  }
  for (int32_t below = kFirstRangeTag; below < tag; ++below) {
    supportPinataMsg_Send_CheekilySetAutoPlayerStat(kAutoStatJournalTag, below, 1);
  }
}
DETIP_NATIVE(sub_8258B240, supportPinataMsg_Send_JournalEntryUnlock);

// supportPinataMsg_Send_SetPlayerActivity(activity, set): 650.
void supportPinataMsg_Send_SetPlayerActivity(uint32_t activity, uint32_t set) {
  SendStatToPlayer(kMsgSetPlayerActivity, activity, set);
}
DETIP_NATIVE(sub_8258B3E8, supportPinataMsg_Send_SetPlayerActivity);

// supportPinataMsg_Send_QueryPlayerActivity(): 651 with +4 0 to the active player; the activity in +4, 0 without a
// player.
int32_t supportPinataMsg_Send_QueryPlayerActivity() {
  auto msg = NewMsg<supportPinataMsgWord_s>(kMsgQueryPlayerActivity);
  msg.value = 0;
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::playerInstSendMessage(player, &msg.head);
  return static_cast<int32_t>(msg.value);
}
DETIP_NATIVE(sub_8258B460, supportPinataMsg_Send_QueryPlayerActivity);

// supportPinataMsg_Send_AlertViewed(alert): 658 with +4 alert to the active scene's listeners and the XUI scenes.
void supportPinataMsg_Send_AlertViewed(uint32_t alert) {
  auto msg = NewMsg<supportPinataMsgWord_s>(kMsgAlertViewed);
  msg.value = alert;
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return;
  }
  SendToListeners(scene, &msg.head);
  SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258B4E0, supportPinataMsg_Send_AlertViewed);

// supportPinataMsg_Send_ProposeAlertsBarSwitch(scene, a, b): 660 with +4 a, +8 b and +12 1 to the XUI scenes; while
// they leave +12 set, the scene's first cursor gets it too. Returns +12.
int32_t supportPinataMsg_Send_ProposeAlertsBarSwitch(app::appScene_s* scene, uint32_t a, uint32_t b) {
  auto msg = NewMsg<supportPinataMsgProposeAlertsBarSwitch_s>(kMsgProposeAlertsBarSwitch);
  msg.a = a;
  msg.accepted = 1;
  msg.b = b;
  SendToUi(&msg.head);
  const uint32_t accepted = msg.accepted;
  if (accepted == 0) {
    return 0;
  }
  cursor::cursorInst_s* const cursor = SceneCursor(scene, false);
  if (cursor == nullptr) {
    return static_cast<int32_t>(accepted);
  }
  SendTo(cursor, msg);
  return static_cast<int32_t>(msg.accepted);
}
DETIP_NATIVE(sub_8258B570, supportPinataMsg_Send_ProposeAlertsBarSwitch);

// supportPinataMsg_Send_AvatarPacked(avatar): 317 with +4 the avatar and +8 its scene, to the avatar.
uint32_t supportPinataMsg_Send_AvatarPacked(avatar::avatarInst_s* avatar) {
  auto msg = NewMsg<supportPinataMsgSceneAvatar_s>(kMsgAvatarPacked);
  msg.avatar = avatar;
  msg.scene = avatar->scene;
  return SendTo(avatar, msg);
}
DETIP_NATIVE(sub_8258B600, supportPinataMsg_Send_AvatarPacked);

// supportPinataMsg_Send_AvatarUnmarked(avatar): 320 with +4 the avatar and +8 its scene, to the avatar.
uint32_t supportPinataMsg_Send_AvatarUnmarked(avatar::avatarInst_s* avatar) {
  auto msg = NewMsg<supportPinataMsgSceneAvatar_s>(kMsgAvatarUnmarked);
  msg.avatar = avatar;
  msg.scene = avatar->scene;
  return SendTo(avatar, msg);
}
DETIP_NATIVE(sub_8258B658, supportPinataMsg_Send_AvatarUnmarked);

namespace {

constexpr uint32_t kPlayerSlots = 9;
constexpr uint32_t kNoPlayerSlot = 12;

}  // namespace

// supportPinataMsg_BroadcastToScene_AvatarSmashed(avatar): 316 with +4 the avatar and +8 its scene, broadcast to the
// avatar's scene and, when the default user holds a player slot, to that slot's scene too.
void supportPinataMsg_BroadcastToScene_AvatarSmashed(avatar::avatarInst_s* avatar) {
  const uint32_t user = live::liveGetDefaultUser();
  int8_t key = -1;
  if (live::liveUserGroupIsSignedIn(user) != 0) {
    key = static_cast<int8_t>(live::liveUserGroupGetSessionKey(user, 0));
  }
  uint32_t slot = kNoPlayerSlot;
  const int8_t* const keys = live::liveGetPlayerSlotKeys();
  for (uint32_t i = 0; i < kPlayerSlots; ++i) {
    if (keys[i] == key) {
      slot = i;
      break;
    }
  }
  auto msg = NewMsg<supportPinataMsgSceneAvatar_s>(kMsgAvatarSmashed);
  app::appScene_s* const scene = avatar->scene;
  if (scene == nullptr) {
    return;
  }
  msg.avatar = avatar;
  msg.scene = scene;
  BroadcastToScene(scene, &msg.head);
  if (slot == kNoPlayerSlot) {
    return;
  }
  if (app::appScene_s* slotScene = app::appSceneGetSceneInState(static_cast<int32_t>(slot) + kSceneIdFirstPlayerSlot); slotScene != nullptr) {
    BroadcastToScene(slotScene, &msg.head);
  }
}
DETIP_NATIVE(sub_8258B6B0, supportPinataMsg_BroadcastToScene_AvatarSmashed);

// supportPinataMsg_BroadcastToScene_AvatarPacked(avatar, crate): 317 with +4 the avatar, +8 its scene and +12 the crate
// it was packed into, broadcast to the avatar's scene (read without a check). The original returns what the effects'
// broadcast leaves in r3, which is nothing it sets; natively 0.
uint32_t supportPinataMsg_BroadcastToScene_AvatarPacked(avatar::avatarInst_s* avatar, avatar::avatarInst_s* crate) {
  auto msg = NewMsg<supportPinataMsgSceneAvatar_s>(kMsgAvatarPacked);
  msg.crate = crate;
  msg.avatar = avatar;
  app::appScene_s* const scene = avatar->scene;
  msg.scene = scene;
  BroadcastToScene(scene, &msg.head);
  return 0;
}
DETIP_NATIVE(sub_8258B840, supportPinataMsg_BroadcastToScene_AvatarPacked);

// supportPinataMsg_Send_WeatherSetTime(scene, time): 656 with +4 time to the scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_WeatherSetTime(app::appScene_s* scene, float time) {
  auto msg = NewMsg<supportPinataMsgFloat_s>(kMsgWeatherSetTime);
  msg.value = time;
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258B8E0, supportPinataMsg_Send_WeatherSetTime);

// supportPinataMsg_Send_SickStateNotifyDastardos(animal, sick, poisoned): 609 with +4 the animal, +8 sick and +12
// poisoned to the garden scene's listeners and the XUI scenes (Dastardos reads +4 as the animal).
uint32_t supportPinataMsg_Send_SickStateNotifyDastardos(avatar::avatarInst_s* animal, uint32_t sick, uint32_t poisoned) {
  app::appScene_s* const scene = GardenScene();
  auto msg = NewMsg<supportPinataMsgSickStateNotify_s>(kMsgSickStateNotifyDastardos);
  msg.animal = animal;
  msg.sick = sick;
  msg.poisoned = poisoned;
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258B960, supportPinataMsg_Send_SickStateNotifyDastardos);

// supportPinataMsg_Send_HelperTrapped(helper): 616 with +4 the helper to its scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_HelperTrapped(avatar::avatarInst_s* helper) {
  app::appScene_s* const scene = helper->scene;
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgHelperTrapped);
  msg.avatar = helper;
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258B9E0, supportPinataMsg_Send_HelperTrapped);

// supportPinataMsg_Send_HelperBeingGivenMoney(helper): 562 with +4 the helper to the helper, its scene's listeners and
// the XUI scenes.
uint32_t supportPinataMsg_Send_HelperBeingGivenMoney(avatar::avatarInst_s* helper) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgHelperBeingGivenMoney);
  msg.avatar = helper;
  SendTo(helper, msg);
  SendToListeners(helper->scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258BA60, supportPinataMsg_Send_HelperBeingGivenMoney);

// supportPinataMsg_Send_PlayerFocused(target, player): 563 with +4 player.
uint32_t supportPinataMsg_Send_PlayerFocused(avatar::avatarInst_s* target, player::playerInst_s* player) {
  auto msg = NewMsg<supportPinataMsgPlayer_s>(kMsgPlayerFocused);
  msg.player = player;
  return SendTo(target, msg);
}
DETIP_NATIVE(sub_8258BAF0, supportPinataMsg_Send_PlayerFocused);

// supportPinataMsg_Send_GetTrappedWalkOutPosition(target, pos): 578 with +4 the target; when the target answers (+20)
// its position at +8 is copied out and 1 returned, else pos is zeroed and 0 returned.
uint32_t supportPinataMsg_Send_GetTrappedWalkOutPosition(avatar::avatarInst_s* target, ml::mlVec* pos) {
  auto msg = NewMsg<supportPinataMsgGetTrappedWalkOutPosition_s>(kMsgGetTrappedWalkOutPosition);
  msg.target = target;
  msg.answered = 0;
  msg.pos = {};
  SendTo(target, msg);
  if (msg.answered != 0) {
    *pos = msg.pos;
    return 1;
  }
  *pos = {};
  return 0;
}
DETIP_NATIVE(sub_8258BB50, supportPinataMsg_Send_GetTrappedWalkOutPosition);

// supportPinataMsg_Send_ActorInteruptDastardos(actor, time): 611 with +4 the actor and +12 time to the garden scene's
// listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_ActorInteruptDastardos(avatar::avatarInst_s* actor, float time) {
  app::appScene_s* const scene = GardenScene();
  auto msg = NewMsg<supportPinataMsgActorInterupt_s>(kMsgActorInteruptDastardos);
  msg.time = time;
  msg.actor = actor;
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258BC10, supportPinataMsg_Send_ActorInteruptDastardos);

// supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar): 355 to an avatar that is in a scene.
void supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar::avatarInst_s* avatar) {
  if (avatar->scene == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgForceAvatarUnSquashAndLand);
  SendTo(avatar, msg);
}
DETIP_NATIVE(sub_8258BCA8, supportPinataMsg_Send_ForceAvatarUnSquashAndLand);

// supportPinataMsg_Send_GetEntrance(target): 360; the entrance in +4.
supportPinataEntrance_s* supportPinataMsg_Send_GetEntrance(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgPointer_s>(kMsgGetEntrance);
  SendTo(target, msg);
  return static_cast<supportPinataEntrance_s*>(msg.pointer.get());
}
DETIP_NATIVE(sub_8258BD00, supportPinataMsg_Send_GetEntrance);

// supportPinataMsg_Send_GetQueue(target): 361; the queue in +4.
supportPinataQueue_s* supportPinataMsg_Send_GetQueue(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgPointer_s>(kMsgGetQueue);
  SendTo(target, msg);
  return static_cast<supportPinataQueue_s*>(msg.pointer.get());
}
DETIP_NATIVE(sub_8258BD50, supportPinataMsg_Send_GetQueue);

// supportPinataMsg_Send_HideProduce(target, hide): 365 with +4 hide.
uint32_t supportPinataMsg_Send_HideProduce(avatar::avatarInst_s* target, uint32_t hide) {
  return SendWord(target, kMsgHideProduce, hide);
}
DETIP_NATIVE(sub_8258BDA0, supportPinataMsg_Send_HideProduce);

// supportPinataMsg_Send_SceneTriggerActivated(target, trigger, triggerAvatar, activatorAvatar): 323 with +4 trigger, +8
// triggerAvatar and +12 activatorAvatar, when both the target and the trigger's avatar are in a scene.
void supportPinataMsg_Send_SceneTriggerActivated(avatar::avatarInst_s* target, scene::scenePinataTrigger_s* trigger, avatar::avatarInst_s* triggerAvatar, avatar::avatarInst_s* activatorAvatar) {
  if (target->scene == nullptr || triggerAvatar->scene == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgTriggerActivated_s>(kMsgSceneTriggerActivated);
  msg.trigger = trigger;
  msg.triggerAvatar = triggerAvatar;
  msg.activatorAvatar = activatorAvatar;
  SendTo(target, msg);
}
DETIP_NATIVE(sub_8258BE00, supportPinataMsg_Send_SceneTriggerActivated);

// supportPinataMsg_Send_IsActorFighting(actor): 535 with +4 the actor; the answer in +8.
int32_t supportPinataMsg_Send_IsActorFighting(avatar::avatarInst_s* actor) {
  auto msg = NewMsg<supportPinataMsgAvatarAnswer_s>(kMsgIsActorFighting);
  msg.avatar = actor;
  msg.answer = 0;
  SendTo(actor, msg);
  return static_cast<int32_t>(msg.answer);
}
DETIP_NATIVE(sub_8258BE70, supportPinataMsg_Send_IsActorFighting);

// supportPinataMsg_Send_GetTargetHome(target): 536 with +4 cleared; the home in +4.
avatar::avatarInst_s* supportPinataMsg_Send_GetTargetHome(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgGetTargetHome);
  msg.avatar = nullptr;
  SendTo(target, msg);
  return msg.avatar;
}
DETIP_NATIVE(sub_8258BED0, supportPinataMsg_Send_GetTargetHome);

// supportPinataMsg_Send_FinishedTalking(target, value): 550 with +4 value (every stage 1 caller passes 0 or 1); the
// answer in +8.
uint32_t supportPinataMsg_Send_FinishedTalking(avatar::avatarInst_s* target, uint32_t value) {
  auto msg = NewMsg<supportPinataMsgWords2_s>(kMsgFinishedTalking);
  msg.first = value;
  msg.second = 0;
  SendTo(target, msg);
  return msg.second;
}
DETIP_NATIVE(sub_8258BF28, supportPinataMsg_Send_FinishedTalking);

// supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(target): 632 with +4 0; the answer in +4.
uint32_t supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgHasCocoonAndCanBeDestroyed, 0);
}
DETIP_NATIVE(sub_8258BF90, supportPinataMsg_Send_HasCocoonAndCanBeDestroyed);

// supportPinataMsg_Send_CheckVacancies(home, avatar, a): 289 with +4 a and +8 the avatar; the answer in +12.
int32_t supportPinataMsg_Send_CheckVacancies(avatar::avatarInst_s* home, avatar::avatarInst_s* avatar, uint32_t a) {
  auto msg = NewMsg<supportPinataMsgCheckVacancies_s>(kMsgCheckVacancies);
  msg.avatar = avatar;
  msg.a = a;
  msg.answer = 0;
  SendTo(home, msg);
  return static_cast<int32_t>(msg.answer);
}
DETIP_NATIVE(sub_8258BFE8, supportPinataMsg_Send_CheckVacancies);

// supportPinataMsg_Send_ValueChanged(actor): 290 with +4 the actor to its pinata juice and the active player.
void supportPinataMsg_Send_ValueChanged(avatar::avatarInst_s* actor) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgValueChanged);
  msg.avatar = actor;
  pinatajuice::pinatajuiceInstMessageHandler(static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get()), &msg.head);
  if (player::playerInst_s* player = player::playerInstGetCurrentPlayer(); player != nullptr) {
    player::playerInstSendMessage(player, &msg.head);
  }
}
DETIP_NATIVE(sub_8258C040, supportPinataMsg_Send_ValueChanged);

// supportPinataMsg_Send_CompetitionStart(): 707 to everything in the garden scene, then the XUI scenes.
uint32_t supportPinataMsg_Send_CompetitionStart() {
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgCompetitionStart);
  if (app::appScene_s* scene = app::appSceneGetSceneInState(kSceneIdGarden); scene != nullptr) {
    scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
  }
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C0C8, supportPinataMsg_Send_CompetitionStart);

// supportPinataMsg_Send_HouseBlockBought(block): 680 with +4 the block to its scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_HouseBlockBought(avatar::avatarInst_s* block) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgHouseBlockBought);
  msg.avatar = block;
  SendToListeners(block->scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C138, supportPinataMsg_Send_HouseBlockBought);

// supportPinataMsg_Send_SendHelperFromShopToGarden(helper, flag): 681 with +4 helper and the byte +8 flag to the garden
// scene's listeners and the XUI scenes; the answer in +12, 0 without a garden scene.
uint32_t supportPinataMsg_Send_SendHelperFromShopToGarden(uint32_t helper, uint32_t flag) {
  auto msg = NewMsg<supportPinataMsgSendHelperToGarden_s>(kMsgSendHelperFromShopToGarden);
  app::appScene_s* const scene = app::appSceneGetSceneInState(kSceneIdGarden);
  msg.helper = helper;
  msg.flag = static_cast<uint8_t>(flag);
  msg.answer = 0;
  if (scene == nullptr) {
    return 0;
  }
  SendToListeners(scene, &msg.head);
  SendToUi(&msg.head);
  return msg.answer;
}
DETIP_NATIVE(sub_8258C1B0, supportPinataMsg_Send_SendHelperFromShopToGarden);

// supportPinataMsg_Send_TrapBought(trap): 684 with +4 the trap to its scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_TrapBought(avatar::avatarInst_s* trap) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgTrapBought);
  msg.avatar = trap;
  SendToListeners(trap->scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C278, supportPinataMsg_Send_TrapBought);

// supportPinataMsg_Send_ActorMarkedForHeal(actor): 678 with +4 the actor to the garden's doctor (its scene control,
// gardenMain_s +0x4BD0), when there is one. The scene's pinata workspace is read without a check.
void supportPinataMsg_Send_ActorMarkedForHeal(avatar::avatarInst_s* actor) {
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgActorMarkedForHeal);
  app::appScene_s* const scene = actor->scene;
  msg.avatar = actor;
  garden::gardenMain_s* const garden = scene->game->garden;
  if (garden == nullptr) {
    return;
  }
  if (scene::sceneControlObjInst_s* const doctor = garden->doctor; doctor != nullptr) {
    SendTo(&doctor->objInstance, msg);
  }
}
DETIP_NATIVE(sub_8258C2F0, supportPinataMsg_Send_ActorMarkedForHeal);

// supportPinataMsg_Send_BuilderHBUnreachable(): 606 to the garden scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_BuilderHBUnreachable() {
  app::appScene_s* const scene = GardenScene();
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgBuilderHBUnreachable);
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C360, supportPinataMsg_Send_BuilderHBUnreachable);

// supportPinataMsg_Send_RunScriptEx(script, endCallback, endCallbackData): 655 with +4 the script's aid, +12 the
// callback and +16 its data to the garden scene's listeners and the XUI scenes; the answer in +8 (set once a script
// controller started it), 0 without a garden.
uint32_t supportPinataMsg_Send_RunScriptEx(const uint8_t* script, supportPinataRunScriptEndFunc endCallback, void* endCallbackData) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return 0;
  }
  auto msg = NewMsg<supportPinataMsgRunScript_s>(kMsgRunScriptEx);
  msg.script = script;
  msg.answer = 0;
  msg.endCallback = endCallback;
  msg.endCallbackData = endCallbackData;
  SendToListeners(garden::gardenMainGetScene(garden), &msg.head);
  SendToUi(&msg.head);
  return msg.answer;
}
DETIP_NATIVE(sub_8258C3D8, supportPinataMsg_Send_RunScriptEx);

// supportPinataMsg_Send_CountActiveFeelings(target): 555 with +4 0; the count in +4.
uint32_t supportPinataMsg_Send_CountActiveFeelings(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgCountActiveFeelings, 0);
}
DETIP_NATIVE(sub_8258C478, supportPinataMsg_Send_CountActiveFeelings);

// supportPinataMsg_Send_TryScareRuffian(actor, pos, a): 558 with +4 the actor, +8 pos and +12 a to its scene's
// listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_TryScareRuffian(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a) {
  app::appScene_s* const scene = actor->scene;
  auto msg = NewMsg<supportPinataMsgTryScareRuffian_s>(kMsgTryScareRuffian);
  msg.actor = actor;
  msg.pos = pos;
  msg.a = a;
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C4D0, supportPinataMsg_Send_TryScareRuffian);

// supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(target): 351 with +4 0; the answer in +4.
uint32_t supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(avatar::avatarInst_s* target) {
  return SendWordAsk(target, kMsgForceDropFruitAvatarFromSlot, 0);
}
DETIP_NATIVE(sub_8258C548, supportPinataMsg_Send_ForceDropFruitAvatarFromSlot);

// supportPinataMsg_Send_FightEnded(winner, loser): 332 with +4 winner and +8 loser to everything in the scene of the
// winner (read without a check), or of the loser without a winner.
void supportPinataMsg_Send_FightEnded(avatar::avatarInst_s* winner, avatar::avatarInst_s* loser) {
  auto msg = NewMsg<supportPinataMsgFightEnded_s>(kMsgFightEnded);
  if (winner == nullptr && loser == nullptr) {
    return;
  }
  app::appScene_s* const scene = (winner != nullptr ? winner : loser)->scene;
  msg.winner = winner;
  msg.loser = loser;
  scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
}
DETIP_NATIVE(sub_8258C5A0, supportPinataMsg_Send_FightEnded);

// supportPinataMsg_Send_GetSweetData(target): 353 with +4 cleared; the data in +4.
void* supportPinataMsg_Send_GetSweetData(avatar::avatarInst_s* target) {
  auto msg = NewMsg<supportPinataMsgPointer_s>(kMsgGetSweetData);
  msg.pointer = nullptr;
  SendTo(target, msg);
  return msg.pointer.get();
}
DETIP_NATIVE(sub_8258C610, supportPinataMsg_Send_GetSweetData);

// supportPinataMsg_Send_StartLiveController(): 700 to the garden scene's listeners and the XUI scenes, when there is a
// garden scene.
void supportPinataMsg_Send_StartLiveController() {
  auto msg = NewMsg<supportPinataMsgEmpty_s>(kMsgStartLiveController);
  app::appScene_s* const scene = app::appSceneGetSceneInState(kSceneIdGarden);
  if (scene == nullptr) {
    return;
  }
  SendToListeners(scene, &msg.head);
  SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258C668, supportPinataMsg_Send_StartLiveController);

// _meSendMessageToJournal(msg): the message to the journal scene's listeners and the XUI scenes. Without a journal
// scene the original reads the listener list from guest address 240 (no listeners natively).
uint32_t _meSendMessageToJournal(obj::objMsg_s* msg) {
  SendToListeners(app::appSceneGetSceneInState(kSceneIdJournal), msg);
  return SendToUi(msg);
}
DETIP_NATIVE(sub_8258C718, _meSendMessageToJournal);

// supportPinataMsg_Send_JournalOpenForTag(tag, a): the journal opened at a tag's entry.
uint32_t supportPinataMsg_Send_JournalOpenForTag(int32_t tag, uint32_t a) {
  return OpenJournal(kJournalForTag, kNoSection, kJournalUnset12, kJournalUnset16, static_cast<uint32_t>(tag), 0, a);
}
DETIP_NATIVE(sub_8258C7B8, supportPinataMsg_Send_JournalOpenForTag);

// supportPinataMsg_Send_JournalOpenMenu(section): the journal's menu, at a section.
uint32_t supportPinataMsg_Send_JournalOpenMenu(uint32_t section) {
  return OpenJournal(kJournalMenu, section, kJournalUnset12, kJournalUnset16, 1, 0, 0);
}
DETIP_NATIVE(sub_8258C838, supportPinataMsg_Send_JournalOpenMenu);

// supportPinataMsg_Send_JournalOpenContents(section, a): the journal's contents of a section.
uint32_t supportPinataMsg_Send_JournalOpenContents(uint32_t section, uint32_t a) {
  return OpenJournal(kJournalContents, section, kJournalUnset12, kJournalUnset16, 1, a, 0);
}
DETIP_NATIVE(sub_8258C8A8, supportPinataMsg_Send_JournalOpenContents);

// supportPinataMsg_Send_JournalOpenComputerRecords(a): the journal's computer records (section 57).
uint32_t supportPinataMsg_Send_JournalOpenComputerRecords(uint32_t a) {
  return OpenJournal(kJournalComputerRecords, kComputerRecordsSection, kJournalUnset12, kJournalUnset16, 1, a, 0);
}
DETIP_NATIVE(sub_8258C920, supportPinataMsg_Send_JournalOpenComputerRecords);

// supportPinataMsg_Send_JournalOpenHowTo(topic): the journal's how to pages, at a topic (+12).
uint32_t supportPinataMsg_Send_JournalOpenHowTo(uint32_t topic) {
  return OpenJournal(kJournalHowTo, kNoSection, topic, kJournalUnset16, 1, 0, 0);
}
DETIP_NATIVE(sub_8258C998, supportPinataMsg_Send_JournalOpenHowTo);

// supportPinataMsg_Send_JournalOpenAwards(page, a, b): the journal's awards, at a page (+16).
uint32_t supportPinataMsg_Send_JournalOpenAwards(uint32_t page, uint32_t a, uint32_t b) {
  return OpenJournal(kJournalAwards, kNoSection, kJournalUnset12, page, 1, a, b);
}
DETIP_NATIVE(sub_8258CA08, supportPinataMsg_Send_JournalOpenAwards);

// supportPinataMsg_Send_JournalOpenPlayerStatus(): the journal's player status.
uint32_t supportPinataMsg_Send_JournalOpenPlayerStatus() {
  return OpenJournal(kJournalPlayerStatus, kNoSection, kJournalUnset12, kJournalUnset16, 1, 0, 0);
}
DETIP_NATIVE(sub_8258CA70, supportPinataMsg_Send_JournalOpenPlayerStatus);

// supportPinataMsg_Send_JournalOpenPlayerLog(a): the journal's player log.
uint32_t supportPinataMsg_Send_JournalOpenPlayerLog(uint32_t a) {
  return OpenJournal(kJournalPlayerLog, kNoSection, kJournalUnset12, kJournalUnset16, 1, a, 0);
}
DETIP_NATIVE(sub_8258CAD8, supportPinataMsg_Send_JournalOpenPlayerLog);

// supportPinataMsg_Send_JournalOpenResidentsList(a): the journal's residents list.
uint32_t supportPinataMsg_Send_JournalOpenResidentsList(uint32_t a) {
  return OpenJournal(kJournalResidentsList, kNoSection, kJournalUnset12, kJournalUnset16, 1, a, 0);
}
DETIP_NATIVE(sub_8258CB50, supportPinataMsg_Send_JournalOpenResidentsList);

// supportPinataMsg_Send_JournalOpenSpace(a): the journal's space page; +28 is whether a is set.
uint32_t supportPinataMsg_Send_JournalOpenSpace(uint32_t a) {
  return OpenJournal(kJournalSpace, kNoSection, kJournalUnset12, kJournalUnset16, 1, a != 0 ? 1u : 0u, 0);
}
DETIP_NATIVE(sub_8258CBC8, supportPinataMsg_Send_JournalOpenSpace);

// supportPinataMsg_Send_OpenLeaderboardList(): the journal's leaderboards.
uint32_t supportPinataMsg_Send_OpenLeaderboardList() {
  return OpenJournal(kJournalLeaderboards, kNoSection, kJournalUnset12, kJournalUnset16, 1, 0, 0);
}
DETIP_NATIVE(sub_8258CC48, supportPinataMsg_Send_OpenLeaderboardList);

// supportPinataMsg_Send_JournalOpenPage17(section, a): the journal's screen 17, at a section.
uint32_t supportPinataMsg_Send_JournalOpenPage17(uint32_t section, uint32_t a) {
  return OpenJournal(kJournalPage17, section, kJournalUnset12, kJournalUnset16, 1, a, 0);
}
DETIP_NATIVE(sub_8258CCB0, supportPinataMsg_Send_JournalOpenPage17);

// supportPinataMsg_Send_JournalNavigateBack(a, b): 689 with +4 a and +8 b to the journal; the answer in +12.
uint32_t supportPinataMsg_Send_JournalNavigateBack(uint32_t a, uint32_t b) {
  auto msg = NewMsg<supportPinataMsgJournalNavigateBack_s>(kMsgJournalNavigateBack);
  msg.a = a;
  msg.b = b;
  msg.answer = 0;
  _meSendMessageToJournal(&msg.head);
  return msg.answer;
}
DETIP_NATIVE(sub_8258CD30, supportPinataMsg_Send_JournalNavigateBack);

// supportPinataMsg_Send_Paralyse(actor): 579 with +4 the actor to the actor, its scene's listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_Paralyse(avatar::avatarInst_s* actor) {
  app::appScene_s* const scene = actor->scene;
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgParalyse);
  msg.avatar = actor;
  SendTo(actor, msg);
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258CD90, supportPinataMsg_Send_Paralyse);

// supportPinataMsg_Send_PlayMessage(target, event, sender): 586 with +4 sender and +8 event; the answer in +12.
int32_t supportPinataMsg_Send_PlayMessage(avatar::avatarInst_s* target, uint32_t event, avatar::avatarInst_s* sender) {
  auto msg = NewMsg<supportPinataMsgPlayMessage_s>(kMsgPlayMessage);
  msg.sender = sender;
  msg.event = event;
  msg.answer = 0;
  SendTo(target, msg);
  return static_cast<int32_t>(msg.answer);
}
DETIP_NATIVE(sub_8258CE28, supportPinataMsg_Send_PlayMessage);

// supportPinataMsg_Send_StoreMark(target, mark): 371 with +4 mark.
uint32_t supportPinataMsg_Send_StoreMark(avatar::avatarInst_s* target, uint32_t mark) {
  return SendWord(target, kMsgStoreMark, mark);
}
DETIP_NATIVE(sub_8258CE80, supportPinataMsg_Send_StoreMark);

// supportPinataMsg_Send_InteractionStatus(target, status): 590 with +4 status.
uint32_t supportPinataMsg_Send_InteractionStatus(avatar::avatarInst_s* target, uint32_t status) {
  return SendWord(target, kMsgInteractionStatus, status);
}
DETIP_NATIVE(sub_8258CEE0, supportPinataMsg_Send_InteractionStatus);

// supportPinataMsg_Send_LeavingCompetition(scene, unused, competitor): 338 with +4 1 and +8 competitor to everything in
// the scene, its listeners and the XUI scenes.
uint32_t supportPinataMsg_Send_LeavingCompetition(app::appScene_s* scene, [[maybe_unused]] uint32_t unused, avatar::avatarInst_s* competitor) {
  auto msg = NewMsg<supportPinataMsgLeavingCompetition_s>(kMsgLeavingCompetition);
  msg.competitor = competitor;
  msg.leaving = 1;
  scene::sceneObjMsgSendToAllInScene(scene, &msg.head);
  SendToListeners(scene, &msg.head);
  return SendToUi(&msg.head);
}
DETIP_NATIVE(sub_8258CF40, supportPinataMsg_Send_LeavingCompetition);

// supportPinataMsg_Send_CrateSent(actor): 698 with +4 the actor to the cursor holding it: the player's cursor (+3780 of
// the cursor avatar, its part's player) whose avatar (class 11) picks up the actor's juice, when there is one. The
// cursor's marker hears that what it waited on is gone.
void supportPinataMsg_Send_CrateSent(avatar::avatarInst_s* actor) {
  avatar::avatarInst_s* const picker = pinatajuice::pinatajuiceGetPickingUp(static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get()));
  if (picker == nullptr || picker->_pinata.tagClass != kTagClassCursor) {
    return;
  }
  cursor::cursorInst_s* const cursor = entity::CursorAvatarOf(picker)->player;
  if (cursor == nullptr) {
    return;
  }
  auto msg = NewMsg<supportPinataMsgAvatar_s>(kMsgCrateSent);
  msg.avatar = actor;
  SendTo(cursor, msg);
}
DETIP_NATIVE(sub_8258CFD0, supportPinataMsg_Send_CrateSent);

namespace {

// The live errors meShowLiveError has a text for (0x80140618 to 0x8014061B) and the character text table the lines
// come from. Whether the errors show as a popup with buttons instead is the word at 0x83DC25EC.
constexpr uint32_t kFirstLiveError = 0x80140618;
constexpr uint32_t kCharacterTextTable = 383;

}  // namespace

// supportPinataMsg_meShowLiveError(error, popup, pip, owner, callback, context): a live error's text shown once (+12
// marks it shown): as a popup (gameEventCreateButtonsAndPopup) or said by a character. The NAT error has a text for the
// moderate and strict types only; another type just marks it shown.
void supportPinataMsg_meShowLiveError(obj::objMsg_s* error, uint32_t* popup, uint32_t* pip, void* owner, game::gameEventPopupFunc callback, void* context) {
  supportPinataLiveError_s* const shown = reinterpret_cast<supportPinataLiveError_s*>(error);
  if (shown->shown != 0) {
    return;
  }
  uint32_t text = 69;
  switch (shown->code - kFirstLiveError) {
    case 0:
      text = 230;
      break;
    case 1:
      text = 231;
      break;
    case 2: {
      const int32_t nat = live::liveSessionGetNatType();
      if (nat == 1) {
        text = 232;
      } else if (nat == 2) {
        text = 233;
      } else {
        shown->shown = 1;
        return;
      }
      break;
    }
    case 3:
      text = 236;
      break;
    default:
      break;
  }
  if (ui::uiTutorialGetFrozen() != 0) {
    game::gameEventCreateButtonsAndPopup(popup, pip, owner, text, callback, context);
  } else {
    game::gameEventSendCharacterFromTable(kCharacterTextTable, text, nullptr, nullptr, nullptr, 1);
  }
  shown->shown = 1;
}
DETIP_NATIVE(sub_8258D050, supportPinataMsg_meShowLiveError);

// supportPinataXuiTextSetFormatted(box, value): the display box's amount text (+476) set to value printed as "%d" in
// the shared text buffer.
void supportPinataXuiTextSetFormatted(ui::uiShopDisplayBox_s* box, int32_t value) {
  char16_t* const buffer = ui::uiGetSharedTextBuffer();
  buffer[0] = 0;
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, kNumberFormat, value);
  ui::XuiTextElementSetText(&box->amountText, buffer);
}
DETIP_NATIVE(sub_82632810, supportPinataXuiTextSetFormatted);

// supportPinataXuiImageSetAsset(box, aid): the display box's item icon (+488) shown the asset aid (opened into its +520,
// the one it held closed first), or nothing without one.
uint32_t supportPinataXuiImageSetAsset(ui::uiShopDisplayBox_s* box, const uint8_t* aid) {
  Ptr<void>* const data = &box->unitB;
  if (data->get() != nullptr) {
    asset::assetManCloseData(data->get());
    *data = nullptr;
  }
  if (aid != nullptr) {
    *data = asset::assetManOpen_821D1CD0(aid);
  }
  // Stage 1 hands back what the image element call leaves in r3; the native one returns nothing.
  ui::uiXuiSystemImageElementSetTexture(box->iconItem, data->get());
  return 0;
}
DETIP_NATIVE(sub_82632878, supportPinataXuiImageSetAsset);

}  // namespace detip::native::support
