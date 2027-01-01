// entity_avatar_pinata_spade_tick, native: the spade's tick: its queued dig actions, its interface, and its modes moved
// on as their anims end and their timers run down.

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The multi hit plays a scythe anim each time its loop passes this cycle (0x82161708: 0.99).
constexpr float kMultiCycle = std::bit_cast<float>(0x3F7D70A4u);

// The multi scythe's anim name (0x8212E81C), printed into a buffer of 2048 bytes (the guest's at 0x83E9ECB0).
constexpr char kAnimMultiScythe[] = "multiscythe%i";
constexpr std::size_t kAnimNameSize = 2048;
char g_animName[kAnimNameSize];

// The area glides' timer runs to the cursor's point over a tenth of a second (0x8210A9F4: 10).
constexpr float kAreaTimerScale = 10.0f;

// The pond hole's reach a preparation may grow it to (0x82161200).
constexpr float kPondReachMax = 14.0f;

// The controller input that grows the pond hole.
constexpr uint32_t kInputGrow = 1;

// A timer run down by the step: what is left, kept at 0 once it runs out. Whether it ran out (not above 0).
bool RunDown(float& timer, float step) {
  const float left = timer - step;
  timer = left;
  if (!(left > 0.0f)) {
    timer = 0.0f;
    return true;
  }
  return false;
}

}  // namespace

// entityAvatarPinataSpade_meInstTick(spade): the spade's queued dig actions run; outside the area modes its interface
// follows its target; then its mode moves on: an anim at its end goes back to stand (or on: the held whack into its
// hit, its end or its loop, the multi hit into its loop, the area's seed dig back to the area); the whack loop and the
// multi loop run their timers down; the multi loop plays a scythe anim each cycle once its interface changed to the dig
// (19); the area glides move the cursor from the area's centre back to where it was; the preparations 23 and 26 grow
// the pond hole with the cursor's controller (its reach at most 14). Its abilities are set, the pinata avatar ticks,
// and the cursor area's beams follow it.
void entityAvatarPinataSpade_meInstTick(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const float frameTime = spade->_timer.secs;
  support::supportPinataSpadeTickActionQueue(spade, &part->digList);
  switch (static_cast<uint32_t>(part->mode)) {
    case 16: case 17: case 20: case 21: case 28:
      break;
    default:
      entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget(spade);
      break;
  }
  int32_t next = -1;
  switch (static_cast<uint32_t>(part->mode)) {
    case 2: case 3: case 6: case 7: case 8: case 10: case 11: case 12: case 15: case 18: case 19:
      if (AnimAtEnd(spade)) {
        next = kSpadeModeIdle;
      }
      break;
    case 4:
      if (AnimAtEnd(spade)) {
        if (part->hitHoldDoHit != 0) {
          avatarInst_s* target = part->target;
          part->hitHoldDoHit = 0;
          next = target != nullptr ? kSpadeModeWhackHit : kSpadeModeWhackOut;
        } else {
          next = kSpadeModeWhackLoop;
        }
      }
      break;
    case 5:
      if (RunDown(part->timer, spade->_timer.secs)) {
        next = kSpadeModeWhackOut;
      }
      break;
    case 9: {
      avatarInst_s* target = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(part->parentCursor));
      if (AnimAtEnd(spade) || (target != nullptr && part->hasDugSeedHole == 0)) {
        next = kSpadeModeIdle;
      }
      break;
    }
    case 13:
      if (AnimAtEnd(spade)) {
        next = kSpadeModeMulti;
      }
      break;
    case 14:
      if (part->quitOutOfMultiSpank != 0) {
        if (RunDown(part->timer, spade->_timer.secs)) {
          part->quitOutOfMultiSpank = 0;
          next = kSpadeModeMultiOut;
        }
        break;
      }
      if (avatar::avatarAnimHasStreamJustPassedCycle(spade, 0u, kMultiCycle) == 0) {
        break;
      }
      if (part->animInterfaceId == part->interfaceId) {
        break;
      }
      part->animInterfaceId = part->interfaceId;
      if (part->interfaceId == kInterfaceDig) {
        const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
        const float pick = (random - 1.0f) + 1.0f;
        std::snprintf(g_animName, kAnimNameSize, kAnimMultiScythe, fpu::ConvertToInt32TowardZero(static_cast<double>(pick)));
        PlayAnim(spade, g_animName);
      }
      break;
    case 20:
    case 21: {
      const float left = part->timer - frameTime;
      part->timer = left;
      if (left < 0.0f) {
        part->timer = 0.0f;
      }
      cursor::cursorInst_s* cursor = part->parentCursor;
      const ml::mlVec* at = cursor::cursorInstGetPos(cursor);
      const float t = part->timer * kAreaTimerScale;
      const float rest = 1.0f - t;
      ml::mlVec to;
      to = part->areaCentre * rest + *at * t;
      cursor::cursorInstSetPosAndRot(cursor, &to, nullptr, 0u);
      if (part->timer == 0.0f) {
        next = part->mode != kSpadeModeAreaGlideDig ? kSpadeModeAreaFill : kSpadeModeAreaDig;
      }
      break;
    }
    case 22:
      next = kSpadeModePondPrepGrow;
      break;
    case 25:
      next = kSpadeModeFillPrepGrow;
      break;
    case 24:
    case 27:
      next = kSpadeModeIdle;
      break;
    case 23:
    case 26: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor == nullptr) {
        break;
      }
      cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
      if (marker == nullptr) {
        break;
      }
      cursor::cursorController_s* controls = cursor::cursorInstGetController(cursor);
      const app::appScene_s* scene = cursor::cursorInstGetScene(cursor::cursorControllerGetCursor(controls));
      const float rate = scene->timer.pauseTimer > 0.0f ? 0.0f : scene->timer.scale * app::appGetDeltaTick();
      const float delta = cursor::cursorControlsGetDeltaValue(controls, kInputGrow, cursor::cursorControllerGetValue(controls), rate);
      const float growth = delta + part->pondHole.growth;
      part->pondHole.growth = growth;
      if (growth < 0.0f) {
        part->pondHole.growth = 0.0f;
      } else {
        const float reach = part->pondHole.radius + growth;
        if (reach > kPondReachMax) {
          part->pondHole.growth = growth - (reach - kPondReachMax);
        }
      }
      avatarInst_s* seedHole = marker->tokens[0];
      avatarInst_s* pondHole = marker->tokens[1];
      const float radius = part->pondHole.radius + part->pondHole.growth;
      entity::CursorAvatarOf(seedHole)->size.target = radius;
      entity::CursorAvatarOf(pondHole)->size.target = radius;
      break;
    }
    case 29:
      if (AnimAtEnd(spade)) {
        next = kSpadeModeArea;
      }
      break;
    default:
      break;
  }
  if (next >= 0) {
    entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(next));
  }
  entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 0u);
  pinataavatar::pinataavatarInstTick(spade);
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (cursor != nullptr) {
    cursor::cursorAreaUpdateBeams(cursor::cursorInstGetArea(cursor));
  }
}
DETIP_NATIVE(sub_82369E98, entityAvatarPinataSpade_meInstTick);

#if DETIP_NATIVE_POINTER_BITS == 32
// The scene's time scale and pause the pond hole's growth reads are the words the original reads at +3108 and +3132.
static_assert(offsetof(app::appScene_s, timer) + offsetof(scene::sceneTimerWorkspace_s, scale) == 3108);
static_assert(offsetof(app::appScene_s, timer) + offsetof(scene::sceneTimerWorkspace_s, pauseTimer) == 3132);
#endif

}  // namespace detip::native::entity
