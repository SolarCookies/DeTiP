// entity_avatar_pinata_paving, native: the paving slabs the player lays in the garden: their class, their placing and
// snapping, their light (the disco slabs' colours and sounds), their messages and their save. Their net sync is in
// entity_avatar_pinata_paving/entity_avatar_pinata_paving_netsync.cpp.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/garden/garden_types.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_tree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

// The disco slabs: tags 1441 to 1446, a colour index of 0 or 6 added, so twelve colours (0x82BD6798) and twelve lit
// colours (+48), RGBA with red in the high byte.
constexpr int32_t kFirstDiscoTag = 1441;
constexpr int32_t kLastDiscoTag = 1446;
constexpr uint32_t kColourStep = 6;
constexpr uint32_t kDiscoColours[12] = {0x050A3CFF, 0x3C0500FF, 0x003700FF, 0x414100FF, 0x505050FF, 0x410A41FF, 0x053C3CFF, 0x3C140AFF, 0x283C0AFF, 0x3C2D0FFF, 0x1E283CFF, 0x19053CFF};
constexpr uint32_t kDiscoLitColours[12] = {0x2D3CFFFF, 0xFF1400FF, 0x14FF14FF, 0xFFFF0AFF, 0xFFFFFFFF, 0xFF3CFFFF, 0x05FFFFFF, 0xFF8C14FF, 0xAAFF46FF, 0xFFB464FF, 0x8CC8FFFF, 0x6419FFFF};

// The light sounds of the disco slabs (128 byte cue names after the lit colours, 0x82BD67F8): a note per colour, a
// chord per colour from 12 on for a slab whose hit points are below 60.
constexpr const char* kLitSounds[24] = {
    "XACT_CUE_DISCOPAVING_NOTE_C", "XACT_CUE_DISCOPAVING_NOTE_D", "XACT_CUE_DISCOPAVING_NOTE_E", "XACT_CUE_DISCOPAVING_NOTE_F", "XACT_CUE_DISCOPAVING_NOTE_G", "XACT_CUE_DISCOPAVING_NOTE_A",
    "XACT_CUE_DISCOPAVING_NOTE_CSHARP", "XACT_CUE_DISCOPAVING_NOTE_DSHARP", "XACT_CUE_DISCOPAVING_NOTE_FSHARP", "XACT_CUE_DISCOPAVING_NOTE_GSHARP", "XACT_CUE_DISCOPAVING_NOTE_ASHARP", "XACT_CUE_DISCOPAVING_NOTE_B",
    "XACT_CUE_DISCOPAVING_CHORD_C", "XACT_CUE_DISCOPAVING_CHORD_D", "XACT_CUE_DISCOPAVING_CHORD_E", "XACT_CUE_DISCOPAVING_CHORD_F", "XACT_CUE_DISCOPAVING_CHORD_G", "XACT_CUE_DISCOPAVING_CHORD_A",
    "XACT_CUE_DISCOPAVING_CHORD_CSHARP", "XACT_CUE_DISCOPAVING_CHORD_DSHARP", "XACT_CUE_DISCOPAVING_CHORD_FSHARP", "XACT_CUE_DISCOPAVING_CHORD_GSHARP", "XACT_CUE_DISCOPAVING_CHORD_ASHARP", "XACT_CUE_DISCOPAVING_CHORD_B",
};
constexpr uint32_t kLitSoundSetSize = 12;
constexpr int32_t kLowHitPoints = 60;

// The juice's props that keep a slab in its tick tree, and the one a placed slab has (8).
constexpr uint32_t kPropsAwakeFlags = 0x00200000 | 0x4 | 0x8;
constexpr uint32_t kPropsPlaced = 0x8;

// The garden's diggable surface cells: 129 a row, four to a paving square.
constexpr int32_t kDiggableCells = 129;

// The messages the paving handles.
constexpr uint32_t kMsgLive = 124;            // a live message: the colour (240) a session member sent
constexpr uint16_t kMsgColour = 240;
constexpr uint32_t kMsgLifted = 160;
constexpr uint32_t kMsgInserted = 163;
constexpr uint32_t kMsgLanded = 173;
constexpr uint32_t kMsgPlaced = 279;
constexpr uint32_t kMsgTickTreeOn = 317;
constexpr uint32_t kMsgTickTreeFollow = 318;  // the tick tree status the crate that unpacked it gives (+12)
constexpr uint32_t kMsgRegister = 319;
constexpr uint32_t kMsgNextColour = 455;      // kind 9 at +16
constexpr uint32_t kNextColourKind = 9;
constexpr uint32_t kMsgCanPlace = 479;
constexpr uint32_t kMsgTickTreeSet = 679;

constexpr float kSnapTolerance = 0.7f;   // 0x8204E438

// The message layouts the paving reads (guest offsets in the comments).
struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct HolderMsg {  // 318: the avatar meant (+4) and the crate that unpacked it (+12)
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint32_t unknown_08;
  Ptr<avatarInst_s> holder;
};

garden::gardenMain_s* Garden(const avatarInst_s* paving) {
  return avatar_support::PinataAvatarOf(paving)->juice.garden;
}

// The index of a disco slab's colour: its tag from 1441 plus its colour index.
uint32_t DiscoIndex(const avatarInst_s* paving) {
  return static_cast<uint32_t>(paving->_pinata.tag) + PavingOf(paving)->alternativeColourIndex - static_cast<uint32_t>(kFirstDiscoTag);
}

// The juice's colour set, when it has a juice.
void SetJuiceColour(avatarInst_s* paving, uint32_t colour) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(paving);
  if (juice != nullptr) {
    juice->colour.rgb = colour;
  }
}

// A disco slab's normal colour given to its juice and the juice told to keep it. (Without a juice the original writes
// guest address 500.)
void ApplyDiscoColour(avatarInst_s* paving) {
  SetJuiceColour(paving, kDiscoColours[DiscoIndex(paving)]);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(paving);
  if (juice != nullptr) {
    juice->colour.persistentRGB = 1;
  }
}

// Whether a slab registers with the garden on a surface type: 0, 9, 12, 13 and 15.
bool TakesPaving(int32_t surfaceType) {
  switch (surfaceType) {
    case 0:
    case 9:
    case 12:
    case 13:
    case 15:
      return true;
    default:
      return false;
  }
}

// The slab lifted out of the garden's paving grid (message 160 on a registered slab): its grid square cleared, a
// disco slab's column and row counts lowered, and the slab no longer registered.
void UnregisterFromGarden(avatarInst_s* paving) {
  entityAvatarPinataPavingInst_s* part = PavingOf(paving);
  garden::gardenMain_s* garden = Garden(paving);
  ml::mlVec pos{};
  int32_t column = 0;
  int32_t row = 0;
  avatar::avatarPosGet(paving, &pos);
  garden::gardenPaving_meGetPavingArrayIndicesForPos(garden, &pos, &column, &row);
  *garden::gardenMainGetPavingSquare(garden, column, row) = nullptr;
  if (part->isDiscoPaving != 0) {
    uint32_t* columnCount = garden::gardenMainGetPavingColumnCount(garden, column);
    uint32_t* rowCount = garden::gardenMainGetPavingRowCount(garden, row);
    --*columnCount;
    --*rowCount;
  }
  part->registeredWithGarden = 0;
}

// The constructor slot and the size the class reports.
void GetSize(obj::objSizeInfo_s* sizeInfo) {
  entityAvatarPinataPaving_meGetSizeNative(sizeInfo);
}

// The create size slot: the guest's function returning 1 (sub_8237ACF8).
uint32_t CreateSizeOne([[maybe_unused]] const obj::objInst_s* inst) {
  return 1;
}

void Tick(avatarInst_s* paving) {
  entityAvatarPinataPaving_meInstTick(paving);
}

}  // namespace

// meOnImpact_4(avatar, other, pos, dir, b, force, threshold): a slab's impact is the pinata impact handler's (a jump),
// typed as the juice's onImpact the home and the toy hand it to.
void meOnImpact_4(avatarInst_s* avatar, avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold) {
  support::supportPinataImpactHandleImpact(avatar, other, pos, dir, b, force, threshold);
}
DETIP_NATIVE(sub_82347648, meOnImpact_4);

// The slab's size (native only: the guest's getSize slot is the camera target's, 8231FB10, which reports 3792 and 616
// bytes): its instance and the pinata avatar's parameters.
void entityAvatarPinataPaving_meGetSizeNative(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataPavingInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataPavingClassFuncGet() (IDA: entityAvatarPinataPaving_ClassFuncInit): the slab's function table, the
// pinata avatar's with the slab's own functions over it, filled on the first call (the init is inlined): its size,
// construction, messages, tick and draw, its move (the table's slot at +0xC0) and its create net sync set (the create's
// size a function returning 1, its params size the fence's).
obj::objFunc_s* entityAvatarPinataPavingClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataPavingInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = GetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataPaving_meInstConstruct>;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataPaving_meInstMessage>;
    // The slot at +0xC0 holds the move call; the shared pinataavatarFunc_s still types it as a void call of the avatar.
    table.funcs->extra = reinterpret_cast<pinataavatar::pinataavatarExtraFunc>(reinterpret_cast<void (*)()>(entityAvatarPinataPaving_meGetMovePosRot));
    table.funcs->avatar.tickX = Tick;
    table.funcs->avatar.draw = fence::j_pinataavatarInstDraw;
    obj::objNetSyncFunctionSet_s& create = objFuncs.netsync[obj::kSetCreate];
    create.netSyncPackGeneric = entityAvatarPinataPavingNetSyncPackCreate;
    create.netSyncUnpackGeneric = entityAvatarPinataPavingNetSyncUnpackCreate;
    create.netSyncGetGenericSize = CreateSizeOne;
    create.netSyncGetGenericParamsSize = _entityAvatarPinataFenceNetSyncGetCreateParamsSize;
    create.netSyncGenericExecute = entityAvatarPinataPavingNetSyncCreateExecute;
  });
}
DETIP_NATIVE(sub_82350FA8, entityAvatarPinataPavingClassFuncGet);

// entityAvatarPinataPaving_meInstConstruct(paving, params, fromStream): the juice's placing and impact callbacks, the
// disco flag of tags 1441 to 1446 (whose juice gets the slab's colour), and the slab snapped to its nearest axis.
// Returns 1.
uint32_t entityAvatarPinataPaving_meInstConstruct(avatarInst_s* paving, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(paving);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetCanPlaceHere(juice, entityAvatarPinataPaving_meGetCanPlaceHere);
    juice->onImpact = meOnImpact_4;
    pinatajuice::pinatajuiceInstSetOnImpactSecond(juice, meOnImpact_4);
  }
  entityAvatarPinataPavingInst_s* part = PavingOf(paving);
  part->registeredWithGarden = 0;
  part->litCount = 0;
  const int32_t tag = paving->_pinata.tag;
  part->isDiscoPaving = (tag >= kFirstDiscoTag && tag <= kLastDiscoTag) ? 1u : 0u;
  part->alternativeColourIndex = 0;
  const int32_t axis = pinatajuice::meGetAxisClosestToCurrentAngle(pinatajuice::JuiceOf(paving));
  pinataobj::pinataobjSnapToAxis(paving, static_cast<uint32_t>(axis));
  if (part->isDiscoPaving != 0) {
    ApplyDiscoColour(paving);
  }
  return 1;
}
DETIP_NATIVE(sub_82351088, entityAvatarPinataPaving_meInstConstruct);

// entityAvatarPinataPaving_meInstTick(paving): a slab (not a decoy) whose juice does not keep it there leaves its tick
// tree once, then the pinata avatar's tick.
void entityAvatarPinataPaving_meInstTick(avatarInst_s* paving) {
  if (support::supportPinataObjIsDecoy(paving) == 0) {
    const uint32_t props = pinatajuice::JuiceOf(paving)->props;
    if ((props & kPropsAwakeFlags) == 0 && paving->notAddedToTickTree == 0) {
      ds::dsTreeNodeRemove(&paving->tickTreeNode);
      paving->notAddedToTickTree = 1;
    }
  }
  pinataavatar::pinataavatarInstTick(paving);
}
DETIP_NATIVE(sub_82351190, entityAvatarPinataPaving_meInstTick);

// entityAvatarPinataPaving_meGetMovePosRot(paving, pos, outPos, rot, outRot, keep): the move's position snapped to the
// garden's paving grid, unless `keep` is set. Returns 1.
uint32_t entityAvatarPinataPaving_meGetMovePosRot(avatarInst_s* paving, [[maybe_unused]] const ml::mlVec* pos, ml::mlVec* outPos, [[maybe_unused]] const ml::mlRot_s* rot, [[maybe_unused]] ml::mlRot_s* outRot, uint32_t keep) {
  if (keep == 0) {
    support::supportPinataSurfaceSnapPosition(Garden(paving), outPos);
  }
  return 1;
}
DETIP_NATIVE(sub_823518E0, entityAvatarPinataPaving_meGetMovePosRot);

// entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(paving): whether the slab registers
// with the garden when it is put in: on the surface types (its juice's owner kind) 0, 9, 12, 13 and 15.
uint32_t entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(const avatarInst_s* paving) {
  return TakesPaving(avatar_support::PinataAvatarOf(paving)->juice.owner) ? 1u : 0u;
}
DETIP_NATIVE(sub_82351A98, entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality);

// entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(paving): the slab registered with its
// garden at its position.
void entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(avatarInst_s* paving) {
  garden::gardenMain_s* garden = Garden(paving);
  if (garden == nullptr) {
    return;
  }
  ml::mlVec pos{};
  avatar::avatarPosGet(paving, &pos);
  garden::gardenPavingRegisterPavingtAtPos(garden, paving, &pos, 0u);
  PavingOf(paving)->registeredWithGarden = 1;
}
DETIP_NATIVE(sub_82351B10, entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality);

// entityAvatarPinataPavingNextColour(paving) (name proposed): the slab's colour moved on by six (back to 0 past 6), its
// juice (and, while it is lit, its model) given the new colour, and the session told, unless a session is running on a
// box that does not host it.
void entityAvatarPinataPavingNextColour(avatarInst_s* paving) {
  entityAvatarPinataPavingInst_s* part = PavingOf(paving);
  const uint32_t colour = part->alternativeColourIndex + kColourStep;
  part->alternativeColourIndex = colour;
  if (colour > kColourStep) {
    part->alternativeColourIndex = 0;
  }
  if (part->litCount != 0) {
    if (paving->_model.draw.get() != nullptr) {
      model::modelInstClearPavingLight(paving->_model.draw);
    }
    const uint32_t lit = kDiscoLitColours[DiscoIndex(paving)];
    if (paving->_model.draw.get() != nullptr) {
      SetJuiceColour(paving, lit);
      model::modelInstSetPavingLight(paving->_model.draw, lit);
    }
  } else {
    SetJuiceColour(paving, kDiscoColours[DiscoIndex(paving)]);
  }
  // A running session on a box that does not host it is told nothing.
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session != nullptr && platform::online::liveSessionInstGetState(session) != 0 && platform::online::liveSessionInstGetIsHost(session) == 0) {
    return;
  }
  entityAvatarPinataPavingNetSyncSendColour(paving);
}
DETIP_NATIVE(sub_82351CE8, entityAvatarPinataPavingNextColour);

// entityAvatarPinataPavingInst_Serialise(stream, paving): a paving slab: registeredWithGarden, isDiscoPaving,
// alternativeColourIndex.
int32_t entityAvatarPinataPavingInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* paving) {
  entityAvatarPinataPavingInst_s* part = PavingOf(paving);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataPavingInst_s>());
  serialise::RWBool(stream, &part->registeredWithGarden, "registeredWithGarden");
  serialise::RWBool(stream, &part->isDiscoPaving, "isDiscoPaving");
  serialise::RWInt(stream, &part->alternativeColourIndex, "alternativeColourIndex");
  return 1;
}
DETIP_NATIVE(sub_82351DE0, entityAvatarPinataPavingInst_Serialise);

// entityAvatarPinataPaving_meGetCanPlaceHere(paving, pos): whether a slab can go down at pos: not while its juice
// turns it, only where the garden's paving grid snaps it to within 0.7, not on another slab, and not where any of the
// 3 by 3 diggable surface cells under its grid square (from +1 to +3 of four per square, below 129) holds a plant.
// Without a diggable surface the original reads guest memory near 0, which holds zero: nothing is in the way.
uint32_t entityAvatarPinataPaving_meGetCanPlaceHere(avatarInst_s* paving, const ml::mlVec* pos) {
  if (pinatajuice::JuiceOf(paving)->rotate.flags != 0) {
    return 0;
  }
  garden::gardenMain_s* garden = Garden(paving);
  ml::mlVec snapped = *pos;
  support::supportPinataSurfaceSnapPosition(garden, &snapped);
  if (!ml::mlVecIsNearlyEqual(pos, &snapped, kSnapTolerance)) {
    return 0;
  }
  if (garden::gardenPavingIsPavingPresentAtPos(garden, pos) != 0) {
    return 0;
  }
  int32_t gridColumn = 0;
  int32_t gridRow = 0;
  garden::gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, &gridColumn, &gridRow);
  const diggablesurface::diggablesurfaceInst_s* diggable = garden::gardenMainGetLinkedDiggableSurface(garden);
  const int32_t firstI = static_cast<int32_t>(static_cast<uint32_t>(gridRow) * 4u + 1u);
  const int32_t endI = static_cast<int32_t>(static_cast<uint32_t>(gridRow) * 4u + 4u);
  const int32_t firstJ = static_cast<int32_t>(static_cast<uint32_t>(gridColumn) * 4u + 1u);
  const int32_t endJ = static_cast<int32_t>(static_cast<uint32_t>(gridColumn) * 4u + 4u);
  for (int32_t i = firstI; i < endI; ++i) {
    for (int32_t j = firstJ; j < endJ; ++j) {
      if (i < kDiggableCells && j < kDiggableCells && diggable != nullptr) {
        if (diggable->field.plantField[j * kDiggableCells + i] != 0) {
          return 0;
        }
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82351918, entityAvatarPinataPaving_meGetCanPlaceHere);

// entityAvatarPinataPavingSetLit(paving, lit, playSound) (name proposed): one more (or one fewer) of what lights the
// slab. The first light gives its model and juice the lit colour and, when asked and the garden plays them (its owner
// word), its colour's light sound (a chord for a slab below 60 hit points); the last one out puts its normal colour
// back.
void entityAvatarPinataPavingSetLit(avatarInst_s* slab, uint32_t lit, uint32_t a) {
  entityAvatarPinataPavingInst_s* part = PavingOf(slab);
  if (lit == 0) {
    --part->litCount;
  } else {
    const uint32_t count = part->litCount + 1u;
    part->litCount = count;
    if (count == 1) {
      const uint32_t index = DiscoIndex(slab);
      const uint32_t colour = kDiscoLitColours[index];
      if (slab->_model.draw.get() != nullptr) {
        SetJuiceColour(slab, colour);
        model::modelInstSetPavingLight(slab->_model.draw, colour);
      }
      if (a == 0 || garden::gardenMainGetGarden() == nullptr || garden::gardenMainGetGarden()->paving.numTurntables == 0) {
        return;
      }
      const int32_t hitPoints = static_cast<int32_t>(avatar_support::PinataAvatarOf(slab)->impact.hitPoints);
      const uint32_t set = hitPoints < kLowHitPoints ? kLitSoundSetSize : 0u;
      const uint32_t token = audio::audioCueIdGetToken(kLitSounds[set + index]);
      scene::sceneSfxOneShotHash(slab->scene, &token, &slab->position, nullptr, 1.0f);
      return;
    }
  }
  if (part->litCount != 0) {
    return;
  }
  if (slab->_model.draw.get() != nullptr) {
    model::modelInstClearPavingLight(slab->_model.draw);
  }
  SetJuiceColour(slab, kDiscoColours[DiscoIndex(slab)]);
}
DETIP_NATIVE(sub_82351B68, entityAvatarPinataPavingSetLit);

// entityAvatarPinataPaving_meInstMessage(paving, msg): the slab registers with the garden when it is put in or lands
// (163, 173, 279, 319, on the surfaces that take it), leaves the grid when it is lifted (160), follows its tick tree
// (317, 318, 679), takes the colour a session member sent (124, live message 240) or its next one (455 kind 9), and
// answers whether it can be placed (479). Then the pinata avatar's handler, whose result is returned. The colour
// messages return early instead: the bits read when the colour is already right, else what the original leaves in r3
// after the colour moves on, 0 natively.
uint32_t entityAvatarPinataPaving_meInstMessage(avatarInst_s* paving, obj::objMsg_s* msg) {
  entityAvatarPinataPavingInst_s* part = PavingOf(paving);
  switch (msg->id) {
    case kMsgLive: {
      auto* live = reinterpret_cast<LiveMsg*>(msg);
      if (live->id != kMsgColour) {
        break;
      }
      return entityAvatarPinataPavingNetSyncHandleColour(paving, live->msg, live->offset);
    }
    case kMsgLifted:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() != paving || part->registeredWithGarden == 0) {
        break;
      }
      if (!TakesPaving(avatar_support::PinataAvatarOf(paving)->juice.owner) && ((pinatajuice::JuiceOf(paving)->props >> 3) & 1u) == 0) {
        break;
      }
      UnregisterFromGarden(paving);
      break;
    case kMsgInserted:
      if (entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(paving) != 0) {
        entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(paving);
      }
      break;
    case kMsgLanded:
      if (entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(paving) != 0) {
        entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(paving);
      }
      if (part->isDiscoPaving != 0) {
        ApplyDiscoColour(paving);
      }
      break;
    case kMsgPlaced:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() == paving && part->registeredWithGarden == 0 && (pinatajuice::JuiceOf(paving)->props & kPropsPlaced) != 0) {
        entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(paving);
      }
      break;
    case kMsgTickTreeOn:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() == paving) {
        avatar::avatarInstChangeTickTreeStatus(paving, 1);
      }
      break;
    case kMsgTickTreeFollow: {
      auto* held = reinterpret_cast<HolderMsg*>(msg);
      if (held->avatar.get() == paving) {
        avatar::avatarInstChangeTickTreeStatus(paving, static_cast<int32_t>(CrateOf(held->holder)->properties & kCratePropertyHostOnly));
      }
      break;
    }
    case kMsgRegister:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() == paving && entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(paving) != 0 && part->registeredWithGarden == 0) {
        entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(paving);
      }
      break;
    case kMsgNextColour:
      if (reinterpret_cast<support::supportPinataMsgImpact_s*>(msg)->c == kNextColourKind && part->isDiscoPaving != 0) {
        entityAvatarPinataPavingNextColour(paving);
        return 0;
      }
      break;
    case kMsgCanPlace: {
      ml::mlVec pos{};
      ml::mlRot_s rot{};
      avatar::avatarPosGet(paving, &pos);
      avatar::avatarRotGetPYR(paving, &rot);
      // The original passes the rotation too; the check reads only the slab and the position.
      const uint32_t can = entityAvatarPinataPaving_meGetCanPlaceHere(paving, &pos);
      auto* place = reinterpret_cast<support::supportPinataMsgCanBePlaced_s*>(msg);
      place->placeable = can;
      place->first = can;
      break;
    }
    case kMsgTickTreeSet:
      avatar::avatarInstChangeTickTreeStatus(paving, static_cast<int32_t>(reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value));
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(paving, msg);
}
DETIP_NATIVE(sub_82351210, entityAvatarPinataPaving_meInstMessage);

// The slab's fields and constant data other modules read (native only, unmarked). The lit count is the word at
// +0xEC4 (+3780); entity_body_pinata_animal_pending.h's note names +3784, which is the disco flag.
uint32_t* entityAvatarPinataPavingGetLitCount(avatarInst_s* slab) {
  return &PavingOf(slab)->litCount;
}

uint32_t entityAvatarPinataPavingGetLitCount(const avatarInst_s* paving) {
  return PavingOf(paving)->litCount;
}

uint32_t entityAvatarPinataPavingGetColourIndex(const avatarInst_s* slab) {
  return PavingOf(slab)->alternativeColourIndex;
}

uint32_t entityAvatarPinataPavingGetLights(const avatarInst_s* slab) {
  return PavingOf(slab)->isDiscoPaving;
}

uint32_t entityAvatarPinataPavingGetDiscoColour(uint32_t index) {
  return kDiscoColours[index];
}

}  // namespace detip::native::entity
