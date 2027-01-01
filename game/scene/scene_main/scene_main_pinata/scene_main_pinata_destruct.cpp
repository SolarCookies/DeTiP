// scene_main_pinata_destruct, native: the pinata workspace torn down with its scene: the food sources, the astar and
// imap, the garden, the screen masks and their textures, the cursor targets and the animation manager's lists; the
// last scene also releases the game wide systems (tag groups, requirements, meters, stats and the imap system).

#include <cstdint>

#include "game/anim/anim_pending.h"
#include "game/asset/asset.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/rendermanager/rendermanager_screenmask_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/table/table.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// A buffer the workspace owns freed and its pointer cleared, when there is one.
template <typename T>
void FreeAndClear(Ptr<T>& pointer) {
  if (pointer != nullptr) {
    gl::glMemFree(pointer.get());
    pointer = nullptr;
  }
}

// The game wide systems the first scene made, released with the last: the tag groups, the requirements manager (its
// units, its lookup and the default requirement's asset) and the meters' buffers.
void ReleaseRequirements() {
  support::supportPinataTagGroupRelease();
  requirements::requirementsWorkspace_s* const workspace = requirements::requirementsGetWorkspace();
  if (workspace->manager.initialised != 0) {
    requirements::requirementsManagerRelease();
    ds::dsMemoryContainerDestruct(&workspace->manager.list);
    gl::glMemFree(workspace->manager.lookup.get());
    asset::assetManCloseData(workspace->defaultRequirement.get());
    workspace->defaultRequirement = nullptr;
    workspace->manager.initialised = 0;
  }
  Ptr<ds::dsList_s>& happy = support::supportPinataHappyMeterGetWorkspace()->rows;
  if (happy != nullptr) {
    gl::glMemFree(happy.get());
  }
  happy = nullptr;
  Ptr<ds::dsList_s>& sweetNSour = support::supportPinataSweetNSourMeterGet()->table;
  if (sweetNSour != nullptr) {
    gl::glMemFree(sweetNSour.get());
  }
  sweetNSour = nullptr;
}

// The screen masks: their lists cleared and the manager freed (the console released its two command buffers once the
// GPU was idle).
void DestroyScreenMasks(rendermanager::rendermanagerScreenMaskManager_s* masks) {
  for (uint32_t k = 0; k < rendermanager::kTickParities; ++k) {
    masks->rendered[k] = 0;
    masks->busy[k] = 0;
    masks->spawnTick[k] = 0;
    masks->fenceWanted[k] = 0;
    masks->resultA[k] = 0;
    masks->resultB[k] = 0;
  }
  masks->queryCount = 0;
  masks->queriesPaused = 0;
  masks->lastQueryFence = 0xFFFF;
  masks->made = 0;
  // Its command buffers last for the program (render_command_buffer.h), so nothing waits for the GPU here.
  gl::glMemFree(masks);
}

// One of the animation manager's avatar lists emptied (its buffer freed unless the spare lists keep it) and freed.
void FreeAvatarList(ds::dsList2_s* list) {
  uint8_t* const buffer = list->base;
  if (buffer != nullptr && reinterpret_cast<intptr_t>(buffer) != -1 && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base.get());
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
  gl::glMemFree(list);
}

}  // namespace

// sceneMainPinataDestruct(scene, pinata): the pinata workspace of scene released, the game wide systems too when it is
// the last scene, and the workspace freed.
void sceneMainPinataDestruct(app::appScene_s* scene, scenePinata_s* pinata) {
  const bool last = app::appSceneGetCount() - 1 == 0;
  ds::dsMemoryContainerDestruct(&pinata->foodSource.list.memoryContainer);
  ds::dsMemoryContainerDestruct(&pinata->foodSource.specialList.memoryContainer);
  if (pinata->fightGlobal != nullptr) {
    asset::assetManCloseData(pinata->fightGlobal.get());
    pinata->fightGlobal = nullptr;
  }
  if (last) {
    ReleaseRequirements();
  }

  scenePinataAStarPPWorkspace_s* const aStar = &pinata->aStar;
  FreeAndClear(aStar->dirtyBits);
  FreeAndClear(aStar->dirtyList);
  if (aStar->nodeList != nullptr) {
    ds::dsList2Destruct(&aStar->nodeList->nodeList);
    gl::glMemFree(aStar->nodeList.get());
    aStar->nodeList = nullptr;
  }
  if (garden::gardenMainGetTablesSetUp(pinata->garden) != 0) {
    table::tableMainRelease(&pinata->tables);
  }
  garden::gardenMainDestruct(pinata->garden, last ? 1u : 0u);
  stats::statsManager_s* const statsManager = stats::statsManagerGetWorkspace();
  if (last && statsManager->initialised != 0) {
    support::supportCameronReleaseAssets();
    ds::dsMemoryContainerDestruct(&statsManager->list);
    gl::glMemFree(statsManager->lookup.get());
    statsManager->initialised = 0;
  }
  ds::dsMemoryContainerDestruct(&pinata->targets.groupList.memoryContainer);
  ds::dsMemoryContainerDestruct(&pinata->targets.targetList.memoryContainer);

  scenePinataIMapWorkspace_s* const imap = pinata->iMap;
  if (imap != nullptr) {
    if (imap->inst != nullptr) {
      imap::imapInstDestroy(imap->inst.get());
      imap->inst = nullptr;
    }
    FreeAndClear(imap->dirtyList);
    if (imap->search != nullptr) {
      astar::aStarInstFree(imap->search.get());
      imap->search = nullptr;
    }
    gl::glMemFree(imap);
    pinata->iMap = nullptr;
  }
  if (last) {
    imap::imapSystemRelease();
    imap::imapSystemInitialise();
  }

  rendermanager::rendermanagerScreenMaskManager_s* const masks = pinata->screenMasks;
  rendermanager::rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene);
  DestroyScreenMasks(masks);

  // The cursor targets: the three target lists cleared and freed, the cursor's pad released.
  scenePinataCursorTargets_s* const targets = &pinata->cursorTargets;
  for (Ptr<cursor::cursorTargetList_s>& slot : targets->targetLists) {
    cursor::cursorTargetListClear(slot.get());
    gl::glMemFree(slot.get());
    slot = nullptr;
  }
  pad::padInfoRelease(targets->pad.get());
  targets->pad = nullptr;
  targets->padActive = 0;
  targets->unknown_C8 = 0;
  targets->unknown_CC = 0;
  targets->padFlag = 0;
  targets->active = 0;

  // The animation manager's lists.
  scenePinataRenderJobs_s* const jobs = &pinata->renderJobs;
  ds::dsList2_s* const newlyRegistered = jobs->newlyRegisteredList;
  ds::dsList2Destruct(newlyRegistered);
  gl::glMemFree(newlyRegistered);
  jobs->newlyRegisteredList = nullptr;
  for (Ptr<ds::dsList2_s>& list : jobs->avatarLists) {
    FreeAvatarList(list.get());
    list = nullptr;
  }
  gl::glMemFree(pinata);
}
DETIP_NATIVE(sub_8253A7D0, sceneMainPinataDestruct);

}  // namespace detip::native::scene
