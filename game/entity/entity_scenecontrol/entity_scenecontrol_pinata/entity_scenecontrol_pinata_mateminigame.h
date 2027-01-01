#pragma once

// entity_scenecontrol_pinata_mateminigame, native: the mate mini game's (the romance maze's) functions, by the source
// file they mirror (entity_scenecontrol_pinata_mateminigame.cpp and the folder entity_scenecontrol_pinata_mateminigame/:
// _inst, _play and _tick). Each is marked with its guest symbol where it is defined. Apart from the class getter and
// its install they live in the nested namespace mateminigame, as their stage 1 names (meChangeState, meInstTick and
// the like) are shared by other controllers.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cam {

struct camVirt_s;

}  // namespace detip::native::cam

namespace detip::native::scene {

struct sceneObjDrawParams_s;
struct sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataMateMiniGameLevel_s;
struct supportPinataMateMiniGameLoather_s;

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

// XUIMessage: an XUI message (20 bytes on the guest): its size, its id, whether it was handled and the data it carries.
struct xuiMessage_s {
  uint32_t cbSize;
  uint32_t dwMessage;
  uint32_t bHandled;
  uint32_t cbData;
  Ptr<void> pvData;
};

// entity_scenecontrol_pinata_mateminigame.cpp
obj::objFunc_s* entitySceneControlPinataMateMiniGameClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataMateMiniGameInstall();

// The MateMiniGame scene's close callback: the controller's ui scene cleared (the guest folds it with the meet's
// meClearMeetPending, sub_823F3E38). In entity_scenecontrol_pinata_mateminigame_inst.cpp.
void entitySceneControlPinataMateMiniGameClearUiScene(void* data);

namespace mateminigame {

using Inst = entitySceneControlPinataMateMiniGameInst_s;
using Play = entitySceneControlPinataMateMiniGamePlay_s;

// entity_scenecontrol_pinata_mateminigame.cpp
void XuiMessage(xuiMessage_s* msg, uint32_t message);
void XuiMessageInit2003(xuiMessage_s* msg);
void meResetCamera(Inst* inst);
void XuiMessageGetBounds(xuiMessage_s* msg, void* data);
void XuiMessageInit6(xuiMessage_s* msg);
ui::SpeechBubble_s* SpeechBubble__GetObjectFromHandle(uint32_t handle);
void meSpeechBubbleCallback(Inst* inst);
void meEndMiniGameUi(Inst* inst);
ui::uiMateMiniGame_s* MateMiniGame__GetObjectFromHandle(uint32_t handle);
void meGetSize(obj::objSizeInfo_s* sizeInfo);
void XuiMessageGetBoundsSized(xuiMessage_s* msg, void* data);
uint32_t XuiElementIsShown(uint32_t element);
void XuiMessageInit2012(xuiMessage_s* msg);

// The callbacks the character lines and the ui call with the controller (native only, unmarked: they take the
// context as the void pointer the callers hold).
void SpeechBubbleCallback(void* inst);
void EndMiniGameUi(void* inst);
void DrawSceneSlot(scene::sceneControlObjInst_s* inst, const scene::sceneObjDrawParams_s* params);

// entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_inst.cpp
ui::SpeechBubble_s* entitySceneControlPinataMateMiniGameSpeechBubbleCreate(const uint8_t* locText, avatar::avatarInst_s* avatar, const char* name, float x, float y, void* owner, uint32_t variant, uint32_t pointing, void (*callback)(void*), void* callbackData, uint32_t angle);
void entitySceneControlPinataMateMiniGameTryOpenPip(Inst* inst);
void entitySceneControlPinataMateMiniGame_meShowSpeechBubbleCommentary(Inst* inst);
ui::SpeechBubble_s* entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(Inst* inst, const uint8_t* locText, uint32_t tagName, float time, uint32_t variant, uint32_t atMazePoint, uint32_t angle);
void meUpdateSpeechBubblePosition(Inst* inst);
void meUpdateSpeechBubbleAngle(Inst* inst);
int32_t entitySceneControlPinataMateMiniGame_meInstConstruct(Inst* inst, const entitySceneControlPinataMateMiniGameParams_s* params, int32_t isSerialising);
void entitySceneControlPinataMateMiniGame_meInstDestruct(Inst* inst);
void entitySceneControlPinataMateMiniGame_meInstMessage(Inst* inst, obj::objMsg_s* msg);
void entitySceneControlPinataMateMiniGame_meInstDrawScene(Inst* inst, const scene::sceneObjDrawParams_s* params);
void entitySceneControlPinataMateMiniGame_meLoadMiniGame(Inst* inst, int32_t tagA, int32_t tagB);
avatar::avatarInst_s* entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy(Inst* inst, int32_t tag);
void meFlipLoathers(Inst* inst);
void entitySceneControlPinataMateMiniGameSetupCamera(cam::camVirt_s* camera, const entitySceneControlPinataMateMiniGameSettings_s* settings, Play* view);

// entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_play.cpp
void SetActorFacingActor(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
uint32_t PlayerMove(const float* stick, avatar::avatarInst_s* actor, const cam::camVirt_s* camera, uint32_t a, const support::supportPinataMateMiniGameLevel_s* level, const entitySceneControlPinataMateMiniGameSettings_s* settings);
void TickPlaying(Inst* inst, Play* game, cam::camVirt_s* camera, float step, uint32_t* halted, uint32_t* loathersMove, uint32_t* finished);
void meRollEndBonuses(Inst* inst);
void meStartResults(Inst* inst);
void HandleExplosion(Play* game, support::supportPinataMateMiniGameLoather_s* object);
void meShowReactionsOfTarget(avatar::avatarInst_s* mate, float distSq, float time, Play* game);

// entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_tick.cpp
void meChangeState(Inst* inst, uint32_t state);
void meRunActorState(avatar::avatarInst_s* avatar, uint32_t transition);
void meUpdateCamera(cam::camVirt_s* camera, Play* game);
void meResetMiniGame(Inst* inst);
void meReportResult(Inst* inst);
void meStartScreenBlur(Inst* inst);
void meEnteringState(Inst* inst);
void meInstTick(Inst* inst);

}  // namespace mateminigame

}  // namespace detip::native::entity::scenecontrol
