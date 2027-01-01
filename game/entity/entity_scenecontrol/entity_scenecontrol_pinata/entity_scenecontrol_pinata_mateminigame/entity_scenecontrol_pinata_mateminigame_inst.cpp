// entity_scenecontrol_pinata_mateminigame_inst, native: the mate mini game's (the romance maze's) scene controller: its
// life (construct, destruct, messages), loading the maze, the camera, the scene draw, the speech bubbles and the help
// pips. The tick and the play itself are in the other files of this folder; the instance is
// entitySceneControlPinataMateMiniGameInst_s (entity_scenecontrol_pinata_mateminigame_types.h).

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "math/math_trig.h"
#include "lib/libcmt/libcmt.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol::mateminigame {

namespace {

// The ui's can do set words that count the mini games running (+140 and +244 of the current set; the game session's
// counts at 0x83DC2474 and 0x83DC24DC, 248 bytes a set).
constexpr uint32_t kCanDoMiniGames = 140;
constexpr uint32_t kCanDoMiniGamesToo = 244;

using ml::fpu::ConvertToInt32TowardZero;
using ml::fpu::ConvertToInt64;
using ml::fpu::Select;
using support::supportPinataMateMiniGameLoather_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kBodyFlagMateMiniGame = 112;  // body +1152: its states play the mate mini game's anims

// The character table of the maze's lines (Tinker).
constexpr uint32_t kCharacterTinker = 383;

// The XUI scenes the controller opens.
constexpr uint32_t kSceneSpeechBubble = 71;
constexpr uint32_t kSceneMateMiniGame = 74;

// The MateMiniGame scene's element the bubble's pointer shows in.
// The two special animals whose sizes differ by the settings' ratio.
constexpr int32_t kTagSpecialA = 90;
constexpr int32_t kTagSpecialB = 119;

// The pad and camera names.
constexpr char kPadName[] = "matingminigame";      // 0x82131AB8
constexpr char kCameraName[] = "scenecontroller";  // 0x82130070
constexpr char kSpeechName[] = "speech";           // 0x82131A94

// The scene counter's filter for the animals the garden has mated: the guest's empty filter at 0x820DA08C, which asks
// nothing.
constexpr scene::scenePinataSearchFlags_s kMateCountFilter = {0, 0, 0};

// The commentary rows (0x82BF7C08): six rows of three variants, a row picked at random.
constexpr uint32_t kCommentaryRows[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};

// The rings' colours (0x820E8FE8 and 0x820E8FF0), half transparent.
constexpr ml::mlColour_s kRingColourA = {0xFF, 0x00, 0x00, 0xFF};
constexpr ml::mlColour_s kRingColourB = {0xFF, 0xFF, 0x00, 0xFF};
constexpr uint8_t kRingAlpha = 128;

constexpr float kRingScale = 30.0f;                                // 0x820E74F4
constexpr float kRingRadius = 13.0f;                               // 0x8204E684
constexpr float kRingStep = 0.785398185253143310546875f;           // 0x821613E4, pi / 4
constexpr float kRingOffset = 0.3926990926265716552734375f;        // 0x82161504, pi / 8
constexpr float kSegmentsPerArea = 4.774648189544677734375f;       // 0x82161C5C, 15 / pi
constexpr float kDegreesPerRadian = 57.2957763671875f;             // 0x821614C4
constexpr float kFullTurn = 360.0f;                                // 0x82161460
constexpr float kCommentaryRowCount = -6.0f;                       // 0x821616B4
constexpr float kRingTimer = 120.0f;                               // 0x821613FC
constexpr double kNearHalf = 0.49999999990000000827403710935;      // 0x821611A0, 0.5 less a little
constexpr double kTwoPiDouble = 6.283185482025146484375;           // 0x821612B0
constexpr double kScreenCentreX = 148.0;                           // 0x82161B68
constexpr double kScreenCentreY = 121.5;                           // 0x82161B60

// A help pip: past its time, while no other is open and its flag says it is owed, it opens; then its flag clears and,
// for most, a player stat is set. The threshold and flag are indexes of the play block's arrays.
struct HelpPip {
  uint32_t threshold;
  uint32_t flag;
  uint32_t line;  // the line of the character table
  uint32_t stat;  // the player stat set after it, 0 none
};

constexpr HelpPip kHelpPips[] = {
    {0, 0, 104, 4586},
    {1, 1, 107, 0},
    {6, 6, 116, 4588},
    {5, 5, 103, 4590},
    {4, 4, 117, 4591},
    {8, 8, 111, 4592},
    {7, 7, 110, 4592},
    {9, 9, 115, 4593},
};

// The bubble's settings when it is made: it waits 3 seconds before it scrolls, holds 1 second at the end and scrolls at
// 2 lines a second, 5 when hurried (ui_xui_class_speechbubble.cpp's uiXuiSpeechBubbleParams_s).
constexpr float kBubbleParams[4] = {3.0f, 1.0f, 2.0f, 5.0f};

// The text control's finished callback (SpeechBubbleCallback on the guest, which takes no reason): the controller told
// its bubble is done.
void BubbleFinished(void* inst, [[maybe_unused]] int32_t reason) {
  SpeechBubbleCallback(inst);
}

// The bubble position static: on the first use its guard bit is set (0x83EB1EEC), then it takes (x, y, 0).
const ml::mlVec* BubblePosition(float x, float y) {
  static ml::mlVec position;
  position = {x, y, 0.0f};
  return &position;
}

// The pinata actor's own part of an actor (guest +0xAA0), found after the actor's part.
pinataactor::pinataactorInst_s* PinataPartOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize());
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The tag the first special mate of an animal's stats transforms to (its mate data's transformToTag, +1700 on the
// console), 0 without a record.
int32_t StatsMateCountTag(const stats::statsCommon_s* record) {
  if (record == nullptr) {
    return 0;
  }
  const auto* animal = stats::StatsAs<stats::statsActorAnimal_s>(record);
  return animal->mateDataSpecials[0].mateData.transformToTag;
}

}  // namespace

// meUpdateSpeechBubblePosition(inst): the open bubble moved to where it points from and turned. With the follow camera
// it sits at the settings' corner, at frame 315 of its timeline, and the mini game scene's pointer element shows;
// otherwise it sits at the maze's point, turned to the mate (in degrees), and that element hides.
void meUpdateSpeechBubblePosition(Inst* inst) {
  ui::SpeechBubble_s* const bubble = inst->play.bubble;
  if (bubble == nullptr) {
    return;
  }
  if (inst->play.followCamera != 0) {
    const entitySceneControlPinataMateMiniGameSettings_s* settings = inst->play.settings;
    const float x = settings->bubbleX;
    const float y = settings->bubbleY;
    ui::uiXuiElementSetPosition(ui::uiXuiObjectGetHandle(bubble), BubblePosition(x, y));
    ui::uiXuiElementPlayTimeline(inst->play.bubble->bitsNBobs, 315, 315, 315, 1, 0);
    ui::uiMateMiniGame_s* const scene = inst->play.ui;
    if (scene != nullptr) {
      ui::uiXuiElementSetShow(scene->speechBubbleIcon, 1);
    }
    return;
  }
  const support::supportPinataMateMiniGameLevel_s* level = inst->play.maze->level;
  const float x = level->pointX;
  const float y = level->pointY;
  ui::uiXuiElementSetPosition(ui::uiXuiObjectGetHandle(bubble), BubblePosition(x, y));
  const uint32_t angle = inst->bubbleAngle;
  ui::uiXuiElementPlayTimeline(inst->play.bubble->bitsNBobs, static_cast<int32_t>(angle), static_cast<int32_t>(angle), static_cast<int32_t>(angle), 1, 0);
  ui::uiMateMiniGame_s* const scene = inst->play.ui;
  if (scene != nullptr) {
    ui::uiXuiElementSetShow(scene->speechBubbleIcon, 0);
  }
}
DETIP_NATIVE(sub_823F25E8, meUpdateSpeechBubblePosition);

// meUpdateSpeechBubbleAngle(inst): the angle from the maze's point (offset by the screen's centre, 148 and 121.5) to
// the mate's head on screen (its locator 5, else its position), in whole degrees from 0 to 360. Off screen it stays as
// it was.
void meUpdateSpeechBubbleAngle(Inst* inst) {
  float pixel[2];
  ml::mlVec from;
  ml::mlVec to;
  avatar::avatarInst_s* const mate = inst->play.mate;
  const db::dbLocatorUnit_s* const locator = avatar::avatarModelLocatorGetFirst(mate, 5);
  if (locator != nullptr) {
    model::modelInst_s* const model = mate->_model.draw;
    const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    db::dbLocatorGetPosition(locator, &mate->_mtx.basis, pose, &from);
  } else {
    avatar::avatarPosGet(mate, &from);
  }
  // Native: in canvas units, where the maze's point is (support_core.h, supportCamMapPosToCanvas).
  if (support::supportCamMapPosToCanvas(&from, pixel, nullptr, 1) == 0) {
    return;
  }
  const support::supportPinataMateMiniGameLevel_s* level = inst->play.maze->level;
  from = {pixel[0], 0.0f, pixel[1]};
  to.x = static_cast<float>(static_cast<double>(level->pointX) + kScreenCentreX);
  to.y = 0.0f;
  to.z = static_cast<float>(static_cast<double>(level->pointY) + kScreenCentreY);
  ml::mlVecGetYawTo(&from, &to, &pixel[0]);
  // The turns the yaw makes, less its whole turns (rounded the way the current mode rounds, from just under a half),
  // back in radians and then degrees, kept to 0 to 360.
  const float turns = -pixel[0] * ml::kInverseTwoPi;
  const float whole = static_cast<float>(ConvertToInt64(static_cast<double>(turns) - kNearHalf));
  const float radians = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPiDouble);
  const float degrees = radians * kDegreesPerRadian;
  const float clamped = std::min(std::max(0.0f, degrees), kFullTurn);
  inst->bubbleAngle = static_cast<uint32_t>(ConvertToInt32TowardZero(static_cast<double>(clamped)));
}
DETIP_NATIVE(sub_823F2738, meUpdateSpeechBubbleAngle);

// entitySceneControlPinataMateMiniGameSpeechBubbleCreate(locText, avatar, name, x, y, owner, variant, pointing,
// callback, callbackData, angle): a SpeechBubble scene opened for an avatar, its text the line `name` followed by the
// digit `variant`, placed at (x, y). Pointing, it turns to `angle` (its own when it has one, -1, else from the talker)
// and picks the quadrant its transitions come from. Returns the bubble. Retail quirk: the callback passed is not used;
// the bubble always calls meSpeechBubbleCallback with callbackData.
ui::SpeechBubble_s* entitySceneControlPinataMateMiniGameSpeechBubbleCreate(const uint8_t* locText, avatar::avatarInst_s* avatar, const char* name, float x, float y, void* owner, uint32_t variant, uint32_t pointing, [[maybe_unused]] void (*callback)(void*), void* callbackData, uint32_t angle) {
  const char text[2] = {static_cast<char>(variant + 48), '\0'};
  ui::uiXuiSceneCreateInit_s create{};
  ui::SpeechBubbleInit_s* const init = New<ui::SpeechBubbleInit_s>();
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  gl::glMemClear1(init, 0, sizeof(ui::SpeechBubbleInit_s));
  init->control.finished = BubbleFinished;
  init->control.finishedOwner = callbackData;
  init->control.text = ui::uiLocTextGetTextById(locText, name, text);
  init->hasParams = 1;
  std::memcpy(init->params, kBubbleParams, sizeof(kBubbleParams));
  init->talker = avatar;
  init->followTalker = 0;
  init->pointAtTalker = static_cast<int32_t>(pointing);
  init->timelineFrame = pointing != 0 ? static_cast<int32_t>(angle) : 315;
  // The scene's create block: no parent, the ui's user, drawn to the screen, this controller told when it goes, the
  // bubble's init handed to the scene (XuiSystem_c::CreateScene(system, 71, &created, &create, 0, 0) on the guest).
  create.parent = kNone;
  create.owner = static_cast<obj::objInst_s*>(owner);
  create.data = init;
  create.rendersToTexture = 0;
  create.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  uint32_t created = 0;
  const uint32_t handle = ui::uiXuiSystemCreateScene(xui, kSceneSpeechBubble, &created, &create, 0, 0);
  ui::SpeechBubble_s* const bubble = SpeechBubble__GetObjectFromHandle(ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(xui), handle));
  ui::uiXuiElementSetPosition(ui::uiXuiObjectGetHandle(bubble), BubblePosition(x, y));
  if (pointing != 0) {
    const uint32_t own = static_cast<uint32_t>(bubble->timelineFrame);
    int32_t turn;
    if (own != kNone) {
      ui::uiXuiElementPlayTimeline(bubble->bitsNBobs, static_cast<int32_t>(own), static_cast<int32_t>(own), static_cast<int32_t>(own), 1, 0);
      turn = static_cast<int32_t>(own);
    } else {
      turn = ui::SpeechBubble___MeUpdatePosToSuitTalker(bubble);
    }
    uint32_t quadrant;
    if (turn < 90) {
      quadrant = 2;
    } else if (turn < 180) {
      quadrant = 0;
    } else if (turn < 270) {
      quadrant = 1;
    } else {
      quadrant = 3;
    }
    ui::SpeechBubble__SetupTransitions(bubble, quadrant);
  }
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetNavigateParent(xui), ui::uiXuiObjectGetHandle(bubble), ui::uiSystemInstGetUserIndex() & 0xFF);
  Delete(init);
  return bubble;
}
DETIP_NATIVE(sub_823F1AE8, entitySceneControlPinataMateMiniGameSpeechBubbleCreate);

// entitySceneControlPinataMateMiniGameTryOpenPip(inst): the help pips of the maze, each once, the first that is due
// opening (character table 383) when none is. A pip still unviewed holds the rest back. The seconds into the game are
// the time limit less the time left. Then three stats owed without a pip are set, and with no pip open the mini game's
// ui is closed (the global open flag cleared), else the flag is set.
void entitySceneControlPinataMateMiniGameTryOpenPip(Inst* inst) {
  const uint32_t open = inst->gameEvent;
  if (open != kNone && ui::uiGameAlertCheckViewed(open) == 0) {
    return;
  }
  Play& play = inst->play;
  const float elapsed = inst->timeLimit - play.time;
  inst->gameEvent = kNone;
  for (const HelpPip& pip : kHelpPips) {
    if (elapsed < play.pipThresholds[pip.threshold] || inst->gameEvent != kNone || play.flags[pip.flag] == 0) {
      continue;
    }
    const uint32_t alert = game::gameEventSendCharacterFromTableArgListAButton(kCharacterTinker, pip.line, 0, inst, 0, EndMiniGameUi, inst, 0);
    inst->gameEvent = alert;
    if (alert != kNone) {
      meStartScreenBlur(inst);
    }
    if (inst->gameEvent != kNone) {
      ui::uiGameClearAllButtonFlashes();
      ui::uiGameFlashButton(81, 0);
    }
    play.flags[pip.flag] = 0;
    if (pip.stat != 0) {
      support::supportPinataMsg_Send_SetClearPlayerStat(pip.stat, 1);
    }
  }
  if (inst->gameEvent == kNone && play.flags[10] != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(4594, 1);
  }
  if (inst->gameEvent == kNone && play.flags[11] != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(4594, 1);
  }
  if (inst->gameEvent == kNone && play.flags[2] != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(4589, 1);
  }
  if (inst->gameEvent != kNone) {
    *ui::uiGetMiniGameOpen() = 1;
    return;
  }
  fx::effectScreenBlur* const blur = inst->blur;
  *ui::uiGetMiniGameOpen() = 0;
  if (blur == nullptr) {
    return;
  }
  fx::effectScreenBlurRelease(blur);
  ui::uiMateMiniGame_s* const scene = play.ui;
  inst->blur = nullptr;
  if (scene != nullptr) {
    ui::MateMiniGame__MeShowAll(scene);
  }
}
DETIP_NATIVE(sub_823F1D10, entitySceneControlPinataMateMiniGameTryOpenPip);

// entitySceneControlPinataMateMiniGame_meShowSpeechBubbleCommentary(inst): past the settings' line wait since the last
// line, and with the meter not full, the next line: a hit (while lives remain), the help line, a slow time (the time
// left under the level's hurry time), or after the settings' commentary wait a commentary line: the next of a row of
// three, a new random row of the six every three lines.
void entitySceneControlPinataMateMiniGame_meShowSpeechBubbleCommentary(Inst* inst) {
  Play& play = inst->play;
  const entitySceneControlPinataMateMiniGameSettings_s* settings = play.settings;
  const float since = inst->pipTime;
  if (!(since > settings->lineWait) || play.meterFull != 0) {
    play.hurt = 0;
    return;
  }
  const uint32_t atMazePoint = play.followCamera == 0 ? 1u : 0u;
  const float time = settings->bubbleTime;
  if (play.hurt != 0 && play.lives > 0) {
    entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, inst->hitText, 0, time, 0, atMazePoint, inst->bubbleAngle);
    play.hurt = 0;
    return;
  }
  if (play.reacted != 0) {
    entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, inst->helpText, 0, time, 0, atMazePoint, inst->bubbleAngle);
    play.reacted = 0;
    return;
  }
  const support::supportPinataMateMiniGameLevel_s* level = play.maze->level;
  if (play.time < level->hurryTime) {
    entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, inst->slowText, 0, time, 0, atMazePoint, inst->bubbleAngle);
    return;
  }
  if (!(since > settings->commentaryWait)) {
    return;
  }
  if (static_cast<int32_t>(inst->commentaryLine) > 2) {
    const float random = actor::RandomUnit();
    inst->commentaryLine = 0;
    const int32_t row = static_cast<int32_t>(random * kCommentaryRowCount);
    // The guest keeps the row's address, the table less row * 12 bytes; natively its index.
    inst->commentaryRow = static_cast<uint32_t>(-row);
  }
  const uint32_t line = inst->commentaryLine;
  const uint32_t variant = kCommentaryRows[inst->commentaryRow][line];
  entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, inst->commentaryText, 1, play.settings->bubbleTime, variant, play.followCamera == 0 ? 1u : 0u, inst->bubbleAngle);
  ++inst->commentaryLine;
}
DETIP_NATIVE(sub_823F2288, entitySceneControlPinataMateMiniGame_meShowSpeechBubbleCommentary);

// entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(inst, locText, tagName, time, variant, atMazePoint, angle):
// the open bubble closed and a new one opened for the mate, at the maze's point or at the settings' corner (then the
// scene's pointer element shows). Its line is "speech", or with tagName the mate's shortest tag name. The bubble lasts
// `time`. Returns the bubble.
ui::SpeechBubble_s* entitySceneControlPinataMateMiniGame_meCreateSpeechBubble(Inst* inst, const uint8_t* locText, uint32_t tagName, float time, uint32_t variant, uint32_t atMazePoint, uint32_t angle) {
  Play& play = inst->play;
  ui::SpeechBubble_s* const old = play.bubble;
  if (old != nullptr) {
    old->talker = nullptr;  // so closing it does not stop the mate's talking
    ui::uiXuiSceneClose(play.bubble);
    play.bubble = nullptr;
  }
  float x;
  float y;
  if (atMazePoint != 0) {
    const support::supportPinataMateMiniGameLevel_s* level = play.maze->level;
    x = level->pointX;
    y = level->pointY;
  } else {
    const entitySceneControlPinataMateMiniGameSettings_s* settings = play.settings;
    ui::uiMateMiniGame_s* const scene = play.ui;
    x = settings->bubbleX;
    y = settings->bubbleY;
    if (scene != nullptr) {
      ui::uiXuiElementSetShow(scene->speechBubbleIcon, 1);
    }
  }
  const char* name = kSpeechName;
  if (tagName != 0) {
    name = support::supportPinataTagGetResourceName(support::supportPinataAnimalGetBaseTag(inst->tagB));
  }
  ui::SpeechBubble_s* const bubble = entitySceneControlPinataMateMiniGameSpeechBubbleCreate(locText, play.mate, name, x, y, inst, variant, atMazePoint, SpeechBubbleCallback, inst, angle);
  inst->pipTimer = time;
  play.bubble = bubble;
  inst->bubbleDone = 0;
  play.meterAlpha = 1.0f;
  return bubble;
}
DETIP_NATIVE(sub_823F24D0, entitySceneControlPinataMateMiniGame_meCreateSpeechBubble);

// entitySceneControlPinataMateMiniGame_meInstConstruct(inst, params): the pad pushed ("matingminigame"), the settings
// opened, the camera set up, the lines' asset ids copied from the parameters, the state cleared, the two ring avatars
// made (red and yellow, half transparent), the sound's distance scaled and the mode's mini game counts raised. Always 1.
int32_t entitySceneControlPinataMateMiniGame_meInstConstruct(Inst* inst, const entitySceneControlPinataMateMiniGameParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  Play& play = inst->play;
  app::appScene_s* const parentScene = params->base.__objParameters.scene;
  pad::padInfoInit(&play.pad, 3, 0);
  pad::padManagerPush(play.pad, kPadName);
  pad::padInfo_s* const pad = play.pad;
  play.cameraMode = ui::uiSystemInstGetUserIndex();
  pad::padInfoSetPadIndex(pad, static_cast<int32_t>(ui::uiSystemInstGetUserIndex()));
  play.pad2 = play.pad;
  auto* const settings = static_cast<entitySceneControlPinataMateMiniGameSettings_s*>(asset::assetManOpen_821D1CD0(params->settingsAid));
  play.settings = settings;
  const float area = settings->areaDepth * settings->spinTime;
  const int32_t segments = ConvertToInt32TowardZero(static_cast<double>(area * kSegmentsPerArea + 0.5f));
  play.spinRate = static_cast<float>(segments) * ml::kTwoPi;
  entitySceneControlPinataMateMiniGameSetupCamera(&inst->camera, settings, &play);
  play.followCamera = 0;
  CopyAssetId(inst->hitText, params->hitText);
  CopyAssetId(inst->mazeSceneId, params->mazeSceneId);
  CopyAssetId(inst->commentaryText, params->commentaryText);
  CopyAssetId(inst->meterFullText, params->meterFullText);
  CopyAssetId(inst->slowText, params->slowText);
  CopyAssetId(inst->helpText, params->helpText);
  CopyAssetId(inst->textTable, params->textTable);
  inst->state = 0;
  inst->enteredLate = 0;
  play.over = 0;
  inst->entered = 1;
  play.hurt = 0;
  inst->stateTime = 0.0f;
  inst->pipTimer = 0.0f;
  inst->pipTime = 0.0f;
  inst->ringAngle = 0.0f;
  inst->skipIntro = params->skipIntro;
  play.heartWait = 0.0f;
  play.ui = nullptr;
  inst->results = nullptr;
  play.bubble = nullptr;
  inst->commentaryLine = 3;
  inst->ringsShown = 0;
  inst->noMates = 0;
  play.meterFull = 0;
  play.spinDone = 1;
  inst->uiOpen = 0;
  inst->leaving = 0;
  avatar::avatarParams_s* const avatarParams = New<avatar::avatarParams_s>();
  avatar::avatarParamsInit(avatarParams);
  avatarParams->position.x = 0.0f;
  avatarParams->objParams.scene = parentScene;
  avatarParams->position.y = 0.0f;
  avatarParams->position.z = 0.0f;
  avatarParams->rotation = {};
  avatarParams->scale = 1.0f;
  const entitySceneControlPinataMateMiniGameSettings_s* ringSettings = play.settings;
  CopyAssetId(avatarParams->modelAid, ringSettings->ringAidA);
  auto* const ringA = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&avatarParams->objParams));
  inst->ringA = ringA;
  ringA->_draw.colour = ml::mlColour_s{kRingColourA.r, kRingColourA.g, kRingColourA.b, kRingAlpha};
  CopyAssetId(avatarParams->modelAid, play.settings->ringAidB);
  auto* const ringB = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&avatarParams->objParams));
  inst->ringB = ringB;
  ringB->_draw.colour = ml::mlColour_s{kRingColourB.r, kRingColourB.g, kRingColourB.b, kRingAlpha};
  Delete(avatarParams);
  support::supportPinataSceneGetUidForMateMinigame(&inst->mateKey);
  play.boundsCentre[0] = 0.0f;
  play.boundsCentre[1] = 0.0f;
  play.boundsRadius = kRingTimer;
  const float distance = play.settings->distanceScalar * audio::audioMainGetDistanceScalar();
  audio::audioWorkspaceSetDistanceScalar(0, distance);
  inst->resultsStarted = 0;
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *ui::uiGameCanDoGetCount(set, kCanDoMiniGames) = *ui::uiGameCanDoGetCount(set, kCanDoMiniGames) + 1;
    *ui::uiGameCanDoGetCount(set, kCanDoMiniGamesToo) = *ui::uiGameCanDoGetCount(set, kCanDoMiniGamesToo) + 1;
  }
  return 1;
}
DETIP_NATIVE(sub_823F2A88, entitySceneControlPinataMateMiniGame_meInstConstruct);

// entitySceneControlPinataMateMiniGame_meInstDestruct(inst): the camera disconnected, the pad popped and released, the
// settings closed, the maze freed (every Loather deleted first), the screen blur let go, the sound's distance back to
// normal and the mode's mini game counts lowered.
void entitySceneControlPinataMateMiniGame_meInstDestruct(Inst* inst) {
  Play& play = inst->play;
  cam::camManDisconnect(&inst->camera);
  pad::padManagerPop(play.pad);
  pad::padInfoRelease(play.pad);
  const entitySceneControlPinataMateMiniGameSettings_s* settings = play.settings;
  play.pad = nullptr;
  asset::assetManCloseData(settings);
  play.settings = nullptr;
  support::supportPinataMateMiniGame_s* const maze = play.maze;
  if (maze != nullptr) {
    // The layout's copy (supportPinataMateMiniGameLoadMiniGame's), which the console freed as one block.
    Delete(maze->data.get());
    ds::dsList2_s& loathers = maze->loathers;
    if (loathers.top.get() != loathers.base.get()) {
      supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
      for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
        support::supportPinataMateMiniGameLoatherDelete(loather);
      }
      if (loathers.base.get() != nullptr && !ds::IsUnownedBase(loathers.base) && ds::meKeepSpareList(&loathers) == 0) {
        gl::glMemFree(loathers.base);
      }
      loathers.base = nullptr;
      loathers.top = nullptr;
      loathers.max = nullptr;
      loathers.listSize = 0;
      loathers.blockSize = 0;
      loathers.allocSize = 0;
    }
    gl::glMemFree(maze);
    play.maze = nullptr;
  }
  fx::effectScreenBlur* const blur = inst->blur;
  if (blur != nullptr) {
    fx::effectScreenBlurRelease(blur);
    inst->blur = nullptr;
  }
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar());
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    const int32_t count = *ui::uiGameCanDoGetCount(set, kCanDoMiniGames);
    if (count > 0) {
      *ui::uiGameCanDoGetCount(set, kCanDoMiniGames) = count - 1;
    }
    const int32_t count2 = *ui::uiGameCanDoGetCount(set, kCanDoMiniGamesToo);
    if (count2 > 0) {
      *ui::uiGameCanDoGetCount(set, kCanDoMiniGamesToo) = count2 - 1;
    }
  }
}
DETIP_NATIVE(sub_823F2F80, entitySceneControlPinataMateMiniGame_meInstDestruct);

namespace {

// The background's id (pinatabg, objDefId 23).
constexpr uint32_t kDefIdPinataBg = 23;

// A ground texture let go and the mini game's (by its aid) put in its place, the closes first as the original does.
void SwapTexture(Ptr<db::dbTexture_s>& texture, const uint8_t* aid) {
  asset::assetManCloseData(texture.get());
  texture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
}

}  // namespace

// entitySceneControlPinataMateMiniGame_meInstMessage(inst, msg):
//   135 (its byte set): play left; the result reported, the play and the leaving flag cleared.
//   163: the player's mate unit of the garden's background reloads its six assets from the settings, then the maze is
//        loaded for the two mates (the user's mate controller, or on a client the ids the net sync gives) and their
//        looks copied; without them the game ends (state 4). With no garden scene up it waits instead. The bubble's
//        angle follows.
//   167: while the garden scene is up, the alls are there, nothing has frozen the tutorial and no scene has the id 20,
//        the help line of the alls: 105 once the mate is reached, else 106 while leaving with the time out or no lives.
// Every message then goes to the scene controller's handler.
void entitySceneControlPinataMateMiniGame_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgPlayLeft = 135;
  constexpr uint32_t kMsgSceneBegin = 163;
  constexpr uint32_t kMsgSceneEnd = 167;
  struct MsgByte {
    obj::objMsg_s header;
    uint8_t value;
  };
  Play& play = inst->play;
  const uint32_t id = msg->id;
  if (id == kMsgPlayLeft) {
    if (reinterpret_cast<const MsgByte*>(msg)->value == 1) {
      meReportResult(inst);
      play.over = 0;
      inst->leaving = 0;
    }
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (id == kMsgSceneBegin) {
    // The maze's ground: the background's diggable surface (+3712) takes the mini game's floor, normal map and
    // occlusion map textures (+8, +28, +44) and its grass, grass fur and grass tip textures (+20, +16, +24).
    avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(ControllerGarden(&inst->base)));
    diggablesurface::diggablesurfaceInst_s* surface = nullptr;
    if (background != nullptr && static_cast<uint32_t>(actor::AsObj(background)->defId) == kDefIdPinataBg) {
      surface = avatar::avatarInstGetDiggableSurface(background);
    }
    // Retail quirk: without the background's surface the original reads and writes its fields at guest address 0 plus
    // their offset; natively the swaps are left out then.
    if (surface != nullptr) {
      const entitySceneControlPinataMateMiniGameSettings_s* const settings = play.settings;
      SwapTexture(surface->floorTexture, settings->mateUnitAids[0]);
      SwapTexture(surface->normalMapTexture, settings->mateUnitAids[1]);
      SwapTexture(surface->occMapTexture, settings->mateUnitAids[2]);
      SwapTexture(surface->grassTexture, settings->mateUnitAids2[0]);
      SwapTexture(surface->grassFurTexture, settings->mateUnitAids2[1]);
      SwapTexture(surface->grassTipTexture, settings->mateUnitAids2[2]);
    }
    const int32_t garden = FindSceneUnit(1);
    if (garden < 0 || app::appSceneWorkspaceGetUnitScene(static_cast<uint32_t>(garden)) == nullptr || inst->skipIntro != 0) {
      inst->waitingForGarden = inst;
    } else {
      avatar::avatarInst_s* mateA = nullptr;
      avatar::avatarInst_s* mateB = nullptr;
      if (live::liveSessionInstIsClient(0) == 0) {
        scene::sceneControlObjInst_s* const controller = support::supportPinataSceneGetMateControllerForUser(&inst->mateKey);
        if (controller != nullptr) {
          mateA = support::supportPinataSceneMateControllerGetActor(controller, 0);
          mateB = support::supportPinataSceneMateControllerGetActor(controller, 1);
        }
      } else {
        obj::gameIdComplete_s idA{};
        obj::gameIdComplete_s idB{};
        entitySceneControlPinataMateNetSyncGetActorIdsToMate(mateminigame::MateUid(inst), &idA, &idB, nullptr);
        mateA = game::gameIdFindOwner(&idA, 1, 1);
        mateB = game::gameIdFindOwner(&idB, 1, 1);
      }
      if (mateA != nullptr && mateB != nullptr) {
        entitySceneControlPinataMateMiniGame_meLoadMiniGame(inst, mateA->_pinata.tag, mateB->_pinata.tag);
        meResetMiniGame(inst);
        support::supportPinataAnimalCopyAppearance(mateA, play.player);
        support::supportPinataAnimalCopyAppearance(mateB, play.mate);
      } else {
        inst->noMates = 1;
        meChangeState(inst, 4);
      }
    }
    meUpdateSpeechBubbleAngle(inst);
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (id != kMsgSceneEnd) {
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  const int32_t garden = FindSceneUnit(1);
  if (garden < 0) {
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (app::appSceneWorkspaceGetUnitScene(static_cast<uint32_t>(garden)) == nullptr || ui::uiGameGetIngameAllsObj() == nullptr || ui::uiTutorialGetFrozen() != 0 || FindSceneUnit(20) >= 0) {
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (play.over != 0) {
    game::gameEventSendCharacterFromTable(kCharacterTinker, 105, nullptr, static_cast<avatar::avatarInst_s*>(ui::uiGameGetIngameAllsObj()), nullptr, 1);
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (play.time > 0.0f && play.lives != 0) {
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (inst->leaving != 0) {
    game::gameEventSendCharacterFromTable(kCharacterTinker, 106, nullptr, static_cast<avatar::avatarInst_s*>(ui::uiGameGetIngameAllsObj()), nullptr, 1);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823F30F8, entitySceneControlPinataMateMiniGame_meInstMessage);

// entitySceneControlPinataMateMiniGame_meInstDrawScene(inst, view): while the rings show, two rings of eight models
// around the player, 13 units out, 30 times their size: the red one from the spin angle and the yellow one an eighth
// of a turn on, each model a quarter turn of the ring on from the last (pi / 4). Then the scene's effects of stage 3.
void entitySceneControlPinataMateMiniGame_meInstDrawScene(Inst* inst, const scene::sceneObjDrawParams_s* params) {
  ml::mlRot_s rot;
  ml::mlVec scale;
  ml::mlVec centre;
  ml::mlVec pos;
  app::appScene_s* const scene = inst->base.scene;
  if (inst->ringsShown != 0) {
    model::modelInst_s* const modelA = inst->ringA->_model.draw;
    model::modelInst_s* const modelB = inst->ringB->_model.draw;
    scale = {kRingScale, kRingScale, kRingScale};
    avatar::avatarPosGet(inst->play.player, &centre);
    rot.p = 0.0f;
    rot.r = 0.0f;
    float angle = inst->ringAngle;
    rot.y = angle;
    pos.y = centre.y;
    model::modelInst_s* const models[2] = {modelA, modelB};
    for (uint32_t ring = 0; ring < 2; ++ring) {
      if (ring == 1) {
        angle = inst->ringAngle + kRingOffset;
        rot.y = angle;
      }
      for (uint32_t i = 0; i < 8; ++i) {
        pos.x = centre.x + math::mathSin(static_cast<double>(angle)) * kRingRadius;
        pos.z = centre.z + math::mathCos(static_cast<double>(angle)) * kRingRadius;
        gl::glModelDrawPYRScaleVec(models[ring], &pos, &rot, &scale, params->pass, params->state);
        angle = rot.y - kRingStep;
        rot.y = angle;
      }
    }
  }
  if (scene != nullptr) {
    scene::sceneEffectsDrawStage(app::appSceneGetEffectLists(scene), 3);
  }
}
DETIP_NATIVE(sub_823F34A0, entitySceneControlPinataMateMiniGame_meInstDrawScene);

// entitySceneControlPinataMateMiniGame_meLoadMiniGame(inst, tagA, tagB): the maze for two mates. The level is how
// many of the animal the garden has mated (plus 2 for two kinds; one kind counts its own without the 2), capped through
// the maze's own levels at 6; both mates are made as plain actors, the maze is loaded from the second's mate data (else
// the settings' own), the level sets the play's flags, its limits and the pickup cues (twelve 128 byte blocks of the
// settings), the mates are scaled to the level (the two special animals 90 and 119 by their size ratio), and the
// MateMiniGame scene is opened.
void entitySceneControlPinataMateMiniGame_meLoadMiniGame(Inst* inst, int32_t tagA, int32_t tagB) {
  Play& play = inst->play;
  uint32_t level;
  if (tagA == tagB) {
    level = static_cast<uint32_t>(scene::scenePinataCountGetNumWithTag(1, tagA, &kMateCountFilter, 0, 1, 1));
  } else {
    stats::statsManagerUnit_s* const stats = stats::meLoadStats(tagA);
    const stats::statsCommon_s* const record = stats != nullptr ? stats->common.get() : nullptr;
    // Retail quirk: without stats the count's tag is read at guest address 1700, and the release below writes address 8;
    // natively the tag is 0 and the release is left out then.
    level = static_cast<uint32_t>(scene::scenePinataCountGetNumWithTag(1, StatsMateCountTag(record), &kMateCountFilter, 0, 1, 1)) + 2;
    if (stats != nullptr) {
      --stats->refCount;
    }
  }
  *ui::uiGetMiniGameLevel() = level;
  const uint32_t mazeLevel = level > 6 ? 4u : level - 2;
  inst->tagA = tagA;
  inst->tagB = tagB;
  play.mirrored = 0;
  play.player = entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy(inst, tagA);
  play.mate = entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy(inst, tagB);
  actor::ActorOf(play.player)->playerControlledSometimes = 1;
  actor::ActorOf(play.mate)->playerControlledSometimes = 1;
  stats::statsManagerUnit_s* const statsLink = PinataPartOf(play.player)->juice.statsUnit;
  const auto* const animal = statsLink != nullptr ? stats::StatsAs<stats::statsActorAnimal_s>(statsLink->common.get()) : nullptr;
  const stats::statsActorAnimal_MateData_s* const mateData = stats::statsActorAnimalGetMateData(animal, tagB);
  const uint8_t* const mazeAid = mateData->miniGameData;
  uint64_t mazeAidWord;
  std::memcpy(&mazeAidWord, mazeAid, sizeof(mazeAidWord));
  const uint8_t* aid;
  if (mazeAidWord != 0 && asset::assetDbExists(mazeAid) != 0) {
    aid = mazeAid;
  } else {
    aid = play.settings->mazeAid;
  }
  play.maze = support::supportPinataMateMiniGameLoadMiniGame(inst->base.scene, aid, &play, inst->mazeSceneId, mazeLevel);
  if (play.mirrored != 0) {
    meFlipLoathers(inst);
  }
  const uint32_t shownLevel = *ui::uiGetMiniGameLevel();
  play.flags[0] = 1;
  play.flags[1] = 1;
  play.flags[2] = 1;
  play.pipThresholds[1] = 0.0f;
  play.pipThresholds[2] = 0.0f;
  play.flags[3] = shownLevel >= 6 ? 1u : 0u;
  if (shownLevel > 2) {
    play.flags[5] = 1;
  }
  if (shownLevel >= 6) {
    play.flags[4] = 1;
  }
  support::supportPinataMateMiniGame_s* const maze = play.maze;
  const support::supportPinataMateMiniGameLevel_s* const levelData = maze->level;
  uint32_t levelValue;
  if (level == 2) {
    levelValue = levelData->levelValues[0];
  } else if (level == 3) {
    levelValue = levelData->levelValues[1];
  } else if (level == 4) {
    levelValue = levelData->levelValues[2];
  } else if (level == 5) {
    levelValue = levelData->levelValues[3];
  } else {
    levelValue = levelData->levelValues[4];
  }
  play.heartsNeeded = static_cast<int32_t>(levelValue);
  const entitySceneControlPinataMateMiniGameSettings_s* const settings = play.settings;
  // The fixed stage 1 bug: twelve blocks of 128 bytes, play +0x100 (inst +0x278) to +0x700 from the settings' +0x39C to
  // +0x99C. Fourteen would run over the cue count, the goal flag and the controller's fields after the play block.
  for (uint32_t block = 0; block < kMateMiniGameCueNames; ++block) {
    std::memset(play.cueNames[block], 0, kMateMiniGameCueNameSize);
    libcmt::strncpy_s(play.cueNames[block], kMateMiniGameCueNameSize, settings->cueNames[block].c_str(), kMateMiniGameCueNameSize - 1);
  }
  play.heartsNeeded = static_cast<int32_t>(maze->level->levelOffset + static_cast<uint32_t>(play.heartsNeeded) - 1);
  const support::supportPinataMateMiniGameLevel_s* const data = maze->level;
  const int32_t past = static_cast<int32_t>(level - static_cast<uint32_t>(data->baseLevel));
  float limit = data->totalTime;
  if (past > 0) {
    limit -= data->timePerLevel * static_cast<float>(past);
  }
  const float minimum = maze->level->minimumTime;
  limit = std::max(limit, minimum);
  inst->timeLimit = limit;
  const support::supportPinataMateMiniGameLevel_s* const thresholds = maze->level;
  int32_t hearts;
  if (static_cast<int32_t>(level) <= thresholds->heartLevels[0]) {
    hearts = 5;
  } else if (static_cast<int32_t>(level) <= thresholds->heartLevels[1]) {
    hearts = 4;
  } else if (static_cast<int32_t>(level) <= thresholds->heartLevels[2]) {
    hearts = 3;
  } else if (static_cast<int32_t>(level) <= thresholds->heartLevels[3]) {
    hearts = 2;
  } else {
    hearts = 1;
  }
  inst->heartsStart = hearts;
  const float scaleA = maze->level->scale;
  float scaleB = scaleA;
  if (tagA == kTagSpecialA) {
    if (tagB == kTagSpecialB) {
      scaleB = scaleA / settings->sizeRatio;
    }
  } else if (tagA == kTagSpecialB && tagB == kTagSpecialA) {
    scaleB = settings->sizeRatio * scaleA;
  }
  // avatarScaleSetVec returns nothing natively; the original hands its r3 (the avatar) on to avatarMtxBuild.
  avatar::avatarInst_s* const mateA = play.player;
  ml::mlVec scaleVec = mateA->scale * scaleA;
  avatar::avatarScaleSetVec(mateA, &scaleVec);
  avatar::avatarMtxBuild(mateA);
  avatar::avatarInst_s* const mateB = play.mate;
  scaleVec = mateB->scale * scaleB;
  avatar::avatarScaleSetVec(mateB, &scaleVec);
  avatar::avatarMtxBuild(mateB);
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  if (xui != nullptr) {
    // The scene's parameters: the hearts, the twin heart count, the first mate's tag and the hearts wanted.
    uint32_t sceneData[4];
    sceneData[0] = static_cast<uint32_t>(inst->heartsStart);
    sceneData[2] = static_cast<uint32_t>(play.player->_pinata.tag);
    sceneData[3] = static_cast<uint32_t>(play.heartsNeeded);
    sceneData[1] = static_cast<uint32_t>(play.twinHearts);
    const uint32_t handle = ui::uiXuiSystemOpenScene(xui, kSceneMateMiniGame, sceneData, ui::uiSystemInstGetUserIndex(), inst, 0, kNone, 0, 0, 0, 0);
    ui::uiMateMiniGame_s* const scene = MateMiniGame__GetObjectFromHandle(ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(xui), handle));
    play.ui = scene;
    scene->closed = entitySceneControlPinataMateMiniGameClearUiScene;
    scene->closedData = inst;
  }
  play.topLevel = level >= 6 ? 1u : 0u;
}
DETIP_NATIVE(sub_823F3628, entitySceneControlPinataMateMiniGame_meLoadMiniGame);

// entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy(inst, tag): an animal of the tag made at the origin
// (its budget exception taken and given back), marked not to sync, its controller this scene control, its strategy set
// to 1141 (directly when the animal is in no scene), its body still and its light blend timer cleared.
avatar::avatarInst_s* entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy(Inst* inst, int32_t tag) {
  constexpr uint32_t kStrategyMateMiniGame = 1141;
  constexpr ml::mlVec kZeroVec = {0.0f, 0.0f, 0.0f};   // 0x820EB760
  constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};  // 0x8211A2EC
  garden::gardenBudgetSetException(tag, 0);
  // The original's call stands its two ones in r6 and r8, which the callee overwrites; it reads r9, r10, f1 and f2.
  avatar::avatarInst_s* const actor = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &kZeroVec, &kZeroRot, tag, 0u, 14, 1.0f, 1.0f);
  garden::gardenBudgetSetException(1, 46);
  obj::objInst_s* const object = actor::AsObj(actor);
  object->_netsync.properties |= 1;
  object->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(object);
  actor::actorInst_s* const part = actor::ActorOf(actor);
  entity::entityStrategyPinataAnimalControllerSet(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(part->strategy.get()), reinterpret_cast<avatar::avatarInst_s*>(inst));
  actor::actorStrategyInst_s* const strategy = part->strategy;
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyMateMiniGame);
  } else {
    strategy->initialStrategyId = kStrategyMateMiniGame;
  }
  reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(part->body.get())->flags[kBodyFlagMateMiniGame] = 1;
  PinataPartOf(actor)->resColBlendTimer = 0.0f;
  return actor;
}
DETIP_NATIVE(sub_823F3B30, entitySceneControlPinataMateMiniGameCreateActorWithoutStrategy);

// meFlipLoathers(inst): the maze mirrored: every object's x negated (zero stays) and the player's initial x as well.
// Retail quirk: the player's x is negated twice, so it ends as it was (a NaN's sign too).
void meFlipLoathers(Inst* inst) {
  support::supportPinataMateMiniGame_s* const maze = inst->play.maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
  for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
    const float value = loather->position.x;
    if (!(value == 0.0f)) {
      loather->position.x = -value;
    }
  }
  for (uint32_t pass = 0; pass < 2; ++pass) {
    ml::mlVec& initial = actor::ActorOf(inst->play.player)->initialPosition;
    const float value = initial.x;
    if (!(value == 0.0f)) {
      initial.x = -value;
    }
  }
}
DETIP_NATIVE(sub_823F3C18, meFlipLoathers);

// entitySceneControlPinataMateMiniGameSetupCamera(camera, settings, view): the mini game's camera: its position and
// rotation from the settings (y, z and the pitch; function statics set once, the position's x left at zero), made and
// connected, then shown; the play block's follow camera height from the settings, its yaw cleared. Retail quirk: the
// statics keep the first game's settings for every later one.
void entitySceneControlPinataMateMiniGameSetupCamera(cam::camVirt_s* camera, const entitySceneControlPinataMateMiniGameSettings_s* settings, Play* view) {
  static ml::mlVec position;   // 0x83E9CE00
  static ml::mlRot_s rotation;  // 0x83E9CE0C
  static uint32_t guard = 0;    // 0x83EDBD38: bit 0 the position, bit 1 the rotation
  if ((guard & 1) == 0) {
    position.y = settings->cameraY;
    guard |= 1;
    position.z = settings->cameraZ;
  }
  if ((guard & 2) == 0) {
    guard |= 2;
    rotation = {settings->cameraPitch, 0.0f, 0.0f};
  }
  cam::camVirtInit(camera, kCameraName, 1);
  cam::camManConnect(0, camera);
  camera->pos = position;
  cam::camVirtSetRotD(camera, &rotation);
  cam::camManSetCameraViewX(0, kCameraName);
  view->cameraHeight = settings->followHeight;
  view->cameraYaw = 0.0f;
}
DETIP_NATIVE(sub_823F3D48, entitySceneControlPinataMateMiniGameSetupCamera);

}  // namespace detip::native::entity::scenecontrol::mateminigame

namespace detip::native::entity::scenecontrol {

// The MateMiniGame scene's close callback: the folded meClearMeetPending (0x823F3E38), which clears the +0x220 of the
// object it is handed: here the controller's ui scene.
void entitySceneControlPinataMateMiniGameClearUiScene(void* data) {
  static_cast<mateminigame::Inst*>(data)->play.ui = nullptr;
}

}  // namespace detip::native::entity::scenecontrol
