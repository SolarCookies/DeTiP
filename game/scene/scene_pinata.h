#pragma once

// scene, native: the functions of the pinata area of the scene module (scene_main_pinata.cpp, scene_main_pinata/,
// scene_pinata_loading.cpp, scene_pinata_pause.cpp, scene_pinata_lighting.cpp) that have native versions, by the
// source file they mirror. Each is marked with its guest symbol where it is defined.
//
// The pinata workspace (scenePinata_s, sceneMainPinataWorkspace_s in the beta) is made by sceneMainPinataConstruct and
// kept at the scene's game field. The requirement tests are run by the requirements evaluator through its function
// table, so they take requirements::requirementsTestFunc's arguments. The getters of scene_pinata_access.cpp stand for
// field reads other modules inline.

#include <cstdint>

#include "game/requirements/requirements.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_types.h"

namespace detip::native::support {

struct supportPinataFightGlobal_s;

}  // namespace detip::native::support

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;
using scenePinata_s = sceneMainPinataWorkspace_s;

// scene_main_pinata.cpp
void sceneMainPinataInit();                                               // the game's hooks, its award categories and threads
void sceneMainPinataTickPlay(app::appScene_s* scene);                     // one tick of play
void sceneMainPinataResetToStartOfGame();                                 // the boot scene loaded as the game scene
void sceneMainPinataMakeAfterBackgroundImmediate(app::appScene_s* scene);  // the partition's cubes over the garden
void sceneMainPinataMakeAfterBackground(app::appScene_s* scene);          // the garden finished, its astar and imap
void sceneMainPinataSceneMake(app::appScene_s* scene);                    // the food sources' page lists
void sceneMainPinataPostPackageLoad(app::appScene_s* scene);              // the strategy tables, when the garden asks
void sceneMainPinataReset(app::appScene_s* scene);                        // the camera reset and settings put back
void sceneMainPinataPostSceneTick(app::appScene_s* scene);                // the dirtied astar nodes flushed
rendermanager::rendermanagerScreenMaskManager_s* sceneGetScreenMaskManager(app::appScene_s* scene);  // the render manager
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);  // the scene's render jobs finished

// scene_main_pinata/scene_main_pinata_construct.cpp: the requirement tests, each a requirements::requirementsTestFunc.
int32_t meGardenSurfaceCoverSingle(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meGardenSurfaceCoverMultipleTagGroup(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meGardenSurfaceCoverMultiple(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meGardenValue(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t mePlayerIsClient(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meCurrentGardenIsOfType(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t SelfIsOfTag(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meDummy(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t LearntTrick(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t CouchSocialGamePlayTimeReached(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t mePlayerHasEvent(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t mePlayerHasStat(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);
int32_t meAnimalGeneratorFlagSet(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);

// scene_main_pinata/scene_main_pinata_construct.cpp
uint32_t req_meGetGardenSurfaceCoverOfTag(garden::gardenMain_s* self, int32_t tag);  // a surface tag's cover, tens of percent
scenePinata_s* sceneMainPinataConstruct(app::appScene_s* scene);                     // the pinata workspace of a scene
int32_t sceneMainPinataWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinata_s* pinata);
int32_t scenePinataAStarPPWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataAStarPPWorkspace_s* aStar);

// scene_main_pinata/scene_main_pinata_destruct.cpp
void sceneMainPinataDestruct(app::appScene_s* scene, scenePinata_s* pinata);  // the workspace and, last, the game's systems

// scene_pinata/scene_pinata_loading.cpp
int32_t scenePinataLoadingWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataLoadingWorkspace_s* workspace);

// scene_pinata/scene_pinata_pause.cpp
scenePinataPauseWorkspace_s* scenePinataPauseGetWorkspace();  // native only: the pause at 0x83DBED8C
void scenePinataPauseInit();                                  // no mode, no tune, the pause cue looked up
void scenePinataPauseBegin();                                 // paused, the pause tune pushed
void scenePinataPauseEnd();                                   // running, the pause tune popped
void scenePinataPauseTick();                                  // the ui master scene following the guide
void scenePiantaPauseSetMode(int32_t mode);                   // a new mode; the pause menu opened on a pause

// scene_pinata/scene_pinata_lighting.cpp
uint32_t meSelectLightingEnvironment();  // the main point light's draw mode
void scenePinataLightingPreRenderSetupCallback(app::appScene_s* scene, uint32_t* mode);
void scenePinataLightingShadowTypeCallback(avatar::avatarInst_s* avatar, uint32_t inGarden, uint32_t* type, uint32_t* flag, float* scale, float* distance);
void scenePinataLightingBackgroundPreRenderSetupCallback(avatar::avatarInst_s* background);
void scenePinataLightingAvatarPreRenderSetupCallback(avatar::avatarInst_s* avatar, uint32_t pass);
int32_t scenePinataLightingWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataLightingWorkspace_s* workspace);
void scenePinataLightingDirectionalShadowingPreTilingPass(app::appScene_s* scene);                       // around the origin
void scenePinataLightingDirectionalShadowingPreTilingPassEx(app::appScene_s* scene, const ml::mlVec* focus, float radius);  // around a focus

// scene_pinata_access.cpp: the pinata workspace's fields other modules read inline, and the area's globals.
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);                // +0x8E4
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata);    // +0x9B8
cursor::cursorInst_s* scenePinataGetUiGameCursor(const scenePinata_s* pinata, uint32_t slot);  // +0x8FC, +0x900
scenePinataTargetWorkspace_s* scenePinataGetTargetGroups(scenePinata_s* pinata);            // +0x7D4
scenePinataIMapWorkspace_s* scenePinataGetIMap(scenePinata_s* pinata);                     // +0x838
scenePinataFoodSourceWorkspace_s* scenePinataGetFoodSources(scenePinata_s* pinata);        // +0x87C
const float* scenePinataGetFightWateredTable(const scenePinata_s* pinata);                  // the tables' fightwatered
const support::supportPinataFightGlobal_s* scenePinataGetFightGlobal(const scenePinata_s* pinata);  // +0x9D8
scenePinataGameSettings_s* scenePinataGetGameSettings();  // native only: the settings at 0x82BA6C98
scenePinataPeek_s* scenePinataGetPeek();                  // native only: the peek numbering at 0x83D1DD18 and 0x83DC2358

}  // namespace detip::native::scene

namespace detip::native::generator2 {

// scene_pinata_access.cpp: the generator's reads of the peek numbering sceneMainPinataConstruct makes (declared in
// generator2_pending.h).
uint32_t PeekSpeciesIndex(int32_t tag);  // the guest table at 0x83D1DD18, from tag 3
uint32_t PeekEntryScale();               // the word at 0x83DC2358

}  // namespace detip::native::generator2
