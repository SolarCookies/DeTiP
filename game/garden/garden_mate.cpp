// garden_mate, native: the garden's side of the romance (mate) mini game, launching its scene, and the paving grid's
// cell records saved with the garden, whose pinata is made again when a save is read (stage 1
// game/garden/garden_mate.cpp).

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The mate mini game's XUI scene.
constexpr uint32_t kSceneMateMiniGame = 115;

// The juice props that keep a pinata from being made again.
constexpr uint32_t kPropsNoRemake = 0x4 | 0x100 | 0x8;

// A record with no pinata keeps this tag.
constexpr int32_t kNoTag = 1;

// A yaw in radians to quarter turns and back (2/pi at 82161CBC, pi/2 at 82161234), the made pinata's scales (1.0 at
// 8215C734, 0.0 at 8215C724), and a paving cell to its position across the ground: 16 units a cell, from -248.
constexpr float kYawToQuarters = 0.6366197466850281f;
constexpr float kQuarterTurn = 1.5707963705062866f;
constexpr int32_t kCellSize = 16;
constexpr int32_t kCellOrigin = 248;

// The record filled from its pinata before it is written (the pinata's made again flag set with it): whether it is
// kept and made again, its paving cell, tag, disco variant, hit points and yaw in quarter turns; all cleared with tag
// 1 when there is none. The record's pinata is cleared.
//
// Retail quirk: a pinata without juice has the original read its props at guest address 460; natively it has none.
void FillRecord(gardenMateRecord_s* record) {
  avatar::avatarInst_s* const pinata = record->avatar;
  record->flags = 0;
  if (pinata != nullptr) {
    const pinatajuice::pinatajuiceInst_s* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(pinata->_teamData.get());
    const uint32_t props = juice != nullptr ? juice->props : 0u;
    if ((props & kPropsNoRemake) == 0) {
      pinata->createdFromMarker = 1;
      record->flags = static_cast<uint8_t>(record->flags | kMateRecordKept | kMateRecordRemake);
    } else {
      pinata->createdFromMarker = 0;
      record->flags = static_cast<uint8_t>(record->flags | kMateRecordKept);
    }
  }
  record->avatar = nullptr;
  if (pinata == nullptr) {
    record->x = 0;
    record->z = 0;
    record->tag = kNoTag;
    record->discoVariant = 0;
    record->hitPoints = 0;
    record->yaw = 0;
    return;
  }
  int32_t column = 0;
  int32_t row = 0;
  gardenPaving_meGetPavingArrayIndicesForPos(gardenMainGetGarden(), &pinata->position, &column, &row);
  record->x = static_cast<uint8_t>(column);
  record->z = static_cast<uint8_t>(row);
  record->tag = pinata->_pinata.tag;
  record->discoVariant = entity::PavingOf(pinata)->alternativeColourIndex != 0 ? 1 : 0;
  record->hitPoints = static_cast<uint8_t>(entity::avatar_support::PinataAvatarOf(pinata)->impact.hitPoints);
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(pinata, &rotation);
  // The original converts with fctidz and keeps the low byte of the 64 bit result.
  record->yaw = static_cast<uint8_t>(ml::fpu::ConvertToInt64TowardZero(rotation.y * kYawToQuarters));
}

// The pinata of a read record made again in the main garden scene, at its paving cell and yaw, with its tag, hit points
// and disco variant.
//
// Retail quirk: a pinata that fails to be made has the original write its hit points at guest address 0xCBC; natively
// nothing more is done.
void RemakePinata(const gardenMateRecord_s* record) {
  ml::mlVec position;
  ml::mlRot_s rotation;
  rotation.p = 0.0f;
  rotation.r = 0.0f;
  const int32_t cellX = static_cast<int32_t>(record->x) * kCellSize - kCellOrigin;
  position.x = static_cast<float>(cellX);
  position.y = 0.0f;
  const int32_t cellZ = static_cast<int32_t>(record->z) * kCellSize - kCellOrigin;
  position.z = static_cast<float>(cellZ);
  const float quarters = static_cast<float>(record->yaw);
  rotation.y = quarters * kQuarterTurn;
  const app::appSceneUnit_s* const mainUnit = AppSceneOfId(app::kAppSceneIdGarden);
  app::appScene_s* const scene = mainUnit != nullptr ? mainUnit->scene.get() : nullptr;
  avatar::avatarInst_s* const pinata = spawn::spawn_supportPinataCreateGeneralEx(scene, &position, &rotation, record->tag, 0u, 0u, 1.0f, 0.0f);
  if (pinata == nullptr) {
    return;
  }
  entity::avatar_support::PinataAvatarOf(pinata)->impact.hitPoints = record->hitPoints;
  if (record->discoVariant != 0) {
    entity::entityAvatarPinataPavingNextColour(pinata);
  }
}

}  // namespace

// gardenMateLaunchMateMiniGame(garden, mating): the mate game's parameters (6 bytes) copied in, the cursor's tool
// tasks stopped, and the mate game's scene opened on the first XUI instance (kept as the garden's ui scene handle).
// Nothing without an XUI system.
//
// Retail quirk: without an XUI instance the original reads the owner at guest address 12; natively it is null.
void gardenMateLaunchMateMiniGame(gardenMain_s* garden, void* mating) {
  ui::uiXuiSystem_s* const xuiSystem = ui::uiSystemInstGetXuiSystem();
  if (xuiSystem == nullptr) {
    return;
  }
  // The mate game's parameters: the mating controller's uid, kept in the music player's workspace (+12, its
  // minigameUid), where the mate game's scene looks it up.
  void* const parameters = &audio::audioGetMusicBlock()->minigameUid;
  if (parameters != mating) {
    std::memcpy(parameters, mating, sizeof(obj::gameIdComplete_s));
  }
  ::detip::native::support::supportPinataMsg_Send_CursorToolStopTasks(1u, 1u);
  void* const instance = ui::XuiSystem_c_GetInstance(ui::uiXuiSystemGetHandleManager(xuiSystem), ui::uiXuiHandleManagerGetFirstInstanceId(ui::uiXuiSystemGetHandleManager(xuiSystem)));
  void* const owner = instance != nullptr ? ui::uiXuiInstanceGetHandle(instance) : nullptr;
  garden->uiSceneHandle = ui::uiXuiSystemOpenScene(xuiSystem, kSceneMateMiniGame, nullptr, ui::uiSystemInstGetSceneParent(), owner, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
}
DETIP_NATIVE(sub_824E2FF8, gardenMateLaunchMateMiniGame);

// gardenMateRecord_Serialise(stream, record): a paving cell's record. Written, it is filled from its pinata first,
// with the pinata pointer saved as null and put back afterwards. Read with its kept and remake flags, its pinata is
// made again (and lays itself in the grid). Returns 1.
int32_t gardenMateRecord_Serialise(serialiseStream_s* stream, gardenMateRecord_s* record) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenMateRecord_s)));
  avatar::avatarInst_s* pinata = nullptr;
  if (stream->streamType == serialise::kStreamWrite) {
    pinata = record->avatar;
    FillRecord(record);
  }
  serialise::RWPointer(stream, &record->avatar, "avatar");
  serialise::RWByte(stream, &record->flags, "avatarFlags");
  serialise::RWByte(stream, &record->x, "x");
  serialise::RWByte(stream, &record->z, "z");
  serialise::RWTag(stream, &record->tag, "tag");
  serialise::RWByte(stream, &record->discoVariant, "discoVariant");
  serialise::RWByte(stream, &record->hitPoints, "hitPoints");
  serialise::RWByte(stream, &record->yaw, "yaw");
  if (stream->streamType == serialise::kStreamWrite) {
    record->avatar = pinata;
    return 1;
  }
  if (stream->streamType == serialise::kStreamRead && (record->flags & kMateRecordKept) != 0 && (record->flags & kMateRecordRemake) != 0) {
    RemakePinata(record);
  }
  return 1;
}
DETIP_NATIVE(sub_824E2B28, gardenMateRecord_Serialise);

}  // namespace detip::native::garden
