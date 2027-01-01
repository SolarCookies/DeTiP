// entity_avatar_pinata_fence, native: fences and gates: their class, their posts and panels in the garden's fence
// posts, where a gate swings, its modes and how it answers being opened or closed, its messages, its tick and its path
// finder blocking.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/cheats/cheats_movement.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_tree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "lib/anim/anim.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// The messages and actions the fence sends and answers.
constexpr uint32_t kMsgPostSerialise = 7;
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgBeginFence = 163;
constexpr uint32_t kMsgRemoved = 167;
constexpr uint32_t kMsgGetCarried = 259;  // answered at +4: how the fence is held (1, 11 and 15: picked up)
constexpr uint32_t kMsgInserted = 260;    // +4: null for the garden's own insert
constexpr uint32_t kMsgGetName = 261;
constexpr uint32_t kMsgOpen = 265;        // +4: outward
constexpr uint32_t kMsgClose = 267;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgTickOn = 317;
constexpr uint32_t kMsgTickOnIfHeld = 318;
constexpr uint32_t kMsgDropped = 341;
constexpr uint32_t kMsgTellListeners = 455;
constexpr uint32_t kMsgCanPlace = 479;
constexpr uint32_t kMsgImpacted = 513;
constexpr uint32_t kMsgGateChanged = 595;
constexpr uint32_t kMsgTickTree = 679;
constexpr int32_t kActionOpen = 24;
constexpr int32_t kActionClose = 25;
constexpr uint32_t kActionGroupGate = 3;
constexpr uint32_t kAbilityGate = 3;
constexpr uint32_t kAbilityFour = 4;
constexpr int32_t kSwingEither = 8;      // meGetActionResponse: the gate could swing either way
constexpr int32_t kGateClass = 13;        // the tag class meFindClose looks for a gate's other half in

// The anim events of the gate's swing and their callouts.
constexpr uint16_t kEventSwingEnd = 93;
constexpr uint16_t kEventSwingMid = 76;
constexpr uint16_t kEventSwingStart = 75;
constexpr int32_t kCalloutSwingEnd = 90;
constexpr int32_t kCalloutSwingMid = 91;
constexpr int32_t kCalloutSwingStart = 92;

// The juice's kinds the garden (12) and a store (15) insert a gate as, and its flags that keep the fence awake.
constexpr int32_t kOwnerGarden = 12;
constexpr int32_t kOwnerStore = 15;
constexpr uint32_t kPropsDecoyFlags = 0x8;
constexpr uint32_t kPropsAwakeFlags = 0x200000 | 0x4 | 0x8;

constexpr uint32_t kPostSwitchFirst = 19;
constexpr uint32_t kDoubleGateDrawFlags = 0x404;

constexpr const char* kAnimOpenOut = "openout";    // 0x8212D894
constexpr const char* kAnimCloseOut = "closeout";  // 0x8212D89C
constexpr const char* kAnimOpenIn = "openin";      // 0x8212D8A8
constexpr const char* kAnimCloseIn = "closein";    // 0x8212D8B0

// The save's node types and the hinge list's.
constexpr uint32_t kNodeAStarNodeList = 13008;
constexpr uint32_t kNodeHit = 19;

constexpr float kPlaceTolerance = 0.2f;  // 0x820C92DC

// The gate axis and the gate's offset (x, z) per variant: modes 2 and 3 use the first tables, 5 and 6 the second
// (constant data at 0x8212D834 to 0x8212D893).
constexpr uint32_t kGateAxesOut[4] = {3, 0, 1, 2};
constexpr uint32_t kGateAxesIn[4] = {1, 2, 3, 0};
constexpr float kGateOffsetsOut[4][2] = {{-8.0f, 8.0f}, {8.0f, 8.0f}, {8.0f, -8.0f}, {-8.0f, -8.0f}};
constexpr float kGateOffsetsIn[4][2] = {{-8.0f, -8.0f}, {-8.0f, 8.0f}, {8.0f, 8.0f}, {8.0f, -8.0f}};

// The message layouts the fence reads (guest offsets in the comments).
struct TextMsg {  // 261: a buffer and its size
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

struct HolderMsg {  // 318: the avatar meant (+4) and the crate that unpacked it (+12)
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint32_t unknown_08;
  Ptr<avatarInst_s> holder;
};

// The flip between two equally good swings (0x82BF7BC4 on the guest).
uint32_t g_tieBreak = 0;

pinatajuice::pinatajuiceInst_s* Juice(avatarInst_s* inst) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get());
}

const pinatajuice::pinatajuiceInst_s* Juice(const avatarInst_s* inst) {
  return static_cast<const pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get());
}

// The fence's variant: the quarter turns of its juice's axis.
uint32_t Variant(const avatarInst_s* inst) {
  return static_cast<uint32_t>(Juice(inst)->rotate.axis);
}

// The fence's stats, null without a stats unit (where the original reads guest memory near 0, which holds zero).
const stats::statsAvatarFence_s* Stats(const avatarInst_s* inst) {
  const pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsAvatarFence_s>(juice->statsUnit->common.get());
}

bool IsGate(const avatarInst_s* inst) {
  const stats::statsAvatarFence_s* stats = Stats(inst);
  return stats != nullptr && stats->isAGate != 0;
}

// How the fence is held, as it answers message 259.
int32_t HeldState(avatarInst_s* inst) {
  support::supportPinataMsgWord_s msg{};
  obj::objMsgInit(&msg.head, kMsgGetCarried);
  obj::objInstSendMsg(avatar_support::AsObj(inst), &msg.head);
  return static_cast<int32_t>(msg.value);
}

bool PickedUp(int32_t state) {
  return state == 1 || state == 11 || state == 15;
}

// The garden of the fence's scene, and the garden its juice was made in.
garden::gardenMain_s* SceneGarden(const avatarInst_s* inst) {
  return inst->scene->game->garden;
}

garden::gardenMain_s* JuiceGarden(const avatarInst_s* inst) {
  return avatar_support::PinataAvatarOf(inst)->juice.garden;
}

// The panel flags the fence puts in the garden's fence panels where it stands: a closed or closing one 2 for a gate
// and 1 for a fence, an open or swinging one 8 for variants 0 and 3 and 16 for the others.
uint32_t PanelFlags(const avatarInst_s* inst) {
  const int32_t mode = FenceOf(inst)->mode;
  const uint32_t variant = Variant(inst);
  if (mode == kFenceModeClosed || mode == kFenceModeClosingIn || mode == kFenceModeClosingOut) {
    return IsGate(inst) ? 2u : 1u;
  }
  return variant == 0 || variant == 3 ? 8u : 16u;
}

// A model switch's two bits (the switch states, four to a byte) set to `state`.
void SetModelSwitch(model::modelInst_s* model, uint32_t index, uint32_t state) {
  const uint32_t bit = (index * 2) & 0x1FEu;
  const uint32_t byte = bit >> 3;
  const uint32_t shift = bit - byte * 8;
  uint8_t& states = gl::glModelGetSwitchStates(model)[byte];
  states = static_cast<uint8_t>((states & ~(3u << shift)) | (state << shift));
}

// A coordinate held within -limit and limit by the original's two fsel steps.
float ClampToEdge(float value, float limit) {
  const float low = -limit;
  return std::min(std::max(low, value), limit);
}

// The point `scale` cursor offsets of direction `dir` away from `from`, into `out`.
void OffsetByDirection(ml::mlVec* out, const ml::mlVec* from, uint32_t dir, float scale) {
  *out = *from + support::supportPinataGetCursorOffsets()[dir] * scale;
}

// The first unit of the garden's gate list holding the gate, null for none.
scene::scenePinataFenceGatesUnit_s* FindGateUnit(scene::scenePinataFenceGatesWorkspace_s* gates, const avatarInst_s* inst) {
  for (ds::dsLinkedListNode_s* node = gates->gateListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    auto* unit = reinterpret_cast<scene::scenePinataFenceGatesUnit_s*>(node);
    if (unit->avatar.get() == inst) {
      return unit;
    }
  }
  return nullptr;
}

// The gate's first anim controller played backwards and the mixer marked changed: a closed gate rests at the start of
// its open animation.
void PlayBackwards(avatarInst_s* inst) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* controller = mixer->streamUnits[0].anCtrl;
  if (controller != nullptr) {
    anim::animSetPlayDirection(&controller->state.header, 1u);
  }
  mixer->dirty = 1;
}

// A gate whose hits were disabled while it swung gets its surface mask back.
void RestoreSurfaceMask(avatarInst_s* inst) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  if (part->hitsDisabled != 0) {
    part->hitsDisabled = 0;
    inst->_deflect.surfaceMask = inst->_deflect.backupSurfaceMask;
  }
}

// The gate's action asked for, then set to `action` (open or close) with its changed flag.
void SetGateAction(avatarInst_s* inst, uint32_t* query, uint32_t action) {
  support::supportPinataMsg_Send_ActionQuery(inst, kActionGroupGate, 0u, query);
  query[0] = action;
  query[3] = 1;
  support::supportPinataMsg_Send_ActionModify(inst, kActionGroupGate, 0u, query);
}

// Flips the tie break between two equally good swings; returns the new value.
uint32_t ToggleTieBreak() {
  g_tieBreak = g_tieBreak == 0 ? 1u : 0u;
  return g_tieBreak;
}

// The swing a gate takes by its favour (meGetActionResponse answered 8) when the other half answered `other`: the
// opposite of the other half's swing, else by the favour's sign, a tie broken by the flipping tie break.
int32_t SwingFromFavour(float favour, int32_t other) {
  if (other == kFenceModeOpeningIn) {
    return kFenceModeOpeningOut;
  }
  if (other == kFenceModeOpeningOut) {
    return kFenceModeOpeningIn;
  }
  const int32_t lean = fpu::ConvertToInt32TowardZero(static_cast<double>(favour));
  if (lean > 0) {
    return kFenceModeOpeningOut;
  }
  if (lean < 0) {
    return kFenceModeOpeningIn;
  }
  return ToggleTieBreak() != 0 ? kFenceModeOpeningOut : kFenceModeOpeningIn;
}

bool SwingingOrOpen(int32_t mode) {
  return mode == kFenceModeOpeningOut || mode == kFenceModeOpenOut || mode == kFenceModeOpeningIn || mode == kFenceModeOpenIn;
}

// A hinge node list (aStarNodeList_s, made when read): a read stream looks for its node and, when there is one, makes
// the list and reads it into the field; any other stream writes the list when there is one.
void SerialiseHingeNodeList(serialise::serialiseStream_s* stream, Ptr<astar::aStarNodeList_s>* field, const char* name) {
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeAStarNodeList, name, 1u);
    if (node == nullptr) {
      return;
    }
    auto* list = static_cast<astar::aStarNodeList_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(astar::aStarNodeList_s))));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, list, name, kNodeAStarNodeList);
    *field = list;
    astar::aStarNodeList_Serialise(stream, list);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  astar::aStarNodeList_s* list = *field;
  if (list == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, list, name, kNodeAStarNodeList, 1u);
  astar::aStarNodeList_Serialise(stream, list);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The avatars listening for the fence's impacts (its deflect list) told with message 513. Retail quirk: an empty slot
// is only removed when the list's base is null, so in practice never.
void TellImpactListeners(avatarInst_s* inst) {
  ds::dsList_s* list = inst->_deflect.ignoreList;
  if (list == nullptr) {
    return;
  }
  uint8_t* const first = list->base;
  uint8_t* const top = list->top;
  support::supportPinataMsgEmpty_s msg{};
  obj::objMsgInit(&msg.head, kMsgImpacted);
  for (uint8_t* entry = first; entry < top; entry += sizeof(Ptr<avatarInst_s>)) {
    avatarInst_s* listener = *reinterpret_cast<Ptr<avatarInst_s>*>(entry);
    if (listener != nullptr) {
      obj::objInstSendMsg(avatar_support::AsObj(listener), &msg.head);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(list, entry);
      entry -= sizeof(Ptr<avatarInst_s>);
    }
  }
}

void FenceCallout(avatarInst_s* inst, int32_t id) {
  avatar::avatarCalloutExec(&inst->_callout, id, nullptr, nullptr, inst, inst);
}

void TickTree(avatarInst_s* inst, int32_t on) {
  avatar::avatarInstChangeTickTreeStatus(inst, on);
}

// The class's slots that do nothing in the version 2 create: nullsub_1 (pack, unpack) and rex_Null (the size, which
// leaves the instance in r3 on the guest; 0 natively).
void NoPack([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] uint8_t* buffer, [[maybe_unused]] uint32_t* offset) {}

void NoUnpack([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] obj::objNetSyncCreateParams_s* params, [[maybe_unused]] const uint8_t* buffer, [[maybe_unused]] uint32_t* offset) {}

uint32_t NoSize([[maybe_unused]] const obj::objInst_s* inst) {
  return 0;
}

// The tick slot: the fence's tick (a void tick of the avatar).
void Tick(avatarInst_s* inst) {
  entityAvatarPinataFence_meInstTick(inst);
}

// The class table's draw slot.
int32_t Draw(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  return fence::j_pinataavatarInstDraw(inst, params);
}

}  // namespace

// entityAvatarPinataFence_meGetSize(sizeInfo): a fence's instance (3856 bytes on the guest) and its parameters (616,
// the pinata avatar's).
void entityAvatarPinataFence_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataFenceInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_82338FB8, entityAvatarPinataFence_meGetSize);

// entityAvatarPinataFenceClassFuncGet(): the fence's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataFenceClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataFenceInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataFenceClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82338FD0, entityAvatarPinataFenceClassFuncGet);

namespace fence {

// meGetGateAxis(inst): the axis a gate in its mode swings on at its variant; in other modes the variant itself.
uint32_t meGetGateAxis(const avatarInst_s* inst) {
  const uint32_t variant = Variant(inst);
  switch (static_cast<uint32_t>(FenceOf(inst)->mode) - 2u) {
    case 0:
    case 1:
      return kGateAxesOut[variant];
    case 3:
    case 4:
      return kGateAxesIn[variant];
    default:
      return variant;
  }
}
DETIP_NATIVE(sub_82339030, meGetGateAxis);

// meGetGateWp(inst, out): where the gate stands: the fence's position, moved by its mode's offset at its variant.
void meGetGateWp(const avatarInst_s* inst, ml::mlVec* out) {
  avatar::avatarPosGet(inst, out);
  const float (*offsets)[2];
  switch (static_cast<uint32_t>(FenceOf(inst)->mode) - 2u) {
    case 0:
    case 1:
      offsets = kGateOffsetsOut;
      break;
    case 3:
    case 4:
      offsets = kGateOffsetsIn;
      break;
    default:
      return;
  }
  const float x = out->x;
  const float z = out->z;
  const float* entry = offsets[Variant(inst)];
  out->x = entry[0] + x;
  out->z = entry[1] + z;
}
DETIP_NATIVE(sub_823390A0, meGetGateWp);

}  // namespace fence

// entityAvatarPinataFence_meInstDestruct(inst): a fence's posts leave the garden's fence posts; a gate lets go of its
// other half.
void entityAvatarPinataFence_meInstDestruct(avatarInst_s* inst) {
  if (!IsGate(inst)) {
    garden::gardenMain_s* garden = JuiceGarden(inst);
    if (garden == nullptr) {
      garden = garden::gardenMainGetGarden();
    }
    scene::scenePinataFencePostsRemove(garden::gardenMainGetFencePosts(garden), inst, Variant(inst));
    return;
  }
  avatarInst_s* other = FenceOf(inst)->otherGate;
  if (other != nullptr) {
    FenceOf(other)->otherGate = nullptr;
    fence::meSetDoubleGateSwitches(other);
  }
}
DETIP_NATIVE(sub_82339D40, entityAvatarPinataFence_meInstDestruct);

namespace fence {

// meAdjustPostsForPickedUpCount(inst): a fence in mode 1, 3 or 6 that is not picked up has its posts in the garden's
// fence posts (updated, its switches set); otherwise they are taken out.
void meAdjustPostsForPickedUpCount(avatarInst_s* inst) {
  scene::scenePinataFencePosts_s* posts = garden::gardenMainGetFencePosts(JuiceGarden(inst));
  const uint32_t variant = Variant(inst);
  const int32_t state = HeldState(inst);
  if (!PickedUp(state)) {
    entityAvatarPinataFenceInst_s* part = FenceOf(inst);
    const int32_t mode = part->mode;
    if (mode == kFenceModeClosed || mode == kFenceModeOpenOut || mode == kFenceModeOpenIn) {
      scene::scenePinataFencePostsAdd(posts, inst, variant);
      scene::scenePinataFencePostsUpdate(posts, inst, variant, reinterpret_cast<int32_t*>(part->present));
      entityAvatarPinataFence_meSetPostSwitches(inst);
      return;
    }
  }
  scene::scenePinataFencePostsRemove(posts, inst, variant);
}
DETIP_NATIVE(sub_82339DD0, meAdjustPostsForPickedUpCount);

// meAdjustPanelsForPickedUpCount(inst): a closed fence in modes 1 to 7 that is not picked up blocks the path finder;
// a picked up or open one stops blocking it.
void meAdjustPanelsForPickedUpCount(avatarInst_s* inst) {
  const int32_t state = HeldState(inst);
  if (PickedUp(state) || FenceOf(inst)->pickedUp != 0) {
    pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
    if (juice == nullptr || juice->isAffectingAStar == 0) {
      return;
    }
    pinataobj::pinataobjAffectAStar(inst, 0u);
    return;
  }
  const int32_t mode = FenceOf(inst)->mode;
  if (mode <= 0 || mode > kFenceModeClosingIn) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  if (juice != nullptr && juice->isAffectingAStar != 0) {
    return;
  }
  pinataobj::pinataobjAffectAStar(inst, 1u);
}
DETIP_NATIVE(sub_82339EA0, meAdjustPanelsForPickedUpCount);

// j_pinataavatarInstDraw(inst, drawParams): the jump to pinataavatarInstDraw, the draw slot of most pinata avatars.
int32_t j_pinataavatarInstDraw(avatarInst_s* inst, const scene::sceneObjDrawParams_s* drawParams) {
  return pinataavatar::pinataavatarInstDraw(inst, drawParams);
}
DETIP_NATIVE(sub_8233B138, j_pinataavatarInstDraw);

}  // namespace fence

// entityAvatarPinataFence_meSetPostSwitches(inst): a fence (not a gate) shows its two posts (model switches 19 and 20)
// unless their present flags are set.
void entityAvatarPinataFence_meSetPostSwitches(avatarInst_s* inst) {
  if (IsGate(inst)) {
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t hidden = FenceOf(inst)->present[i];
    model::modelInst_s* model = inst->_model.draw;
    if (model != nullptr) {
      SetModelSwitch(model, kPostSwitchFirst + i, hidden != 0 ? 0u : 1u);
    }
  }
}
DETIP_NATIVE(sub_82339140, entityAvatarPinataFence_meSetPostSwitches);

namespace fence {

// meHandleActionExecuteMsg(inst, msg): an open (24) or close (25) action on a gate and its other half: each answers
// how it would swing (meGetActionResponse), two that could swing either way go opposite ways by their favour, each
// tries to swing, and when one did (on the host) both offer the other action next. The message is marked handled.
void meHandleActionExecuteMsg(avatarInst_s* inst, obj::objMsg_s* msg) {
  if (inst->scene.get() == nullptr) {
    return;
  }
  auto* execute = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  const support::supportPinataActionExec_s* data = execute->action;
  if (data == nullptr) {
    return;
  }
  const int32_t action = static_cast<int32_t>(data->action);
  if (action < kActionOpen || action > kActionClose) {
    return;
  }
  float favour = 0.0f;
  int32_t swing = static_cast<int32_t>(meGetActionResponse(inst, static_cast<uint32_t>(action), &favour));
  avatarInst_s* other = FenceOf(inst)->otherGate;
  float otherFavour = 0.0f;
  float otherValue = 0.0f;
  int32_t otherSwing = 0;
  if (other != nullptr) {
    otherSwing = static_cast<int32_t>(meGetActionResponse(other, static_cast<uint32_t>(action), &otherFavour));
    otherValue = otherFavour;
  }
  if (swing == kSwingEither) {
    const float value = favour;
    if (otherSwing == kSwingEither) {
      const int32_t lean = fpu::ConvertToInt32TowardZero(static_cast<double>(value - otherValue));
      if (lean > 0 || (lean == 0 && ToggleTieBreak() != 0)) {
        swing = kFenceModeOpeningOut;
        otherSwing = kFenceModeOpeningIn;
      } else {
        swing = kFenceModeOpeningIn;
        otherSwing = kFenceModeOpeningOut;
      }
    } else {
      swing = SwingFromFavour(value, otherSwing);
    }
  } else if (otherSwing == kSwingEither) {
    otherSwing = SwingFromFavour(otherValue, swing);
  }
  uint32_t changed = meTryOpenOrClose(inst, data, swing);
  avatarInst_s* partner = FenceOf(inst)->otherGate;
  if (partner != nullptr) {
    changed |= meTryOpenOrClose(partner, data, otherSwing);
  }
  if (changed != 0 && live::liveSessionInstIsClient(0u) == 0) {
    const bool open = SwingingOrOpen(FenceOf(inst)->mode) || (other != nullptr && SwingingOrOpen(FenceOf(other)->mode));
    const uint32_t next = static_cast<uint32_t>(open ? kActionClose : kActionOpen);
    uint32_t query[4] = {};
    SetGateAction(inst, query, next);
    if (FenceOf(inst)->otherGate.get() != nullptr) {
      SetGateAction(FenceOf(inst)->otherGate, query, next);
    }
  }
  execute->answer = 1;
}
DETIP_NATIVE(sub_82339238, meHandleActionExecuteMsg);

// meGetCanPlaceHere(inst, pos): whether a fence can be put down at pos: not while held, only where the garden lets a
// fence stand (pushed out, it must stay within 0.2 of the reach it is placed at), not over other panels; a gate only
// between posts. The original is handed the rotation too and does not read it.
uint32_t meGetCanPlaceHere(avatarInst_s* inst, const ml::mlVec* pos) {
  garden::gardenMain_s* garden = JuiceGarden(inst);
  if (garden == nullptr) {
    garden = garden::gardenMainGetGarden();
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  const uint32_t variant = static_cast<uint32_t>(juice->rotate.axis);
  if (juice->rotate.flags != 0) {
    return 0;
  }
  ml::mlVec placed = *pos;
  if (support::supportPinataFencePushOutWp(garden, &placed, variant) == 0) {
    return 0;
  }
  const float posX = pos->x;
  const float x = placed.x;
  const float z = placed.z;
  if (x != posX || placed.y != pos->y || z != pos->z) {
    const float posZ = pos->z;
    ml::mlVec interact{};
    float radius = 0.0f;
    support::supportPinataAvatarGetInteractPosAndRadius(inst, &interact, &radius, 1u);
    const float reachX = interact.x - posX;
    const float reachZ = interact.z - posZ;
    const float movedX = x - posX;
    const float movedZ = z - posZ;
    placed.y = 0.0f;
    const float reach = std::sqrt(reachX * reachX + reachZ * reachZ);
    const float moved = std::sqrt(movedX * movedX + movedZ * movedZ);
    if (moved < reach - kPlaceTolerance) {
      return 0;
    }
    if (moved > reach + kPlaceTolerance) {
      return 0;
    }
  }
  if ((scene::scenePinataFencePanelsGetPanelsHere(garden::gardenMainGetFencePanels(garden), &placed, variant) & 7u) != 0) {
    return 0;
  }
  if (IsGate(inst)) {
    return FenceOf(inst)->gateHasPost;
  }
  return 1;
}
DETIP_NATIVE(sub_82339568, meGetCanPlaceHere);

}  // namespace fence

// entityAvatarPinataFenceSetMode(inst, mode): the gate leaves its mode (a swinging gate over a post has its hits
// disabled; a resting one, or a closing one going anywhere but a resting mode, stops blocking the path finder for the
// change and blocks it again after), takes the new one and starts its animation with the net correction of the swing
// (a closed gate rests at the start of its open animation).
void entityAvatarPinataFenceSetMode(avatarInst_s* inst, int32_t mode) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  bool reblock = false;
  switch (part->mode) {
    case kFenceModeOpeningOut:
    case kFenceModeOpeningIn: {
      const uint32_t axis = fence::meGetGateAxis(inst);
      scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(SceneGarden(inst));
      if ((scene::scenePinataFencePanelsGetPanelsHere(panels, &part->inAStarWp, axis) & 1u) != 0) {
        part->hitsDisabled = 1;
        inst->_deflect.backupSurfaceMask = inst->_deflect.surfaceMask;
        inst->_deflect.surfaceMask = 0;
      }
      [[fallthrough]];
    }
    case kFenceModeClosingOut:
    case kFenceModeClosingIn:
      if (mode == kFenceModeOpenOut || mode == kFenceModeOpenIn || mode == kFenceModeClosed) {
        break;
      }
      [[fallthrough]];
    case kFenceModeClosed:
    case kFenceModeOpenOut:
    case kFenceModeOpenIn: {
      pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
      if (juice != nullptr && juice->isAffectingAStar != 0) {
        reblock = true;
        pinataobj::pinataobjAffectAStar(inst, 0u);
      }
      break;
    }
    default:
      break;
  }
  part->mode = mode;
  part->isNearlyClosed = 0;
  if (reblock) {
    pinataobj::pinataobjAffectAStar(inst, 1u);
  }
  switch (part->mode) {
    case kFenceModeClosed:
      if (IsGate(inst)) {
        avatar::PlayAnim(inst, kAnimOpenOut);
        PlayBackwards(inst);
      }
      break;
    case kFenceModeOpeningOut:
      avatar::PlayAnim(inst, kAnimOpenOut);
      scenecontrol::entitySceneControlPinataNetCorrectAddObject(inst, 4, 0u);
      break;
    case kFenceModeClosingOut:
      RestoreSurfaceMask(inst);
      avatar::PlayAnim(inst, kAnimCloseOut);
      scenecontrol::entitySceneControlPinataNetCorrectAddObject(inst, 5, 0u);
      break;
    case kFenceModeOpeningIn:
      avatar::PlayAnim(inst, kAnimOpenIn);
      scenecontrol::entitySceneControlPinataNetCorrectAddObject(inst, 6, 0u);
      break;
    case kFenceModeClosingIn:
      RestoreSurfaceMask(inst);
      avatar::PlayAnim(inst, kAnimCloseIn);
      scenecontrol::entitySceneControlPinataNetCorrectAddObject(inst, 7, 0u);
      break;
    default:
      break;
  }
  part->panelsDirty = 1;
  TickTree(inst, 1);
}
DETIP_NATIVE(sub_82339708, entityAvatarPinataFenceSetMode);

// entityAvatarPinataFenceClassFuncInit(funcs): the pinata avatar's table with the fence's slots over it: its size,
// construction, messages, tick and draw, its move (the table's slot at +0xC0) and the create (0), version 1 (4) and
// version 2 (5) net sync sets. It always fills the fence's own table, whatever it is given.
void entityAvatarPinataFenceClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataFenceInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataFence_meGetSize;
  objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataFence_meInstConstruct>;
  objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataFence_meInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataFence_meInstMessage>;
  table->avatar.tickX = Tick;
  table->avatar.draw = Draw;
  // The slot at +0xC0 holds the move call; the shared pinataavatarFunc_s still types it as a void call of the avatar.
  table->extra = reinterpret_cast<pinataavatar::pinataavatarExtraFunc>(reinterpret_cast<void (*)()>(fence::meGetMovePosRot));
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataFenceNetSyncPackCreate, _entityAvatarPinataFenceNetSyncUnpackCreate, _entityAvatarPinataFenceNetSyncGetCreateSize, _entityAvatarPinataFenceNetSyncGetCreateParamsSize, _entityAvatarPinataFenceNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataFenceDOV1NetSyncPackCreate, _entityAvatarPinataFenceDOV1NetSyncUnpackCreate, _entityAvatarPinataFenceDOV1NetSyncGetCreateSize, _entityAvatarPinataFenceDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataFenceDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], NoPack, NoUnpack, NoSize, _entityAvatarPinataFenceDOV2NetSyncGetCreateParamsSize, fence::j_pinataavatarDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_82339A30, entityAvatarPinataFenceClassFuncInit);

// entityAvatarPinataFence_meInstConstruct(inst, params, loading): snapped to the axis it faces (and, when made, to the
// garden's edge), its juice callbacks set, its interface action and abilities set (a gate's action offers opening); a
// fence made now starts closed, and a gate shows whether it is double. Returns 1.
uint32_t entityAvatarPinataFence_meInstConstruct(avatarInst_s* inst, const obj::objParams_s* params, int32_t loading) {
  garden::gardenMain_s* garden = params->scene->game->garden;
  pinataobj::pinataobjSnapToAxis(inst, static_cast<uint32_t>(pinatajuice::meGetAxisClosestToCurrentAngle(Juice(inst))));
  if (loading == 0) {
    fence::meSnapToGardenEdge(inst, garden);
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  part->inAStarAxis = static_cast<uint32_t>(pinatajuice::meGetAxisClosestToCurrentAngle(Juice(inst)));
  pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
  part->hit.count = 0;
  part->gateHasPost = 0;
  part->otherGate = nullptr;
  part->hit.timer = 0.0f;
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetImpactHandler(juice, fence::meOnImpact);
    pinatajuice::pinatajuiceInstSetImpactHandlerSecond(juice, fence::meOnImpact);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, fence::meSetXZ);
    pinatajuice::pinatajuiceInstSetAdjustOccupancy(juice, fence::meAffectAStar);
    juice->onInsert = fence::meOnSceneInsertAStar;
  }
  const bool isGate = IsGate(inst);
  uint32_t action[4] = {};
  support::supportPinataMsgActionQuery_s query{};
  obj::objMsgInit(&query.head, kMsgActionQuery);
  query.slot = 0;
  query.answer = 0;
  query.group = kActionGroupGate;
  query.action = action;
  obj::objInstSendMsg(avatar_support::AsObj(inst), &query.head);
  action[3] = 1;
  action[0] = isGate ? static_cast<uint32_t>(kActionOpen) : 0u;
  support::supportPinataMsg_Send_ActionModify(inst, kActionGroupGate, 0u, action);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityGate, isGate ? 1u : 0u);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityFour, 0u);
  if (loading == 0) {
    entityAvatarPinataFenceSetMode(inst, kFenceModeClosed);
  }
  if (IsGate(inst)) {
    fence::meSetDoubleGateSwitches(inst);
  }
  return 1;
}
DETIP_NATIVE(sub_82339B60, entityAvatarPinataFence_meInstConstruct);

namespace fence {

// meTickGateCheckPosts(inst): a gate checks the posts where it stands: a decoy or carried one only notes whether it is
// between posts (turned round when the posts are behind it); one off its posts is destroyed (on the host); one between
// posts with a gate's panel in front looks for a gate there to make a double gate with.
void meTickGateCheckPosts(avatarInst_s* inst) {
  if (!IsGate(inst)) {
    return;
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  const uint32_t variant = Variant(inst);
  garden::gardenMain_s* garden = SceneGarden(inst);
  scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(garden);
  scene::scenePinataFencePosts_s* posts = garden::gardenMainGetFencePosts(garden);
  ml::mlVec pos{};
  avatar::avatarPosGet(inst, &pos);
  const uint32_t here = scene::scenePinataFencePostsGetAreHere(posts, &pos, variant);
  if (support::supportPinataObjIsDecoy(inst) != 0 || (Juice(inst)->props & kPropsDecoyFlags) != 0) {
    if ((here & 1u) != 0) {
      part->gateHasPost = 1;
      return;
    }
    if ((here & 2u) != 0 && Juice(inst)->rotate.flags == 0) {
      int32_t axis = static_cast<int32_t>(variant) + 2;
      if (axis >= 4) {
        axis -= 4;
      }
      pinataobj::pinataobjSnapToAxis(inst, static_cast<uint32_t>(axis));
    }
    part->gateHasPost = 0;
    return;
  }
  if ((here & 1u) == 0) {
    if (part->gateHasPost != 0) {
      part->gateHasPost = 0;
      return;
    }
    if (live::liveSessionInstIsClient(0u) == 0) {
      pinataavatar::pinataavatarImpactDestroy(inst);
    }
    return;
  }
  part->gateHasPost = 1;
  if ((here & 2u) != 0) {
    return;
  }
  OffsetByDirection(&pos, &pos, variant, 16.0f);
  const uint32_t panelsHere = scene::scenePinataFencePanelsGetPanelsHere(panels, &pos, variant);
  if (((panelsHere >> 2) & 1u) == 0 || part->otherGate.get() != nullptr) {
    return;
  }
  static const scene::scenePinataSearchFlags_s kGateSearchFlags{};  // 0x820DA08C: nothing asked for or ignored
  const int32_t search = kGateClass;
  avatarInst_s* partner = scene::meFindClose(inst->scene, inst, &pos, 0u, scene::meMatchPinataClass, &search, &kGateSearchFlags, 0u, 1.0f, nullptr, 1u, nullptr, nullptr, nullptr);
  part->otherGate = partner;
  if (partner == nullptr) {
    return;
  }
  FenceOf(partner)->otherGate = inst;
  meSetDoubleGateSwitches(inst);
  meSetDoubleGateSwitches(partner);
}
DETIP_NATIVE(sub_82339F70, meTickGateCheckPosts);

}  // namespace fence

// entityAvatarPinataFence_meInstTick(inst): a swinging gate moves on to its next mode when its animation ends; the
// posts and panels follow a mode change, the posts a move; then the pinata avatar's tick. A resting fence that is not
// held, moving or a gate leaves the tick tree.
void entityAvatarPinataFence_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  bool resting = false;
  auto animEnded = [inst] { return avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0; };
  switch (part->mode) {
    case kFenceModeClosed:
      resting = animEnded();
      break;
    case kFenceModeOpeningOut:
      if (animEnded()) {
        entityAvatarPinataFenceSetMode(inst, kFenceModeOpenOut);
      }
      break;
    case kFenceModeClosingOut:
    case kFenceModeClosingIn:
      if (animEnded()) {
        entityAvatarPinataFenceSetMode(inst, kFenceModeClosed);
      }
      break;
    case kFenceModeOpeningIn:
      if (animEnded()) {
        entityAvatarPinataFenceSetMode(inst, kFenceModeOpenIn);
      }
      break;
    default:
      resting = true;
      break;
  }
  if (part->panelsDirty != 0) {
    if (!IsGate(inst)) {
      fence::meAdjustPostsForPickedUpCount(inst);
    }
    fence::meAdjustPanelsForPickedUpCount(inst);
    part->panelsDirty = 0;
  }
  fence::meTickGateCheckPosts(inst);
  if (part->moved != 0) {
    scene::scenePinataFencePosts_s* posts = garden::gardenMainGetFencePosts(JuiceGarden(inst));
    scene::scenePinataFencePostsUpdate(posts, inst, Variant(inst), reinterpret_cast<int32_t*>(part->present));
    entityAvatarPinataFence_meSetPostSwitches(inst);
    part->moved = 0;
  }
  pinataavatar::pinataavatarInstTick(inst);
  if (part->pickedUp != 0) {
    resting = false;
  }
  if (IsGate(inst)) {
    resting = false;
  }
  const uint32_t props = Juice(inst)->props;
  if ((props & kPropsAwakeFlags) != 0 || !resting || inst->notAddedToTickTree != 0) {
    return;
  }
  ds::dsTreeNodeRemove(&inst->tickTreeNode);
  inst->notAddedToTickTree = 1;
}
DETIP_NATIVE(sub_8233A1A0, entityAvatarPinataFence_meInstTick);

namespace fence {

// meGateCollisionDataInit(inst, gate): the gate's collision data: the gate, its axis and variant, the panels where it
// stands, the path finder nodes next to its panel, and the point 8 behind it.
void meGateCollisionDataInit(avatarInst_s* inst, entityAvatarPinataFenceGateData_s* gate) {
  ml::mlVec pos{};
  scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(SceneGarden(inst));
  avatar::avatarPosGet(inst, &pos);
  gate->inst = inst;
  gate->axis = meGetGateAxis(inst);
  const uint32_t variant = Variant(inst);
  gate->variant = variant;
  gate->panels = static_cast<uint8_t>(scene::scenePinataFencePanelsGetPanelsHere(panels, &pos, variant));
  scene::scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, gate->nodes, &pos, gate->variant);
  OffsetByDirection(&gate->front, &pos, gate->variant, -8.0f);
}
DETIP_NATIVE(sub_8233A3A0, meGateCollisionDataInit);

// meSwingDirDataInit(swing, gate, mode): which way the gate swings in a mode (0 and 1: its own mode): its variant
// turned back a step for the outward modes, on a step for the inward ones; the panels and posts 8 that way, and
// whether something blocks the swing there (a path finder node marked solid, other panels, or its own panel's side).
void meSwingDirDataInit(entityAvatarPinataFenceSwingData_s* swing, const entityAvatarPinataFenceGateData_s* gate, int32_t mode) {
  avatarInst_s* inst = gate->inst;
  app::appScene_s* scene = inst->scene;
  const astar::aStarData_s* data = scene->aStar.data;
  int32_t dir = Juice(inst)->rotate.axis;
  garden::gardenMain_s* garden = scene->game->garden;
  scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(garden);
  scene::scenePinataFencePosts_s* posts = garden::gardenMainGetFencePosts(garden);
  if (mode == 0 || mode == 1) {
    mode = FenceOf(inst)->mode;
  }
  switch (mode) {
    case kFenceModeOpeningOut:
    case kFenceModeOpenOut:
    case kFenceModeClosingOut:
      if (--dir < 0) {
        dir = 3;
      }
      break;
    case kFenceModeOpeningIn:
    case kFenceModeOpenIn:
    case kFenceModeClosingIn:
      if (++dir >= 4) {
        dir = 0;
      }
      break;
    default:
      break;
  }
  swing->dir = static_cast<uint32_t>(dir);
  ml::mlVec front{};
  OffsetByDirection(&front, &gate->front, static_cast<uint32_t>(dir), 8.0f);
  swing->panels = static_cast<uint8_t>(scene::scenePinataFencePanelsGetPanelsHere(panels, &front, static_cast<uint32_t>(dir)));
  swing->posts = scene::scenePinataFencePostsGetAreHere(posts, &front, static_cast<uint32_t>(dir));
  const int32_t swingDir = static_cast<int32_t>(swing->dir);
  uint32_t panelMask = 0;
  if (swingDir != static_cast<int32_t>(gate->axis)) {
    const int32_t variant = static_cast<int32_t>(gate->variant);
    panelMask = variant == 0 || variant == 3 ? 8u : 16u;
  }
  int32_t node;
  uint32_t nodeMask;
  if (swingDir == 0 || swingDir == 3) {
    node = gate->nodes[1];
    nodeMask = 8;
  } else {
    node = gate->nodes[0];
    nodeMask = 16;
  }
  const auto* nodeData = reinterpret_cast<const astar::aStarNodeData_s*>(data->nodes.get() + data->nodeStride * static_cast<uint32_t>(node));
  const uint32_t flags = nodeData->flags;
  const bool blocked = (flags & 0x78u) != 0 || (flags & 0xF800u) != 0 || (swing->panels & panelMask) != 0 || (gate->panels & nodeMask) != 0;
  swing->blocked = blocked ? 1u : 0u;
}
DETIP_NATIVE(sub_8233A480, meSwingDirDataInit);

// meGetSwingDirFavourability(swing): how good a swing direction is: 50 with panels there and no gate's panel, else
// with posts there 2 (1 with a gate's panel), without 40 (3 with a gate's panel).
uint32_t meGetSwingDirFavourability(const entityAvatarPinataFenceSwingData_s* swing) {
  const uint32_t panels = swing->panels;
  const bool gatePanel = (panels & 4u) != 0;
  if ((panels & 3u) != 0 && !gatePanel) {
    return 50;
  }
  if ((swing->posts & 2u) != 0) {
    return gatePanel ? 1u : 2u;
  }
  return gatePanel ? 3u : 40u;
}
DETIP_NATIVE(sub_8233A658, meGetSwingDirFavourability);

// meTryOpenOrClose(inst, data, mode): a gate starts to swing (2, 5) or close (4, 7) unless the swing is blocked: the
// host sets the mode (and tells the session), a client asks the host; then (on the host) every actor in the scene is
// told the gate changed. Returns whether it tried.
uint32_t meTryOpenOrClose(avatarInst_s* inst, [[maybe_unused]] const void* data, int32_t mode) {
  const bool opening = mode == kFenceModeOpeningOut || mode == kFenceModeOpeningIn;
  if (mode != kFenceModeOpeningOut && mode != kFenceModeOpeningIn && mode != kFenceModeClosingOut && mode != kFenceModeClosingIn) {
    return 0;
  }
  entityAvatarPinataFenceGateData_s gate{};
  entityAvatarPinataFenceSwingData_s swing{};
  meGateCollisionDataInit(inst, &gate);
  meSwingDirDataInit(&swing, &gate, mode);
  if (swing.blocked != 0) {
    return 0;
  }
  if (live::liveSessionInstIsClient(0u) == 0) {
    entityAvatarPinataFenceSetMode(inst, mode);
    if (live::liveSessionInstIsHosting(0u) != 0) {
      entityAvatarPinataFenceNetSyncSendGateSwing(inst, opening ? 1u : 0u, mode == kFenceModeOpeningOut ? 1u : 0u);
    }
  } else {
    entityAvatarPinataFenceNetSyncSendGateRequest(inst, opening ? 1u : 0u);
  }
  if (live::liveSessionInstIsClient(0u) != 0) {
    return 1;
  }
  support::supportPinataMsgAvatar_s msg{};
  obj::objMsgInit(&msg.head, kMsgGateChanged);
  msg.avatar = inst;
  for (ds::dsLinkedListNode_s* node = inst->scene->obj.actorListSentinel.nextPtr; node != nullptr;) {
    avatarInst_s* actor = avatar::avatarInstFromSceneListNode(node);
    node = node->nextPtr;
    obj::objInstSendMsg(avatar_support::AsObj(actor), &msg.head);
  }
  return 1;
}
DETIP_NATIVE(sub_8233B140, meTryOpenOrClose);

// meAddGate(inst): a gate not in the garden's gate list yet gets its path finder lists on both sides (registered on
// layer 3) and joins the list.
void meAddGate(avatarInst_s* inst) {
  garden::gardenMain_s* garden = inst->scene.get() != nullptr ? SceneGarden(inst) : garden::gardenMainGetGarden();
  scene::scenePinataFenceGatesWorkspace_s* gates = garden::gardenMainGetFenceGates(garden);
  if (FindGateUnit(gates, inst) != nullptr) {
    return;
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  part->hingeNodeList4 = scene::scenePinataFencePanelsGetGateSideNodes(garden::gardenMainGetFencePanels(JuiceGarden(inst)), &part->inAStarWp, part->inAStarAxis, 4);
  part->hingeNodeList6 = scene::scenePinataFencePanelsGetGateSideNodes(garden::gardenMainGetFencePanels(JuiceGarden(inst)), &part->inAStarWp, part->inAStarAxis, 6);
  scene::sceneAStarListRegister(part->hingeNodeList4, 3);
  scene::sceneAStarListRegister(part->hingeNodeList6, 3);
  scene::scenePinataFenceGatesAdd(gates, inst);
}
DETIP_NATIVE(sub_8233B278, meAddGate);

// meRemoveGate(inst): a gate in the garden's gate list lets go of its path finder lists and leaves the list (its unit
// unlinked from its neighbours, cleared and freed).
// Retail quirk: the list's head is not moved on when the gate's unit is the first one.
void meRemoveGate(avatarInst_s* inst) {
  scene::scenePinataFenceGatesWorkspace_s* gates = garden::gardenMainGetFenceGates(SceneGarden(inst));
  if (FindGateUnit(gates, inst) == nullptr) {
    return;
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  scene::sceneAStarListUnregister(part->hingeNodeList4, 3);
  scene::sceneAStarListUnregister(part->hingeNodeList6, 3);
  for (Ptr<astar::aStarNodeList_s>* field : {&part->hingeNodeList4, &part->hingeNodeList6}) {
    astar::aStarNodeList_s* list = *field;
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
  }
  scene::scenePinataFenceGatesUnit_s* unit = FindGateUnit(gates, inst);
  if (unit == nullptr) {
    return;
  }
  ds::dsLinkedListNode_s* node = &unit->node;
  ds::dsLinkedListNode_s* previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  unit->avatar = nullptr;
  gl::glMemFree(unit);
}
DETIP_NATIVE(sub_8233B340, meRemoveGate);

// meSetXZ(inst, pos, rot): the fence moved to pos (when it differs) and turned to rot (when given), marked moved; a
// moved fence stays in the tick tree and has its matrix built.
void meSetXZ(avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  ml::mlVec current{};
  avatar::avatarPosGet(inst, &current);
  if (pos != nullptr) {
    const bool same = pos->x == current.x && pos->y == current.y && pos->z == current.z;
    if (!same) {
      avatar::avatarPosSet(inst, pos);
      part->moved = 1;
    }
  }
  if (rot != nullptr) {
    avatar::avatarRotSetPYR(inst, rot);
    part->moved = 1;
  }
  if (part->moved != 0) {
    TickTree(inst, 1);
    avatar::avatarMtxBuild(inst);
  }
}
DETIP_NATIVE(sub_8233B450, meSetXZ);

// meGetActionResponse(inst, action, favour): how a gate answers an open (24) or close (25) action: the mode it would
// swing into (2 or 5, and 1 when it cannot swing either way), or 8 when it could swing either way, with how much
// better outward is in favour; 0 for no answer.
uint32_t meGetActionResponse(avatarInst_s* inst, uint32_t action, float* favour) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  const int32_t mode = part->mode;
  const int32_t asked = static_cast<int32_t>(action);
  if (asked == kActionClose) {
    switch (mode) {
      case kFenceModeOpeningOut:
      case kFenceModeOpenOut:
        return static_cast<uint32_t>(kFenceModeClosingOut);
      case kFenceModeOpeningIn:
      case kFenceModeOpenIn:
        return static_cast<uint32_t>(kFenceModeClosingIn);
      default:
        return 0;
    }
  }
  if (asked != kActionOpen || (mode != kFenceModeClosed && mode != kFenceModeClosingOut && mode != kFenceModeClosingIn)) {
    return 0;
  }
  if (mode == kFenceModeClosingIn && part->isNearlyClosed == 0) {
    return static_cast<uint32_t>(kFenceModeOpeningIn);
  }
  if (mode == kFenceModeClosingOut && part->isNearlyClosed == 0) {
    return static_cast<uint32_t>(kFenceModeOpeningOut);
  }
  entityAvatarPinataFenceSwingData_s swingIn{};
  entityAvatarPinataFenceSwingData_s swingOut{};
  entityAvatarPinataFenceGateData_s gate{};
  meGateCollisionDataInit(inst, &gate);
  meSwingDirDataInit(&swingOut, &gate, kFenceModeOpeningOut);
  meSwingDirDataInit(&swingIn, &gate, kFenceModeOpeningIn);
  const bool inBlocked = swingIn.blocked != 0;
  if (swingOut.blocked != 0) {
    return inBlocked ? 1u : static_cast<uint32_t>(kFenceModeOpeningIn);
  }
  if (inBlocked) {
    return static_cast<uint32_t>(kFenceModeOpeningOut);
  }
  const uint32_t inFavour = meGetSwingDirFavourability(&swingIn);
  const uint32_t outFavour = meGetSwingDirFavourability(&swingOut);
  *favour = static_cast<float>(static_cast<int32_t>(outFavour - inFavour));
  return static_cast<uint32_t>(kSwingEither);
}
DETIP_NATIVE(sub_8233B518, meGetActionResponse);

// meGetMovePosRot(inst, pos, outPos, rot, outRot, unchecked): a fence being moved is kept inside the garden (within its
// grid offset along its variant's length, 8 less across it) and, unless unchecked, pushed out of where fences cannot
// stand. Only outPos is read and written. Returns 1.
uint32_t meGetMovePosRot(avatarInst_s* inst, [[maybe_unused]] const ml::mlVec* pos, ml::mlVec* outPos, [[maybe_unused]] const ml::mlRot_s* rot, [[maybe_unused]] ml::mlRot_s* outRot, uint32_t unchecked) {
  garden::gardenMain_s* garden = JuiceGarden(inst);
  const uint32_t variant = Variant(inst);
  if (variant <= 3) {
    const bool along = (variant & 1u) != 0;
    const float size = static_cast<float>(garden->gardenHalfWidth);
    const float inner = size - 8.0f;
    const float x = ClampToEdge(outPos->x, along ? size : inner);
    const float z = ClampToEdge(outPos->z, along ? inner : size);
    outPos->z = z;
    outPos->x = x;
  }
  if (unchecked == 0) {
    support::supportPinataFencePushOutWp(garden, outPos, variant);
  }
  return 1;
}
DETIP_NATIVE(sub_8233B6E0, meGetMovePosRot);

// meOnImpact(inst, other, pos, dir, b, force, threshold): the avatars listening for the fence's impacts are told (message
// 513); unless its stats ignore impacts, the impact is handled as any pinata's. Returns 1 or the handler's result.
uint32_t meOnImpact(avatarInst_s* inst, avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold) {
  TellImpactListeners(inst);
  const stats::statsAvatarFence_s* stats = Stats(inst);
  if (stats != nullptr && stats->isFixed != 0) {
    return 1;
  }
  return support::supportPinataImpactHandleImpact(inst, other, pos, dir, b, force, threshold);
}
DETIP_NATIVE(sub_8233B7E0, meOnImpact);

// meAffectAStar(inst, on): the fence's panels put in (on) or taken out of the garden's fence panels where the gate
// stands (and a gate's own panel where it is), the gate's end positions marked, and the six path finder nodes around
// it worked out again. The original passes a sixth word to the panel calls, which take five.
void meAffectAStar(avatarInst_s* inst, uint32_t on) {
  if (inst->scene.get() == nullptr) {
    return;
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  ml::mlVec pos{};
  int32_t nodes[6] = {};
  scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(JuiceGarden(inst));
  const uint32_t variant = Variant(inst);
  avatar::avatarPosGet(inst, &pos);
  meGetGateWp(inst, &part->inAStarWp);
  const uint32_t axis = meGetGateAxis(inst);
  part->inAStarAxis = axis;
  if (on != 0) {
    scene::scenePinataFencePanelsAdd(panels, inst, &part->inAStarWp, axis, PanelFlags(inst));
    if (IsGate(inst)) {
      scene::scenePinataFencePanelsAdd(panels, inst, &pos, variant, 4u);
    }
  } else {
    pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
    if (juice != nullptr && juice->isAffectingAStar != 0) {
      scene::scenePinataFencePanelsRemove(panels, inst, &part->inAStarWp, axis, PanelFlags(inst));
      if (IsGate(inst)) {
        scene::scenePinataFencePanelsRemove(panels, inst, &pos, variant, 4u);
      }
    }
  }
  meAStarPPUpdateSolidEndPositions(inst, on);
  auto* grid = reinterpret_cast<astar::aStarDataPP_s*>(panels->owner->aStar.data.get());
  scene::scenePinataFencePanelsGetNodesAroundPanelAtPos(panels, nodes, &part->inAStarWp, part->inAStarAxis);
  for (int32_t node : nodes) {
    scene::scenePinataFencePanelsUpdateNodeRadius(panels, node, grid);
  }
}
DETIP_NATIVE(sub_8233B8E0, meAffectAStar);

// meOnSceneInsertAStar(inst, on): where the gate stands and its axis worked out, then (on) its panels put in.
void meOnSceneInsertAStar(avatarInst_s* inst, uint32_t on) {
  if (inst->scene.get() == nullptr) {
    return;
  }
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  meGetGateWp(inst, &part->inAStarWp);
  part->inAStarAxis = meGetGateAxis(inst);
  if (on != 0) {
    meAffectAStar(inst, on);
  }
}
DETIP_NATIVE(sub_8233BB48, meOnSceneInsertAStar);

// meSnapToGardenEdge(inst, garden): a new fence snapped onto the garden's edge (the garden's corner width and offset,
// +32 and +36) along the axis it faces, and its matrix built.
void meSnapToGardenEdge(avatarInst_s* inst, garden::gardenMain_s* garden) {
  ml::mlVec pos{};
  avatar::avatarPosGet(inst, &pos);
  const float sizeX = static_cast<float>(garden->gardenMaxWidth);
  const float sizeZ = static_cast<float>(garden->gardenMaxHalfWidth);
  const uint32_t axis = static_cast<uint32_t>(pinatajuice::meGetAxisClosestToCurrentAngle(Juice(inst)));
  support::supportPinataSurfaceSnapEdgePosition(&pos, axis, sizeX, sizeZ);
  avatar::avatarPosSet(inst, &pos);
  avatar::avatarMtxBuild(inst);
}
DETIP_NATIVE(sub_8233BBA8, meSnapToGardenEdge);

// mePostSerialise(inst): after a load the gate's place, axis and panels are put back (no path finder change); a gate
// also its own panel, its place in the gate list and, when open or swinging, the close action; a closed gate rests at
// the start of its open animation.
void mePostSerialise(avatarInst_s* inst) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  garden::gardenMain_s* garden = JuiceGarden(inst);
  const uint32_t variant = Variant(inst);
  scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(garden);
  scene::scenePinataFenceGatesWorkspace_s* gates = garden::gardenMainGetFenceGates(garden);
  ml::mlVec pos{};
  avatar::avatarPosGet(inst, &pos);
  meGetGateWp(inst, &part->inAStarWp);
  const uint32_t axis = meGetGateAxis(inst);
  part->inAStarAxis = axis;
  scene::scenePinataFencePanelsAddNoAStar(panels, &part->inAStarWp, axis, PanelFlags(inst));
  if (IsGate(inst)) {
    scene::scenePinataFencePanelsAddNoAStar(panels, &pos, variant, 4u);
    scene::scenePinataFenceGatesAdd(gates, inst);
    if (SwingingOrOpen(part->mode)) {
      uint32_t query[4] = {};
      SetGateAction(inst, query, static_cast<uint32_t>(kActionClose));
    }
  }
  if (part->mode == kFenceModeClosed) {
    PlayBackwards(inst);
  }
  TickTree(inst, 1);
  cheats::cheatsFenceLoaded(inst);  // native only: the cheat Walk Through Walls (game/cheats)
}
DETIP_NATIVE(sub_8233BC50, mePostSerialise);

// meSetDoubleGateSwitches(inst): a double gate shows model switch 1 (and its model's draw flags cleared), a single one
// switch 2 (draw flags 0x404 set).
void meSetDoubleGateSwitches(avatarInst_s* inst) {
  const bool paired = FenceOf(inst)->otherGate.get() != nullptr;
  avatar::avatarModelSetSwitchState(inst, 1u, paired ? 1u : 0u);
  avatar::avatarModelSetSwitchState(inst, 2u, paired ? 0u : 1u);
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  uint32_t* flags = gl::glModelGetDrawFlags(model);
  if (paired) {
    *flags = 0;
  } else {
    *flags |= kDoubleGateDrawFlags;
  }
}
DETIP_NATIVE(sub_8233BE08, meSetDoubleGateSwitches);

// meAStarPPUpdateSolidEndPositions(inst, on): the path finder nodes 8 before and behind the gate along its axis
// counted solid once more (on) or once less, and the gate's end positions marked between them both ways.
void meAStarPPUpdateSolidEndPositions(avatarInst_s* inst, uint32_t on) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  app::appScene_s* scene = inst->scene;
  ml::mlVec front = part->inAStarWp;
  ml::mlVec back = front;
  auto* grid = reinterpret_cast<astar::aStarDataPP_s*>(scene->aStar.data.get());
  scene::scenePinataAStarPPWorkspace_s* gateEnds = &scene->game->aStar;
  switch (part->inAStarAxis) {
    case 0:
    case 2:
      front.x += 8.0f;
      back.x -= 8.0f;
      break;
    case 1:
    case 3:
      front.z += 8.0f;
      back.z -= 8.0f;
      break;
    default:
      break;
  }
  const int32_t width = grid->numberOfNodesOverlayX;
  const int32_t height = grid->numberOfNodesOverlayZ;
  const float cell = grid->nodeSize;
  const float originX = grid->minOverlayX;
  const float originZ = grid->minOverlayZ;
  int32_t column = 0;
  int32_t row = 0;
  astar::meGetClosestNodeToPositionOnLayer(&front, cell, originX, originZ, width, height, &column, &row);
  const int32_t first = row * width + grid->numberOfNodesBase + column;
  astar::meGetClosestNodeToPositionOnLayer(&back, cell, originX, originZ, width, height, &column, &row);
  const int32_t second = row * width + grid->numberOfNodesBase + column;
  for (int32_t index : {first, second}) {
    auto* node = reinterpret_cast<astar::aStarNodeData_s*>(grid->data.nodes.get() + grid->data.nodeStride * static_cast<uint32_t>(index));
    const uint32_t flags = node->flags;
    uint32_t count;
    if (on != 0) {
      count = (flags & 0xFFFFFFF8u) + 8u;
    } else {
      count = ((flags >> 3) - 1u) << 3;
    }
    node->flags = static_cast<uint16_t>((count & 0x78u) | (flags & 0xFF87u));
  }
  const astar::aStarData_s* data = gateEnds->sceneAStar->data;
  scene::meApplyProximityMapNeighbour(gateEnds, data, first, second, on);
  scene::meApplyProximityMapNeighbour(gateEnds, data, second, first, on);
}
DETIP_NATIVE(sub_8233BEB0, meAStarPPUpdateSolidEndPositions);

}  // namespace fence

// entityAvatarPinataFenceInst_Serialise(stream, inst): a fence: key, mode, isNearlyClosed, inAStarAxis, inAStarWp,
// present[2], pickedUp, gateHasPost, hingeNodeList4, hingeNodeList6, avatarCalloutId, hitsDisabled and hit (timer,
// count). A read marks the posts and panels for the tick and forgets the other half of a double gate.
int32_t entityAvatarPinataFenceInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataFenceInst_s>());
  serialise::RWInt(stream, &part->key, "key");
  serialise::RWInt(stream, &part->mode, "mode");
  serialise::RWBool(stream, &part->isNearlyClosed, "isNearlyClosed");
  serialise::RWIntLeaveSuccess(stream, &part->inAStarAxis, "inAStarAxis");
  serialise::RWStructure(stream, &part->inAStarWp, "inAStarWp", ml::kTypeIdVec, 1u, ml::mlVec_Serialise);
  stream->isSerialisingLoop = 1;
  for (uint32_t& present : part->present) {
    serialise::RWBool(stream, &present, "present");
  }
  stream->isSerialisingLoop = 0;
  part->panelsDirty = stream->streamType == serialise::kStreamRead ? 1u : part->panelsDirty;
  part->moved = stream->streamType == serialise::kStreamRead ? 1u : part->moved;
  serialise::RWInt(stream, &part->pickedUp, "pickedUp");
  serialise::RWBool(stream, &part->gateHasPost, "gateHasPost");
  if (stream->streamType == serialise::kStreamRead) {
    part->otherGate = nullptr;
  }
  SerialiseHingeNodeList(stream, &part->hingeNodeList4, "hingeNodeList4");
  SerialiseHingeNodeList(stream, &part->hingeNodeList6, "hingeNodeList6");
  serialise::RWInt(stream, &part->avatarCalloutId, "avatarCalloutId");
  serialise::RWBool(stream, &part->hitsDisabled, "hitsDisabled");
  // The hit is a sub structure: its end is not checked, only a failed begin fails it.
  if (serialise::serialiseStreamRW_BeginStructureX(stream, &part->hit, "hit", kNodeHit, 0u) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataFenceHit_s)));
    serialise::RWFloat(stream, &part->hit.timer, "timer");
    serialise::RWInt(stream, &part->hit.count, "count");
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialise::serialiseStreamRW_Failed(stream, &part->hit, static_cast<uint32_t>(sizeof(entityAvatarPinataFenceHit_s)));
  }
  return 1;
}
DETIP_NATIVE(sub_8233C0C0, entityAvatarPinataFenceInst_Serialise);

// entityAvatarPinataFence_meInstMessage(inst, msg): after a load the gate is put back; the swing's anim events run its
// callouts (the end marks a closing gate nearly closed); a gate joins the garden's gates when it begins (telling the
// stork controller of its insert) or the garden inserts it, and leaves them when removed (its impact listeners told);
// its name is "%s gate" or "%s fence"; open swings it out or in, close swings it shut; picked up or put down it counts
// it and wakes (put down it snaps to the garden's edge); dropped it gets its hits back once off a panel; 479 says
// whether it can be placed where it is. Then the pinata avatar's handler, whose result it returns.
uint32_t entityAvatarPinataFence_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataFenceInst_s* part = FenceOf(inst);
  switch (msg->id) {
    case kMsgPostSerialise:
      fence::mePostSerialise(inst);
      break;
    case kMsgAnimEvent: {
      const uint16_t event = reinterpret_cast<avatar::avatarAnimEventMsg_s*>(msg)->event->eventId;
      if (event == kEventSwingEnd) {
        FenceCallout(inst, kCalloutSwingEnd);
        if (part->mode == kFenceModeClosingIn || part->mode == kFenceModeClosingOut) {
          part->isNearlyClosed = 1;
        }
      } else if (event == kEventSwingMid) {
        FenceCallout(inst, kCalloutSwingMid);
      } else if (event == kEventSwingStart) {
        FenceCallout(inst, kCalloutSwingStart);
      }
      break;
    }
    case kMsgBeginFence: {
      if (support::supportPinataObjIsDecoy(inst) != 0) {
        break;
      }
      scenecontrol::entitySceneControlPinataStorkInst_s* stork = scenecontrol::entitySceneControlPinataStorkController();
      if (stork != nullptr) {
        // The juice's notify field holds the controller's address, as on the guest.
        Juice(inst)->objToNotifyOnSceneInsert = reinterpret_cast<avatarInst_s*>(stork);
      }
      if (IsGate(inst)) {
        fence::meAddGate(inst);
      }
      break;
    }
    case kMsgRemoved:
      TellImpactListeners(inst);
      if (IsGate(inst)) {
        fence::meRemoveGate(inst);
      }
      break;
    case kMsgInserted: {
      if (reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value != 0) {
        break;
      }
      const int32_t owner = Juice(inst)->owner;
      if ((owner == kOwnerGarden || owner == kOwnerStore) && IsGate(inst)) {
        fence::meAddGate(inst);
      }
      break;
    }
    case kMsgGetName: {
      auto* text = reinterpret_cast<TextMsg*>(msg);
      const auto* common = &Stats(inst)->avatarCommon.common;
      std::snprintf(text->buffer, text->size, IsGate(inst) ? "%s gate" : "%s fence", common->name);
      break;
    }
    case kMsgOpen:
      if (reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value != 0) {
        if (part->mode != kFenceModeOpenOut) {
          entityAvatarPinataFenceSetMode(inst, kFenceModeOpeningOut);
        }
      } else if (part->mode != kFenceModeOpenIn) {
        entityAvatarPinataFenceSetMode(inst, kFenceModeOpeningIn);
      }
      break;
    case kMsgClose:
      switch (part->mode) {
        case kFenceModeOpeningOut:
        case kFenceModeOpenOut:
          entityAvatarPinataFenceSetMode(inst, kFenceModeClosingOut);
          break;
        case kFenceModeOpeningIn:
        case kFenceModeOpenIn:
          entityAvatarPinataFenceSetMode(inst, kFenceModeClosingIn);
          break;
        default:
          break;
      }
      break;
    case kMsgPickedUp:
      part->panelsDirty = 1;
      ++part->pickedUp;
      TickTree(inst, 1);
      break;
    case kMsgPutDown: {
      part->panelsDirty = 1;
      --part->pickedUp;
      TickTree(inst, 1);
      pinatajuice::pinatajuiceInst_s* juice = Juice(inst);
      fence::meSnapToGardenEdge(inst, juice != nullptr ? juice->garden.get() : nullptr);
      break;
    }
    case kMsgActionExecute:
      fence::meHandleActionExecuteMsg(inst, msg);
      break;
    case kMsgTickOn:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() == inst) {
        TickTree(inst, 1);
      }
      break;
    case kMsgTickOnIfHeld: {
      auto* held = reinterpret_cast<HolderMsg*>(msg);
      if (held->avatar.get() == inst) {
        const bool keepsAwake = (CrateOf(held->holder)->properties & kCratePropertyHostOnly) != 0;
        TickTree(inst, (keepsAwake || IsGate(inst)) ? 1 : 0);
      }
      break;
    }
    case kMsgDropped:
      if (part->hitsDisabled != 0) {
        const uint32_t axis = fence::meGetGateAxis(inst);
        scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(SceneGarden(inst));
        if ((scene::scenePinataFencePanelsGetPanelsHere(panels, &part->inAStarWp, axis) & 1u) == 0) {
          part->hitsDisabled = 0;
          inst->_deflect.surfaceMask = inst->_deflect.backupSurfaceMask;
        }
      }
      part->panelsDirty = 1;
      TickTree(inst, 1);
      break;
    case kMsgTellListeners:
      TellImpactListeners(inst);
      break;
    case kMsgCanPlace: {
      ml::mlVec pos{};
      ml::mlRot_s rot{};
      avatar::avatarPosGet(inst, &pos);
      avatar::avatarRotGetPYR(inst, &rot);
      const uint32_t can = fence::meGetCanPlaceHere(inst, &pos);
      auto* place = reinterpret_cast<support::supportPinataMsgCanBePlaced_s*>(msg);
      place->placeable = can;
      place->first = can;
      break;
    }
    case kMsgTickTree:
      TickTree(inst, (reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value != 0 || IsGate(inst)) ? 1 : 0);
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_8233A6B8, entityAvatarPinataFence_meInstMessage);

// The fence's fields other modules read (native only, unmarked).
garden::gardenMain_s* entityAvatarPinataFenceGetGarden(const avatarInst_s* fence) {
  return JuiceGarden(fence);
}

int32_t entityAvatarPinataFenceGetStatsIsGate(const avatarInst_s* fence) {
  return IsGate(fence) ? 1 : 0;
}

int32_t entityAvatarPinataFenceGetState(const avatarInst_s* fence) {
  return FenceOf(fence)->mode;
}

uint32_t entityAvatarPinataFenceGetDir(const avatarInst_s* fence) {
  return FenceOf(fence)->inAStarAxis;
}

const ml::mlVec* entityAvatarPinataFenceGetPos(const avatarInst_s* fence) {
  return &FenceOf(fence)->inAStarWp;
}

uint32_t entityAvatarPinataFenceGetIsDouble(const avatarInst_s* fence) {
  return FenceOf(fence)->otherGate.get() != nullptr ? 1u : 0u;
}

avatarInst_s* entityAvatarPinataFenceGetSubGate(const avatarInst_s* fence) {
  return FenceOf(fence)->otherGate;
}

}  // namespace detip::native::entity
