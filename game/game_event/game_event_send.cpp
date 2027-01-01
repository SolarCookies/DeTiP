// game_event_send, native: the game events built and handed to the pinata support's game event message, and the ones
// that arrive from the other machines (stage 1 game/game_event/game_event_send.cpp).

#include "game/game_event/game_event_send.h"

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/award/award_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_ui.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/game/game.h"
#include "game/game_event/game_event_netsync.h"
#include "game/game_event/game_event_send_pending.h"
#include "game/garden/garden_main_ida.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::game {

namespace {

using support::supportPinataGameEvent_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kErrorBadMessage = 0x140A05;

// The event messages from the other machines (396 .. 404) and the ones sent from here.
constexpr uint32_t kMsgFirstEvent = 396;
constexpr uint32_t kMsgMate = 397;
constexpr uint32_t kMsgEggDelivery = 402;
constexpr uint32_t kMateBits = 63;  // three game ids

// The player stats the events read and set.
constexpr uint32_t kStatLadybirdResident = 9232;
constexpr uint32_t kStatFirstFight = 9044;
constexpr uint32_t kStatFirstResident = 9042;
constexpr uint32_t kStatRomanceValue = 9313;
constexpr uint32_t kStatHost = 9194;  // a line's done or set stat that is the host's
constexpr uint32_t kStatTagTutorialA = 9232;
constexpr uint32_t kStatTagTutorialB = 9190;
constexpr uint32_t kAutoStatMates = 5;
constexpr uint32_t kAutoStatCharacter = 21;
constexpr uint32_t kMsgPlayerStat = 647;

constexpr int32_t kTagButterfly = 136;  // a new resident of this tag also raises the follow up event
constexpr uint32_t kFollowUpNewButterfly = 6;
constexpr uint32_t kCharacterAutoStat = 400;  // a line of this character marks its auto stat
constexpr uint32_t kCharacterSighting = 383;
constexpr uint32_t kCharacterLevel = 400;
constexpr uint32_t kLineLevelReached = 188;
constexpr uint32_t kCharacterLevelUp = 383;
constexpr uint32_t kLineLevelUp = 87;
constexpr uint32_t kCharacterEgg = 385;
constexpr uint32_t kLineEggDelivered = 64;
constexpr uint32_t kJustForFunLevel = 9;  // the level the tutorial player of the just for fun mode is said to reach

// The character line table's lines that read more than their row: line 120 shows at once for two tags while their
// tutorial stats are set, and the lines from 81 (to 250) of the original's jump table always show as pips.
constexpr uint32_t kLineTagIntro = 120;
constexpr int32_t kTagIntroA = 65;
constexpr int32_t kTagIntroB = 140;
constexpr uint32_t kTableLineBase = 81;

// The level up line's text ("levelUpText", its tag "level" mangled with the level or "default"), and the tag whose
// pinata must be in the game for the level's own text.
constexpr const char* kLevelUpText = "levelUpText";
constexpr const char* kLevelTag = "level";
constexpr const char* kDefaultTag = "default";
constexpr int32_t kTagLevelText = 134;
constexpr uint32_t kLevelTextLength = 2048;  // the guest's two 2048 byte buffers (0x83E9ECB0, 0x83E9F4B0)
constexpr uint32_t kMangledTagLength = 256;

// The tags of the ladybird resident's script.
constexpr const char* kLadybird = "zz3ladybird";
constexpr const char* kResident = "resident";

// The pinata sighting search's filter (0x820DA08C, all zero).
constexpr scene::scenePinataSearchFlags_s kSightingFilter = {0, 0, 0};
constexpr int32_t kNoSightingTag = 1;  // supportPinataPermissions_meIsTagUnlocked: no tag to look for

constexpr float kRomanceScale = std::bit_cast<float>(0x3C23D70Au);  // 0.01f (820E62A4)

bool PlayerHasStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0;
}

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &avatar->objectInstance._id.complete;
}

const gameEventAlertParams_s* AlertParamsOf(const void* params) {
  return static_cast<const gameEventAlertParams_s*>(params);
}

// The event being sent and its alert's answer (gameEventGetSendingAnswer).
struct SendingAnswer {
  const supportPinataGameEvent_s* event = nullptr;
  uint32_t* answer = nullptr;
};

SendingAnswer& Sending() {
  static SendingAnswer sending;
  return sending;
}

// The event sent with its alert's answer kept beside it while the event goes out (to the scene and the ui, in the
// call): the alert the event makes writes its id there, as the original's does through the event's alert word 5.
uint32_t SendWithAnswer(const supportPinataGameEvent_s* event, const void* params) {
  SendingAnswer& sending = Sending();
  const SendingAnswer outer = sending;
  sending = {event, params != nullptr ? AlertParamsOf(params)->answer.get() : nullptr};
  const uint32_t result = support::supportPinataMsg_Send_GameEvent(event);
  sending = outer;
  return result;
}

// An event's alert words from the caller's parameters, or the defaults (shown, queued, with a pip, nothing else). The
// answer pointer goes beside the event instead (SendWithAnswer).
void SetAlertParams(uint32_t* alert, const gameEventAlertParams_s* params) {
  if (params != nullptr) {
    alert[0] = params->automatic;
    alert[1] = params->keepOpen;
    alert[2] = params->timed;
    alert[3] = params->dismissable;
    alert[4] = params->viewedCancelled;
    alert[5] = 0;
    alert[6] = params->returnMode;
    alert[7] = params->unknown_1C;
    return;
  }
  std::memset(alert, 0, support::kGameEventAlertWords * sizeof(uint32_t));
  alert[1] = 1;
  alert[2] = 1;
  alert[3] = 1;
}

// An event with its type set and everything else clear.
supportPinataGameEvent_s NewEvent(uint32_t type) {
  supportPinataGameEvent_s event = {};
  event.type = type;
  return event;
}

// Whether the line is one of the original's jump table that always shows as a pip (81, 89, 234, 235, 243, 247, 249 and
// 250).
bool AlwaysPip(uint32_t line) {
  switch (line - kTableLineBase) {
    case 0: case 8: case 153: case 154: case 162: case 166: case 168: case 169:
      return true;
    default:
      return false;
  }
}

// A number from 0 below count: the thread's seed stepped once, its float in 0..1 scaled by count and cut toward zero.
int32_t RandomBelow(int32_t count) {
  const float scale = static_cast<float>(count);
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  return ml::fpu::ConvertToInt32TowardZero(unit * scale);
}

// The character line table the ui system's pinata hook keeps.
const gameEventCharacterLine_s* CharacterTable() {
  const ui::uiSystemPinata_s* pinata = static_cast<const ui::uiSystemPinata_s*>(ui::uiSystemGetInst()->hookContext.get());
  return static_cast<const gameEventCharacterLine_s*>(pinata->characterEvents.get());
}

// The text of a line from its asset id list (an aidlist asset): the item at index, or a random one for a negative
// index, stepped through assetListGetNextAid (a step past the last item starts again at the first, as the original's
// did). Retail quirk: an empty list copies the asset id at guest address 0; natively the id is left clear.
void PickFromList(const uint8_t* list, int32_t index, uint8_t* aid) {
  const auto* const data = static_cast<const asset::assetList_s*>(asset::assetManOpen_821D1CD0(list));
  int32_t pick = index;
  if (index < 0) {
    int32_t count = 0;
    for (const uint8_t* next = asset::assetListGetNextAid(data, nullptr); next != nullptr; next = asset::assetListGetNextAid(data, next)) {
      ++count;
    }
    pick = RandomBelow(count);
  }
  const uint8_t* picked = asset::assetListGetNextAid(data, nullptr);
  for (; pick > 0; --pick) {
    picked = asset::assetListGetNextAid(data, picked);
  }
  if (picked != nullptr) {
    std::memcpy(aid, picked, 8);
  } else {
    std::memset(aid, 0, 8);
  }
  if (data != nullptr) {
    asset::assetManCloseData(data);
  }
}

// A player stat a line sets: the host's stat goes to the host as message 647, any other is set here.
void SetLineStat(int32_t stat) {
  if (static_cast<uint32_t>(stat) != kStatHost) {
    support::supportPinataMsg_Send_SetClearPlayerStat(static_cast<uint32_t>(stat), 1u);
    return;
  }
  player::playerInst_s* host = player::playerMainGetHost();
  if (host == nullptr) {
    return;
  }
  player::playerMsgStat_s msg;
  obj::objMsgInit(&msg.header, kMsgPlayerStat);
  msg.value = 1;
  msg.stat = kStatHost;
  player::playerInstSendMessage(host, &msg);
}

// The running session of key 0 runs and this machine does not host it.
bool RunningAsGuest() {
  return live::liveSessionInstIsHosting(0) == 0;
}

// The mature events switch (dword_82BA4C74), on in the image.
int32_t g_matureEventsOn = 1;

}  // namespace

// gameEventGetSendingAnswer(event): the answer word of the event's alert while the event is being sent, null for none
// or for another event.
uint32_t* gameEventGetSendingAnswer(const supportPinataGameEvent_s* event) {
  const SendingAnswer& sending = Sending();
  return event != nullptr && event == sending.event ? sending.answer : nullptr;
}

int32_t gameGetMatureEventsOn() {
  return g_matureEventsOn;
}

void gameSetMatureEventsOn(int32_t on) {
  g_matureEventsOn = on;
}

// meHandleCharacterXuidEvent(msg, size) (name proposed): a character line from another machine about an avatar and a
// player's XUID: the avatar's own character says it when the avatar is here.
void meHandleCharacterXuidEvent(live::liveMsg_s* msg, uint32_t size) {
  uint8_t* buffer = net::UnpackLiveMsg(reinterpret_cast<const platform::online::liveMsg_s*>(msg), size);
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  avatar::avatarInst_s* owner = gameIdFindOwner(&id, 1u, 1u);
  uint64_t xuid = 0;
  net::netPackPinataCompressXUIDFrom(buffer, &xuid, net::kGameIdBits);
  if (owner != nullptr) {
    // Retail passes the XUID's address as the line's asset id.
    gameEventSendCharacter(static_cast<uint32_t>(owner->_pinata.tag), reinterpret_cast<const uint8_t*>(&xuid), owner, nullptr, nullptr, nullptr, 0u, -1, 0u, -1, 0u);
  }
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CA6D0, meHandleCharacterXuidEvent);

// gameEventNetSyncHandleMessage(a, msg, size) (name proposed): a game event message from another machine, by the
// message id packed at its start (396 .. 404), to its handler. Unknown ids answer 0.
uint32_t gameEventNetSyncHandleMessage([[maybe_unused]] uint32_t unused, live::liveMsg_s* msg, uint32_t size) {
  const auto* online = reinterpret_cast<const platform::online::liveMsg_s*>(msg);
  uint32_t value = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), reinterpret_cast<const uint8_t*>(msg), &value, 0u, size);
  switch ((value & 0xFFFFu) - kMsgFirstEvent) {
    case 0:
      return game_event::meHandleCharacterEvent(online, size);
    case 1:
      gameEventSendMateRemote(msg, size);
      return 0;
    case 2:
      return generator2::generator2GeneratorHandleRemoteSighting(msg, size);
    case 3:
      return ui::uiGameAvatarNewResidentRemote(msg, size);
    case 4:
      game_event::gameEventNetSync_meHandleNewResident(online, size);
      return 0;
    case 5:
      return ui::uiGameAvatarNewVisitRemote(msg, size);
    case 6: {
      uint8_t* buffer = net::UnpackLiveMsg(online, size);
      obj::gameIdComplete_s id = {};
      net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
      net::ReleaseDataBuffer(buffer);
      if (avatar::avatarInst_s* egg = gameIdFindOwner(&id, 1u, 1u); egg != nullptr) {
        gameEventSendEggDeliveryAlert(egg);
        return 0;
      }
      return kErrorBadMessage;
    }
    case 7:
      return meHandleCharacterSighting(msg, size);
    case 8:
      meHandleCharacterXuidEvent(msg, size);
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824CA7C8, gameEventNetSyncHandleMessage);

// gameEventSendPinataScript(award, accepted, a): the pinata script event of an award; the ladybird resident's award
// counts as shown at once once the player has that stat. The guest answers the event's result; the one caller ignores
// it.
void gameEventSendPinataScript(const award::awardId_s* award, uint32_t accepted, [[maybe_unused]] uint32_t unused) {
  supportPinataGameEvent_s event = NewEvent(kGameEventPinataScript);
  event.fields[0].pointer = const_cast<award::awardId_s*>(award);
  event.fields[1].word = accepted;
  event.alert[1] = 1;
  event.alert[2] = 1;
  event.alert[3] = 1;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatLadybirdResident, player::playerInstGetCurrentPlayer()) != 0) {
    const char* name = award->string;
    if (std::strstr(name, kLadybird) != nullptr && std::strstr(name, kResident) != nullptr) {
      event.alert[0] = 1;
    }
  }
  support::supportPinataMsg_Send_GameEvent(&event);
}
DETIP_NATIVE(sub_824CA9A0, gameEventSendPinataScript);

// gameEventSendFight(first, second, start, winner, params): the fight event; the first fight also sets its player
// stat.
uint32_t gameEventSendFight(avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t start, uint32_t winner, gameEventFightParams_s* params) {
  supportPinataGameEvent_s event = NewEvent(kGameEventFight);
  event.fields[0].pointer = first;
  event.fields[1].pointer = second;
  event.fields[2].word = start;
  event.fields[3].word = winner;
  SetAlertParams(event.alert, AlertParamsOf(params));
  event.alert[2] = 0;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFirstFight, player::playerInstGetCurrentPlayer()) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstFight);
  }
  return SendWithAnswer(&event, params);
}
DETIP_NATIVE(sub_824CAA88, gameEventSendFight);

// gameEventSendMail(a, subject, body, sentTime, name, sender, data, flags): the mail event with its two 16 byte texts.
void gameEventSendMail([[maybe_unused]] uint32_t unused, const void* subject, const void* body, const void* sentTime, const void* name, uint32_t sender, void* data, uint32_t flags) {
  gameEventMail_s event = {};
  event.type = kGameEventMail;
  SetAlertParams(event.alert, nullptr);
  event.fields[0].pointer = const_cast<void*>(subject);
  event.fields[1].pointer = const_cast<void*>(body);
  event.fields[2].word = sender;
  event.fields[3].pointer = data;
  event.fields[4].word = flags;
  std::memcpy(event.sentTime, sentTime, kGameEventMailTextSize);
  std::memcpy(event.name, name, kGameEventMailTextSize);
  support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const supportPinataGameEvent_s*>(&event));
}
DETIP_NATIVE(sub_824CAB88, gameEventSendMail);

// gameEventSendMate(a, b, baby, id, send, params): the mate event here, and to the other machines too when send is set
// and this machine hosts the session (or there is none).
void gameEventSendMate(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* baby, const obj::gameIdComplete_s* id, uint32_t send, const void* params) {
  meGameEventSendMateLocal(a, b, baby, id, send, params);
  if (RunningAsGuest() || send == 0) {
    return;
  }
  uint8_t* buffer = net::GetDataBuffer(0u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(a), 0u, 1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(b), net::kGameIdBits, 1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(baby), 2 * net::kGameIdBits, 1u);
  net::SendToSession(kMsgMate, buffer, kMateBits);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CAC70, gameEventSendMate);

// gameEventSendMateRemote(msg, size): a mate event from another machine: its three avatars, when all are here, mate
// here too (without sending it on).
void gameEventSendMateRemote(live::liveMsg_s* msg, uint32_t size) {
  uint8_t* buffer = net::UnpackLiveMsg(reinterpret_cast<const platform::online::liveMsg_s*>(msg), size);
  avatar::avatarInst_s* owners[3] = {};
  for (uint32_t index = 0; index < 3; ++index) {
    obj::gameIdComplete_s id = {};
    net::netPackCommonAvatarFrom(buffer, &id, index * net::kGameIdBits, 1u);
    owners[index] = gameIdFindOwner(&id, 1u, 1u);
  }
  if (owners[0] != nullptr && owners[1] != nullptr && owners[2] != nullptr) {
    meGameEventSendMateLocal(owners[0], owners[1], owners[2], nullptr, 1u, nullptr);
  }
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CAD80, gameEventSendMateRemote);

// gameEventSendNewResident(actor, announce, params, send): the new resident event (the first one also shows at once
// when the player lacks its stat), a follow up event for a new butterfly, and the hosting machine sends it on. The
// guest returns nothing; 0 here.
uint32_t gameEventSendNewResident(avatar::avatarInst_s* actor, uint32_t announce, gameEventCharacterParams_s* params, uint32_t send) {
  supportPinataGameEvent_s event = NewEvent(kGameEventNewResident);
  event.fields[0].pointer = actor;
  event.fields[1].word = announce;
  event.fields[2].word = send;
  SetAlertParams(event.alert, AlertParamsOf(params));
  if (announce != 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFirstResident, player::playerInstGetCurrentPlayer()) == 0) {
    event.alert[0] = 1;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatFirstResident, 1u);
  SendWithAnswer(&event, params);
  if (announce != 0 && actor->_pinata.tag == kTagButterfly) {
    supportPinataGameEvent_s followUp = NewEvent(kGameEventFollowUp);
    followUp.alert[0] = kFollowUpNewButterfly;
    support::supportPinataMsg_Send_GameEvent(&followUp);
  }
  if (send != 0 && announce != 0 && live::liveSessionInstIsHosting(0) != 0) {
    game_event::gameEventNetSyncSendNewResident(kNone, actor);
  }
  return 0;
}
DETIP_NATIVE(sub_824CAEA8, gameEventSendNewResident);

// gameEventSendEvolve(actor, a, tag, alert): the evolve event. Answers the first word of its alert parameters.
uint32_t gameEventSendEvolve(avatar::avatarInst_s* actor, uint32_t a, int32_t tag, gameEventAlert_s* alert) {
  supportPinataGameEvent_s event = NewEvent(kGameEventEvolve);
  event.fields[0].pointer = actor;
  event.fields[1].word = a;
  event.fields[2].value = tag;
  SetAlertParams(event.alert, AlertParamsOf(alert));
  SendWithAnswer(&event, alert);
  return event.alert[0];
}
DETIP_NATIVE(sub_824CB008, gameEventSendEvolve);

// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g): a character line event; a line
// of character 400 also marks its auto stat.
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g) {
  if (character == kCharacterAutoStat) {
    support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(kAutoStatCharacter, static_cast<int32_t>(kCharacterAutoStat), 1u);
  }
  supportPinataGameEvent_s event = NewEvent(kGameEventCharacter);
  event.fields[0].pointer = const_cast<uint8_t*>(aid);
  event.fields[1].pointer = avatar;
  event.fields[2].word = character;
  event.fields[3].pointer = subject;
  event.fields[4].pointer = args;
  event.fields[5].word = c;
  event.fields[6].value = d;
  event.fields[7].word = e;
  event.fields[8].value = f;
  event.fields[9].word = g;
  SetAlertParams(event.alert, AlertParamsOf(params));
  return SendWithAnswer(&event, params);
}
DETIP_NATIVE(sub_824CB2B8, gameEventSendCharacter);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c): a table line about subject (an avatar or
// none), kept open when c is set.
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c) {
  return gameEventSendCharacterFromTableEx(character, line, kNone, avatar, allsObj, subject, nullptr, nullptr, nullptr, 0, 0, 0, c, kNone, 0, kNone);
}
DETIP_NATIVE(sub_824CB440, gameEventSendCharacterFromTable);

// gameEventSendCharacterFromTablePipCallback(character, line, a, ingame, b, callback, context, user): a table line
// with a pip callback, kept open, for the user given.
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, [[maybe_unused]] uint32_t unused1, void* ingame, [[maybe_unused]] uint32_t unused2, gameEventPipFunc callback, void* context, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, kNone, nullptr, ingame, nullptr, callback, context, nullptr, 0, 0, 0, 1, kNone, 0, user);
}
DETIP_NATIVE(sub_824CB4A0, gameEventSendCharacterFromTablePipCallback);

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen): a table line with
// text arguments.
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen) {
  return gameEventSendCharacterFromTableEx(character, line, kNone, avatar, ingame, subject, nullptr, nullptr, args, 0, 0, 0, keepOpen, kNone, 0, kNone);
}
DETIP_NATIVE(sub_824CB508, gameEventSendCharacterFromTableArgList);

// gameEventSendCharacterFromTableWithPlayerLevelOverlay(a, b, c, d, e, level): the level up line of character 383 with
// the level's text ("levelUpText", tag "level" mangled with the level, or "default") as its argument. The first five
// words are not read.
uint32_t gameEventSendCharacterFromTableWithPlayerLevelOverlay([[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, [[maybe_unused]] uint32_t d, [[maybe_unused]] uint32_t e, uint32_t level) {
  static char number[kLevelTextLength];
  static char16_t text[kLevelTextLength];
  uint8_t aid[8] = {};
  char tag[kMangledTagLength] = {};
  gameAssetRefGetAid(kLevelUpText, aid);
  void* const data = asset::assetManOpen_821D1CD0(aid);
  const auto* texts = static_cast<const loc::locText_s*>(data);
  int32_t found = 0;
  const bool usable = support::supportPinataTagIsUsable(kTagLevelText) != 0;
  if (usable) {
    std::snprintf(number, sizeof(number), "%d", static_cast<int32_t>(level));
    loc::meMangleTagName(kLevelTag, number, tag, static_cast<int32_t>(kMangledTagLength));
    found = loc::meGetStringFromTagInOpenAsset(texts, tag, text, kLevelTextLength, 1);
  }
  if (!usable || found == 0) {
    loc::meMangleTagName(kLevelTag, kDefaultTag, tag, static_cast<int32_t>(kMangledTagLength));
    loc::meGetStringFromTagInOpenAsset(texts, tag, text, kLevelTextLength, 0);
  }
  ui::uiLocTextArgList_s* list = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(list, text, kLevelTextLength);
  asset::assetManCloseData(data);
  const uint32_t result = gameEventSendCharacterFromTableEx(kCharacterLevelUp, kLineLevelUp, kNone, nullptr, nullptr, nullptr, nullptr, nullptr, list, 0, 0, 0, 1, level, 0, kNone);
  ui::uiLocTextArgListRelease(list);
  return result;
}
DETIP_NATIVE(sub_824CB568, gameEventSendCharacterFromTableWithPlayerLevelOverlay);

// gameEventSendCharacterFromTableArgListAButton(a, line, b, ingame, c, callback, context, d): a line of character 383
// that waits for the A button. The original reads seven arguments; its callers pass an eighth.
uint32_t gameEventSendCharacterFromTableArgListAButton([[maybe_unused]] uint32_t unused1, uint32_t line, [[maybe_unused]] uint32_t unused2, void* ingame, [[maybe_unused]] uint32_t unused3, gameEventPipFunc callback, void* context, [[maybe_unused]] uint32_t unused4) {
  return gameEventSendCharacterFromTableEx(kCharacterLevelUp, line, kNone, nullptr, ingame, nullptr, callback, context, nullptr, 0, 0, 1, 1, kNone, 0, kNone);
}
DETIP_NATIVE(sub_824CB6F8, gameEventSendCharacterFromTableArgListAButton);

// gameEventSendPlayerLevelChange(level, player, announce, show): the level change event; shown, the level up line and,
// when announced, character 400's line for the level category reached (level 9 for the tutorial player in the just
// for fun mode). -1 when not shown, else what the level up line answered.
uint32_t gameEventSendPlayerLevelChange(uint32_t level, player::playerInst_s* player, uint32_t announce, uint32_t show) {
  supportPinataGameEvent_s event = NewEvent(kGameEventPlayerLevelChange);
  event.alert[0] = level;
  support::supportPinataMsg_Send_GameEvent(&event);
  if (show == 0) {
    return kNone;
  }
  const uint32_t result = gameEventSendCharacterFromTableWithPlayerLevelOverlay(kCharacterLevelUp, kLineLevelUp, 0, 0, 0, level);
  if (announce != 0) {
    const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
    uint32_t reached = kJustForFunLevel;
    if (workspace->justForFunFlag == 0 || workspace->tutorialPlayer.get() != player) {
      reached = player->category;
    }
    gameEventSendCharacterFromTableEx(kCharacterLevel, kLineLevelReached, reached - 1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
  }
  return result;
}
DETIP_NATIVE(sub_824CBF40, gameEventSendPlayerLevelChange);

// meGameEventSendMateLocal(a, b, baby, id, counts, params): the mate event of a and b (the baby, id its game id). When
// it counts, the mates auto stat goes up (the first one shows at once) and the romance values of a and b are raised as
// a stat and cleared. The guest answers the event's result; the callers ignore it.
void meGameEventSendMateLocal(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* baby, const obj::gameIdComplete_s* id, uint32_t counts, const void* params) {
  supportPinataGameEvent_s event = NewEvent(kGameEventMate);
  event.fields[0].pointer = a;
  event.fields[1].pointer = b;
  event.fields[2].pointer = baby;
  // The baby's game id takes the 6 bytes from field 3, as on the guest (+48).
  obj::gameIdComplete_s* eventId = reinterpret_cast<obj::gameIdComplete_s*>(&event.fields[3]);
  if (id != nullptr) {
    std::memcpy(eventId, id, sizeof(obj::gameIdComplete_s));
  } else {
    eventId->id = 0;
    eventId->key = 0xFF;
    eventId->unknown_03 = 0;
    eventId->save = 0;
  }
  event.fields[5].value = baby->_pinata.tag;
  event.fields[6].word = counts;
  if (params != nullptr) {
    SetAlertParams(event.alert, AlertParamsOf(params));
  } else {
    event.alert[1] = 1;
    event.alert[3] = 1;
  }
  event.alert[2] = 0;
  if (counts != 0) {
    player::playerInst_s* active = player::playerInstGetCurrentPlayer();
    const int32_t aTag = a->_pinata.tag;
    if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatMates, aTag, active) == 0 && active != nullptr && active->permissions != 0) {
      event.alert[0] = 1;
    }
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatMates, aTag, 1);
    for (avatar::avatarInst_s* parent : {a, b}) {
      if (parent == nullptr) {
        continue;
      }
      pinataactor::pinataactorBodyInst_s* body = pinataactor::PinataBodyOf(actor::ActorOf(parent)->body);
      const float scaled = body->distanceTravelledSinceLastRomance * kRomanceScale;
      const uint32_t value = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(scaled)));
      support::supportPinataMsg_RaisePlayerStat(kStatRomanceValue, value);
      body->distanceTravelledSinceLastRomance = 0.0f;
    }
  }
  SendWithAnswer(&event, params);
}
DETIP_NATIVE(sub_824CC040, meGameEventSendMateLocal);

// gameEventSendCharacterFromTableWithArgs(character, line, a, ingame, b, c, callback, context, extraActions, user)
// (name proposed; the IDA name is gameEventSendCharacterFromTable): a table line with a pip callback, kept open, its
// last two words passed on as the pip's extra actions and user.
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, [[maybe_unused]] uint32_t unused1, avatar::avatarInst_s* ingame, [[maybe_unused]] uint32_t unused2, [[maybe_unused]] uint32_t unused3, gameEventPipFunc callback, void* context, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, kNone, nullptr, ingame, nullptr, callback, context, nullptr, 0, 0, 0, 1, kNone, extraActions, user);
}
DETIP_NATIVE(sub_824CB3D0, gameEventSendCharacterFromTableWithArgs);

uint32_t gameEventSendCharacterPip(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* ingame, uint32_t user) {
  const cheats::PipPopup popup(cheats::PipPopupSource::kCharacterLine);
  return ui::uiGameShowPipEx(ingame, character, 1u, 0u, aid, nullptr, nullptr, nullptr, 0u, 0u, 0u, user, 0u);
}

// gameEventSendEggDeliveryAlert(egg): the egg delivery line of character 385 (line 64) said with the egg's baby tag name
// as its argument, then, unless this machine is a guest of the running session, the egg's id sent to every member of
// the session (message 402). Retail quirk: an egg without stats reads its tag at guest address 852; natively an egg
// has its stats.
void gameEventSendEggDeliveryAlert(avatar::avatarInst_s* egg) {
  const int32_t tag = entity::EggBabyTag(egg);
  ui::uiLocTextArgList_s* list = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTagNameArg(list, tag);
  gameEventSendCharacterFromTableEx(kCharacterEgg, kLineEggDelivered, kNone, egg, nullptr, nullptr, nullptr, nullptr, list, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(list);
  if (RunningAsGuest()) {
    return;
  }
  uint8_t* buffer = net::GetDataBuffer(0u);
  const uint32_t bits = net::netPackCommonAvatarTo(buffer, GameIdOf(egg), 0u, 1u);
  net::SendToSessionMembers(kMsgEggDelivery, buffer, bits);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CB0B0, gameEventSendEggDeliveryAlert);

// meHandleCharacterSighting(msg, size): another machine sighted a pinata (an avatar and a player's XUID). The closest
// pinata in the garden of the tag the sighting counts against is hidden once (its draw hide count raised from zero or
// below), and character 383 says the avatar's sighting line. 0x140A05 when the avatar is not here.
uint32_t meHandleCharacterSighting(live::liveMsg_s* msg, uint32_t size) {
  uint8_t* buffer = net::UnpackLiveMsg(reinterpret_cast<const platform::online::liveMsg_s*>(msg), size);
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  avatar::avatarInst_s* owner = gameIdFindOwner(&id, 1u, 1u);
  uint64_t xuid = 0;
  net::netPackPinataCompressXUIDFrom(buffer, &xuid, net::kGameIdBits);
  net::ReleaseDataBuffer(buffer);
  if (owner == nullptr) {
    return kErrorBadMessage;
  }
  const int32_t tag = support::supportPinataPermissions_meIsTagUnlocked(owner->_pinata.tag);
  if (tag != kNoSightingTag) {
    if (app::appScene_s* garden = garden::gardenMainGetGardenScene(); garden != nullptr) {
      const ml::mlVec origin = {};
      avatar::avatarInst_s* pinata = scene::scenePinataSearchFindClosestPinataTag(garden, nullptr, &origin, tag, 0u, nullptr, &kSightingFilter, 0u, 0.0f);
      if (pinata != nullptr && pinata->_draw.hide <= 0) {
        pinata->_draw.hide += 1;
      }
    }
  }
  // Retail quirk: an owner without stats passes guest address 2624 as the line's asset id; natively none.
  stats::statsCommon_s* stats = pinataactor::OwnJuiceStats(owner);
  const uint8_t* aid = stats != nullptr ? stats::statsActorCommonGetAid(stats::StatsAs<stats::statsActorCommon_s>(stats)) : nullptr;
  gameEventAlertParams_s params = {};
  params.automatic = 1;
  params.timed = 1;
  params.dismissable = 1;
  gameEventSendCharacter(kCharacterSighting, aid, owner, reinterpret_cast<gameEventCharacterParams_s*>(&params), nullptr, nullptr, 0u, -1, 0u, -1, 0u);
  return 0;
}
DETIP_NATIVE(sub_824CA4C0, meHandleCharacterSighting);

// gameEventCharacterTableGetLine(line) (native only): a row of the character line table the ui system's pinata hook
// keeps, as callers read it inline (the alert's return to the main garden reads row 85 at +4760).
const gameEventCharacterLine_s* gameEventCharacterTableGetLine(uint32_t line) {
  return &CharacterTable()[line];
}

// gameEventSendCharacterFromTableEx(character, line, index, avatar, ingame, subject, callback, context, args, show, c,
// keepActions, keepOpen, d, extraActions, user): a line of the character line table said by the character. The line's
// text is its own asset id or one of its list's (the index given, or a random one for a negative index). A line the
// table disables, or whose done stat the player already has, is not said (-1). It shows as a pip (whose handle is
// answered) or as a character event; either way at once when the table, the caller or a clear first time stat says
// so. Afterwards the line's stats are set and cleared. A character event's answer is the id of the alert it makes,
// written through the alert's answer pointer (-1 when it makes none).
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, void* ingame, void* subject, gameEventPipFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  uint32_t result = kNone;
  gameEventCharacterLine_s entry = CharacterTable()[line];
  if (entry.disabled != 0) {
    return result;
  }
  if (entry.doneStat > 0) {
    player::playerInst_s* player = static_cast<uint32_t>(entry.doneStat) == kStatHost ? player::playerMainGetHost() : player::playerInstGetCurrentPlayer();
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(entry.doneStat), player) != 0) {
      return result;
    }
  }

  // The line's text.
  uint8_t aid[8] = {};
  if (asset::LoadAid(entry.aid) != 0) {
    std::memcpy(aid, entry.aid, sizeof(aid));
  } else {
    PickFromList(entry.aidList, static_cast<int32_t>(index), aid);
  }

  // Whether the line shows at once.
  uint32_t now = 0;
  if (entry.alwaysShow != 0 || show != 0) {
    now = 1;
  } else if (entry.firstTimeStat > 0) {
    now = PlayerHasStat(static_cast<uint32_t>(entry.firstTimeStat)) ? 0u : 1u;
  }
  if (line == kLineTagIntro) {
    if (PlayerHasStat(kStatTagTutorialA)) {
      if (avatar != nullptr && avatar->_pinata.tag == kTagIntroA) {
        now = 1;
      }
    } else if (PlayerHasStat(kStatTagTutorialB) && avatar != nullptr && avatar->_pinata.tag == kTagIntroB) {
      now = 1;
    }
  }

  uint32_t forcedPip = 0;
  if (AlwaysPip(line)) {
    forcedPip = 1;
    entry.pip = 1;
  }
  if (forcedPip != 0 || entry.pip != 0) {
    void* owner = ingame != nullptr ? ingame : ui::uiGameGetIngameAllsObj();
    // The pip calls its closed callback with the result and its value too (ui_xui_ingame_pip_types.h).
    const auto closed = reinterpret_cast<ui::uiGamePipClosedFunc>(reinterpret_cast<void (*)()>(callback));
    const cheats::PipPopup popup(cheats::PipPopupSource::kCharacterLine);  // native only: No Pip Popups, Ignore Alerts (game/cheats)
    result = ui::uiGameShowPipEx(owner, character, now == 0 ? 1u : 0u, now, aid, args, closed, context, 0u, keepActions, extraActions, user, forcedPip);
  } else {
    gameEventAlertParams_s params = {};
    params.automatic = now;
    params.keepOpen = keepOpen;
    params.timed = 1;
    params.dismissable = 1;
    params.answer = &result;
    // The guest's +24 and +28 carry the callback and its context, which the event's alert words can not carry
    // natively.
    gameEventSendCharacter(character, aid, avatar, reinterpret_cast<gameEventCharacterParams_s*>(&params), subject, args, c, static_cast<int32_t>(d), extraActions, static_cast<int32_t>(user), entry.eventArg);
  }

  if (entry.setStat > 0) {
    SetLineStat(entry.setStat);
  }
  if (entry.clearStat > 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(static_cast<uint32_t>(entry.clearStat), 0u);
  }
  return result;
}
DETIP_NATIVE(sub_824CB760, gameEventSendCharacterFromTableEx);

}  // namespace detip::native::game
