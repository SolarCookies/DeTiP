// ui_xui_ingame_mateminigameborder, native: MateMiniGameBorder, the border around the mating mini game (the mini game
// starts behind its loading loop, and the main cursor counts as in a mini game meanwhile), and the making and
// unmaking of MateMiniGameResults, the results scene shown after it.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/garden/garden.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigameborder.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMateMiniGameBorder = 115;
constexpr uint32_t kSceneMateMiniGameResults = 75;

// The abilities the border takes away while it shows.
constexpr uint32_t kTakenAbilities[] = {82, 80, 79, 86, 171};

constexpr uint32_t kMsgQuery = 294;
constexpr uint32_t kMsgAbility = 295;
constexpr uint32_t kMsgCanClose = 660;
constexpr int32_t kNoButton = 220;  // what the original tests without a button

// The cursor of the active scene's main slot (+20), null along any null.
cursor::cursorInst_s* ActiveCursor() {
  return BorderSceneCursor(BorderActiveScene(), 0);
}

// MateMiniGameBorder's table (0x821565C0): Border's with the mini game border's handlers (its loading finished is a
// jump to Border::_MePlayDisappearSwoopOut).
const uiBorderVtable_s* MateMiniGameBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return MateMiniGameBorder__OnInit(SceneAs<uiMateMiniGameBorder_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { MateMiniGameBorder__OnDestroy(SceneAs<uiMateMiniGameBorder_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { MateMiniGameBorder__GameMessageHandler(SceneAs<uiMateMiniGameBorder_s>(scene), msg); };
    table.appearSweptIn = +[](uiBorder_s* border) { MateMiniGameBorder___MeAppearSweptIn(reinterpret_cast<uiMateMiniGameBorder_s*>(border)); };
    table.loadingFinished = Border___MePlayDisappearSwoopOut;
    table.finished = +[](uiBorder_s* border) { MateMiniGameBorder___MeFinished(reinterpret_cast<uiMateMiniGameBorder_s*>(border)); };
  });
}

// MateMiniGameResults' table (0x82156838): the pinata scene's with the results' handlers.
const uiXuiSceneFuncs_s* MateMiniGameResultsVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return MateMiniGameResults__OnInit(SceneAs<uiMateMiniGameResults_s>(scene), static_cast<const uiMateMiniGameResultsInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { MateMiniGameResults__OnDestroy(SceneAs<uiMateMiniGameResults_s>(scene)); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { MateMiniGameResults__OnOpenShow(SceneAs<uiMateMiniGameResults_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { MateMiniGameResults__OnClosing(SceneAs<uiMateMiniGameResults_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { MateMiniGameResults__GameMessageHandler(SceneAs<uiMateMiniGameResults_s>(scene), msg); };
  });
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// MateMiniGameBorder
// ---------------------------------------------------------------------------------------------------------------------

// MateMiniGameBorder::CreateInstance(handle, out): a new 584 byte mini game border (scene 115). kXuiOk, or
// kXuiOutOfMemory.
int32_t MateMiniGameBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiMateMiniGameBorder_s>(object, out, kSceneMateMiniGameBorder, MateMiniGameBorderVtable());
}
DETIP_NATIVE(sub_82620A58, MateMiniGameBorder__CreateInstance);

// MateMiniGameBorder::OnInit(this, initData): the border set up, five abilities taken away, the active scene's main
// cursor marked in a mini game (once), and on a client the owners of the two pinatas to mate looked up. Returns 1.
uint32_t MateMiniGameBorder__OnInit(uiMateMiniGameBorder_s* self, void* initData) {
  Border__OnInit(&self->border, initData);
  self->exiting = 0;
  self->showGardenName = 0;
  self->finished = 0;
  for (const uint32_t ability : kTakenAbilities) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, ability, 0);
  }
  cursor::cursorInst_s* cursor = ActiveCursor();
  if (cursor != nullptr && cursor->locks.unknown_3804 == 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.unknown_3804 = 1;
    cursor->holdCount = holds + 1;
  }
  obj::gameIdComplete_s uid = {};
  support::supportPinataSceneGetUidForMateMinigame(&uid);
  if (live::liveSessionInstIsClient(0) != 0) {
    obj::gameIdComplete_s first = {};
    obj::gameIdComplete_s second = {};
    uint8_t script[8] = {};
    entity::scenecontrol::entitySceneControlPinataMateNetSyncGetActorIdsToMate(&uid, &first, &second, script);
    game::gameIdFindOwner(&first, 0, 1);
    game::gameIdFindOwner(&second, 0, 1);
  }
  return 1;
}
DETIP_NATIVE(sub_82620AD0, MateMiniGameBorder__OnInit);

// MateMiniGameBorder::OnDestroy(this): the active scene's main cursor no longer in the mini game, then the border's.
void MateMiniGameBorder__OnDestroy(uiMateMiniGameBorder_s* self) {
  cursor::cursorInst_s* cursor = ActiveCursor();
  if (cursor != nullptr && cursor->locks.unknown_3804 != 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.unknown_3804 = 0;
    cursor->holdCount = holds - 1;
  }
  Border__OnDestroy(&self->border);
}
DETIP_NATIVE(sub_82620C20, MateMiniGameBorder__OnDestroy);

// MateMiniGameBorder::GameMessageHandler(this, msg): message 294 and the abilities 79, 80, 82 and 86 are answered yes,
// a close request (660) no; then the pinata scene's handling.
void MateMiniGameBorder__GameMessageHandler(uiMateMiniGameBorder_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgQuery) {
    reinterpret_cast<support::supportPinataMsgAction_s*>(msg)->answer = 1;
  } else if (id == kMsgAbility) {
    auto* button = reinterpret_cast<uiBorderMsgButton_s*>(msg);
    const int32_t buttonId = button->button != nullptr ? *button->button : kNoButton;
    switch (buttonId) {
      case 79:
      case 80:
      case 82:
      case 86:
        button->handled = 1;
        break;
      default:
        break;
    }
  } else if (id == kMsgCanClose) {
    reinterpret_cast<uiBorderMsgWords_s*>(msg)->word0C = 0;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->border.scene, msg);
}
DETIP_NATIVE(sub_82620C98, MateMiniGameBorder__GameMessageHandler);

// MateMiniGameBorder::_MeAppearSweptIn(this): going out, the scene popped and the swoop out played (a refocus asked for
// when the saving wants one); coming in, the mini game starts behind the loading loop (without the loading music), or
// the border swoops out when it can not.
void MateMiniGameBorder___MeAppearSweptIn(uiMateMiniGameBorder_s* self) {
  if (self->exiting != 0) {
    app::appScenePop(self->border.scene.scene.system->scene, 0);
    Border___MePlayDisappearSwoopOut(&self->border);
    scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
    if (saving->autoSaveADone != 0) {
      saving->forceAutoSaveB = 1;
    }
    return;
  }
  if (entity::scenecontrol::entitySceneControlPinataMateStartMinigame() == 0) {
    Border___MePlayDisappearSwoopOut(&self->border);
    return;
  }
  self->border.playsMusic = 0;
  Border___MePlayLoadingLoop(&self->border);
}
DETIP_NATIVE(sub_82620D28, MateMiniGameBorder___MeAppearSweptIn);

// MateMiniGameBorder::_MeFinished(this): an exiting border closes; otherwise it is finished, and when the garden's name
// is to show the garden's name border shows it.
void MateMiniGameBorder___MeFinished(uiMateMiniGameBorder_s* self) {
  if (self->exiting != 0) {
    XuiClass_Scene__Close(&self->border.scene.scene);
    return;
  }
  const uint32_t showName = self->showGardenName;
  self->finished = 1;
  if (showName == 0) {
    return;
  }
  self->finished = 0;
  garden::gardenNameShowBorder(garden::gardenMainGetGarden());
}
DETIP_NATIVE(sub_82620DD8, MateMiniGameBorder___MeFinished);

// ---------------------------------------------------------------------------------------------------------------------
// MateMiniGameResults
// ---------------------------------------------------------------------------------------------------------------------

// MateMiniGameResults::CreateInstance(handle, out): a new 544 byte results scene (scene 75), its element handles
// cleared. kXuiOk, or kXuiOutOfMemory.
int32_t MateMiniGameResults__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiMateMiniGameResults_s>(object, out, kSceneMateMiniGameResults, MateMiniGameResultsVtable(), [](uiMateMiniGameResults_s* results) {
    for (uiXuiHandle* handle : {&results->titleLabel, &results->finishTimeLabel, &results->finishTime, &results->twinBonusLabel, &results->heartsRemainingLabel, &results->heartsRemaining, &results->wildCardBonusLabel, &results->timeRemainingLabel, &results->timeRemaining, &results->coinBonusLabel, &results->coinBonus, &results->pressButtonLabel}) {
      *handle = 0;
    }
    results->totalTimeLabel = 0;
    results->totalTime = 0;
  });
}
DETIP_NATIVE(sub_82620E38, MateMiniGameResults__CreateInstance);

// MateMiniGameResults::OnInit(this, init): the init block's word kept, the result elements found, and an html text made
// to draw into the press button label. Returns 1.
uint32_t MateMiniGameResults__OnInit(uiMateMiniGameResults_s* self, const uiMateMiniGameResultsInit_s* init) {
  struct Child {
    const char16_t* id;
    uiXuiHandle* field;
  };
  const Child children[] = {
      {u"titleLabel", &self->titleLabel},                      // 0x82150E9C
      {u"finishTimeLabel", &self->finishTimeLabel},            // 0x82156678
      {u"finishTime", &self->finishTime},                      // 0x82156698
      {u"twinBonusLabel", &self->twinBonusLabel},              // 0x821566B0
      {u"heartsRemainingLabel", &self->heartsRemainingLabel},  // 0x821566D0
      {u"heartsRemaining", &self->heartsRemaining},            // 0x821566FC
      {u"wildCardBonusLabel", &self->wildCardBonusLabel},      // 0x8215671C
      {u"timeRemainingLabel", &self->timeRemainingLabel},      // 0x82156744
      {u"timeRemaining", &self->timeRemaining},                // 0x8215676C
      {u"coinBonusLabel", &self->coinBonusLabel},              // 0x82156788
      {u"coinBonus", &self->coinBonus},                        // 0x821567A8
      {u"pressButtonLabel", &self->pressButtonLabel},          // 0x821567BC
      {u"totalTime", &self->totalTime},                        // 0x821567E0
      {u"totalTimeLabel", &self->totalTimeLabel},              // 0x821567F4
  };
  self->param = init->param;
  for (const Child& child : children) {
    uiXuiElementGetChildById(self->scene.scene.handle, child.id, child.field);
  }
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  const uiXuiHandle label = self->pressButtonLabel;
  self->html = html;
  // Retail quirk: when the text could not be made the original writes the label through a null text.
  if (html != nullptr) {
    XuiHTMLTextSetElement(html, label);
  }
  return 1;
}
DETIP_NATIVE(sub_82620EE8, MateMiniGameResults__OnInit);

// MateMiniGameResults::OnDestroy(this): the html text's textures let go and the text deleted, then the scene's owner
// told when it gave a callback.
void MateMiniGameResults__OnDestroy(uiMateMiniGameResults_s* self) {
  XuiHTMLText___MeClearTextureCache(self->html);
  uiXuiHtmlText_s* html = self->html;
  if (html != nullptr) {
    uiXuiHtmlTextDestroy(html);
  }
  const auto closed = self->closed;
  self->html = nullptr;
  if (closed != nullptr) {
    closed(self->closedData);
  }
}
DETIP_NATIVE(sub_82621070, MateMiniGameResults__OnDestroy);

}  // namespace detip::native::ui
