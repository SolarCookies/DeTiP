// cam_move, native: camera moves through a list of shots: their save and load.

#include <cstdint>

#include "game/cam/cam.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::cam {

// camMoveShotPoint_Serialise(stream, point): flags, t, the positions and the rotations. Returns 1.
int32_t camMoveShotPoint_Serialise(serialise::serialiseStream_s* stream, camMoveShotPoint_s* point) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camMoveShotPoint_s));
  RWInt(stream, &point->flags, "flags");
  RWFloat(stream, &point->t, "t");
  RWStructure(stream, &point->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &point->posFocal, "posFocal", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &point->rot, "rot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWStructure(stream, &point->rotFromMidPoint, "rotFromMidPoint", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821F1710, camMoveShotPoint_Serialise);

// camMoveShot_Serialise(stream, shot): flags, the three markers, the move (its result not kept) and the time. Returns 1.
int32_t camMoveShot_Serialise(serialise::serialiseStream_s* stream, camMoveShot_s* shot) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camMoveShot_s));
  RWInt(stream, &shot->flags, "flags");
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (camMoveShotMarkers_s& markers : shot->markers) {
    RWStructure(stream, &markers, "markers", kMarkersNodeType, 1, camMoveShotMarkers_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWIntLeaveSuccess(stream, &shot->move, "move");
  RWFloat(stream, &shot->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821F19B0, camMoveShot_Serialise);

// camMoveShotMarkers_Serialise(stream, markers): only t; the destination is not saved. Returns 1.
int32_t camMoveShotMarkers_Serialise(serialise::serialiseStream_s* stream, camMoveShotMarkers_s* markers) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camMoveShotMarkers_s));
  RWFloat(stream, &markers->t, "t");
  return 1;
}
DETIP_NATIVE(sub_821F1B68, camMoveShotMarkers_Serialise);

// camMoveInst_Serialise(stream, inst): the camera, the move's state and points, and its shots (when it has them).
// state and move leave the stream's success as it was; the original writes currentShot with serialiseStreamWriteIntX
// inlined, which makes the same node. Returns 1.
int32_t camMoveInst_Serialise(serialise::serialiseStream_s* stream, camMoveInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camMoveInst_s));
  RWStructure(stream, &inst->camera, "camera", kCamVirtNodeType, 1, camVirt_Serialise);
  RWInt(stream, &inst->camValue, "camValue");
  RWInt(stream, &inst->flags, "flags");
  RWIntLeaveSuccess(stream, &inst->state, "state");
  RWIntLeaveSuccess(stream, &inst->move, "move");
  RWFloat(stream, &inst->moveTimeLeft, "moveTimeLeft");
  RWStructure(stream, &inst->from, "from", kShotPointNodeType, 1, camMoveShotPoint_Serialise);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (camMoveShotPoint_s& to : inst->to) {
    RWStructure(stream, &to, "to", kShotPointNodeType, 1, camMoveShotPoint_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWStructure(stream, &inst->current, "current", kShotPointNodeType, 1, camMoveShotPoint_Serialise);
  RWFloat(stream, &inst->radius, "radius");
  RWStructure(stream, &inst->midWayPoint, "midWayPoint", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &inst->totalShots, "totalShots");
  if (inst->shots != nullptr) {
    serialiseStreamSetIsSerialisingLoop(stream, 1);
    for (int32_t i = 0; i < inst->totalShots; ++i) {
      RWStructure(stream, inst->shots.get() + i, "shots", kShotNodeType, 1, camMoveShot_Serialise);
    }
    serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  RWInt(stream, &inst->currentShot, "currentShot");
  return 1;
}
DETIP_NATIVE(sub_821F1C00, camMoveInst_Serialise);

}  // namespace detip::native::cam
