// ui_xui_ingame, native: the in game XUI scenes' root: IngameAll (with its nested time, credits, alerts bar, button
// menu and experience bar scenes), the vision scene's OnDestroy and OnTick, and the registration of every in game
// class.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cheque.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cookiecutter.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_credits.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_creditsborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_endcredits.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_houseborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_datatransfer.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loading.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigameborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_nocontroller.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_saving.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_startmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_totemcursor.h"
#include "game/ui/ui_xui/ui_xui_ingame_pending.h"
#include "game/vision/vision.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneIngameAll = 122;
constexpr uint32_t kSceneTime = 136;
constexpr uint32_t kSceneCredits = 123;
constexpr uint32_t kSceneAlertsBar = 127;
constexpr uint32_t kSceneButtonMenu = 125;
constexpr uint32_t kSceneExperienceBar = 126;
constexpr uint32_t kAnyUser = 255;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;

constexpr uint32_t kClearAll = 63;  // D3DCLEAR target, z and stencil

// vtbl_IngameAll: XuiClass_Scene's table with IngameAll's OnInit and OnDestroy (checked against vtbl_XuiClass_Scene in
// the IDB: the only two slots that differ).
const uiXuiSceneFuncs_s* IngameAllVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_SceneGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return IngameAll__OnInit(SceneAs<uiIngameAll_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { IngameAll__OnDestroy(SceneAs<uiIngameAll_s>(scene)); };
  });
}

// A nested scene destroyed by its handle manager id (stage 1's DestroySceneById): its transitions interrupted, then the
// object destroyed.
void DestroySceneById(uiIngameAll_s* self, uint32_t id) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.system->handleManager.get(), id);
  if (object == 0) {
    return;
  }
  uiXuiSceneInterruptTransitions(object);
  uiXuiDestroyObject(object);
}

// An in game class registered inline (XuiRegisterClass as stage 1's RegisterClasses inlines it): its name and its
// CreateInstance, on XuiScene, deleted through XuiShared_XuiClassDestroyInstance.
struct uiIngameClass_s {
  const char16_t* name;
  uiXuiCreateInstanceFunc createInstance;
};

// A run of classes registered in order. Stage 1 writes each class's two statics (its class and XuiScene's, looked up
// again after the registration) where that class's GetObjectFromHandle reads them; natively each class finds itself by
// name on first use (EnsureClass), so the statics filled here are this file's own.
template <size_t N>
void RegisterIngameClasses(const uiIngameClass_s (&classes)[N], uiXuiClassStatics_s (&statics)[N]) {
  for (size_t i = 0; i < N; ++i) {
    const uiXuiClassRegistration_s registration[] = {{classes[i].name, u"XuiScene", classes[i].createInstance, XuiShared_XuiClassDestroyInstance, &statics[i]}};
    RegisterClasses(registration);
  }
}

// XuiUnregisterClass of each class name, in order.
template <size_t N>
void UnregisterIngameClasses(const char16_t* const (&names)[N]) {
  for (const char16_t* name : names) {
    uiXuiUnregisterClass(name);
  }
}

const uiIngameClass_s kIngameClasses1[] = {
    {u"IngameAll", IngameAll__CreateInstance},
};
const uiIngameClass_s kIngameClasses2[] = {
    {u"IngameAlertsBar", IngameAlertsBar__CreateInstance},
};
const uiIngameClass_s kIngameClasses3[] = {
    {u"AudioOptions", AudioOptions__CreateInstance},
};
const uiIngameClass_s kIngameClasses4[] = {
    {u"AvatarFinder", AvatarFinder__CreateInstance},
};
const uiIngameClass_s kIngameClasses5[] = {
    {u"BagDisplay", BagDisplay__CreateInstance},
    {u"Border", Border__CreateInstance},
    {u"BuilderHouseblockCounter", BuilderHouseblockCounter__CreateInstance},
    {u"ButtonMenu", ButtonMenu__CreateInstance},
    {u"CameraReticule", CameraReticule__CreateInstance},
    {u"Cheque", Cheque__CreateInstance},
    {u"CompetitionBorder", CompetitionBorder__CreateInstance},
};
const uiIngameClass_s kIngameClasses6[] = {
    {u"CompetitionOptions", CompetitionOptions__CreateInstance},
    {u"CompetitionSearchQuick", CompetitionSearchQuick__CreateInstance},
};
const uiIngameClass_s kIngameClasses7[] = {
    {u"JudgeSelection", JudgeSelection__CreateInstance},
    {u"JudgeTalk", JudgeTalk__CreateInstance},
    {u"CrateSendMenu", CrateSendMenu__CreateInstance},
    {u"CrateDisplayBox", CrateDisplayBox__CreateInstance},
    {u"CreditsBorder", CreditsBorder__CreateInstance},
    {u"Credits", Credits__CreateInstance},
};
const uiIngameClass_s kIngameClasses8[] = {
    {u"EndCredits", EndCredits__CreateInstance},
};
const uiIngameClass_s kIngameClasses9[] = {
    {u"HouseBorder", HouseBorder__CreateInstance},
    {u"CoOpHud", CoOpHud__CreateInstance},
};
const uiIngameClass_s kIngameClasses10[] = {
    {u"Loading", Loading__CreateInstance},
    {u"LoadingBorder", LoadingBorder__CreateInstance},
};
const uiIngameClass_s kIngameClasses11[] = {
    {u"MateMiniGame", MateMiniGame__CreateInstance},
    {u"MateMiniGameResults", MateMiniGameResults__CreateInstance},
    {u"MateMiniGameBorder", MateMiniGameBorder__CreateInstance},
    {u"NoController", NoController__CreateInstance},
};
const uiIngameClass_s kIngameClasses12[] = {
    {u"Saving", Saving__CreateInstance},
};
const uiIngameClass_s kIngameClasses13[] = {
    {u"SlotMachineCursor", SlotMachineCursor__CreateInstance},
    {u"SlotMachineSoldOut", SlotMachineSoldOut__CreateInstance},
};
const uiIngameClass_s kIngameClasses14[] = {
    {u"StartMenu", StartMenu__CreateInstance},
};
const uiIngameClass_s kIngameClasses15[] = {
    {u"ShopBorder", ShopBorder__CreateInstance},
    {u"ShopDisplayBox", ShopDisplayBox__CreateInstance},
    {u"ShopMessageBox", ShopMessageBox__CreateInstance},
    {u"ShopRequirements", ShopRequirements__CreateInstance},
    {u"TagEditor_MainMenu", TagEditor_MainMenu__CreateInstance},
    {u"Time", Time__CreateInstance},
    {u"TotemCursor", TotemCursor__CreateInstance},
    {u"VideoOptions", VideoOptions__CreateInstance},
};
const uiIngameClass_s kIngameClasses16[] = {
    {u"SubGardenBorder", SubGardenBorder__CreateInstance},
    {u"SubGardenBorderMain", SubGardenBorderMain__CreateInstance},
    {u"SubGardenBorderArctic", SubGardenBorderArctic__CreateInstance},
    {u"SubGardenBorderDesert", SubGardenBorderDesert__CreateInstance},
    {u"Store", Store__CreateInstance},
    {u"StoreConfirmSale", StoreConfirmSale__CreateInstance},
    {u"BouncerBoard", BouncerBoard__CreateInstance},
    {u"BouncerBoardNameTag", BouncerBoardNameTag__CreateInstance},
    {u"HarvestMenu", HarvestMenu__CreateInstance},
    {u"Vision", Vision__CreateInstance},
};
const uiIngameClass_s kIngameClasses17[] = {
    {u"GuideText", GuideText__CreateInstance},
    {u"SplashScreen", SplashScreen__CreateInstance},
    {u"PhotosVisioncard", PhotosVisioncard__CreateInstance},
    {u"BootBorder", BootBorder__CreateInstance},
    {u"PhotosUploadVisionCardMenu", PhotosUploadVisionCardMenu__CreateInstance},
    {u"PhotosViewPhoto", PhotosViewPhoto__CreateInstance},
};

uiXuiClassStatics_s g_ingameStatics1[std::size(kIngameClasses1)];
uiXuiClassStatics_s g_ingameStatics2[std::size(kIngameClasses2)];
uiXuiClassStatics_s g_ingameStatics3[std::size(kIngameClasses3)];
uiXuiClassStatics_s g_ingameStatics4[std::size(kIngameClasses4)];
uiXuiClassStatics_s g_ingameStatics5[std::size(kIngameClasses5)];
uiXuiClassStatics_s g_ingameStatics6[std::size(kIngameClasses6)];
uiXuiClassStatics_s g_ingameStatics7[std::size(kIngameClasses7)];
uiXuiClassStatics_s g_ingameStatics8[std::size(kIngameClasses8)];
uiXuiClassStatics_s g_ingameStatics9[std::size(kIngameClasses9)];
uiXuiClassStatics_s g_ingameStatics10[std::size(kIngameClasses10)];
uiXuiClassStatics_s g_ingameStatics11[std::size(kIngameClasses11)];
uiXuiClassStatics_s g_ingameStatics12[std::size(kIngameClasses12)];
uiXuiClassStatics_s g_ingameStatics13[std::size(kIngameClasses13)];
uiXuiClassStatics_s g_ingameStatics14[std::size(kIngameClasses14)];
uiXuiClassStatics_s g_ingameStatics15[std::size(kIngameClasses15)];
uiXuiClassStatics_s g_ingameStatics16[std::size(kIngameClasses16)];
uiXuiClassStatics_s g_ingameStatics17[std::size(kIngameClasses17)];

const char16_t* const kIngameNames1[] = {
    u"IngameAll", u"IngameAlert", u"IngameAlertAward", u"IngameAlertCharacter", u"IngameAlertFight", u"IngameAlertFirstSighting", u"IngameAlertMail", u"IngameAlertMate", u"IngameAlertNewResident", u"IngameAlertsBar", u"IngameAlertSubjectLine",
    u"AudioOptions", u"AvatarDisplay", u"AvatarIcon", u"AvatarList", u"AvatarList_List", u"AvatarMeter", u"AvatarName", u"AvatarHitCounter", u"AvatarFinder", u"AvatarInfo", u"AvatarInfoTabList",
};
const char16_t* const kIngameNames2[] = {
    u"BagDisplay", u"Border", u"BuilderHouseblockCounter", u"ButtonMenu", u"CameraReticule", u"Cheque", u"CompetitionBorder", u"CompetitionHud", u"CompetitionHudMessage", u"CompetitionLeaderboard",
    u"CompetitionLeaderboardItems", u"CompetitionLobby", u"CompetitionScrollyList", u"CompetitionOptions", u"CompetitionSearchQuick", u"ShowJudgeQueue", u"ShowJudge", u"JudgeSelection", u"JudgeTalk",
    u"CrateSendMenu", u"CrateDisplayBox", u"CreditsBorder", u"Credits", u"CookieCutterUI", u"CookieCutterShapeMenu", u"CookieCutterSizebar", u"EndCredits", u"ExperienceBar", u"HistoryAnimal",
    u"HistoryAnimal_List_Events", u"HistoryAnimal_Edit_Details", u"HouseBorder", u"CoOpHud", u"DataTransfer", u"DataTransferLong", u"Loading", u"LoadingBorder",
};
const char16_t* const kIngameNames3[] = {
    u"MateMiniGame", u"MateMiniGameBorder", u"NoController", u"PartyMap", u"CountryList", u"Pip", u"IngameRemoteCamera", u"IngameRemoteCameraAnimal", u"IngameRemoteCameraCutscene",
    u"IngameRemoteCameraFight", u"IngameRemoteCameraMate", u"SlotMachineTitle", u"SlotMachineSale", u"SlotMachineSection", u"SlotMachineItemDesc", u"SlotMachineItemPrice", u"SlotMachineBalance",
    u"SlotMachineCursor", u"SlotMachineSoldOut", u"SpeechBubble", u"SpeechBubbleSmall", u"StarMenu", u"StarMenuDummyControl", u"StartMenu", u"ShopAccessoriser", u"AccessoryAvatarViewer", u"ShopBorder",
    u"ShopDisplayBox", u"ShopMessageBox", u"ShopRequirements", u"TagEditor_MainMenu", u"Time", u"TotemCursor", u"VideoOptions",
};
const char16_t* const kIngameNames4[] = {
    u"SubGardenBorder", u"SubGardenBorderMain", u"SubGardenBorderArctic", u"SubGardenBorderDesert", u"Store", u"StoreConfirmSale", u"BouncerBoard", u"BouncerBoardNameTag", u"HarvestMenu", u"Vision",
    u"PhotosSlideshow", u"PhotoScrollyList", u"GuideText", u"SplashScreen", u"PhotosVisioncard", u"BootBorder", u"PhotosUploadVisionCardMenu", u"PhotosViewPhoto",
};

}  // namespace

// Vision::OnDestroy(this): its render target texture released, its brush let go, and the vision camera forgets the
// scene when it was the one shown.
void Vision__OnDestroy(uiVision_s* self) {
  render::Release(self->texture);
  const uiXuiHandle brush = self->brush;
  self->texture = render::TextureId{};
  if (brush != 0) {
    uiXuiDestroyBrush(brush);
  }
  const uint32_t id = self->scene.scene.id;
  support::visionWorkspace_s* workspace = support::visionGetWorkspace();
  support::visionWorkspace_s* vision = support::visionWorkspaceGetSetUp(workspace) != 0 ? workspace : nullptr;
  // Retail quirk: with the vision global not set up, the original compares with the word at guest address 272.
  if (vision != nullptr && id == static_cast<uint32_t>(vision->camera.sceneHandle)) {
    vision->camera.sceneHandle = -1;
  }
}
DETIP_NATIVE(sub_82644D88, Vision__OnDestroy);

// Vision::OnTick(this): the vision view drawn off screen: its target cleared (depth 0 with a floating point depth
// buffer, else 1), the camera's feed drawn at the element's size, the target resolved into the scene's texture.
void Vision__OnTick(uiVision_s* self) {
  const support::supportPinataLabelRect_s target{self->rect.left, self->rect.top, self->rect.right, self->rect.bottom};
  uiOffscreenBegin(&target);
  const float depth = render::UsesFloatDepthBuffer() != 0 ? 0.0f : 1.0f;
  render::ClearRects(1, &target, kClearAll, 0, depth, 0);
  support::visionCamDrawFeed(self->width, self->height);
  uiOffscreenResolve(render::TextureRef{self->texture, 0, {}});
}
DETIP_NATIVE(sub_82644E10, Vision__OnTick);

// The vision scene's lights (+476, +480 and +484: red, amber and green, 0 to 2) and the owner it was opened under (+12,
// the in game alls object), read inline by the camera's scene calls (support_pinata_label_pending.h).
uint32_t uiVisionSceneGetLight(void* scene, uint32_t light) {
  const uiVision_s* vision = static_cast<const uiVision_s*>(scene);
  const uiXuiHandle lights[] = {vision->lightRed, vision->lightAmber, vision->lightGreen};
  return lights[light];
}

avatar::avatarInst_s* uiVisionSceneGetAllsObj(void* scene) {
  return reinterpret_cast<avatar::avatarInst_s*>(static_cast<uiVision_s*>(scene)->scene.scene.owner.get());
}

// IngameAll::CreateInstance(handle, out): a new in game root scene (scene 122, a plain XuiClass_Scene). kXuiOk, or
// kXuiOutOfMemory.
int32_t IngameAll__CreateInstance(uiXuiHandle object, void** out) {
  uiIngameAll_s* scene = AllocInstance<uiIngameAll_s>(out);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene__XuiClass_Scene(&scene->scene, static_cast<int32_t>(kSceneIngameAll));
  scene->scene.vtable = IngameAllVtable();
  scene->scene.scaled = 0;
  scene->scene.handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_82644EB0, IngameAll__CreateInstance);

// IngameAll::OnInit(this): the time, credits, alerts bar, button menu (any user) and, outside just for fun mode, the
// experience bar nested in the scene; the scene takes no focus. Returns 1.
uint32_t IngameAll__OnInit(uiIngameAll_s* self) {
  uiXuiScene_s* scene = &self->scene;
  const uint32_t user = uiSystemInstGetUserIndex();
  XuiClass_Scene___MeNestScene(scene, u"scene_Ingame_Time", kSceneTime, 1, &self->time, user, scene->owner, nullptr);
  XuiClass_Scene___MeNestScene(scene, u"scene_Ingame_Credits", kSceneCredits, 0, &self->credits, user, scene->owner, nullptr);
  XuiClass_Scene___MeNestScene(scene, u"scene_Ingame_AlertsBar", kSceneAlertsBar, 1, &self->alertsBar, user, scene->owner, nullptr);
  XuiClass_Scene___MeNestScene(scene, u"scene_Ingame_ButtonMenu", kSceneButtonMenu, 1, &self->buttonMenu, kAnyUser, scene->owner, nullptr);
  if (player::playerInstGetJustForFunFlag() != 0) {
    self->experienceBar = kNoScene;
  } else {
    XuiClass_Scene___MeNestScene(scene, u"scene_Ingame_ExperienceBar", kSceneExperienceBar, 1, &self->experienceBar, user, scene->owner, nullptr);
  }
  scene->takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_82644F28, IngameAll__OnInit);

// IngameAll::OnDestroy(this): its nested scenes destroyed (the experience bar only outside just for fun mode).
void IngameAll__OnDestroy(uiIngameAll_s* self) {
  DestroySceneById(self, self->time);
  DestroySceneById(self, self->credits);
  DestroySceneById(self, self->alertsBar);
  DestroySceneById(self, self->buttonMenu);
  if (player::playerInstGetJustForFunFlag() == 0) {
    DestroySceneById(self, self->experienceBar);
  }
}
DETIP_NATIVE(sub_82645058, IngameAll__OnDestroy);

// uiXuiIngameRegisterClasses(): every in game class registered with the UI, the other in game files' registrations in
// between, in the original's order.
void uiXuiIngameRegisterClasses() {
  RegisterIngameClasses(kIngameClasses1, g_ingameStatics1);
  uiXuiIngameAlertRegisterClasses();
  RegisterIngameClasses(kIngameClasses2, g_ingameStatics2);
  uiXuiIngameAlertSubjectLineRegisterClasses();
  RegisterIngameClasses(kIngameClasses3, g_ingameStatics3);
  uiXuiIngameAvatarDisplayRegisterClasses();
  RegisterIngameClasses(kIngameClasses4, g_ingameStatics4);
  uiXuiIngameAvatarInfoRegisterClasses();
  RegisterIngameClasses(kIngameClasses5, g_ingameStatics5);
  uiXuiIngameCompetitionHudRegisterClasses();
  uiXuiIngameCompetitionLeaderboardRegisterClasses();
  uiXuiIngameCompetitionLobbyRegisterClasses();
  RegisterIngameClasses(kIngameClasses6, g_ingameStatics6);
  uiXuiIngameShowJudgeRegisterClasses();
  RegisterIngameClasses(kIngameClasses7, g_ingameStatics7);
  uiXuiIngameCookieCutterRegisterClasses();
  RegisterIngameClasses(kIngameClasses8, g_ingameStatics8);
  uiXuiIngameExperienceBarRegisterClasses();
  uiXuiIngameHistoryAnimalRegisterClasses();
  RegisterIngameClasses(kIngameClasses9, g_ingameStatics9);
  uiXuiIngameDataTransferRegisterClasses();
  RegisterIngameClasses(kIngameClasses10, g_ingameStatics10);
  LoadingBorder__InitStaticData();
  RegisterIngameClasses(kIngameClasses11, g_ingameStatics11);
  uiXuiIngamePartyMapRegisterClasses();
  uiXuiIngamePipRegisterClasses();
  uiXuiIngameRemoteCameraRegisterClasses();
  RegisterIngameClasses(kIngameClasses12, g_ingameStatics12);
  uiXuiIngameSlotMachineRegisterClasses();
  RegisterIngameClasses(kIngameClasses13, g_ingameStatics13);
  uiXuiIngameSpeechBubbleRegisterClasses();
  uiXuiIngameStarMenuRegisterClasses();
  RegisterIngameClasses(kIngameClasses14, g_ingameStatics14);
  uiXuiIngameShopAccessoriserRegisterClasses();
  RegisterIngameClasses(kIngameClasses15, g_ingameStatics15);
  uiXuiIngameJournalRegisterClasses();
  RegisterIngameClasses(kIngameClasses16, g_ingameStatics16);
  uiXuiIngamePhotosSlideshowRegisterClasses();
  RegisterIngameClasses(kIngameClasses17, g_ingameStatics17);
}
DETIP_NATIVE(sub_82645168, uiXuiIngameRegisterClasses);

// uiXuiIngameUnRegisterClasses(): every in game class unregistered, with the avatar info display's and the journal's in
// between, and the loading border's tips list (0x83E9A1D0) destroyed.
void uiXuiIngameUnRegisterClasses() {
  UnregisterIngameClasses(kIngameNames1);
  uiXuiIngameAvatarInfoDisplayUnRegisterClasses();
  UnregisterIngameClasses(kIngameNames2);
  ds::dsList2_s*& tips = LoadingBorderTips();
  ds::dsList2Destruct(tips);
  gl::glMemFree(tips);
  tips = nullptr;
  UnregisterIngameClasses(kIngameNames3);
  uiXuiIngameJournalUnRegisterClasses();
  UnregisterIngameClasses(kIngameNames4);
}
DETIP_NATIVE(sub_82646EB8, uiXuiIngameUnRegisterClasses);

}  // namespace detip::native::ui
