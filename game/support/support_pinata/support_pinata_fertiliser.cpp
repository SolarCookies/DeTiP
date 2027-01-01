// support_pinata_fertiliser, native: fertiliser spread over an area of the garden.

#include <cstdint>

#include "core/native.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kMsgFertilise = 398;  // the catalyst message
constexpr float kPoleHeight = 10.0f;     // 0x8210A9F4
constexpr float kPoleBottom = 0.0f;      // 0x8215C724
constexpr int32_t kAnyStage = -1;

}  // namespace

// supportPinataFertiliseArea(garden, pos, unused, a, b, cursor, radius): on the host or a local game, the catalyst message
// (398: b as its catalyst, a, any growth stage and the cursor that pours, no routing) sent to everything a pole of the
// radius at pos intersects in the garden's scene.
void supportPinataFertiliseArea(garden::gardenMain_s* garden, const ml::mlVec* pos, uint32_t /*unused*/, uint32_t a, uint32_t b, cursor::cursorInst_s* cursor, float radius) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  supportPinataMsgCatalyst_s msg{};
  obj::objMsgInit(&msg.head, kMsgFertilise);
  msg.a = a;
  msg.catalyst = b;
  msg.stage = kAnyStage;
  msg.cursor = cursor;
  scene::sceneObjMsgSendToAllIntersectingPole(garden::gardenMainGetScene(garden), &msg.head, pos, kPoleHeight, kPoleBottom, radius);
}
DETIP_NATIVE(sub_825775A8, supportPinataFertiliseArea);

}  // namespace detip::native::support
