// ui_xui_ingame_mateminigame, native: MateMiniGame, the mating mini game's hud (the timer, the clock with its tick, the
// lives and the hearts, moved down on a 4:3 screen), and the result texts and sounds of MateMiniGameResults.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMateMiniGame = 74;
constexpr float kFullVolume = 1.0f;      // 0x8215C734
constexpr float kFourByThreeDrop = 125.0f;  // 0x82161C9C: how far the hud moves down on a 4:3 screen
constexpr double kSmallestMoney = 0.01;  // 0x821618C8
constexpr int32_t kAppPaused = 2;
constexpr uint32_t kAbilityContinue = 194;
constexpr int32_t kButtonContinue = 83;
constexpr uint32_t kMsgAbility = 295;

constexpr const char16_t* kVisualUnfilled = u"Unfilled";  // 0x821564CC
constexpr const char16_t* kVisualFilled = u"Filled";      // 0x8215650C
constexpr const char16_t* kVisualFill = u"Fill";          // 0x8214ABD4

// A name the way the code builds it: copied into a 128 byte buffer whose rest is cleared.
void BuildCueName(char* buffer, const char* name) {
  const size_t length = std::strlen(name) + 1;
  std::memcpy(buffer, name, length);
  std::memset(buffer + length, 0, 128 - length);
}

// A texture asset opened by its tag name (copied into a 128 byte buffer first).
const void* OpenTexture(const char* tag) {
  char name[128];
  BuildCueName(name, tag);
  uint8_t aid[8];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return asset::assetManOpen_821D1CD0(aid);
}

// The clock's tick sound released in the sfx scene when it is playing or pending.
void StopClockSfx(uiMateMiniGame_s* self) {
  scene::sceneSfxWorkspace_s* sfx = &XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system)->sfx;
  if (scene::sceneSfxUnitIsActiveOrPending(sfx, &self->clockSfx) != 0) {
    scene::sceneSfxUnitRelease(sfx, &self->clockSfx);
  }
}

// A number of seconds shown with two decimals by a text element (no less than 0, a NaN shows 0).
void ShowSeconds(uiXuiHandle text, float seconds) {
  const double shown = seconds >= 0.0f ? static_cast<double>(seconds) : 0.0;
  gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"%0.2f", shown);  // 0x82156500
  uiSetText(text, uiTextBuffer());
}

// A result text: the buffer emptied, then printed into and shown.
void ShowTime(uiXuiHandle text, float seconds) {
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%.2f", static_cast<double>(seconds));  // 0x82156828
  uiSetText(text, buffer);
}

void ShowCount(uiXuiHandle text, uint32_t count) {
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%d", count);  // 0x82119BF4
  uiSetText(text, buffer);
}

// MateMiniGame's table (0x82156520): the pinata scene's with the hud's handlers.
const uiXuiSceneFuncs_s* MateMiniGameVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return MateMiniGame__OnInit(SceneAs<uiMateMiniGame_s>(scene), static_cast<const uiMateMiniGameInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { MateMiniGame__OnDestroy(SceneAs<uiMateMiniGame_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { MateMiniGame__OnTick(SceneAs<uiMateMiniGame_s>(scene), seconds); };
  });
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// MateMiniGame
// ---------------------------------------------------------------------------------------------------------------------

// MateMiniGame::CreateInstance(handle, out): a new 684 byte mini game hud (scene 74) with its handles cleared. kXuiOk,
// or kXuiOutOfMemory.
int32_t MateMiniGame__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiMateMiniGame_s>(object, out, kSceneMateMiniGame, MateMiniGameVtable(), [](uiMateMiniGame_s* hud) {
    hud->timer = 0;
    hud->clockface = 0;
    for (uiXuiHandle& life : hud->lives) {
      life = 0;
    }
    for (uiXuiHandle& heart : hud->hearts) {
      heart = 0;
    }
    hud->backgroundForLives = 0;
    hud->nineGrid = 0;
    hud->speechBubbleIcon = 0;
  });
}
DETIP_NATIVE(sub_8261FED0, MateMiniGame__CreateInstance);

// MateMiniGame::OnInit(this, init): the lives, hearts and totals taken from the init block, the heart textures and the
// pinata's image opened, the hud's elements found (the lives and hearts by their numbered ids, each given its texture),
// the clock stopped, the speech bubble hidden; on a 4:3 screen every hud element moves 125 down (an element whose
// position can not be read keeps the last one's x and z and y, as the original). Returns 1.
uint32_t MateMiniGame__OnInit(uiMateMiniGame_s* self, const uiMateMiniGameInit_s* init) {
  const uiXuiHandle handle = self->scene.scene.handle;
  self->lifeCount = init->lifeCount;
  self->heartsTotal = init->heartsTotal;
  self->heartCount = init->heartCount;
  self->heartTexture = OpenTexture("aid_texture_pinata_ui_mateminigame_hearticon");             // 0x821563B0
  self->heartBonusTexture = OpenTexture("aid_texture_pinata_ui_mateminigame_heartbonusicon");   // 0x821563E0
  uint8_t imageAid[8];
  uiGameGetImageFromTag(init->imageTag, imageAid);
  self->lifeTexture = asset::assetManOpen_821D1CD0(imageAid);
  uiXuiElementGetChildById(handle, u"timer", &self->timer);  // 0x82156414
  scene::sceneSfxUnitInit(&self->clockSfx);
  uiXuiElementGetChildById(handle, u"clockface", &self->clockface);  // 0x82156420
  uiXuiControlSetEnable(self->clockface, 0);
  StopClockSfx(self);
  uiXuiElementGetChildById(handle, u"background_for_lives", &self->backgroundForLives);  // 0x82156434
  uiXuiElementGetChildById(handle, u"XuiNineGrid2", &self->nineGrid);                   // 0x82156460
  char16_t* text = uiTextBuffer();
  for (uint32_t life = 0; life < init->lifeCount; ++life) {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"life%u", life);  // 0x8215647C
    uiXuiElementGetChildById(self->scene.scene.handle, text, &self->lives[life]);
    uiXuiSystemControlSetTexture_Obj(self->lives[life], self->lifeTexture);
  }
  for (uint32_t heart = 0; heart < init->heartCount; ++heart) {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"heartIcon%u", heart);  // 0x8215648C
    uiXuiElementGetChildById(self->scene.scene.handle, text, &self->hearts[heart]);
    const void* texture = heart < init->heartsTotal ? self->heartTexture.get() : self->heartBonusTexture.get();
    uiXuiSystemControlSetTexture_Obj(self->hearts[heart], texture);
  }
  self->livesUsed = 0;
  self->heartsMade = 0;
  self->clockPaused = 0;
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"speech_bubble_icon", &self->speechBubbleIcon);  // 0x821564A4
  XuiElementSetShow(self->speechBubbleIcon, 0);
  uiXuiSystemControlSetTexture_Obj(self->speechBubbleIcon, self->lifeTexture);
  if (video::videoMainIsWideScreen() == 0) {
    // Retail quirk: the first element's y starts as an unset word of the original's frame; natively 0.
    ml::mlVec position = {0.0f, 0.0f, 0.0f};
    float y = 0.0f;
    // The element's position read when it is an element with an object (x and z kept, y carried).
    const auto read = [&](uiXuiHandle element) {
      if (ElementObjectOfClass(element, uiXuiElementClass()) == nullptr) {
        return;
      }
      ml::mlVec found;
      uiXuiElementGetPosition(element, &found);
      position.x = found.x;
      position.z = found.z;
      y = found.y;
    };
    // The carried y plus 125, and the element put there.
    const auto drop = [&](uiXuiHandle element) {
      y += kFourByThreeDrop;
      position.y = y;
      uiXuiElementSetPosition(element, &position);
    };
    read(self->timer);
    drop(self->timer);
    read(self->clockface);
    drop(self->clockface);
    for (uint32_t heart = 0; heart < self->heartCount; ++heart) {
      read(self->hearts[heart]);
      drop(self->hearts[heart]);
    }
    for (uint32_t life = 0; life < self->lifeCount; ++life) {
      read(self->lives[life]);
      drop(self->lives[life]);
    }
    read(self->backgroundForLives);
    drop(self->backgroundForLives);
    read(self->nineGrid);
    drop(self->nineGrid);
    read(self->speechBubbleIcon);
    drop(self->speechBubbleIcon);
  }
  return 1;
}
DETIP_NATIVE(sub_8261FF98, MateMiniGame__OnInit);

// MateMiniGame::Reset(this, seconds) (name proposed): everything shown, the hearts and lives back to unfilled, the
// counters cleared and the timer showing the seconds.
void MateMiniGame__Reset(uiMateMiniGame_s* self, float seconds) {
  MateMiniGame__MeShowAll(self);
  for (uint32_t heart = 0; heart < self->heartCount; ++heart) {
    uiXuiControlPlayVisualRangeEx(self->hearts[heart], kVisualUnfilled, nullptr, kVisualUnfilled, 1);
  }
  for (uint32_t life = 0; life < self->lifeCount; ++life) {
    uiXuiControlPlayVisualRangeEx(self->lives[life], kVisualUnfilled, nullptr, kVisualUnfilled, 1);
  }
  self->livesUsed = 0;
  self->heartsMade = 0;
  self->clockPaused = 0;
  ShowSeconds(self->timer, seconds);
}
DETIP_NATIVE(sub_82620588, MateMiniGame__Reset);

// MateMiniGame::OnDestroy(this): the three textures closed, the clock stopped and its sound released, then the scene's
// owner told when it gave a callback.
void MateMiniGame__OnDestroy(uiMateMiniGame_s* self) {
  for (Ptr<const void>* texture : {&self->lifeTexture, &self->heartTexture, &self->heartBonusTexture}) {
    if (*texture != nullptr) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(*texture));
      *texture = nullptr;
    }
  }
  uiXuiControlSetEnable(self->clockface, 0);
  StopClockSfx(self);
  if (self->closed != nullptr) {
    self->closed(self->closedData);
  }
}
DETIP_NATIVE(sub_82620688, MateMiniGame__OnDestroy);

// MateMiniGame::OnTick(this, seconds): while the game is paused a running clock stops (remembered as stopped by the
// pause); once the pause ends a clock the pause stopped runs again.
void MateMiniGame__OnTick(uiMateMiniGame_s* self, [[maybe_unused]] float seconds) {
  if (app::appMainGetPauseMode() == kAppPaused) {
    if (uiXuiControlIsEnabled(self->clockface) == 0) {
      return;
    }
    self->clockPaused = 1;
    uiXuiControlSetEnable(self->clockface, 0);
    StopClockSfx(self);
    return;
  }
  if (self->clockPaused == 0) {
    return;
  }
  self->clockPaused = 0;
  MateMiniGame__SetClockEnabled(self, 1);
}
DETIP_NATIVE(sub_82620748, MateMiniGame__OnTick);

// MateMiniGame::SetClockEnabled(this, on): the clock face enabled or not; its tick sound asked for (when it is not
// already playing or pending) or released to match.
void MateMiniGame__SetClockEnabled(uiMateMiniGame_s* self, uint32_t on) {
  uiXuiControlSetEnable(self->clockface, on);
  scene::sceneSfxWorkspace_s* sfx = &XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system)->sfx;
  const int32_t active = scene::sceneSfxUnitIsActiveOrPending(sfx, &self->clockSfx);
  if (on != 0) {
    if (active != 0) {
      return;
    }
    char cue[128];
    BuildCueName(cue, "XACT_CUE_MINIGAME_CLOCK_TICK");  // 0x821564E0
    scene::sceneSfxUnitRequestPlay(sfx, &self->clockSfx, 0, nullptr, cue, 1, nullptr, kFullVolume);
    return;
  }
  if (active != 0) {
    scene::sceneSfxUnitRelease(sfx, &self->clockSfx);
  }
}
DETIP_NATIVE(sub_82620808, MateMiniGame__SetClockEnabled);

// MateMiniGame::SetTimerValue(this, seconds): the timer shows the seconds (no less than 0, a NaN shows 0).
void MateMiniGame__SetTimerValue(uiMateMiniGame_s* self, float seconds) {
  ShowSeconds(self->timer, seconds);
}
DETIP_NATIVE(sub_826208C8, MateMiniGame__SetTimerValue);

// MateMiniGame::DecrementLife(this): the next life plays its fill and one more is used (never past the lives).
void MateMiniGame__DecrementLife(uiMateMiniGame_s* self) {
  uiXuiControlPlayVisualRangeEx(self->lives[self->livesUsed], kVisualFill, nullptr, kVisualFilled, 1);
  const uint32_t used = self->livesUsed;
  self->livesUsed = used + (used < self->lifeCount ? 1 : 0);
}
DETIP_NATIVE(sub_82620938, MateMiniGame__DecrementLife);

// MateMiniGame::_MeShowAll(this) (name proposed): the hearts, the lives, the clock face, the timer, the lives'
// background and the nine grid shown.
void MateMiniGame__MeShowAll(uiMateMiniGame_s* self) {
  for (uint32_t heart = 0; heart < self->heartCount; ++heart) {
    XuiElementSetShow(self->hearts[heart], 1);
  }
  for (uint32_t life = 0; life < self->lifeCount; ++life) {
    XuiElementSetShow(self->lives[life], 1);
  }
  XuiElementSetShow(self->clockface, 1);
  XuiElementSetShow(self->timer, 1);
  XuiElementSetShow(self->backgroundForLives, 1);
  XuiElementSetShow(self->nineGrid, 1);
}
DETIP_NATIVE(sub_826209A8, MateMiniGame__MeShowAll);

// MateMiniGame::SetMoneyValue(this, value): the results scene's text at +504 shows the value to two decimals, values
// under 0.01 (but not a NaN) as 0.
void MateMiniGame__SetMoneyValue(uiMateMiniGameResults_s* self, float value) {
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  const double shown = static_cast<double>(value) < kSmallestMoney ? 0.0 : static_cast<double>(value);
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%.2f", shown);  // 0x82156828
  uiSetText(self->timeRemaining, buffer);
}
DETIP_NATIVE(sub_82621340, MateMiniGame__SetMoneyValue);

// ---------------------------------------------------------------------------------------------------------------------
// MateMiniGameResults
// ---------------------------------------------------------------------------------------------------------------------

// MateMiniGameResults::OnOpenShow(this): the swipe sound, then the scene's opening.
void MateMiniGameResults__OnOpenShow(uiMateMiniGameResults_s* self) {
  MateMiniGameResults___MePlaySwipeSfx(self);
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
}
DETIP_NATIVE(sub_826210E8, MateMiniGameResults__OnOpenShow);

// MateMiniGameResults::OnClosing(this): the swipe sound, and a scene with the focus gives its id back to the focus
// manager.
void MateMiniGameResults__OnClosing(uiMateMiniGameResults_s* self) {
  MateMiniGameResults___MePlaySwipeSfx(self);
  uiXuiScene_s* scene = &self->scene.scene;
  if (scene->takesFocus == 0 || scene->focusGiven == 0) {
    return;
  }
  XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
  scene->focusGiven = 0;
}
DETIP_NATIVE(sub_82621120, MateMiniGameResults__OnClosing);

// MateMiniGameResults::_MePlaySwipeSfx(this): the menu swipe sound played once in the xui system's scene.
void MateMiniGameResults___MePlaySwipeSfx(uiMateMiniGameResults_s* self) {
  char cue[128];
  BuildCueName(cue, "XACT_CUE_MENU_SWIPE");  // 0x82156814
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kFullVolume);
}
DETIP_NATIVE(sub_82621180, MateMiniGameResults___MePlaySwipeSfx);

// MateMiniGameResults::SetTotalTime(this, seconds): the total time text.
void MateMiniGameResults__SetTotalTime(uiMateMiniGameResults_s* self, float seconds) {
  ShowTime(self->totalTime, seconds);
}
DETIP_NATIVE(sub_82621208, MateMiniGameResults__SetTotalTime);

// MateMiniGameResults::SetFinishTime(this, seconds): the finish time text.
void MateMiniGameResults__SetFinishTime(uiMateMiniGameResults_s* self, float seconds) {
  ShowTime(self->finishTime, seconds);
}
DETIP_NATIVE(sub_82621270, MateMiniGameResults__SetFinishTime);

// MateMiniGameResults::SetHeartsRemaining(this, count) (name proposed): the hearts remaining text.
void MateMiniGameResults__SetHeartsRemaining(uiMateMiniGameResults_s* self, uint32_t count) {
  ShowCount(self->heartsRemaining, count);
}
DETIP_NATIVE(sub_826212D8, MateMiniGameResults__SetHeartsRemaining);

// MateMiniGameResults::SetCoinBonus(this, count) (name proposed): the coin bonus text.
void MateMiniGameResults__SetCoinBonus(uiMateMiniGameResults_s* self, uint32_t count) {
  ShowCount(self->coinBonus, count);
}
DETIP_NATIVE(sub_826213C0, MateMiniGameResults__SetCoinBonus);

// MateMiniGameResults::GameMessageHandler(this, msg): the pinata scene's handling, then the continue button (83) takes
// the continue ability away and closes the results.
void MateMiniGameResults__GameMessageHandler(uiMateMiniGameResults_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
  if (msg->id != kMsgAbility) {
    return;
  }
  const int32_t* button = reinterpret_cast<const uiBorderMsgButton_s*>(msg)->button;
  if (button == nullptr || *button != kButtonContinue) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityContinue, 0);
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_82621428, MateMiniGameResults__GameMessageHandler);

}  // namespace detip::native::ui
