// entity_scenecontrol_pinata_netcorrect, native: the pinata net correct scene controller: the objects whose state
// changed are sent to the other boxes again a while later, the garden's objects every few seconds, and the corrections
// other boxes send are applied here.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/live/live_session/live_session_send.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMostCorrections = 10000;
constexpr float kCorrectSeconds = 4.0f;   // 0x8216118C, how long an entry stays
constexpr float kResendAt = 2.0f;         // 0x820E6F80, the seconds left at which an entry is sent again
constexpr uint8_t kKeyNone = 254;         // a session key byte of no cursor
constexpr uint32_t kKeyNoCursor = 0xFFFFFFFEu;  // -2, sent for no cursor

// The messages a correction goes out as.
constexpr uint32_t kMsgKey = 147;
constexpr uint32_t kMsgState = 228;
constexpr uint32_t kMsgAvatar = 488;

// The bits of a correction message's avatar id.
constexpr uint32_t kAvatarBits = 21;

// The net correct controller in play and the selecting flag (the guest's globals at 0x83DBDC28 and 0x83DBDC2C).
entitySceneControlPinataNetCorrectInst_s* gNetCorrect = nullptr;
int32_t gSelectingTarget = 0;

// A message buffer let go: the outbox buffer it is has its use count lowered.
void ReleaseDataBuffer(void* buffer) {
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}

// A received correction's cursor: the cursor of its session key among the cursors of the avatar's scene, null for no
// cursor (254).
cursor::cursorInst_s* KeyCursor(const avatar::avatarInst_s* avatar, uint8_t key) {
  if (key == kKeyNone) {
    return nullptr;
  }
  app::appScene_s* const scene = avatar->scene;
  cursor::cursorMain_s* const cursors = scene != nullptr ? scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)) : nullptr;
  return cursor::cursorMainGetCursor(cursors, key);
}

// Whether a correction from `cursor` replaces `other` (the cursor holding the object here): both, where there, have a
// player, and they differ.
bool CursorsDiffer(cursor::cursorInst_s* cursor, cursor::cursorInst_s* other) {
  if (cursor != nullptr && cursor::cursorInstGetPlayer(cursor) == nullptr) {
    return false;
  }
  if (other != nullptr && cursor::cursorInstGetPlayer(other) == nullptr) {
    return false;
  }
  return cursor != other;
}

// objIdIsLocal on a cursor's game id: -1 when this box owns it.
bool CursorIsLocal(cursor::cursorInst_s* cursor) {
  const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

// meGetSize(sizeInfo): an instance and its parameters (192 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataNetCorrectInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823F4A88, meGetSize);

// meInstConstruct(inst): the net correct controller in play, with its list of corrections, first sends on and its
// timer at 0. Always 1.
int32_t meInstConstruct(entitySceneControlPinataNetCorrectInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  gNetCorrect = inst;
  ds::dsList2ConstructX(&inst->entries, static_cast<int32_t>(sizeof(entitySceneControlPinataNetCorrectEntry_s)), 32, 0);
  inst->firstSend = 1;
  inst->timer = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_823F4B28, meInstConstruct);

// meInstDestruct(inst): the list emptied (its count and its end back at the start) and destructed; no net correct
// controller any more.
void meInstDestruct(entitySceneControlPinataNetCorrectInst_s* inst) {
  uint8_t* const start = inst->entries.base;
  inst->entries.listSize = 0;
  gNetCorrect = nullptr;
  inst->entries.top = start;
  ds::dsList2Destruct(&inst->entries);
}
DETIP_NATIVE(sub_823F4B88, meInstDestruct);

// entitySceneControlPinataNetCorrect_meInstMessage(inst, msg): a removed avatar (160) leaves the objects to correct;
// then the scene controller's handling.
void meInstMessage(entitySceneControlPinataNetCorrectInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarRemoved) {
    ds::dsList2_s* const list = &inst->entries;
    const avatar::avatarInst_s* const avatar = AsMsg<entitySceneControlMsgAvatar_s>(msg)->avatar;
    for (uint8_t* at = list->base; at < list->top.get(); at += sizeof(entitySceneControlPinataNetCorrectEntry_s)) {
      auto* const entry = reinterpret_cast<entitySceneControlPinataNetCorrectEntry_s*>(at);
      if (entry->avatar.get() == avatar) {
        entry->avatar = nullptr;
        ds::dsList2RemoveBlockQuick(list, entry);
        break;
      }
    }
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823F4D28, meInstMessage);

// entitySceneControlPinataNetCorrect_meReSendInfo(entry): the entry's avatar's state sent to every connected box, as
// the message its mode takes (a jump table on modes 0 to 42): 147 with the key (modes 0 and 2, the key when the
// state is 8), 228 with the state's flags and the key (most carried modes), nothing for mode 19, else 488 with the
// avatar alone.
void entitySceneControlPinataNetCorrect_meReSendInfo(entitySceneControlPinataNetCorrectEntry_s* entry) {
  uint8_t* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  avatar::avatarInst_s* const avatar = entry->avatar;
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  uint32_t bit = kAvatarBits;
  uint32_t message = kMsgAvatar;
  const uint32_t mode = avatar->_pinata.tagClass;
  const int32_t state = entry->state;
  switch (mode) {
    case 0:
    case 2: {
      message = kMsgKey;
      const uint32_t key = state == 8 ? static_cast<uint32_t>(entry->key) : kKeyNoCursor;
      bit = net::netPackCommonCompressSessionKeyTo(buffer, key, kAvatarBits) + kAvatarBits;
      break;
    }
    case 10: case 12: case 15: case 16: case 17: case 21: case 25: case 28: case 35: case 36: case 42: {
      message = kMsgState;
      uint32_t key = kKeyNoCursor;
      if (state == 0) {
        key = entry->key;
      } else if (state == 2 || state == 3) {
        bit = net::netPackPinataCompressBoolTo(buffer, state == 2 ? 1u : 0u, kAvatarBits) + kAvatarBits;
      }
      bit += net::netPackCommonCompressSessionKeyTo(buffer, key, bit);
      break;
    }
    case 27:
      message = kMsgState;
      bit = net::netPackPinataCompressBoolTo(buffer, state == 2 ? 1u : 0u, kAvatarBits) + kAvatarBits;
      break;
    case 13: {
      message = kMsgState;
      const bool open = state == 4 || state == 6;
      bit = net::netPackPinataCompressBoolTo(buffer, open ? 1u : 0u, kAvatarBits) + kAvatarBits;
      if (open) {
        bit += net::netPackPinataCompressBoolTo(buffer, state == 4 || state == 5 ? 1u : 0u, bit);
      }
      break;
    }
    case 19:
      ReleaseDataBuffer(buffer);
      return;
    default:
      break;
  }
  live::SendToSessionMembers(message & 0xFFFF, buffer, bit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823F4DB8, entitySceneControlPinataNetCorrect_meReSendInfo);

// entitySceneControlPinataNetCorrect_meInstTick(inst): each entry's seconds count down by its avatar's scene step; an
// entry crossing below 2 seconds is sent again (after its first correction, or when first sends are off), and one that
// ran out is taken off the list. Every 4 to 6 seconds (more while the network is busy) the garden's objects are
// corrected.
void entitySceneControlPinataNetCorrect_meInstTick(entitySceneControlPinataNetCorrectInst_s* inst) {
  ds::dsList2_s* const list = &inst->entries;
  uint8_t* end = list->top;
  for (uint8_t* at = list->base; at < end; at += sizeof(entitySceneControlPinataNetCorrectEntry_s)) {
    auto* const entry = reinterpret_cast<entitySceneControlPinataNetCorrectEntry_s*>(at);
    app::appScene_s* const scene = entry->avatar->scene;
    if (scene == nullptr) {
      continue;
    }
    const float before = entry->secondsLeft;
    const float step = SceneStep(scene);
    bool expired = false;
    const float left = entry->secondsLeft;
    if (left > 0.0f) {
      const float after = left - step;
      entry->secondsLeft = after;
      if (!(after > 0.0f)) {
        entry->secondsLeft = 0.0f;
        expired = true;
      }
    }
    if (!(before < kResendAt) && entry->secondsLeft < kResendAt) {
      if (entry->corrections > 1 || inst->firstSend == 0) {
        entitySceneControlPinataNetCorrect_meReSendInfo(entry);
      }
    }
    if (expired) {
      ds::dsList2RemoveBlockQuick(list, entry);
      at -= sizeof(entitySceneControlPinataNetCorrectEntry_s);
      end = list->top;
    }
  }
  const float step = SceneStep(inst->base.scene);
  const float timer = inst->timer + step;
  inst->timer = timer;
  const float idle = 1.0f - live::liveGetNetworkLoad();
  if (timer > idle * kResendAt + kCorrectSeconds) {
    inst->timer = 0.0f;
    entity::entityAvatarPinataToyNetSyncSendAllParts();
  }
}
DETIP_NATIVE(sub_823F4BB0, entitySceneControlPinataNetCorrect_meInstTick);

}  // namespace

// entitySceneControlPinataNetCorrectClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataNetCorrectClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataNetCorrect_meInstTick>;
  });
}
DETIP_NATIVE(sub_823F4AA0, entitySceneControlPinataNetCorrectClassFuncGet);

// entitySceneControlPinataNetCorrectAddObject(avatar, state, key): an avatar in a scene (not being removed) is put on
// the net correct controller's list (or found there): its state, key, four seconds to go and its count of
// corrections (at most 10000).
void entitySceneControlPinataNetCorrectAddObject(avatar::avatarInst_s* avatar, int32_t state, uint32_t key) {
  entitySceneControlPinataNetCorrectInst_s* const control = gNetCorrect;
  if (control == nullptr || avatar->deleteListNode.prevPtr != nullptr || avatar->scene == nullptr) {
    return;
  }
  ds::dsList2_s* const list = &control->entries;
  entitySceneControlPinataNetCorrectEntry_s* entry = nullptr;
  for (uint8_t* at = list->base; at < list->top.get(); at += sizeof(entitySceneControlPinataNetCorrectEntry_s)) {
    auto* const found = reinterpret_cast<entitySceneControlPinataNetCorrectEntry_s*>(at);
    if (found->avatar.get() == avatar) {
      entry = found;
      break;
    }
  }
  if (entry == nullptr) {
    entry = static_cast<entitySceneControlPinataNetCorrectEntry_s*>(ds::dsList2Insert(list));
    entry->corrections = 0;
  }
  entry->avatar = avatar;
  entry->state = state;
  entry->key = static_cast<uint8_t>(key);
  const uint32_t count = entry->corrections + 1;
  entry->corrections = count;
  entry->secondsLeft = kCorrectSeconds;
  if (count > kMostCorrections) {
    entry->corrections = kMostCorrections;
  }
}
DETIP_NATIVE(sub_823F5548, entitySceneControlPinataNetCorrectAddObject);

// entitySceneControlPinataNetCorrectHandleAvatarMsg(avatar, msg, size): a correction of an avatar in a scene (not
// being removed) by its mode: a box opened or closed (13), a prop turned on or set to mode 11 (27), a toy's mode 3 or
// 4 (42, when it has actions); else the cursor carrying it: a different cursor of a player takes it over (dropping it
// from the one here; a local cursor sends the drop, another is given the avatar to carry, landed first), and with no
// cursor the one here drops it.
void entitySceneControlPinataNetCorrectHandleAvatarMsg(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t size) {
  if (avatar->scene == nullptr || avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  uint8_t* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  const int32_t mode = static_cast<int32_t>(avatar->_pinata.tagClass);
  uint32_t flag;
  if (mode == 13) {
    uint32_t open;
    flag = 0;
    const uint32_t bit = net::netPackPinataCompressBoolFrom(buffer, &open, kAvatarBits) + kAvatarBits;
    if (open != 0) {
      net::netPackPinataCompressBoolFrom(buffer, &flag, bit);
      support::supportPinataMsg_Send_Open(avatar, flag);
    } else {
      support::supportPinataMsg_Send_Close(avatar);
    }
  } else if (mode == 27) {
    net::netPackPinataCompressBoolFrom(buffer, &flag, kAvatarBits);
    if (flag != 0) {
      entity::entityAvatarPinataPropTurnOn(avatar);
    } else {
      entity::entityAvatarPinataPropInst_s* const prop = entity::PropOf(avatar);
      if (prop->mode != entity::kPropModeTurningOff && prop->mode != entity::kPropModeOff) {
        prop->wantedMode = entity::kPropModeTurningOn;
        entity::entityAvatarPinataPropSetMode(avatar, entity::kPropModeTurningOff);
      }
    }
  } else if (mode == 42) {
    if (entity::entityAvatarPinataToyGetActions(avatar) != nullptr) {
      net::netPackPinataCompressBoolFrom(buffer, &flag, kAvatarBits);
      const bool on = flag != 0;
      entity::entityAvatarPinataToySetActions(avatar, on ? 0u : 1u);
      entity::entityAvatarPinataToySetMode(avatar, on ? 3u : 4u);
    }
  } else {
    uint8_t key;
    net::netPackCommonCompressSessionKeyFrom(buffer, &key, kAvatarBits);
    cursor::cursorInst_s* const cursor = KeyCursor(avatar, key);
    cursor::cursorInst_s* const other = cursor::cursorMainGetCursorCarryingAvatar(avatar);
    if (CursorsDiffer(cursor, other)) {
      if (cursor == nullptr) {
        cursor::cursorMarkerDrop(cursor::cursorInstGetMarker(other), 1);
      } else {
        if (other != nullptr) {
          cursor::cursorMarkerDrop(cursor::cursorInstGetMarker(other), 1);
        }
        if (CursorIsLocal(cursor)) {
          cursor::cursorMarkerNetSyncSendDrop(cursor, avatar, 0);
        } else {
          support::supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar);
          cursor::cursorMarkerCarry(cursor::cursorInstGetMarker(cursor), avatar, 1, 0, 0);
        }
      }
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823F5100, entitySceneControlPinataNetCorrectHandleAvatarMsg);

// entitySceneControlPinataNetCorrectHandleActorMsg(actor, msg, size): a correction of the cursor directing an actor
// in a scene (not being removed): a different cursor of a player takes it over (the one here recoils; the new one
// targets the actor and selects it, with the selecting flag up meanwhile), and with no cursor the one here recoils.
void entitySceneControlPinataNetCorrectHandleActorMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t size) {
  if (actor->scene == nullptr || actor->deleteListNode.prevPtr != nullptr) {
    return;
  }
  uint8_t* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  uint8_t key;
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, kAvatarBits);
  ReleaseDataBuffer(buffer);
  cursor::cursorInst_s* const cursor = KeyCursor(actor, key);
  cursor::cursorInst_s* const other = cursor::cursorMainGetCursorDirectingActor(actor);
  if (!CursorsDiffer(cursor, other)) {
    return;
  }
  if (cursor == nullptr) {
    cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(other), 0, 0);
    return;
  }
  if (other != nullptr) {
    cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(other), 0, 0);
  }
  cursor::meFillTargetInfoStructureEx(cursor::cursorInstGetTarget(cursor), actor, 0, 0, 1);
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  entity::entityAvatarPinataCursorSetTarget(marker->tokens[cursor::kMarkerTokenFirst], actor, 0, 1);
  gSelectingTarget = 1;
  cursor::_cursorMarkerSelectTarget(cursor::cursorInstGetMarker(cursor));
  gSelectingTarget = 0;
}
DETIP_NATIVE(sub_823F53B0, entitySceneControlPinataNetCorrectHandleActorMsg);

entitySceneControlPinataNetCorrectInst_s*& entitySceneControlPinataNetCorrectGetController() {
  return gNetCorrect;
}

int32_t* entitySceneControlPinataNetCorrectGetSelectingTarget() {
  return &gSelectingTarget;
}

void entitySceneControlPinataNetCorrectInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataNetCorrect, entitySceneControlPinataNetCorrectClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
