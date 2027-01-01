// entity_scenecontrol_pinata_mate_netsync, native: the mate scene controller's net sync. The host starts a romance's
// mini game on the box of the player it is for (message 385), kept there as a mating until the garden can launch it;
// the client sends the result back (386), and the cut scene alerts, the end of the cut scene, its interruption and the
// trouble alert go between them (387 to 390).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netsync_support.h"
#include "game/support/support_pinata_garden.h"

namespace detip::native::entity::scenecontrol {

namespace {

using netsync::kGameIdBits;

// The mate controller's live messages (their ids are the first field of the live message header).
constexpr uint32_t kMsgStartMinigame = 385;
constexpr uint32_t kMsgCompletedMinigame = 386;
constexpr uint32_t kMsgLaunchCutSceneAlert = 387;
constexpr uint32_t kMsgCutSceneFinished = 388;
constexpr uint32_t kMsgInterruptCutScene = 389;
constexpr uint32_t kMsgLaunchTroubleAlert = 390;
constexpr uint32_t kMsgIdMask = 0xFFFF;

// The character and line of the trouble alert.
constexpr uint32_t kCharacterTrouble = 383;
constexpr uint32_t kLineTrouble = 118;

// The game id of an object (its gameId at +20), packed at `bit` or unpacked there: the bits it took.
uint32_t PackGameId(uint8_t* buffer, const obj::gameIdComplete_s* gameId, uint32_t bit) {
  return net::netPackCommonAvatarTo(buffer, gameId, bit, 1);
}

uint32_t UnpackGameId(const uint8_t* buffer, obj::gameIdComplete_s* gameId, uint32_t bit) {
  return net::netPackCommonAvatarFrom(buffer, gameId, bit, 1);
}

// The instance of a game id (gameIdFindOwner(gameId, 1, 1)), as the avatar it is.
avatar::avatarInst_s* FindOwner(const obj::gameIdComplete_s* gameId) {
  return reinterpret_cast<avatar::avatarInst_s*>(game::gameIdFindOwner(gameId, 1, 1));
}

// The mate controller of a game id, as the mate controller it is.
entitySceneControlPinataMateInst_s* MateControllerForUser(const obj::gameIdComplete_s* uid) {
  return reinterpret_cast<entitySceneControlPinataMateInst_s*>(support::supportPinataSceneGetMateControllerForUser(uid));
}

// The eight byte value the net code packs stored as an asset id (the guest writes it as a big endian word).
void StoreXuidAsAid(uint8_t* aid, uint64_t value) {
  for (uint32_t i = obj::kAidSize; i-- > 0;) {
    aid[i] = static_cast<uint8_t>(value);
    value >>= 8;
  }
}

// Whether the mating's id is the game id `uid` (the inlined compare: the key byte, the id, the save and the byte after
// it).
bool MatingIs(const entitySceneControlPinataMating_s* mating, const obj::gameIdComplete_s* uid) {
  const obj::gameIdComplete_s& id = mating->controller;
  return static_cast<int8_t>(id.key) == static_cast<int8_t>(uid->key) && id.id == uid->id && id.unknown_03 == uid->unknown_03 && id.save == uid->save;
}

// The matings, as the blocks of the garden's list.
entitySceneControlPinataMating_s* MatingsBegin(ds::dsList2_s* matings) {
  return reinterpret_cast<entitySceneControlPinataMating_s*>(matings->base.get());
}

entitySceneControlPinataMating_s* MatingsEnd(ds::dsList2_s* matings) {
  return reinterpret_cast<entitySceneControlPinataMating_s*>(matings->top.get());
}

// The mating of the game id `uid`, null for none (the inlined search of the list).
entitySceneControlPinataMating_s* FindMating(const obj::gameIdComplete_s* uid) {
  ds::dsList2_s* const matings = support::supportPinataSceneGetMatings();
  entitySceneControlPinataMating_s* const end = MatingsEnd(matings);
  for (entitySceneControlPinataMating_s* mating = MatingsBegin(matings); mating < end; ++mating) {
    if (MatingIs(mating, uid)) {
      return mating;
    }
  }
  return nullptr;
}

// A game id copied (the inlined copy: nothing when the two are one).
void CopyGameId(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  *dst = *src;
}

// The music kept playing (1) into the mini game's scene, or let go again (0): the main tune's flirt tune and its
// stream, then the playing tune's ambient stream (the pushed tune, else the main one).
void HoldMusicStreams(uint8_t held) {
  audio::audioMusicPlayer_s* const base = audio::audioGetMusicPlayer();
  const int32_t flirtStream = audio::audioMusicPlayerGetFlirtStream(base);
  *audio::audioMusicPlayerGetFlirtIsSceneIndependent(base) = held;
  if (flirtStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(base, flirtStream) = held;
  }
  audio::audioMusicPlayer_s* tune = audio::audioGetMusicPlayerPushed();
  if (tune == nullptr) {
    tune = audio::audioGetMusicPlayer();
    if (tune == nullptr) {
      return;
    }
  }
  const int32_t ambientStream = audio::audioMusicPlayerGetAmbientStream(tune);
  if (ambientStream != -1) {
    *audio::audioMusicPlayerGetStreamKeepThroughSceneChange(tune, ambientStream) = held;
  }
}

}  // namespace

// entitySceneControlPinataMateNetSyncTick(): on a client, the first mating waiting to be launched starts its mini game
// once a mini game may launch and the drawn scene is the main garden: the music's streams held, the mini game launched
// from the active scene's garden, the mating no longer waiting.
void entitySceneControlPinataMateNetSyncTick() {
  if (!IsClient()) {
    return;
  }
  ds::dsList2_s* const matings = support::supportPinataSceneGetMatings();
  entitySceneControlPinataMating_s* const end = MatingsEnd(matings);
  for (entitySceneControlPinataMating_s* mating = MatingsBegin(matings); mating < end; ++mating) {
    if (mating->pending == 0 || support::supportPinataSceneCanLaunchMinigame() == 0) {
      continue;
    }
    if (support::supportSceneIsThisTheMainGardenScene(app::appSceneGetDrawnScene()) == 0) {
      continue;
    }
    HoldMusicStreams(1);
    // Retail quirk: with no active scene the garden is read from guest address 18944; natively there is no garden.
    app::appScene_s* const active = app::appSceneGetSceneById(1);
    garden::gardenMateLaunchMateMiniGame(active != nullptr ? SceneGarden(active) : nullptr, mating);
    mating->pending = 0;
    return;
  }
}
DETIP_NATIVE(sub_823E7C18, entitySceneControlPinataMateNetSyncTick);

// entitySceneControlPinataMateNetSyncGetActorIdsToMate(uid, first, second, script): the two actors' game ids of the
// mating of `uid` copied out, and its mini game script's asset id when `script` is given. 1 when there is such a
// mating, else 0.
uint32_t entitySceneControlPinataMateNetSyncGetActorIdsToMate(const obj::gameIdComplete_s* uid, obj::gameIdComplete_s* first, obj::gameIdComplete_s* second, uint8_t* script) {
  entitySceneControlPinataMating_s* const mating = FindMating(uid);
  if (mating == nullptr) {
    return 0;
  }
  CopyGameId(first, &mating->first);
  CopyGameId(second, &mating->second);
  if (script != nullptr) {
    std::memcpy(script, mating->scriptAid, obj::kAidSize);
  }
  return 1;
}
DETIP_NATIVE(sub_823E7D68, entitySceneControlPinataMateNetSyncGetActorIdsToMate);

// meGetMatingByUid(uid, index): the mating of a game id, and its index in *index (when given; -1 for none).
entitySceneControlPinataMating_s* meGetMatingByUid(const obj::gameIdComplete_s* uid, int32_t* index) {
  ds::dsList2_s* const matings = support::supportPinataSceneGetMatings();
  entitySceneControlPinataMating_s* const end = MatingsEnd(matings);
  if (index != nullptr) {
    *index = -1;
  }
  int32_t i = 0;
  for (entitySceneControlPinataMating_s* mating = MatingsBegin(matings); mating < end; ++mating, ++i) {
    if (!MatingIs(mating, uid)) {
      continue;
    }
    if (index != nullptr) {
      *index = i;
    }
    return mating;
  }
  return nullptr;
}
DETIP_NATIVE(sub_823E8D08, meGetMatingByUid);

// entitySceneControlPinataMateNetSyncSendStartMinigame(key, inst, first, second, script): the mini game started on the
// box of `key`: the controller's and the two actors' game ids and the script's asset id (its eight bytes read as a big
// endian word, as the guest holds it) sent there (message 385).
void entitySceneControlPinataMateNetSyncSendStartMinigame(uint32_t key, entitySceneControlPinataMateInst_s* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint64_t script) {
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  uint32_t bit = PackGameId(buffer, &inst->base.objInstance._id.complete, 0);
  PackGameId(buffer, &first->objectInstance._id.complete, bit);
  bit += kGameIdBits;
  PackGameId(buffer, &second->objectInstance._id.complete, bit);
  bit += kGameIdBits;
  const uint32_t bits = net::netPackPinataCompressXUIDTo(buffer, script, bit) + bit;
  netsync::SendToBox(key, kMsgStartMinigame, buffer, bits, netsync::kChannelGame);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E7EB0, entitySceneControlPinataMateNetSyncSendStartMinigame);

// entitySceneControlPinataMate_meHandleStartMinigame(msg, offset): message 385 received: a mating not known yet is
// added with the two actors' ids and the script, waiting to be launched.
void entitySceneControlPinataMate_meHandleStartMinigame(live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s uid{};
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  UnpackGameId(buffer, &uid, 0);
  if (FindMating(&uid) == nullptr) {
    auto* const mating = static_cast<entitySceneControlPinataMating_s*>(ds::dsList2Insert(support::supportPinataSceneGetMatings()));
    UnpackGameId(buffer, &mating->first, kGameIdBits);
    UnpackGameId(buffer, &mating->second, kGameIdBits * 2);
    uint64_t script = 0;
    net::netPackPinataCompressXUIDFrom(buffer, &script, kGameIdBits * 3);
    StoreXuidAsAid(mating->scriptAid, script);
    CopyGameId(&mating->controller, &uid);
    mating->load = -1;
    mating->pending = 1;
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E8030, entitySceneControlPinataMate_meHandleStartMinigame);

// entitySceneControlPinataMateNetSyncSendCompletedMinigame(uid, success, a, b, c): the mini game of the mating `uid`
// is over: the music's streams let go, the result sent to the host (the id, four flags and this box's session key,
// message 386) and the mating removed.
void entitySceneControlPinataMateNetSyncSendCompletedMinigame(const obj::gameIdComplete_s* uid, uint32_t success, uint32_t a, uint32_t b, uint32_t c) {
  HoldMusicStreams(0);
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  uint32_t bit = PackGameId(buffer, uid, 0);
  netsync::PackFlag(buffer, success, bit);
  for (const uint32_t flag : {a, b, c}) {
    bit += net::netPackInstGetFirstEntryBits(netsync::BoolPack());
    netsync::PackFlag(buffer, flag, bit);
  }
  bit += net::netPackInstGetFirstEntryBits(netsync::BoolPack());
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, bit) + bit;
  netsync::SendToHost(kMsgCompletedMinigame, buffer, bits, netsync::kChannelGame);
  netsync::ReleaseDataBuffer(buffer);
  int32_t index = 0;
  meGetMatingByUid(uid, &index);
  // Retail quirk: a mating not found has index -1, and the block before the first is removed; natively nothing is.
  if (index == -1) {
    return;
  }
  ds::dsList2_s* const matings = support::supportPinataSceneGetMatings();
  ds::dsList2RemoveBlockQuick(matings, matings->base.get() + static_cast<size_t>(matings->blockSize) * static_cast<uint32_t>(index));
}
DETIP_NATIVE(sub_823E81E8, entitySceneControlPinataMateNetSyncSendCompletedMinigame);

// entitySceneControlPinataMate_meHandleMinigameCompleted(msg, offset): message 386 received on the host: the result
// (four flags after the id, then the sender's session key) handed to the mate controller of the id.
void entitySceneControlPinataMate_meHandleMinigameCompleted(live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s uid{};
  uint32_t success = 0;
  uint32_t a = 0;
  uint32_t b = 0;
  uint32_t c = 0;
  uint8_t key[4] = {};
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  UnpackGameId(buffer, &uid, 0);
  uint32_t bit = net::netPackPinataCompressBoolFrom(buffer, &success, kGameIdBits) + kGameIdBits;
  bit += net::netPackPinataCompressBoolFrom(buffer, &a, bit);
  bit += net::netPackPinataCompressBoolFrom(buffer, &b, bit);
  bit += net::netPackPinataCompressBoolFrom(buffer, &c, bit);
  net::netPackCommonCompressSessionKeyFrom(buffer, key, bit);
  entitySceneControlPinataMateInst_s* const inst = MateControllerForUser(&uid);
  if (inst != nullptr) {
    entitySceneControlPinataMateHandleMinigameResult(inst, success, a, b != 0 ? 1u : 0u, c);
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E8460, entitySceneControlPinataMate_meHandleMinigameCompleted);

// entitySceneControlPinataMate_meHandleLaunchCutSceneAlert(msg, offset): message 387 received: the home of the second
// id gets the mating of the first for this box's user, and the house interior loads for the mating's two actors.
void entitySceneControlPinataMate_meHandleLaunchCutSceneAlert(live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s uid{};
  obj::gameIdComplete_s homeId{};
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  UnpackGameId(buffer, &uid, 0);
  UnpackGameId(buffer, &homeId, kGameIdBits);
  avatar::avatarInst_s* const home = FindOwner(&homeId);
  entityAvatarPinataHomeSetMatingByUser(home, LocalSessionKey(), &uid);
  netsync::ReleaseDataBuffer(buffer);
  // Retail quirk: with no mating of the id the fields are written and read at guest address 0; natively nothing loads.
  entitySceneControlPinataMating_s* const mating = FindMating(&uid);
  if (mating == nullptr) {
    return;
  }
  mating->load = -1;
  avatar::avatarInst_s* const first = FindOwner(&mating->first);
  avatar::avatarInst_s* const second = FindOwner(&mating->second);
  // The mate controller's uid and the mating's load word, which the cut scene alert answers into.
  support::supportPinataHouseLoadInteriorForMating(home, first, second, 1, &uid, reinterpret_cast<uint32_t*>(&mating->load));
}
DETIP_NATIVE(sub_823E8588, entitySceneControlPinataMate_meHandleLaunchCutSceneAlert);

// entitySceneControlPinataMate_meHandleCutSceneFinished(msg, offset): message 388 received: the mate controller of the
// id, while it is not removed and has its home and both stage actors, comes out (mode 17).
void entitySceneControlPinataMate_meHandleCutSceneFinished(live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s uid{};
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  UnpackGameId(buffer, &uid, 0);
  entitySceneControlPinataMateInst_s* const inst = MateControllerForUser(&uid);
  if (inst != nullptr && static_cast<int32_t>(inst->mode) != static_cast<int32_t>(kMateModeRemoved) && inst->mateHouse != nullptr) {
    // Retail reads a missing stage's slots at guest address 0; natively no stage has no actors.
    const support::supportPinataStage_s* const stage = inst->stage;
    if (stage != nullptr && support::supportPinataStageGetActor(stage, 0) != nullptr && support::supportPinataStageGetActor(stage, 1) != nullptr) {
      entitySceneControlPinataMate_meSetMode(inst, kMateModeComeOut);
    }
  }
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E8760, entitySceneControlPinataMate_meHandleCutSceneFinished);

// entityAvatarSceneControlPinataMateNetSyncSendInterruptCutScene(key, inst, interrupt): the cut scene of the mate
// controller interrupted (or not) on the box of `key` (message 389).
void entityAvatarSceneControlPinataMateNetSyncSendInterruptCutScene(uint32_t key, entitySceneControlPinataMateInst_s* inst, uint32_t interrupt) {
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  const uint32_t bit = PackGameId(buffer, &inst->base.objInstance._id.complete, 0);
  netsync::PackFlag(buffer, interrupt, bit);
  netsync::SendToBox(key, kMsgInterruptCutScene, buffer, net::netPackInstGetFirstEntryBits(netsync::BoolPack()) + bit, netsync::kChannelGame);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E8848, entityAvatarSceneControlPinataMateNetSyncSendInterruptCutScene);

// entityAvatarSceneControlPinataMateNetSyncSendLaunchTroubleAlert(key, avatar): the trouble alert of the avatar sent to
// the box of `key` (message 390, on the alert channel).
void entityAvatarSceneControlPinataMateNetSyncSendLaunchTroubleAlert(uint32_t key, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  PackGameId(buffer, &avatar->objectInstance._id.complete, 0);
  netsync::SendToBox(key, kMsgLaunchTroubleAlert, buffer, kGameIdBits, netsync::kChannelAlert);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823E89B8, entityAvatarSceneControlPinataMateNetSyncSendLaunchTroubleAlert);

// entitySceneControlPinataMate_meMateNetSyncMsgHandler(inst, msg, offset): a mate message received, by its id (read
// from the message itself through the live header pack): 385 to 388 to their handlers, 389 interrupts the cut scene of
// the id, 390 has character 383 say its trouble line (118) about the avatar. Always 0.
uint32_t entitySceneControlPinataMate_meMateNetSyncMsgHandler([[maybe_unused]] const void* inst, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t id = 0;
  net::netPackInstCompressFrom(net::liveMsgsInstGetHeaderPack(), reinterpret_cast<const uint8_t*>(msg), &id, 0, offset);
  switch (id & kMsgIdMask) {
    case kMsgStartMinigame:
      entitySceneControlPinataMate_meHandleStartMinigame(msg, offset);
      break;
    case kMsgCompletedMinigame:
      entitySceneControlPinataMate_meHandleMinigameCompleted(msg, offset);
      break;
    case kMsgLaunchCutSceneAlert:
      entitySceneControlPinataMate_meHandleLaunchCutSceneAlert(msg, offset);
      break;
    case kMsgCutSceneFinished:
      entitySceneControlPinataMate_meHandleCutSceneFinished(msg, offset);
      break;
    case kMsgInterruptCutScene: {
      uint32_t interrupt = 0;
      obj::gameIdComplete_s uid{};
      uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
      net::netPackPinataCompressBoolFrom(buffer, &interrupt, UnpackGameId(buffer, &uid, 0));
      netsync::ReleaseDataBuffer(buffer);
      support::supportPinataSceneInterruptMateCutScene(&uid, interrupt);
      break;
    }
    case kMsgLaunchTroubleAlert: {
      obj::gameIdComplete_s avatarId{};
      uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
      UnpackGameId(buffer, &avatarId, 0);
      avatar::avatarInst_s* const avatar = FindOwner(&avatarId);
      if (avatar != nullptr) {
        game::gameEventSendCharacterFromTable(kCharacterTrouble, kLineTrouble, avatar, nullptr, nullptr, 1);
      }
      netsync::ReleaseDataBuffer(buffer);
      break;
    }
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_823E8AE8, entitySceneControlPinataMate_meMateNetSyncMsgHandler);

}  // namespace detip::native::entity::scenecontrol
