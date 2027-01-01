// cutscene_access, native: the cutscene fields other modules read and write inline in the original (native only and
// unmarked, as the original has no functions for them).

#include <cstring>

#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_types.h"

namespace detip::native::cutscene {

namespace {

// The base parameters' aid text (0x82C34FC0, 128 bytes on the guest). The retail binary only reads it, so it stays
// empty.
char baseParamAid[kCutsceneTagSize] = {};

}  // namespace

// The parameters every created cutscene avatar is made from: the aid text when it starts with "aid_" (read as one
// word), else null, which makes default avatar parameters (meCreateObjectFromParams). In retail always null.
const char* cutsceneGetBaseParamAid() {
  return std::strncmp(baseParamAid, "aid_", 4) == 0 ? baseParamAid : nullptr;
}

// A cutscene's objects (+68 the count, +72 the objects, each with its avatar first).
int32_t cutsceneInstGetActorCount(const cutsceneStackNode_s* cutInst) {
  return cutInst->numObjects;
}

avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index) {
  return cutInst->objects[index].avInst;
}

// A cutscene's time (+0x30, its local timer) and its length (+0x38).
float cutsceneInstGetTime(const cutsceneStackNode_s* cutInst) {
  return cutInst->localTimer;
}

float cutsceneInstGetLength(const cutsceneStackNode_s* cutInst) {
  return cutInst->duration;
}

// A cutscene's useLastTime (+0xB8): its camera follows the previous local time.
void cutsceneInstSetUseLastTime(cutsceneStackNode_s* cutInst, uint32_t use) {
  cutInst->useLastTime = use;
}

// The scene a cutscene workspace belongs to (+0).
app::appScene_s* cutsceneWorkspaceGetScene(const cutsceneMainWorkspace_s* ws) {
  return ws->scene;
}

}  // namespace detip::native::cutscene
