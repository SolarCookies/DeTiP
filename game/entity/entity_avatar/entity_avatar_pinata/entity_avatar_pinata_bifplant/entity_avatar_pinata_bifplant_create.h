#pragma once

// entity_avatar_pinata_bifplant_create, native: what the plant and the tree share (stage 1 entity_avatar_support.h's
// plant namespace and CreateBifComponents): the bif parts built from the stats' bif spec, and the plant fields their
// digital object create messages carry. Versions 1 and 2 share one layout of those fields after the pinata avatar's
// create params; the bif part's params follow it.
//
// The helpers are templates on the class's own part, which names the shared fields as the plant does (mode,
// wantedMode, prevMode, isHappy, isPermanentlyHappy, watermeter, lifespan, colourDisp, isPastGrowthSpurt,
// curGrowthStage, numCatalystsAdded, maturity, receivedBoostFertiliser, and animCounter, factory, collaboration,
// growingBifPartCount, numGrowthStages, partGrowthStages for the bif parts).
//
// The create params are the guest's unpacked bytes: the pinata avatar's part has no native layout yet, so its bytes
// keep the guest's count, and the bif part's blocks (the net module's) are walked by the size each records.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::entity::plant {

using platform::online::netPackInst_s;

// The lifespan a create message carries (bifLifespan's net sync data, 24 bytes): its last four times, its mode and the
// mode before.
struct plantLifespanSync_s {
  float timeUntilOldAge;
  float timeUntilDieing;
  float timeUntilDead;
  float excludedSurfaceTime;
  int32_t mode;
  int32_t prevMode;
};

// The plant's part of a digital object create message's params (76 bytes; version 2 adds its flags after it).
struct plantCreatePart_s {
  int32_t mode;                      // +0x00 entry 0
  int32_t wantedMode;                // +0x04 entry 1
  int32_t prevMode;                  // +0x08 entry 2
  uint32_t isPastGrowthSpurt;        // +0x0C entry 3
  uint32_t isPermanentlyHappy;       // +0x10 entry 4
  uint32_t receivedBoostFertiliser;  // +0x14 entry 5
  int32_t numCatalystsAdded;         // +0x18 entry 7
  int32_t curGrowthStage;            // +0x1C entry 6
  uint32_t lifespanValid;            // +0x20 set once the lifespan is read
  plantLifespanSync_s lifespan;      // +0x24
  uint32_t hasLevel;                 // +0x3C entry 8: the water level follows
  float level;                       // +0x40
  uint32_t watered;                  // +0x44 entry 11: isHappy
  int32_t maturity;                  // +0x48 entry 12
};

// The bif part's params after the plant's: a count and that many blocks, each recording its size at its +12.
struct plantBifParams_s {
  uint32_t count;
};

// The pinata avatar's part of the version 1 and 2 create params (pinataavatarDOV2NetSyncGetCreateParamsSize, 82512050,
// reports 272; _pinataavatarDOV2NetSyncGetCreateParamsSize, 82512598, 200), the scene state at +24 of version 1's.
inline constexpr uint32_t kPinataAvatarDOV1ParamsSize = 272;
inline constexpr uint32_t kPinataAvatarDOV2ParamsSize = 200;
inline constexpr uint32_t kPinataAvatarSceneStateOffset = 24;

// A plant's version 1 create params (the bif part at +352 on the guest).
struct plantDOV1CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarDOV1ParamsSize];  // +0x000
  uint32_t bifBits;                                   // +0x110 entry 9: the bits the bif part took
  plantCreatePart_s part;                             // +0x114
  plantBifParams_s bif;                               // +0x160
};

// A plant's version 2 create params (the flags at +280, the bif part at +284 on the guest).
struct plantDOV2CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarDOV2ParamsSize];  // +0x000
  uint32_t bifBits;                                   // +0x0C8
  plantCreatePart_s part;                             // +0x0CC
  uint32_t flags;                                     // +0x118 entry 13: the top five cheat flags
  plantBifParams_s bif;                               // +0x11C
};

// The scene state a version 1 create names (the pinata avatar's params +24).
inline int32_t DOV1SceneState(const plantDOV1CreateParams_s* params) {
  int32_t state;
  std::memcpy(&state, params->pinataavatar + kPinataAvatarSceneStateOffset, sizeof(state));
  return state;
}

// What differs between the two versions: the class's pack, the bif part's pack functions, the water level's pack and
// the lifespan's pack functions.
using BifPackFunc = void (*)(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
using BifUnpackFunc = void (*)(obj::objInst_s* obj, plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
using LifespanToFunc = void (*)(bif::bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
using LifespanFromFunc = void (*)(plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

struct CreateVersion {
  netPackInst_s* pack;
  BifPackFunc bifPack;
  BifUnpackFunc bifUnpack;
  netPackInst_s* levelPack;
  LifespanToFunc lifespanTo;
  LifespanFromFunc lifespanFrom;
};

// The bits a pack instance takes.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

// The create message packed at *offset: the bif part after room for the class's pack, the class's fields (the bif
// part's size and a "has the level" flag among them), the water level, the lifespan. `extra(to, scratch)` packs the
// version's own entries after entry 12.
template <typename Part, typename Extra>
void PackCreate(const CreateVersion& version, avatar::avatarInst_s* avatar, Part* part, uint8_t* buffer, uint32_t* offset, Extra extra) {
  uint32_t hasLevel = 1;
  uint32_t scratch = 0;
  const uint32_t start = *offset;
  const uint32_t bifStart = start + PackBits(version.pack);
  *offset = bifStart;
  version.bifPack(avatar, buffer, offset);
  scratch = *offset - bifStart;
  auto to = [&](const void* data, uint32_t index) { platform::online::netPackInstCompressTo(version.pack, buffer, data, index, start); };
  to(&part->mode, 0);
  to(&part->wantedMode, 1);
  to(&part->prevMode, 2);
  to(&part->isPastGrowthSpurt, 3);
  to(&part->isPermanentlyHappy, 4);
  to(&part->receivedBoostFertiliser, 5);
  to(&part->curGrowthStage, 6);
  to(&part->numCatalystsAdded, 7);
  to(&hasLevel, 8);
  to(&scratch, 9);
  scratch = part->isHappy != 0 ? 1u : 0u;
  to(&scratch, 11);
  to(&part->maturity, 12);
  extra(to, scratch);
  if (hasLevel != 0) {
    const float level = part->watermeter.level;
    platform::online::netPackInstCompressTo(version.levelPack, buffer, &level, 0, *offset);
    *offset += PackBits(version.levelPack);
  }
  version.lifespanTo(&part->lifespan, buffer, offset);
}

// The create message unpacked into the params part: the class's fields, the bif part (into bif), the water level when
// sent, the lifespan (marked valid). `extra(from)` unpacks the version's own entries after entry 12.
template <typename Extra>
void UnpackCreate(const CreateVersion& version, obj::objInst_s* obj, uint32_t* bifBits, plantCreatePart_s* part, plantBifParams_s* bif, const uint8_t* buffer, uint32_t* offset, Extra extra) {
  auto from = [&](void* data, uint32_t index) { platform::online::netPackInstCompressFrom(version.pack, buffer, data, index, *offset); };
  from(&part->mode, 0);
  from(&part->wantedMode, 1);
  from(&part->prevMode, 2);
  from(&part->isPastGrowthSpurt, 3);
  from(&part->isPermanentlyHappy, 4);
  from(&part->receivedBoostFertiliser, 5);
  from(&part->curGrowthStage, 6);
  from(&part->numCatalystsAdded, 7);
  from(&part->hasLevel, 8);
  from(bifBits, 9);
  from(&part->watered, 11);
  from(&part->maturity, 12);
  extra(from);
  *offset += PackBits(version.pack);
  version.bifUnpack(obj, bif, buffer, offset);
  if (part->hasLevel != 0) {
    platform::online::netPackInstCompressFrom(version.levelPack, buffer, &part->level, 0, *offset);
    *offset += PackBits(version.levelPack);
  }
  part->lifespanValid = 1;
  version.lifespanFrom(&part->lifespan, buffer, offset);
}

// A create params size: the bytes up to the bif part, then the bif part: its count and that many parts' create params,
// each its own size long (on the guest the parts follow the count and their sizes are at their +12; natively the parts
// start at their alignment and the size is objNetSyncCreateParams_s's, as the net module lays them out).
uint32_t CreateParamsSize(const plantBifParams_s* bif, uint32_t bytesBefore);

// The created plant takes the class's fields from the params part.
template <typename Part>
void ExecuteFields(Part* plant, const plantCreatePart_s* part) {
  plant->mode = part->mode;
  plant->wantedMode = part->wantedMode;
  plant->prevMode = part->prevMode;
  plant->isPastGrowthSpurt = part->isPastGrowthSpurt;
  plant->isPermanentlyHappy = part->isPermanentlyHappy;
  plant->receivedBoostFertiliser = part->receivedBoostFertiliser;
  plant->curGrowthStage = part->curGrowthStage;
  plant->numCatalystsAdded = part->numCatalystsAdded;
  plant->isHappy = part->watered;
  plant->maturity = part->maturity;
}

// The lifespan's times and modes from a create message.
inline void CopyLifespan(bif::bifLifespan_s* lifespan, const plantLifespanSync_s* sync) {
  lifespan->timeUntilOldAge = sync->timeUntilOldAge;
  lifespan->timeUntilDieing = sync->timeUntilDieing;
  lifespan->timeUntilDead = sync->timeUntilDead;
  lifespan->excludedSurfaceTime = sync->excludedSurfaceTime;
  lifespan->mode = sync->mode;
  lifespan->prevMode = sync->prevMode;
}

// Then the water level when it was sent, and the lifespan.
template <typename Part>
void ExecuteLevelAndLifespan(Part* plant, const plantCreatePart_s* part) {
  if (part->hasLevel != 0) {
    bif::bifWatermeterSetLevel(&plant->watermeter, part->level);
  }
  CopyLifespan(&plant->lifespan, &part->lifespan);
}

// The sway (the colour displacement) a plant of its kind starts in: reason 4 for kinds 4, 9 and 12, reason 2 for kind
// 14 (kind 11 goes by its wanted mode, kinds 18 and 19 by its previous mode), its blend timer then set to the
// reason's -x + x (0, or NaN for no number).
template <typename Part>
void ResetSway(Part* plant) {
  int32_t kind = plant->mode;
  if (kind == 11) {
    kind = plant->wantedMode;
  } else if (kind > 17 && kind <= 19) {
    kind = plant->prevMode;
  }
  bif::bifColourDisp_s* disp = &plant->colourDisp;
  switch (static_cast<uint32_t>(kind) - 4u) {
    case 0:
    case 5:
    case 8:
      SetColourTarget(disp, 4);
      break;
    case 10:
      SetColourTarget(disp, 2);
      break;
    default:
      return;
  }
  const float x = disp->spec.reasons[disp->targetReason].blendTime;
  const float negated = -x;
  disp->blendTimer = negated + x;
}

// The bif parts of a plant or tree built from its stats' bif spec (`specAid`): the spec parser and the factory made,
// the factory's stream `owner` (a read stream while a garden loads, else null), the growth stage groups made cleared,
// the collaboration built with the part's anim counter and the anim aid stem, the spec's asset closed and the parser
// freed. Without an owner the part takes the factory's count of parts in existence.
template <typename Part>
void CreateBifComponents(avatar::avatarInst_s* avatar, Part* part, serialise::serialiseStream_s* owner, const uint8_t* specAid, const char* animName) {
  using Stage = std::remove_reference_t<decltype(*part->partGrowthStages.get())>;
  auto* spec = static_cast<bif::bifSpecInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecInst_s))));
  spec->parents.prevPtr = nullptr;
  spec->parents.nextPtr = nullptr;
  bif::bifSpecInstReset(spec);
  auto* factory = static_cast<bif::bifFactory_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifFactory_s))));
  factory->partsInExistanceCount = 0;
  factory->nextUid = 1;
  factory->stream = owner;
  part->factory = factory;
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, specAid, sizeof(aid));
  const auto* items = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(aid));
  auto* stages = static_cast<Stage*>(gl::glMemAlloc(static_cast<uint32_t>(part->numGrowthStages) * static_cast<uint32_t>(sizeof(Stage))));
  part->partGrowthStages = stages;
  for (int32_t i = 0; i < part->numGrowthStages; ++i) {
    std::memset(&part->partGrowthStages.get()[i], 0, offsetof(Stage, finishedGrowing));
  }
  auto* entries = reinterpret_cast<bif::bifSpecInstCollaborationEntry_s*>(part->partGrowthStages.get());
  part->collaboration = bif::bifSpecInstCreateBifCollaboration(spec, items, avatar, part->factory, part->animCounter, animName, entries, part->numGrowthStages);
  asset::assetManCloseData(items);
  gl::glMemFree(spec);
  if (owner == nullptr) {
    part->growingBifPartCount = static_cast<int32_t>(part->factory->partsInExistanceCount);
  }
}

}  // namespace detip::native::entity::plant
