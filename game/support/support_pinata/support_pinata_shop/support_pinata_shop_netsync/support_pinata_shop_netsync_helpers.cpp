// support_pinata_shop_netsync_helpers, native: the price quotes of the doctor and the tinker over the network. The host
// sends a client's player a quote for a callout (358); the client shows it as a picture in picture question and answers
// (359), paying when it accepts; the host hands the answer to the shop's scene control. Local only for now:
// platform::online reports no session, so nothing is sent or received, but the packing and the handlers are the
// original's.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_shop_support.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

constexpr uint32_t kMsgQuote = 358;
constexpr uint32_t kMsgQuoteReply = 359;
constexpr uint32_t kMsgQuoteAnswer = 584;

// The context each service's question hands its callback (the guest's words at 0x82BA47D4): the service itself.
constexpr uint32_t kQuoteContexts[kServiceCount] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

// The price's format (0x82134290), the size of the ui's text buffer the quote is printed to, and the questions by shop.
constexpr char16_t kPriceFormat[] = u"%u";
constexpr uint32_t kQuoteTextSize = 2048;
constexpr uint32_t kTableDoctor = 394;
constexpr uint32_t kTableTinker = 388;
constexpr uint32_t kDoctorQuote = 58;
constexpr uint32_t kDoctorTooDear = 53;
constexpr uint32_t kTinkerQuote = 181;
constexpr uint32_t kTinkerTooDear = 176;
constexpr uint32_t kStatAcceptedQuote = 9052;
constexpr uint64_t kNone64 = 0xFFFFFFFFFFFFFFFFull;

// The quote's answer (584) the doctor or the tinker takes: whether it was accepted (+4).
struct QuoteAnswerMsg_s {
  obj::objMsg_s head;
  uint32_t accepted;
};

// The quote text added to a localised text's arguments, with its terminator.
void AddTextArg(ui::uiLocTextArgList_s* list, const char16_t* text) {
  ui::uiLocTextArgListAddTextArg(list, text, static_cast<uint32_t>(xapi::lstrlenW(text)) + 1);
}

}  // namespace

// supportPinataShopNetSyncHelpersSendQuote(key, service, price, avatar): the host sends a client the price of a
// callout for an item.
void supportPinataShopNetSyncHelpersSendQuote(uint32_t key, uint32_t service, uint32_t price, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  AvatarTo(buffer, avatar, serviceBits);
  value = price;
  const uint32_t priceBit = serviceBits + kGameIdBits;
  live::netPackInst_s* const pricePack = net::netPackPinataGetValuePack();
  CompressTo(pricePack, buffer, &value, 0, priceBit);
  SendToMember(static_cast<uint8_t>(key), kMsgQuote, buffer, PackBits(pricePack) + priceBit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825966E0, supportPinataShopNetSyncHelpersSendQuote);

// _supportPinataShopNetSyncHelpersHandleQuote(msg, bit): a quote from the host: asked of the player when the item is
// known here, else refused at once.
void _supportPinataShopNetSyncHelpersHandleQuote(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t price = 0;
  uint32_t service = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  const uint32_t serviceBits = FirstEntryBits(servicePack);
  AvatarFrom(buffer, &id, serviceBits);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  CompressFrom(net::netPackPinataGetValuePack(), buffer, &price, 0, serviceBits + kGameIdBits);
  ReleaseDataBuffer(buffer);
  if (inst != nullptr) {
    meLaunchQuotePip(service, price, inst);
    return;
  }
  meSendQuoteReply(service, 0);
}
DETIP_NATIVE(sub_82596870, _supportPinataShopNetSyncHelpersHandleQuote);

// meSendQuoteReply(service, accepted): this box's answer to a quote.
void meSendQuoteReply(uint32_t service, uint32_t accepted) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  value = accepted != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &value, 0, serviceBits);
  SendToHost(kMsgQuoteReply, buffer, FirstEntryBits(boolPack) + serviceBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82596988, meSendQuoteReply);

// _supportPinataShopNetSyncHelpersHandleQuoteReply(msg, bit): a client's answer handed to the doctor or the tinker.
void _supportPinataShopNetSyncHelpersHandleQuoteReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint32_t accepted = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  net::netPackPinataCompressBoolFrom(buffer, &accepted, FirstEntryBits(servicePack));
  ReleaseDataBuffer(buffer);
  scene::sceneControl_s* control;
  if (service == kServiceDoctor) {
    control = garden::gardenMainGetDoctorController(garden::gardenMainGetGarden());
  } else if (service == kServiceTinker) {
    control = garden::gardenMainGetTinkerController(garden::gardenMainGetGarden());
  } else {
    return;
  }
  if (control == nullptr) {
    return;
  }
  avatar::avatarInst_s* const helper = service == kServiceDoctor ? entity::scenecontrol::entitySceneControlPinataDoctorGetActor(control) : entity::scenecontrol::entitySceneControlPinataTinkerGetActor(control);
  if (helper == nullptr) {
    return;
  }
  ShopMsgStorage storage;
  QuoteAnswerMsg_s* const answer = NewShopMsg<QuoteAnswerMsg_s>(storage, kMsgQuoteAnswer);
  answer->accepted = accepted;
  SendMsg(helper, &answer->head);
}
DETIP_NATIVE(sub_82596AB0, _supportPinataShopNetSyncHelpersHandleQuoteReply);

// meLaunchQuotePip(service, price, avatar): the quote asked of the local player as a picture in picture question of
// the doctor or the tinker (with the item's name at the tinker); a price the player cannot afford is refused at once.
void meLaunchQuotePip(uint32_t service, uint32_t price, avatar::avatarInst_s* avatar) {
  Workspace()->quotePrices[service] = price;
  ui::uiLocTextArgList_s* const list = ui::uiLocTextArgListInit();
  char16_t* const text = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(text, kQuoteTextSize, kPriceFormat, price);
  AddTextArg(list, text);
  uint32_t table;
  uint32_t entry;
  bool refuse;
  if (static_cast<int32_t>(service) == static_cast<int32_t>(kServiceDoctor)) {
    table = kTableDoctor;
    const bool afford = player::playerCreditsGetCanAfford(player::playerInstGetCurrentPlayer(), price) != 0;
    entry = afford ? kDoctorQuote : kDoctorTooDear;
    refuse = !afford;
  } else if (static_cast<int32_t>(service) == static_cast<int32_t>(kServiceTinker)) {
    table = kTableTinker;
    const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(avatar::avatarInstGetJuice(avatar));
    if (name == nullptr) {
      name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
    }
    libcmt::wcsncpy_s(text, kQuoteTextSize, name, kQuoteTextSize - 1);
    AddTextArg(list, text);
    const bool afford = player::playerCreditsGetCanAfford(player::playerInstGetCurrentPlayer(), price) != 0;
    entry = afford ? kTinkerQuote : kTinkerTooDear;
    refuse = !afford;
  } else {
    return;
  }
  game::gameEventSendCharacterFromTableEx(table, entry, kNone64, avatar, ui::uiGameGetIngameAllsObj(), 0, mePipFinishedCallBack, &kQuoteContexts[service], list, 0, 0, 0, 0, kNone64, 0, kNone64);
  ui::uiLocTextArgListRelease(list);
  if (refuse) {
    meSendQuoteReply(service, 0);
  }
}
DETIP_NATIVE(sub_82596BD0, meLaunchQuotePip);

// mePipFinishedCallBack(context): the player answered the quote of the service in context: accepted (its stat 9052) it
// is paid for, and the answer goes to the host.
void mePipFinishedCallBack(const uint32_t* context) {
  const uint32_t service = *context;
  const uint32_t accepted = supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAcceptedQuote, player::playerInstGetCurrentPlayer());
  if (accepted != 0) {
    player::playerCreditsDebit(player::playerInstGetCurrentPlayer(), Workspace()->quotePrices[service]);
  }
  meSendQuoteReply(service, accepted);
}
DETIP_NATIVE(sub_82596DD8, mePipFinishedCallBack);

}  // namespace detip::native::support
