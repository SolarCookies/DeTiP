// game_event_netsync, native: game events sent to the other machines of the session and handled when they arrive.

#include "game/game_event/game_event_netsync.h"

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/game_event/game_event_netsync_pending.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/support/support_pinata_actor.h"
#include "game/ui/ui_loctext.h"

namespace detip::native::game_event {

namespace {

// The packs of a character event, in the pinata packs: a flag, the character and the line.
constexpr uint32_t kPackCharacter = 0x110;
constexpr uint32_t kPackLine = 0x150;

constexpr uint32_t kMsgCharacterEvent = 396;
constexpr uint32_t kMsgNewResident = 400;

// The lines a character event says with an argument, and what else it needs.
constexpr uint32_t kLineNameFirst = 15;  // lines 15, 19, 20 and 21: the first avatar's name
constexpr uint32_t kLineNameSecond = 19;
constexpr uint32_t kLineNameThird = 20;
constexpr uint32_t kLineNameFourth = 21;
constexpr uint32_t kLineTagName = 37;     // the first avatar's tag name
constexpr uint32_t kLineEggTagName = 65;  // character 385's line with the third avatar's tag name
constexpr uint32_t kLineAlertName = 175;  // an alert with the first avatar's name
constexpr uint32_t kCharacterEgg = 385;
constexpr uint32_t kNameLength = 36;
constexpr uint32_t kErrorBadMessage = 0x140A05;

constexpr uint32_t kNone = 0xFFFFFFFFu;

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete;
}

// The bits of a pack's first entry.
uint32_t FirstEntryBits(const net::netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// The running session of key 0.
platform::online::liveSessionInst_s* Session() {
  return platform::online::liveSessionsGetByKey(0);
}

}  // namespace

// gameEventNetSyncSendCharacterEvent(key, character, line, a, b, c): the character line event packed (the character,
// the line, then for each of the three avatars a flag and, when there is one, its id) and sent to the session, to
// everyone when key is negative, else to that machine.
void gameEventNetSyncSendCharacterEvent(uint32_t key, uint32_t character, uint32_t line, avatar::avatarInst_s* avatarA, avatar::avatarInst_s* avatarB, avatar::avatarInst_s* avatarC) {
  const net::netPackInst_s* characterPack = net::netPackPinataGetPack(kPackCharacter);
  const net::netPackInst_s* linePack = net::netPackPinataGetPack(kPackLine);
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  uint8_t* buffer = net::GetDataBuffer(1u);
  uint32_t value = character;
  net::netPackInstCompressTo(characterPack, buffer, &value, 0u, 0u);
  value = line;
  uint32_t bits = FirstEntryBits(characterPack);
  net::netPackInstCompressTo(linePack, buffer, &value, 0u, bits);
  bits += FirstEntryBits(linePack);
  for (avatar::avatarInst_s* avatar : {avatarA, avatarB, avatarC}) {
    value = avatar != nullptr ? 1u : 0u;
    net::netPackInstCompressTo(boolPack, buffer, &value, 0u, bits);
    bits += FirstEntryBits(boolPack);
    if (avatar != nullptr) {
      net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), bits, 1u);
      bits += net::kGameIdBits;
    }
  }
  const uint32_t mode = static_cast<int8_t>(key) < 0 ? 2u : 1u;  // the key's low byte, sign extended
  platform::online::liveSessionGroupSendMessage(Session(), mode, key, 1u, kMsgCharacterEvent, 6u, 0u, buffer, bits, 0u);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824C9B38, gameEventNetSyncSendCharacterEvent);

// gameEventNetSyncSendNewResident(a, avatar) (name proposed): the new resident event, the avatar's id, sent to everyone.
void gameEventNetSyncSendNewResident([[maybe_unused]] uint32_t unused, avatar::avatarInst_s* avatar) {
  uint8_t* buffer = net::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
  platform::online::liveSessionGroupSendMessage(Session(), 2u, kNone, 1u, kMsgNewResident, 6u, 0u, buffer, net::kGameIdBits, 0u);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CA320, gameEventNetSyncSendNewResident);

// gameEventNetSync_meHandleNewResident(msg, size) (name proposed): a new resident event from another machine: the
// avatar's id unpacked and, when the object is here, gameEventSendNewResident for it.
void gameEventNetSync_meHandleNewResident(const platform::online::liveMsg_s* msg, uint32_t size) {
  uint8_t* buffer = net::UnpackLiveMsg(msg, size);
  obj::gameIdComplete_s id = {};
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1u, 1u);
  if (owner != nullptr) {
    // The event's switches, the six words the original sets on its frame (the record's last two are left as they are
    // there; they are cleared here).
    uint32_t params[8] = {0u, 1u, 1u, 1u, 0u, 0u, 0u, 0u};
    game::gameEventSendNewResident(owner, 1u, reinterpret_cast<game::gameEventCharacterParams_s*>(params), 1u);
  }
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824CA3E8, gameEventNetSync_meHandleNewResident);

// meHandleCharacterEvent(msg, size): a character line event from another machine, unpacked as
// gameEventNetSyncSendCharacterEvent packed it (the character, the line, then for each of three avatars a flag and its
// id), and said here: the lines with an avatar's name or tag name through an argument list, line 175 as an alert, the
// rest from the character line table. 0x140A05 when line 65's third avatar is not here.
uint32_t meHandleCharacterEvent(const platform::online::liveMsg_s* msg, uint32_t size) {
  uint32_t result = 0;
  uint8_t* buffer = net::UnpackLiveMsg(msg, size);
  const net::netPackInst_s* characterPack = net::netPackPinataGetPack(kPackCharacter);
  const net::netPackInst_s* linePack = net::netPackPinataGetPack(kPackLine);
  uint32_t flag = 0;
  uint32_t character = 0;
  uint32_t line = 0;
  obj::gameIdComplete_s id = {};
  net::netPackInstCompressFrom(characterPack, buffer, &character, 0u, 0u);
  uint32_t bits = FirstEntryBits(characterPack);
  net::netPackInstCompressFrom(linePack, buffer, &line, 0u, bits);
  bits += FirstEntryBits(linePack);
  avatar::avatarInst_s* avatars[3] = {nullptr, nullptr, nullptr};
  for (avatar::avatarInst_s*& avatar : avatars) {
    bits += net::netPackPinataCompressBoolFrom(buffer, &flag, bits);
    if (flag != 0) {
      net::netPackCommonAvatarFrom(buffer, &id, bits, 1u);
      bits += net::kGameIdBits;
      avatar = game::gameIdFindOwner(&id, 1u, 1u);
    }
  }
  avatar::avatarInst_s* first = avatars[0];
  avatar::avatarInst_s* second = avatars[1];
  avatar::avatarInst_s* third = avatars[2];
  switch (line) {
    case kLineNameFirst:
    case kLineNameSecond:
    case kLineNameThird:
    case kLineNameFourth:
      if (first != nullptr) {
        ui::uiLocTextArgList_s* list = ui::uiLocTextArgListInit();
        const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<const pinatajuice::pinatajuiceInst_s*>(first->_teamData.get()));
        if (name == nullptr) {
          name = pinataobj::pinataobjGetLocName(first->_pinata.tag);
        }
        ui::uiLocTextArgListAddTextArg(list, name, kNameLength);
        game::gameEventSendCharacterFromTableArgList(character, line, first, second, third, list, 1u);
        ui::uiLocTextArgListRelease(list);
      }
      break;
    case kLineTagName:
      if (first != nullptr) {
        ui::uiLocTextArgList_s* list = ui::uiLocTextArgListInit();
        ui::uiLocTextArgListAddTagNameArg(list, first->_pinata.tag);
        game::gameEventSendCharacterFromTableArgList(character, line, first, nullptr, nullptr, list, 1u);
        ui::uiLocTextArgListRelease(list);
      }
      break;
    case kLineEggTagName:
      if (third != nullptr) {
        ui::uiLocTextArgList_s* list = ui::uiLocTextArgListInit();
        ui::uiLocTextArgListAddTagNameArg(list, third->_pinata.tag);
        game::gameEventSendCharacterFromTableArgList(kCharacterEgg, kLineEggTagName, first, nullptr, nullptr, list, 1u);
        ui::uiLocTextArgListRelease(list);
      } else {
        result = kErrorBadMessage;
      }
      break;
    case kLineAlertName:
      if (first != nullptr) {
        support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kLineAlertName, character, first);
      }
      break;
    default:
      game::gameEventSendCharacterFromTableEx(character, line, kNone, first, second, third, 0u, 0u, nullptr, 0u, 0u, 0u, 1u, kNone, 0u, kNone);
      break;
  }
  net::ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_824C9D48, meHandleCharacterEvent);

}  // namespace detip::native::game_event
