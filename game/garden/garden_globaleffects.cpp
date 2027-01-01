// garden_globaleffects, native: effects on the whole garden (stage 1 game/garden/garden_globaleffects.cpp): the
// weather the garden forces, how the effects are saved, and how the boxes of a session agree on the synced effects.

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/scene/scene_control.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The weather controller's object definition.
constexpr uint32_t kDefWeatherController = 142;

constexpr float kForcedWeatherValue = -1.0f;  // 820F5ABC

// gardenGlobalEffectsType_e of the first effect whose weather the garden forces, and the weather each leaves behind
// (the jump table at 824DE8D0, from type 5; 4 for the others).
constexpr uint32_t kFirstWeatherEffect = 5;
constexpr uint32_t kWeatherAfter[] = {0, 2, 1, 0, 1};
constexpr uint32_t kWeatherAfterOthers = 4;

// The save's names and the unit's node type.
constexpr const char* kNameRefCount = "refCount";  // 8211890C
constexpr const char* kNameValue = "value";        // 8210E790
constexpr const char* kNameUnit = "types";         // 82137894
constexpr uint32_t kUnitNodeType = static_cast<uint32_t>(-30535);

// The effects every box keeps in step (g_gardenGlobalEffects_syncedTypes, 820E6514); whether each is on is the
// garden's harvestMenu.ignored flag at its position.
constexpr int32_t kSyncedEffects[kSyncedEffectCount] = {17, 16, 25, 28, 36};

// The live messages: the synced effects' flags to one box (103), one effect switched (77), both on channel 6; the
// group send to everyone or to nobody, and the session key and flags of the direct send.
constexpr uint32_t kMsgSyncedEffects = 103;
constexpr uint32_t kMsgEffect = 77;
constexpr uint32_t kMsgChannel = 6;
constexpr uint32_t kSendToAll = 2;
constexpr uint32_t kSendToNobody = 0;
constexpr uint32_t kAnyMember = 0xFFFFFFFFu;
constexpr uint32_t kSessionKey = 101;

// The position of type in the synced effect table, -1 when it is not there.
int32_t SyncedEffectIndex(int32_t type) {
  for (uint32_t index = 0; index < kSyncedEffectCount; ++index) {
    if (kSyncedEffects[index] == type) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

// The garden's on flag of the synced effect at position.
//
// Retail quirk: a type not in the table has position -1, and the original reads and writes the word before the flags,
// the last base species' allowed flag of the bouncer board; natively that same flag is used, in the board's side table.
uint32_t* SyncedEffectFlag(gardenMain_s* garden, int32_t position) {
  if (position < 0) {
    return &gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[tags::kBaseSpeciesCount - 1];
  }
  return &garden->harvestMenu.ignored[position];
}

const uint32_t* SyncedEffectFlag(const gardenMain_s* garden, int32_t position) {
  if (position < 0) {
    return &gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[tags::kBaseSpeciesCount - 1];
  }
  return &garden->harvestMenu.ignored[position];
}

// The weather controller of the garden's scene.
entity::scenecontrol::entitySceneControlPinataWeatherControllerInst_s* WeatherController(const gardenMain_s* garden) {
  scene::sceneControl_s* controller = scene::sceneControlFindControllerFromObjDefId(&garden->scene->control, kDefWeatherController);
  return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataWeatherControllerInst_s*>(controller);
}

}  // namespace

// gardenGlobalEffects_meForceWeather(garden, type) (name proposed): the scene's weather controller starts the forced
// weather of effect type.
void gardenGlobalEffects_meForceWeather(const gardenMain_s* garden, uint32_t type) {
  entity::scenecontrol::entitySceneControlPinataWeatherController_meSetWeatherField(WeatherController(garden), type, kForcedWeatherValue);
}
DETIP_NATIVE(sub_824DE840, gardenGlobalEffects_meForceWeather);

// gardenGlobalEffects_meReleaseForcedWeather(garden, type) (name proposed): the scene's weather controller goes back
// from the forced weather of effect type, to the weather that type leaves behind (4 for a type it does not know).
void gardenGlobalEffects_meReleaseForcedWeather(const gardenMain_s* garden, uint32_t type) {
  entity::scenecontrol::entitySceneControlPinataWeatherControllerInst_s* controller = WeatherController(garden);
  const uint32_t slot = type - kFirstWeatherEffect;
  const uint32_t weather = slot <= 4 ? kWeatherAfter[slot] : kWeatherAfterOthers;
  entity::scenecontrol::meTickForcedWeather(controller, static_cast<int32_t>(weather));
}
DETIP_NATIVE(sub_824DE888, gardenGlobalEffects_meReleaseForcedWeather);

// gardenGlobalEffectsUnit_Serialise(stream, unit): the reference count and the value. Returns 1.
int32_t gardenGlobalEffectsUnit_Serialise(serialiseStream_s* stream, gardenGlobalEffectsUnit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenGlobalEffectsUnit_s)));
  serialise::RWInt(stream, &unit->refCount, kNameRefCount);
  serialise::RWFloat(stream, &unit->value, kNameValue);
  return 1;
}
DETIP_NATIVE(sub_824DE930, gardenGlobalEffectsUnit_Serialise);

// gardenGlobalEffectsWorkspace_Serialise(stream, workspace): the ten units, each a structure, in a serialising loop.
// Returns 1.
int32_t gardenGlobalEffectsWorkspace_Serialise(serialiseStream_s* stream, gardenGlobalEffectsWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenGlobalEffectsWorkspace_s)));
  stream->isSerialisingLoop = 1;
  for (gardenGlobalEffectsUnit_s& unit : workspace->types) {
    serialise::RWStructure(stream, &unit, kNameUnit, kUnitNodeType, 1u, gardenGlobalEffectsUnit_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824DEA20, gardenGlobalEffectsWorkspace_Serialise);

// gardenGlobalEffectsNetSyncSendActive(address) (name proposed): which of the synced effects are on, a bool each, sent
// to the member at address.
void gardenGlobalEffectsNetSyncSendActive(void* address) {
  const gardenMain_s* garden = gardenMainGetGarden();
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t bits = 0;
  for (const int32_t type : kSyncedEffects) {
    uint32_t value = gardenGlobalEffectsIsSyncedEffectActive(garden, type) != 0 ? 1u : 0u;
    net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, bits);
    bits += FirstEntryBits(kBoolPack);
  }
  live::liveMsgsOutboxSendEx(0u, kSessionKey, 1u, kMsgSyncedEffects, kMsgChannel, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DEAF0, gardenGlobalEffectsNetSyncSendActive);

// gardenGlobalEffectsNetSyncHandleActive(msg, offset) (name proposed): the synced effects' flags read from a received
// message into the garden.
//
// Retail quirk: the original does not test for a garden and writes through guest address 0 without one; natively the
// flags are only read with a garden.
void gardenGlobalEffectsNetSyncHandleActive(live::liveMsg_s* msg, uint32_t offset) {
  gardenMain_s* garden = gardenMainGetGarden();
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  uint32_t bits = 0;
  for (const int32_t type : kSyncedEffects) {
    uint32_t value = 0;
    net::netPackInstCompressFrom(Pack(kBoolPack), buffer, &value, 0u, bits);
    const uint32_t active = value != 0 ? 1u : 0u;
    bits += FirstEntryBits(kBoolPack);
    if (garden != nullptr) {
      *SyncedEffectFlag(garden, SyncedEffectIndex(type)) = active;
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DEC08, gardenGlobalEffectsNetSyncHandleActive);

// gardenGlobalEffectsNetSyncSendEffect(type, active) (name proposed): one effect switched on or off, sent to the
// session of group 0 (to everyone, or to nobody when this box is a client of a running session).
void gardenGlobalEffectsNetSyncSendEffect(uint32_t type, uint32_t active) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = type;
  net::netPackInstCompressTo(Pack(kEffectPack), buffer, &value, 0u, 0u);
  value = active != 0 ? 1u : 0u;
  const uint32_t typeBits = net::netPackPinataGetWord(kEffectPackBits);
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, typeBits);
  const uint32_t bits = FirstEntryBits(kBoolPack) + typeBits;
  live::liveSessionInst_s* const session = live::liveSessionsGetGroupZero();
  const uint32_t sendTo = SendsToAll() ? kSendToAll : kSendToNobody;
  live::liveSessionGroupSendMessage(session, sendTo, kAnyMember, 1u, kMsgEffect, kMsgChannel, nullptr, buffer, bits, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DED30, gardenGlobalEffectsNetSyncSendEffect);

// gardenGlobalEffectsNetSyncHandleEffect(msg, offset) (name proposed): one effect switched on or off by another box:
// the garden's flag for it set, the effect's indicator on the screen shown or hidden, and the message passed on unless
// this box is a client of a running session.
//
// Retail quirk: the original does not test for a garden and writes through guest address 0 without one; natively the
// flag is only set with a garden.
void gardenGlobalEffectsNetSyncHandleEffect(live::liveMsg_s* msg, uint32_t offset) {
  gardenMain_s* garden = gardenMainGetGarden();
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  uint32_t type = 0;
  uint32_t active = 0;
  net::netPackInstCompressFrom(Pack(kEffectPack), buffer, &type, 0u, 0u);
  net::netPackPinataCompressBoolFrom(static_cast<const uint8_t*>(buffer), &active, net::netPackPinataGetWord(kEffectPackBits));
  const int32_t position = SyncedEffectIndex(static_cast<int32_t>(type));
  if (garden != nullptr) {
    *SyncedEffectFlag(garden, position) = active;
  }
  // The open harvest menu's portrait of the effect turned on or off, its cross shown while it is on.
  if (ui::HarvestMenu_s* menu = *ui::uiHarvestMenuGetOpen(); menu != nullptr) {
    for (ui::HarvestMenuPortraitRow_s& row : menu->portraits.rows) {
      ui::HarvestMenuEffect_s* effect = row.effect;
      if (effect != nullptr && static_cast<int32_t>(type) == effect->type) {
        effect->active = active;
        ui::XuiElementSetShow(row.cross, active);
        break;
      }
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  if (IsClientOfRunningSession()) {
    return;
  }
  gardenGlobalEffectsNetSyncSendEffect(type, active);
}
DETIP_NATIVE(sub_824DEE58, gardenGlobalEffectsNetSyncHandleEffect);

// gardenGlobalEffectsIsSyncedEffectActive(garden, type) (name proposed): the garden's flag for a synced effect type (a
// type not in the table reads the word before the flags, as the original does).
//
// Retail quirk: the original does not test for a garden and reads guest address 0x8BC on without one; natively there
// is no flag then and the effect reads as off.
uint32_t gardenGlobalEffectsIsSyncedEffectActive(const gardenMain_s* garden, int32_t type) {
  if (garden == nullptr) {
    return 0;
  }
  return *SyncedEffectFlag(garden, SyncedEffectIndex(type));
}
DETIP_NATIVE(sub_824DEFF0, gardenGlobalEffectsIsSyncedEffectActive);

}  // namespace detip::native::garden
