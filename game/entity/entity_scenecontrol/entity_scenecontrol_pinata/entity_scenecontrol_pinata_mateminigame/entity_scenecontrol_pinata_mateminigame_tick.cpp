// entity_scenecontrol_pinata_mateminigame_tick, native: the mate mini game's (the romance maze's) state machine and its
// tick.
//
// States: 0 start (opens the start ui), 1 waits for the intro pip, 2 waits for the player to move the stick, 3 plays
// the maze (TickPlaying, the Loathers), 4 the maze is over (the results scene opens on a win), 5 retry offered, 6 gone
// back to the garden (the result is reported), 7 the results sequence, 8 the player lost every heart.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/cursor/cursor_types.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_mouse.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame/entity_scenecontrol_pinata_mateminigame_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_control.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity::scenecontrol::mateminigame {

namespace {

using ml::fpu::ConvertToInt32TowardZero;
using support::supportPinataMateMiniGameLoather_s;

constexpr uint32_t kNoGameEvent = 0xFFFFFFFFu;
constexpr entity::interruptMask_s kInterruptsAll = {{0x1FFFFFFFu, 0x2FFFFFFFu}};  // 0x820E6D40: the animals' interrupts cleared when the game ends
constexpr uint32_t kCharacterTinker = 383;

// The XUI scene the results open in.
constexpr uint32_t kSceneResults = 75;

// The MateMiniGame scene's elements: the start control (+476), the bubble's pointer (+672) and those the blur hides.
// The hud elements hidden behind the screen blur: the clock face, the timer, the lives' background and its frame.
constexpr ui::uiXuiHandle ui::uiMateMiniGame_s::*kUiBlurHidden[] = {&ui::uiMateMiniGame_s::clockface, &ui::uiMateMiniGame_s::timer, &ui::uiMateMiniGame_s::backgroundForLives, &ui::uiMateMiniGame_s::nineGrid};

// The pad's buttons.
constexpr uint32_t kButtonA = 0x1000;
constexpr uint32_t kButtonY = 0x8000;
constexpr uint32_t kButtonX = 0x4000;
constexpr uint32_t kButtonStart = 0x10;

// The object state a reset puts every changed object in.
constexpr uint32_t kObjectArmed = 8;

constexpr char kTransitionStand[] = "supportPinataActorStateTransition_Stand";  // 0x820D9148
constexpr char kWhistleCue[] = "XACT_CUE_MISC_MATINGGAMEWHISTLE";              // 0x82131968

constexpr float kFadeRate = 0.800000011920928955078125f;       // 0x8204CCD0
constexpr float kHurryThreshold = 0.0199999995529651641845703125f;  // 0x82161120
constexpr float kHurriedDelay = 0.00999999977648258209228515625f;   // 0x820E62A4
constexpr float kPipRetry = 0.0000999999974737875163555145263671875f;  // 0x82161404
constexpr float kStickDeadZone = 0.0500000007450580596923828125f;   // 0x820CC434
constexpr float kResultsStart = 0.5f;                          // 0x820CC70C
constexpr float kCoinDelay = 0.11999999731779098510742187500f;  // 0x82161BE8
constexpr float kFastCount = 0.4000000059604644775390625f;     // 0x820C9F6C
constexpr float kYawStickEdge = 0.20000000298023223876953125f;  // 0x820C92DC
constexpr float kYawRate = -0.100000001490116119384765625f;    // 0x821614C8
constexpr float kYawRateNeg = 0.100000001490116119384765625f;  // 0x8215C720
constexpr float kBlur = 0.300000011920928955078125f;           // 0x8210AA10

// The results sequence's step (0x82BD44B0), 0.5 until A hurries it; the camera ability's button shown (0x83A58988);
// the coin step (0x83A5898C, written, never read here). The module's own globals.
float& ResultsDelay() {
  static float delay = 0.5f;
  return delay;
}

uint32_t& CameraAbilityShown() {
  static uint32_t shown = 0;
  return shown;
}

float& CoinStep() {
  static float step = 0.0f;
  return step;
}

// The garden scene's pinata workspace, null without a garden.
scene::sceneMainPinataWorkspace_s* GardenPinata() {
  app::appScene_s* const scene = FindScene(1);
  return scene != nullptr ? app::appSceneGetPinata(scene) : nullptr;
}

// The garden scene's cursors (its pinata workspace +2280). Retail quirk: without a garden the original hands on
// address 0; natively null.
cursor::cursorMain_s* GardenCursors() {
  scene::sceneMainPinataWorkspace_s* const pinata = GardenPinata();
  return pinata != nullptr ? scene::scenePinataGetCursorMain(pinata) : nullptr;
}

// The garden's ui game cursor (the cursors' +24). Retail quirk: callers read it even without a garden, so through
// guest address 24; natively null.
cursor::cursorInst_s* GardenCursor() {
  scene::sceneMainPinataWorkspace_s* const pinata = GardenPinata();
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 1) : nullptr;
}

// The garden's pinata ui scene (the ability buttons), null when there is none. *system is the ui system it came from.
void* GardenUiScene(ui::uiXuiSystem_s** system) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  *system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = garden::gardenMainGetUiSceneHandle(garden);
  if (*system == nullptr) {
    return nullptr;
  }
  return ui::uiXuiHandleManagerGetInstance(ui::uiXuiSystemGetHandleManager(*system), handle);
}

// The pip scene closed and its ui element hidden.
void ClosePip(Inst* inst) {
  ui::SpeechBubble_s* const pip = inst->play.bubble;
  if (pip == nullptr) {
    return;
  }
  pip->talker = nullptr;  // so closing it does not stop the mate's talking
  ui::uiXuiSceneClose(inst->play.bubble);
  ui::uiMateMiniGame_s* const ui = inst->play.ui;
  inst->play.bubble = nullptr;
  if (ui != nullptr) {
    ui::uiXuiElementSetShow(ui->speechBubbleIcon, 0);
  }
}

// The emitters of the Loathers that have one (unit flag 4) released.
void ReleaseLoatherEmitters(Inst* inst) {
  support::supportPinataMateMiniGame_s* const maze = inst->play.maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
  for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
    if ((loather->unit->flags & support::kMateMiniGameUnitEmitter) != 0 && loather->emitting != 0) {
      avatar::avatarEmitterReleaseFromRef(loather->avatar, loather->emitterRef);
    }
  }
}

// What meInstTick keeps across its steps: the original's registers.
struct Tick {
  Inst* inst;
  float step;            // f31: the scene's step this tick
  float resultsDelay;    // f11: the results sequence's step
  uint32_t tickLoathers;  // r24: the Loathers tick this time
  uint32_t loatherMode;   // r25: what TickPlaying tells the Loathers (1 while waiting for the player)
  uint32_t pauseAllowed;  // r20: Start pauses (no cursor is connected)
};

}  // namespace

// meChangeState(inst, state): leaving the play state (3) disables the start ui's control and stops its sound; the new
// state's time starts at 0, it is marked entered, and its entry runs.
void meChangeState(Inst* inst, uint32_t state) {
  if (static_cast<int32_t>(inst->state) == 3) {
    ui::uiMateMiniGame_s* const ui = inst->play.ui;
    if (ui != nullptr) {
      ui::uiXuiControlSetEnable(ui->clockface, 0);
      scene::sceneSfxWorkspace_s* const sfx = app::appSceneGetSfx(ui::uiXuiSystemGetSceneWorkspace(ui->scene.scene.system, 0));
      scene::sceneSfxUnit_s* const unit = &ui->clockSfx;
      if (scene::sceneSfxUnitIsActiveOrPending(sfx, unit) != 0) {
        scene::sceneSfxUnitRelease(sfx, unit);
      }
    }
  }
  inst->state = state;
  inst->entered = 1;
  inst->stateTime = 0.0f;
  meEnteringState(inst);
}
DETIP_NATIVE(sub_823EDF38, meChangeState);

// entitySceneControlPinataMateMiniGame_meRunActorState(avatar, transition): the avatar's mind cleared and given the
// state transition (a supportPinataActorStateTransition_ name by its number), then a wait for it to stand.
void meRunActorState(avatar::avatarInst_s* avatar, uint32_t transition) {
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  actor::actorMindGoalListClear(mind);
  PushGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  AddTransitionGoal(mind, support::supportPinataActorStateTransitionGetName(transition));
  AddWaitForFlagGoal(mind, actor::actorBodyFlagGetName(actor::kBodyFlagIsStanding));
}
DETIP_NATIVE(sub_823EDFD0, meRunActorState);

// meUpdateCamera(camera, game) (name proposed): the follow camera turned by the right stick's x (a tenth of it a tick,
// nothing at exactly 0.2) and placed behind the player at the settings' distance and the play's camera height.
void meUpdateCamera(cam::camVirt_s* camera, Play* game) {
  ml::mlVec player;
  avatar::avatarPosGet(game->player, &player);
  // Frame rate fix: the original turns by a tenth of the stick each frame, faster above 30 fps; scaled to console
  // frames instead (the stick is read as is, so the original's exact 0.2 dead spot stays).
  const float read = pad::padInfoGetCurrentFrame(game->pad)->rightX;
  const float stick = frame_rate::Enabled() ? read * frame_rate::ConsoleFrames(frame_rate::FrameSeconds()) : read;
  if (read < kYawStickEdge) {
    game->cameraYaw += stick * kYawRate;
  } else if (read > kYawStickEdge) {
    game->cameraYaw -= stick * kYawRateNeg;
  }
  ml::mlVec eye = player;
  ml::mlVecMeAddYawDist(&eye, game->cameraYaw, game->settings->cameraDistance);
  const float height = game->cameraHeight;
  camera->pos = {eye.x, height, eye.z};
  cam::camVirtSetLookAt(camera, &player);
}
DETIP_NATIVE(sub_823EE548, meUpdateCamera);

// meResetMiniGame(inst) (name proposed): a new round: the player at one of the maze's start points (the first, or at
// level 3 and above one of five at random), the mate at the maze's goal facing it, the clock and the ui reset, every
// changed Loather back at its start, and both avatars standing.
void meResetMiniGame(Inst* inst) {
  Play& play = inst->play;
  int32_t index = 0;
  if (*ui::uiGetMiniGameLevel() > 2) {
    const float random = actor::RandomUnit();
    index = static_cast<int32_t>(random * 5.0f);
  }
  const support::supportPinataMateMiniGameLevel_s* const maze = play.maze->level;
  const support::supportPinataMateMiniGameStart_s& point = maze->starts[index];
  ml::mlVec start{point.x, 0.0f, point.z};
  ml::mlVec goal{maze->mateX, 0.0f, maze->mateZ};
  ml::mlRot_s pyr{0.0f, point.yaw, 0.0f};
  actor::actorPosSet(play.player, &start);
  actor::actorPosSet(play.mate, &goal);
  avatar::avatarInst_s* const player = play.player;
  avatar::avatarRotSetPYR(player, &pyr);
  actor::actorBodyInst_s* const body = actor::ActorOf(player)->body;
  if (body != nullptr) {
    actor::actorBodyRotationClearWantedRotation(body);
  }
  SetActorFacingActor(play.mate, play.player);

  const int32_t livesStart = inst->heartsStart;
  ui::SpeechBubble_s* const pip = play.bubble;
  const float limit = inst->timeLimit;
  play.spin = 0.0f;
  play.stun = 0.0f;
  play.counted = 0;
  play.time = limit;
  play.hearts = 0;
  play.meterFull = 0;
  play.over = 0;
  play.hurt = 0;
  play.goalPending = 0;
  play.spinDone = 1;
  inst->uiOpen = 0;
  inst->leaving = 0;
  play.lives = livesStart;
  if (pip != nullptr) {
    ui::uiXuiSceneClose(pip);
    ui::uiMateMiniGame_s* const ui = play.ui;
    play.bubble = nullptr;
    if (ui != nullptr) {
      ui::uiXuiElementSetShow(ui->speechBubbleIcon, 0);
    }
  }
  inst->stateTime = 0.0f;
  // Retail quirk: the line playing is cleared to 0, not to none (-1).
  inst->gameEvent = 0;
  inst->pipTimer = 0.0f;
  inst->state = 0;
  inst->pipTime = 0.0f;
  inst->enteredLate = 0;
  inst->entered = 0;
  play.cueCount = 0;
  // Retail quirk: the blur is forgotten here without being let go, so the test of it at the end never finds one.
  inst->blur = nullptr;
  avatar::avatarEmitterReleaseAll(play.player);
  avatar::avatarEmitterReleaseAll(play.mate);
  meResetCamera(inst);
  ui::uiMateMiniGame_s* const ui = play.ui;
  if (ui != nullptr) {
    ui::MateMiniGame__Reset(ui, play.time);
  }

  // Loathers whose unit changed are switched to it, and the hide count of the avatar counting active ones follows.
  support::supportPinataMateMiniGame_s* const mazeList = play.maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(mazeList);
  for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(mazeList); loather < end; ++loather) {
    support::supportPinataMateMiniGameUnit_s* const unit = loather->unit;
    const uint32_t flags = unit->flags;
    if ((flags & support::kMateMiniGameUnitInactive) == 0) {
      continue;
    }
    unit->flags = flags & ~support::kMateMiniGameUnitInactive;
    const uint32_t active = (~loather->unit->flags >> 2) & 1;
    support::supportPinataMateMiniGameLoatherSetState(loather, kObjectArmed, &play);
    const uint32_t was = loather->visible;
    if (static_cast<int32_t>(was) == static_cast<int32_t>(active)) {
      continue;
    }
    int32_t& hide = loather->avatar->_draw.hide;
    const int32_t count = hide;
    if (was != 0) {
      hide = count + 1;
    } else if (count > 0) {
      hide = count - 1;
    }
    loather->visible = active;
  }
  support::supportPinataMateMiniGame_s* const mazeList2 = play.maze;
  supportPinataMateMiniGameLoather_s* const end2 = LoathersEnd(mazeList2);
  for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(mazeList2); loather < end2; ++loather) {
    loather->timer = 0.0f;
    loather->speedOverride = 0.0f;
    loather->speedOverridden = 0;
    const entitySceneControlPinataMateMiniGameSettings_s* const settings = play.settings;
    support::supportPinataMateMiniGameLoatherSetupAppearance(loather, settings);
    if ((loather->unit->flags & support::kMateMiniGameUnitPickups) == 0) {
      support::supportPinataMateMiniGameLoatherResetMatrix(loather, settings);
      support::supportPinataMateMiniGameLoatherSetupAnim(loather, settings, 0);
    }
  }

  actor::actorMindInst_s* const playerMind = actor::ActorOf(play.player)->mind;
  actor::actorMindGoalListClear(playerMind);
  *entity::entityBodyPinataGetStickPush(actor::ActorOf(play.player)->body) = 1.0f;
  CopyName(reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(PushGoal(playerMind, actor::actorMindGoalId_GoToStateUsingButtons))->extra.transitionDb, kTransitionStand);
  actor::actorMindInst_s* const mateMind = actor::ActorOf(play.mate)->mind;
  actor::actorMindGoalListClear(mateMind);
  CopyName(reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(PushGoal(mateMind, actor::actorMindGoalId_GoToStateUsingButtons))->extra.transitionDb, kTransitionStand);
  fx::effectScreenBlur* const blur = inst->blur;
  if (blur != nullptr) {
    fx::effectScreenBlurRelease(blur);
    inst->blur = nullptr;
  }
}
DETIP_NATIVE(sub_823EE638, meResetMiniGame);

// meReportResult(inst) (name proposed): leaving for the garden: a win's time goes on the maze's leaderboard, the button
// flashes stop, and the result (reached the mate, won, perfect) goes to the mate controller, or to the host on a
// client. The garden's name border shows again.
void meReportResult(Inst* inst) {
  constexpr uint32_t kMsgMiniGameCompleted = 715;
  constexpr uint32_t kNoBoard = 197;
  struct MsgCompleted {
    obj::objMsg_s header;
    uint32_t result;
    uint32_t won;
    uint32_t perfect;
  };
  const uint32_t result = inst->play.over;
  app::appScene_s* const scene = FindScene(1);
  // Retail quirk: without a garden scene the original reads the workspace through guest address 18944; natively the
  // garden is null then.
  garden::gardenMain_s* const garden = scene != nullptr ? SceneGarden(scene) : nullptr;
  const float total = inst->totalTime;
  player::playerInst_s* const player = TutorialOrLocalPlayer();
  if (result != 0 && total > 0.0f) {
    const uint32_t stat = static_cast<uint32_t>(inst->tagA);
    const uint32_t board = support::supportPinataLeaderboardsGetColumnCount(stat);
    if (static_cast<int32_t>(board) != static_cast<int32_t>(kNoBoard)) {
      player::playerMVPFloatValueChanged(player::playerInstGetMVPStats(player), board, stat, total);
    }
  }
  ui::uiGameFlashButtonStop(81);
  ui::uiGameFlashButtonStop(80);
  ui::uiGameFlashButtonStop(86);
  ui::uiGameFlashButtonStop(79);
  if (live::liveSessionInstIsClient(0) != 0) {
    const uint32_t entered = player::playerInstGetMVPEntered(player, static_cast<uint32_t>(inst->tagA));
    entitySceneControlPinataMateNetSyncSendCompletedMinigame(mateminigame::MateUid(inst), result, inst->play.won, entered != 0 ? 0u : 1u, inst->play.perfect);
  } else {
    scene::sceneControlObjInst_s* const controller = support::supportPinataSceneGetMateControllerForUser(&inst->mateKey);
    if (controller != nullptr) {
      const uint32_t perfect = inst->play.perfect;
      const uint32_t won = inst->play.won;
      MsgCompleted msg;
      obj::objMsgInit(&msg.header, kMsgMiniGameCompleted);
      msg.result = result;
      msg.won = won;
      msg.perfect = perfect;
      SendMsg(&controller->objInstance, &msg.header);
    }
  }
  garden::gardenNameShowBorder(garden);
}
DETIP_NATIVE(sub_823EEA10, meReportResult);

// meStartScreenBlur(inst) (name proposed): when no blur runs, the screen blur behind a character line starts (0.3 for
// 1 second) and the maze's ui (its hearts, its coins, the clock and the timer) hides.
void meStartScreenBlur(Inst* inst) {
  if (inst->blur != nullptr) {
    return;
  }
  fx::effectScreenBlur* const blur = fx::effectScreenBlurNew(inst->base.scene, 1, 1, kBlur, kBlur, 1.0f);
  ui::uiMateMiniGame_s* const ui = inst->play.ui;
  inst->blur = blur;
  if (ui == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < ui->heartCount; ++i) {
    ui::uiXuiElementSetShow(ui->hearts[i], 0);
  }
  for (uint32_t i = 0; i < ui->lifeCount; ++i) {
    ui::uiXuiElementSetShow(ui->lives[i], 0);
  }
  for (const auto element : kUiBlurHidden) {
    ui::uiXuiElementSetShow(ui->*element, 0);
  }
}
DETIP_NATIVE(sub_823EEBC0, meStartScreenBlur);

// entitySceneControlPinataMateMiniGame_meEnteringState(inst): what a state does as it starts.
void meEnteringState(Inst* inst) {
  Play& play = inst->play;
  switch (inst->state) {
    case 3: {  // play: the clock runs, the whistle blows
      char cue[kMateMiniGameCueNameSize];
      std::memcpy(cue, kWhistleCue, sizeof(kWhistleCue));
      std::memset(cue + sizeof(kWhistleCue), 0, sizeof(cue) - sizeof(kWhistleCue));
      ui::uiMateMiniGame_s* const ui = play.ui;
      if (ui != nullptr) {
        ui::MateMiniGame__SetClockEnabled(ui, 1);
      }
      PlayUiCue(cue);
      return;
    }
    case 4: {  // over: the mate celebrates a win, or turns away and the loss sound plays
      if (play.player == nullptr || play.mate == nullptr) {
        return;
      }
      actor::actorMindGoalListClear(actor::ActorOf(play.mate)->mind);
      if (play.over != 0) {
        meRunActorState(play.player, 5);
        meRunActorState(play.mate, 5);
        return;
      }
      meRunActorState(play.mate, 22);
      PlayUiCue(play.settings->lossCue.c_str());
      return;
    }
    case 5: {  // retry: the maze's level in the text, Tinker's retry line (225) with its pip
      static char16_t levelText[2048];  // 0x83E9F4B0
      const uint32_t level = play.maze->level->requiredLevel;
      gl::glStringUnicodePrintf(levelText, 2048, u"%d", level);
      ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
      ui::uiLocTextArgListAddTextArg(args, levelText, 2049);
      support::supportPinataMsg_Send_SetClearPlayerStat(9052, 0);
      inst->gameEvent = kNoGameEvent;
      uint32_t event;
      if (args == nullptr) {
        event = game::gameEventSendCharacterFromTableArgListAButton(kCharacterTinker, 225, 0, inst, 0, SpeechBubbleCallback, inst, 0);
      } else {
        event = game::gameEventSendCharacterFromTableEx(kCharacterTinker, 225, kNoGameEvent, 0, inst, 0, SpeechBubbleCallback, inst, args, 0, 0, 0, 1, kNoGameEvent, 0, kNoGameEvent);
      }
      inst->gameEvent = event;
      if (static_cast<int32_t>(event) != -1) {
        meStartScreenBlur(inst);
      }
      ui::uiLocTextArgListRelease(args);
      meStartScreenBlur(inst);
      ClosePip(inst);
      if (static_cast<int32_t>(inst->gameEvent) == -1) {
        if (inst->stateTime > play.settings->stateWait) {
          meChangeState(inst, 6);
        }
      } else {
        inst->uiOpen = 1;
      }
      ReleaseLoatherEmitters(inst);
      return;
    }
    case 7: {  // results: the Loathers' emitters go, the blur starts, the pip closes
      ReleaseLoatherEmitters(inst);
      meStartScreenBlur(inst);
      ClosePip(inst);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_823EECC8, meEnteringState);

namespace {

// State 0: the ability buttons the maze uses, then the intro (or straight to waiting when it is skipped).
void TickStart(Tick& t) {
  Inst* const inst = t.inst;
  ui::uiXuiSystem_s* system;
  void* const ui = GardenUiScene(&system);
  if (system != nullptr && ui != nullptr) {
    ui::uiScenePinataModifyAbility(ui, 79, 1);
    CameraAbilityShown() = 0;
  }
  meChangeState(inst, inst->skipIntro != 0 ? 2u : 1u);
}

// State 2: waiting for the player to move the left stick past a dead zone.
void TickWaitForStick(Tick& t) {
  Inst* const inst = t.inst;
  t.loatherMode = 1;
  inst->ringsShown = 1;
  mateMiniGameMouseClaim(&inst->play);
  float stick[2];
  mateMiniGameStick(&inst->play, stick);  // native: the pad's, or the mouse's
  const float x = stick[0];
  const float y = stick[1];
  const float xx = x * x;
  const float yy = y * y;
  // The stick's length clamped to [0, 1], each bound tested on its own square root.
  float length;
  if (std::sqrt(xx + yy) < 0.0f) {
    length = 0.0f;
  } else if (std::sqrt(xx + yy) > 1.0f) {
    length = 1.0f;
  } else {
    length = std::sqrt(xx + yy);
  }
  if (inst->play.bubble != nullptr || !(length > kStickDeadZone)) {
    return;
  }
  ui::uiXuiSystem_s* system;
  void* const ui = GardenUiScene(&system);
  if (system != nullptr && ui != nullptr) {
    ui::uiScenePinataModifyAbility(ui, 80, inst->play.canEnd);
    ui::uiScenePinataModifyAbility(ui, 82, 1);
  }
  meChangeState(inst, 3);
}

// State 3: the maze. False when the tick ends here (the pip is open).
bool TickPlay(Tick& t) {
  Inst* const inst = t.inst;
  entitySceneControlPinataMateMiniGameTryOpenPip(inst);
  if (*ui::uiGetMiniGameOpen() != 0) {
    return false;
  }
  mateMiniGameMouseClaim(&inst->play);
  // The first plays' button flashes: no mate yet (80), the camera (86), then the move (79).
  uint32_t flashing = 0;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9069, TutorialOrLocalPlayer()) == 0 && inst->play.canEnd != 0) {
    ui::uiGameClearAllButtonFlashes();
    ui::uiGameFlashButton(80, 0);
    flashing = 1;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9380, TutorialOrLocalPlayer()) == 0) {
    if (GardenCursor() != nullptr && flashing == 0) {
      ui::uiGameClearAllButtonFlashes();
      ui::uiGameFlashButton(86, 0);
      flashing = 1;
    }
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9340, TutorialOrLocalPlayer()) == 0 && flashing == 0) {
    ui::uiGameClearAllButtonFlashes();
    ui::uiGameFlashButton(79, 0);
  }
  // The camera ability's button shows while the garden's cursor has a pad (its controls' pad).
  ui::uiXuiSystem_s* system;
  void* const ui = GardenUiScene(&system);
  if (system != nullptr && ui != nullptr) {
    ui::uiScenePinataModifyAbility(ui, 82, 1);
    cursor::cursorInst_s* const cursor = GardenCursor();
    if (cursor != nullptr) {
      const bool hasPad = cursor->controls->pad != nullptr;
      const uint32_t shown = CameraAbilityShown();
      if (hasPad) {
        if (shown == 0) {
          ui::uiScenePinataModifyAbility(ui, 86, 1);
          CameraAbilityShown() = 1;
        }
      } else if (shown != 0) {
        ui::uiScenePinataModifyAbility(ui, 86, 0);
        CameraAbilityShown() = 0;
      }
    }
  }
  entitySceneControlPinataMateMiniGame_meShowSpeechBubbleCommentary(inst);
  uint32_t over = 0;
  uint32_t mode = t.loatherMode;
  uint32_t tickLoathers = t.tickLoathers;
  TickPlaying(inst, &inst->play, &inst->camera, t.step, &mode, &tickLoathers, &over);
  if (over != 0) {
    meChangeState(inst, 4);
    if (inst->play.over != 0) {
      // A win keeps the player where it stands.
      ml::mlVec position;
      avatar::avatarPosGet(inst->play.player, &position);
      inst->play.boundsRadius = 0.0f;
      inst->play.boundsCentre[0] = position.x;
      inst->play.boundsCentre[1] = position.z;
    }
  }
  t.tickLoathers = tickLoathers;
  t.loatherMode = mode;
  return true;
}

// State 4: the maze is over. A win opens the results scene (state 7); a loss offers a retry (5) when the player's level
// reaches the maze's, else goes back (6), each once the state has run the settings' wait.
void TickOver(Tick& t) {
  static ui::uiXuiClass_s* resultsClass = nullptr;      // 0x83D21560
  [[maybe_unused]] static ui::uiXuiClass_s* resultsBaseClass = nullptr;  // 0x83D2155C, looked up and never read
  Inst* const inst = t.inst;
  t.tickLoathers = 0;
  meRollEndBonuses(inst);
  ui::uiMateMiniGame_s* const mateUi = inst->play.ui;
  if (mateUi != nullptr) {
    ui::MateMiniGame__SetTimerValue(mateUi, inst->play.time);
  }
  if (inst->skipIntro != 0) {
    return;
  }
  ui::uiXuiSystem_s* system;
  void* const ui = GardenUiScene(&system);
  if (system != nullptr) {
    if (ui != nullptr) {
      for (const uint32_t ability : {82u, 80u, 79u, 86u, 171u}) {
        ui::uiScenePinataModifyAbility(ui, ability, 0);
      }
    }
    system = ui::uiSystemInstGetXuiSystem();
  }
  ui::uiMateMiniGame_s* const mateUi2 = inst->play.ui;
  if (mateUi2 != nullptr) {
    ui::uiScenePinataModifyAbility(mateUi2, 194, 0);
    system = ui::uiSystemInstGetXuiSystem();
  }
  if (inst->play.over != 0) {
    // The scene's parameters: one cleared word. The original's call leaves r11 and its stack words as they were; the
    // remaining arguments are zero here.
    uint32_t parent = 0;
    const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneResults, &parent, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
    const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(system), handle);
    if (resultsClass == nullptr) {
      resultsClass = ui::uiXuiFindClass(u"GameResults");
      resultsBaseClass = ui::uiXuiFindClass(u"XuiScene");
    }
    void* found = nullptr;
    ui::uiXuiObjectFromHandle(object, &found);
    auto* const results = static_cast<ui::uiMateMiniGameResults_s*>(found);
    inst->results = results;
    ui::uiScenePinataModifyAbility(results, 83, 0);
    meChangeState(inst, 7);
    return;
  }
  // The player's level, or every level in just for fun with the tutorial's player.
  player::playerInst_s* player;
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    player = player::playerInstGetTutorialPlayer();
  } else {
    player = player::playerInstGetLocalPlayer();
  }
  uint32_t level;
  if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player) {
    level = 999999999;
  } else {
    level = player::playerInstGetLevel(player);
  }
  const uint32_t needed = inst->play.maze->level->requiredLevel;
  const float time = inst->stateTime;
  const float wait = inst->play.settings->stateWait;
  if (level < needed) {
    if (time > wait) {
      meChangeState(inst, 6);
    }
    inst->leaving = 1;
    return;
  }
  if (time > wait) {
    meChangeState(inst, 5);
  }
}

// State 5: retry offered. When the retry was taken (stat 9052) the maze's fee is paid and the round restarts;
// otherwise the player goes back once the state has run its wait.
void TickRetry(Tick& t) {
  Inst* const inst = t.inst;
  if (static_cast<int32_t>(inst->gameEvent) != -1) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9052, TutorialOrLocalPlayer()) != 0) {
    player::playerInst_s* const player = TutorialOrLocalPlayer();
    player::playerCreditsDebit(player, inst->play.maze->level->requiredLevel);
    meResetMiniGame(inst);
    meChangeState(inst, 0);
    return;
  }
  if (inst->stateTime > inst->play.settings->stateWait) {
    meChangeState(inst, 6);
  }
  inst->leaving = 1;
}

// State 8: every heart lost. Below level 6 the player goes back after the state's wait; from level 6 Tinker's lost
// line (113) plays once first, and the ui stays open while it does.
void TickLost(Tick& t) {
  Inst* const inst = t.inst;
  if (*ui::uiGetMiniGameLevel() >= 6) {
    const uint32_t event = inst->gameEvent;
    if (static_cast<int32_t>(event) != -1 && ui::uiGameAlertCheckViewed(event) == 0) {
      return;
    }
    inst->gameEvent = kNoGameEvent;
    if (inst->play.flags[3] != 0) {
      const uint32_t line = game::gameEventSendCharacterFromTableArgListAButton(kCharacterTinker, 113, 0, inst, 0, SpeechBubbleCallback, inst, 0);
      inst->gameEvent = line;
      if (static_cast<int32_t>(line) != -1) {
        meStartScreenBlur(inst);
      }
      inst->play.flags[3] = 0;
      support::supportPinataMsg_Send_SetClearPlayerStat(4587, 1);
    }
    if (static_cast<int32_t>(inst->gameEvent) != -1) {
      inst->uiOpen = 1;
      return;
    }
  }
  if (inst->stateTime > inst->play.settings->stateWait) {
    meChangeState(inst, 6);
  }
}

// State 7: the results, one line after another on the results step: the finish time, the perfect bonus, the hearts
// left (each one adds the settings' heart time bonus), then the money counted down into coins (one or ten a step, by
// the settings' coin rate), paid to the player.
void TickResults(Tick& t) {
  Inst* const inst = t.inst;
  ui::uiMateMiniGameResults_s* const scene = inst->results;
  float* const timer = &inst->resultsTimer;
  scene::sceneTime_s* const sceneTime = app::appSceneGetTime(inst->base.scene);
  if (inst->resultsStarted == 0) {
    meStartResults(inst);
    t.resultsDelay = kResultsStart;
    *timer = t.resultsDelay;
    ResultsDelay() = t.resultsDelay;
  }
  const uint32_t step = inst->resultsStep;
  if (step > 6) {
    return;
  }
  auto waiting = [&] {
    scene::sceneTimerCountDown(sceneTime, timer);
    return *timer > 0.0f;
  };
  switch (step) {
    case 0:  // the finish time
      if (waiting()) {
        return;
      }
      *timer = t.resultsDelay;
      ui::MateMiniGameResults__SetFinishTime(scene, inst->finishTime);
      ui::uiXuiElementSetShow(scene->finishTime, 1);
      ui::uiXuiElementSetShow(scene->finishTimeLabel, 1);
      inst->resultsStep = 1;
      return;
    case 1:  // the perfect bonus, when there is one
      if (waiting()) {
        return;
      }
      *timer = t.resultsDelay;
      if (inst->play.perfect != 0) {
        ui::uiXuiElementSetShow(scene->twinBonusLabel, 1);
        *timer = ResultsDelay();
      } else {
        ui::uiXuiElementSetShow(scene->twinBonusLabel, 0);
        *timer = 0.0f;
      }
      inst->resultsStep = 3;
      return;
    case 3:  // the hearts
      if (waiting()) {
        return;
      }
      ui::MateMiniGameResults__SetHeartsRemaining(scene, inst->heartsLeft);
      for (const ui::uiXuiHandle element : {scene->heartsRemaining, scene->heartsRemainingLabel, scene->totalTime, scene->totalTimeLabel}) {
        ui::uiXuiElementSetShow(element, 1);
      }
      inst->resultsStep = 2;
      return;
    case 2: {  // a heart into time
      if (!waiting()) {
        *timer = t.resultsDelay;
        ui::MateMiniGameResults__SetHeartsRemaining(scene, inst->heartsLeft);
        if (inst->heartsLeft != 0) {
          const uint32_t left = inst->heartsLeft - 1;
          inst->heartsLeft = left;
          ui::MateMiniGameResults__SetHeartsRemaining(scene, left);
          inst->totalTime += inst->play.settings->heartTimeBonus;
        }
        if (inst->heartsLeft < 1) {
          uint32_t show;
          if (inst->play.won != 0) {
            *timer = ResultsDelay() * 2.0f;
            show = 1;
          } else {
            *timer = 0.0f;
            show = 0;
          }
          ui::uiXuiElementSetShow(scene->wildCardBonusLabel, show);
          const float total = inst->finishTime + inst->totalTime;
          inst->totalTime = total;
          ui::MateMiniGameResults__SetTotalTime(scene, total);
          inst->resultsStep = 4;
          return;
        }
      }
      ui::MateMiniGameResults__SetTotalTime(scene, inst->totalTime + inst->finishTime);
      return;
    }
    case 4:  // the money
      if (waiting()) {
        return;
      }
      *timer = t.resultsDelay * 2.0f;
      ui::uiXuiElementSetShow(scene->coinBonus, 1);
      ui::uiXuiElementSetShow(scene->coinBonusLabel, 1);
      ui::MateMiniGame__SetMoneyValue(scene, inst->money);
      ui::uiXuiElementSetShow(scene->timeRemaining, 1);
      ui::uiXuiElementSetShow(scene->timeRemainingLabel, 1);
      inst->resultsStep = 5;
      CoinStep() = inst->play.settings->coinRate;
      return;
    case 5: {  // the money counted into coins
      if (waiting()) {
        return;
      }
      *timer = t.resultsDelay * kCoinDelay;
      // Frame rate fix: hurried (A held), the timer runs out within every frame and the original counts ten coins a
      // frame, faster above 30 fps; ten per console frame instead (at least one a frame).
      int32_t perStep = t.resultsDelay < kFastCount ? 10 : 1;
      if (perStep == 10 && frame_rate::Enabled()) {
        perStep = std::max(1, static_cast<int32_t>(std::lround(10.0f * frame_rate::ConsoleFrames(t.step))));
      }
      for (int32_t counted = 0; counted < perStep; ++counted) {
        const entitySceneControlPinataMateMiniGameSettings_s* const settings = inst->play.settings;
        const float money = inst->money;
        const float rate = settings->coinRate;
        ++inst->coinBonus;
        inst->money = money - rate;
        if (!(inst->money > 0.0f)) {
          break;
        }
      }
      ui::MateMiniGameResults__SetCoinBonus(scene, inst->coinBonus);
      ui::MateMiniGame__SetMoneyValue(scene, inst->money);
      if (inst->money > 0.0f) {
        return;
      }
      player::playerCreditsCredit(TutorialOrLocalPlayer(), inst->coinBonus);
      ui::uiXuiElementSetShow(scene->pressButtonLabel, 1);
      inst->resultsStep = 6;
      return;
    }
    case 6:  // done: the scene's continue button
      ui::uiScenePinataModifyAbility(inst->results, 83, 1);
      inst->resultsStep = 7;
      return;
    default:
      return;
  }
}

// The player kept inside the area the game set on a win.
void ClampPlayer(Tick& t) {
  Inst* const inst = t.inst;
  avatar::avatarInst_s* const player = inst->play.player;
  ml::mlVec position;
  avatar::avatarPosGet(player, &position);
  const float radius = inst->play.boundsRadius;
  const float x = inst->play.boundsCentre[0];
  if (position.x > x + radius) {
    position.x = x + radius;
  } else if (position.x < x - radius) {
    position.x = x - radius;
  }
  const float z = inst->play.boundsCentre[1];
  if (position.z > z + radius) {
    position.z = z + radius;
  } else if (position.z < z - radius) {
    position.z = z - radius;
  }
  actor::actorPosSet(player, &position);
  avatar::avatarMtxBuild(player);
}

// The follow camera, and the Loathers turned to it.
void UpdateCamera(Tick& t) {
  Inst* const inst = t.inst;
  Play* const game = &inst->play;
  cam::camVirt_s* const camera = &inst->camera;
  meUpdateCamera(camera, game);
  ml::mlVec dir;
  ml::mlVec vec = inst->camera.pos;
  cam::camVirtGetDirVec(camera, &dir);
  support::supportPinataMateMiniGame_s* const maze = inst->play.maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
  for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
    if ((loather->unit->flags & support::kMateMiniGameUnitPickups) == 0) {
      support::supportPinataMateMiniGameLoatherFaceTarget(loather, game, &vec, &dir);
    }
  }
}

// Y: Tinker's camera line (112) the first time, then the camera between following the player and overhead.
void ToggleCamera(Tick& t) {
  Inst* const inst = t.inst;
  if (static_cast<int32_t>(inst->gameEvent) == -1 && inst->play.flags[2] != 0) {
    const uint32_t line = game::gameEventSendCharacterFromTableArgListAButton(kCharacterTinker, 112, 0, inst, 0, SpeechBubbleCallback, inst, 0);
    inst->gameEvent = line;
    if (static_cast<int32_t>(line) != -1) {
      meStartScreenBlur(inst);
    }
    if (static_cast<int32_t>(inst->gameEvent) != -1) {
      ui::uiGameClearAllButtonFlashes();
      ui::uiGameFlashButton(81, 0);
    }
    inst->play.flags[2] = 0;
    support::supportPinataMsg_Send_SetClearPlayerStat(4589, 1);
  }
  if (static_cast<int32_t>(inst->gameEvent) == -1) {
    *ui::uiGetMiniGameOpen() = 0;
    fx::effectScreenBlur* const blur = inst->blur;
    if (blur != nullptr) {
      fx::effectScreenBlurRelease(blur);
      inst->blur = nullptr;
      ui::uiMateMiniGame_s* const ui = inst->play.ui;
      if (ui != nullptr) {
        ui::MateMiniGame__MeShowAll(ui);
      }
    }
  } else {
    inst->uiOpen = 1;
    *ui::uiGetMiniGameOpen() = 1;
  }
  support::supportPinataMateMiniGame_s* const maze = inst->play.maze;
  supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
  if (inst->play.followCamera != 0) {
    meResetCamera(inst);
    support::supportPinataMateMiniGame_s* const maze2 = inst->play.maze;
    supportPinataMateMiniGameLoather_s* const end2 = LoathersEnd(maze2);
    for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze2); loather < end2; ++loather) {
      if ((loather->unit->flags & support::kMateMiniGameUnitPickups) == 0) {
        support::supportPinataMateMiniGameLoatherResetMatrix(loather, inst->play.settings);
        support::supportPinataMateMiniGameLoatherSetupAnim(loather, inst->play.settings, 0);
      }
    }
  } else {
    inst->play.followCamera = 1;
    for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
      if ((loather->unit->flags & support::kMateMiniGameUnitPickups) == 0) {
        support::supportPinataMateMiniGameLoatherSetupAnim(loather, inst->play.settings, 1);
      }
    }
  }
  meUpdateSpeechBubblePosition(inst);
}

// X: the player told the camera stat (9380) is known, and the garden cursor's camera switched.
void SwitchCursorCamera(Tick& t) {
  constexpr uint32_t kMsgSetPlayerStat = 647;
  struct MsgStat {
    obj::objMsg_s header;
    uint32_t stat;
    uint32_t set;
  };
  Inst* const inst = t.inst;
  player::playerInst_s* const player = TutorialOrLocalPlayer();
  if (player != nullptr) {
    MsgStat msg;
    obj::objMsgInit(&msg.header, kMsgSetPlayerStat);
    msg.set = 1;
    msg.stat = 9380;
    player::playerInstSendMessage(player, &msg);
  }
  if (GardenCursor() == nullptr) {
    return;
  }
  const uint32_t mode = inst->play.cameraMode != 0 ? 0u : 1u;
  pad::padInfo_s* const controller = inst->play.pad;
  inst->play.cameraMode = mode;
  pad::padInfoSetPadIndex(controller, static_cast<int32_t>(mode));
}

}  // namespace

// entitySceneControlPinataMateMiniGame_meInstTick(inst): one tick of the mini game.
void meInstTick(Inst* inst) {
  Play& play = inst->play;
  const uint32_t entered = inst->entered;
  app::appScene_s* const scene = inst->base.scene;
  inst->entered = 0;
  inst->enteredLate = entered;
  Tick t{inst, SceneStep(scene), 0.0f, 1, 0, 0};

  // The state's time and the fade run on the scene's step.
  const float fade = inst->ringAngle;
  inst->stateTime += t.step;
  inst->ringAngle = fade - t.step * kFadeRate;
  if (play.throwWait > 0.0f) {
    scene::sceneTimerCountDown(app::appSceneGetTime(scene), &play.throwWait);
  }

  // A held on the results hurries them (steps of 0.01 from step 0 to 6).
  t.resultsDelay = ResultsDelay();
  if (static_cast<int32_t>(inst->state) == 7) {
    pad::padInfo_s* const controller = play.pad;
    const int32_t port = pad::padInfoGetPadIndex(controller);
    if ((pad::padPortGetCurrentFrame(port)->buttons10 & kButtonA) != 0) {
      t.resultsDelay = ResultsDelay();
      const int32_t step = static_cast<int32_t>(inst->resultsStep);
      if (t.resultsDelay > kHurryThreshold && step >= 0 && step <= 6) {
        t.resultsDelay = kHurriedDelay;
        ResultsDelay() = t.resultsDelay;
        inst->resultsTimer = std::min(inst->resultsTimer, t.resultsDelay);
      }
    }
  }

  if (play.player != nullptr) {
    entity::entityStrategyPinataAnimalInterruptHandleMask(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(play.player)->strategy.get()), &kInterruptsAll);
  }
  if (play.mate != nullptr) {
    entity::entityStrategyPinataAnimalInterruptHandleMask(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(play.mate)->strategy.get()), &kInterruptsAll);
  }

  // The pip: once its timer runs out it closes when the speech bubble is done, else it waits a little more.
  if (play.bubble != nullptr) {
    const float pipTimer = inst->pipTimer;
    inst->pipTime = 0.0f;
    if (pipTimer > 0.0f) {
      const float left = pipTimer - t.step;
      inst->pipTimer = left;
      if (!(left > 0.0f)) {
        if (inst->bubbleDone != 0) {
          if (play.followCamera != 0) {
            ui::uiXuiElementSetShow(play.ui->speechBubbleIcon, 0);
          }
          ui::uiXuiSceneClose(play.bubble);
          t.resultsDelay = ResultsDelay();
          play.bubble = nullptr;
        } else {
          inst->pipTimer = kPipRetry;
        }
      }
    }
  } else {
    inst->pipTime += t.step;
  }

  // Start pauses only while no cursor is connected to the garden.
  inst->ringsShown = 0;
  cursor::cursorMain_s* const cursors = GardenCursors();
  int32_t connected = 0;
  for (int32_t i = 0; i < 4; ++i) {
    if (cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(static_cast<int8_t>(i))) != nullptr) {
      ++connected;
    }
  }
  t.pauseAllowed = connected < 1 ? 1u : 0u;

  if (play.maze != nullptr || inst->noMates != 0) {
    switch (inst->state) {
      case 0:
        TickStart(t);
        break;
      case 1:
        entitySceneControlPinataMateMiniGameTryOpenPip(inst);
        if (*ui::uiGetMiniGameOpen() == 0) {
          meChangeState(inst, 2);
        }
        break;
      case 2:
        TickWaitForStick(t);
        break;
      case 3:
        if (!TickPlay(t)) {
          return;
        }
        break;
      case 4:
        TickOver(t);
        break;
      case 5:
        TickRetry(t);
        break;
      case 6:
        t.pauseAllowed = 0;
        if (play.ui != nullptr) {
          ui::uiScenePinataModifyAbility(play.ui, 194, 0);
        }
        t.tickLoathers = 0;
        if (inst->enteredLate != 0) {
          meReportResult(inst);
        }
        break;
      case 7:
        TickResults(t);
        return;
      case 8:
        TickLost(t);
        return;
      default:
        break;
    }
  }

  // The Loathers. Their tick returns early for the explode and pop states (the stage 1 fix of 2026-12-11), inside the
  // support module; nothing here handles their states.
  support::supportPinataMateMiniGame_s* const maze = play.maze;
  if (maze != nullptr && t.tickLoathers != 0) {
    supportPinataMateMiniGameLoather_s* const end = LoathersEnd(maze);
    for (supportPinataMateMiniGameLoather_s* loather = LoathersBegin(maze); loather < end; ++loather) {
      support::supportPinataMateMiniGameLoatherTick(loather, t.loatherMode, play.player, &play, t.step);
    }
  }
  if (play.player != nullptr) {
    ClampPlayer(t);
  }
  if (play.followCamera != 0) {
    UpdateCamera(t);
  }

  // The pad: Y the camera, X the cursor's camera, Start the pause menu.
  if ((pad::padInfoGetCurrentFrame(play.pad2)->buttons04 & kButtonY) != 0) {
    ToggleCamera(t);
  }
  if ((pad::padInfoGetCurrentFrame(play.pad2)->buttons04 & kButtonX) != 0) {
    SwitchCursorCamera(t);
  }
  if (t.pauseAllowed != 0 && (pad::padInfoGetCurrentFrame(play.pad2)->buttons04 & kButtonStart) != 0 && app::appMainGetPauseEnabled() != 0 && app::appMainGetMode() != 2 && *app::appMainGetPauseDisable() == 0) {
    app::meAppMainPauseSetMode(2);
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823EF078, meInstTick);

}  // namespace detip::native::entity::scenecontrol::mateminigame
