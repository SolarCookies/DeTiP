// award_inst, native: one award a player waits for, holding the requirement asset that decides when it is earned.
//
// Not here: awardInst_Serialise, which walks a guest serialise stream.

#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/award/award_pending.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::award {

namespace {

constexpr char kTwoStrings[] = "%s%s";  // 0x82111144
constexpr uint32_t kAidTextSize = 128;

}  // namespace

// awardInstAlloc(id): a new award for id with its requirement asset ("aid_reqspinata_pinata_awards_<name>") open, or
// null when there is no such asset.
awardInst_s* awardInstAlloc(const awardId_s* id) {
  auto* award = static_cast<awardInst_s*>(gl::glMemAlloc(sizeof(awardInst_s)));
  award->node.prevPtr = nullptr;
  award->node.nextPtr = nullptr;
  char reqAid[kAidTextSize];
  asset::assetIdPrintf(reqAid, kTwoStrings, kReqsAidPrefix, id->string);
  award->req = static_cast<const requirements::reqAnimal_Structure_s*>(asset::assetManOpen(reqAid));
  if (award->req == nullptr) {
    gl::glMemFree(award);
    return nullptr;
  }
  awardIdCopy(&award->id, id);
  return award;
}
DETIP_NATIVE(sub_822B08A8, awardInstAlloc);

// awardInst_Serialise(stream, award): the list node and the id as registered sub structures, then the requirement
// pointer.
int32_t awardInst_Serialise(serialise::serialiseStream_s* stream, awardInst_s* award) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(awardInst_s));
  RWStructure(stream, &award->node, "node", kLinkedListNodeTypeId, 1, ds::dsLinkedListNode_Serialise);
  RWStructure(stream, &award->id, "id", kAwardIdTypeId, 1, awardId_Serialise);
  RWPointer(stream, &award->req, "req");
  return 1;
}
DETIP_NATIVE(sub_822B0948, awardInst_Serialise);

}  // namespace detip::native::award
