// ui_xui_ingame_journal_howto, native: the journal's how to pages, a title, a text and a picture per page, the pages
// loaded from the howToPages asset when the classes register; and the audio options' OnDestroy the PDB puts here.

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_howto.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/libcmt/libcmt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneHowTo = 51;
constexpr uint32_t kPictureNameSize = 32;
constexpr uint32_t kAbilityOpen = 80;

// The how to page of the page record.
const uint8_t* HowToPage(const JournalHowTo_s* self) {
  return uiJournalGetHowToPages() + self->page->howTo * kHowToPageSize;
}

// The how to's vtable (vtbl_JournalHowTo, 0x82154420).
const uiXuiSceneFuncs_s* JournalHowToGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalHowTo__OnInit(reinterpret_cast<JournalHowTo_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[]([[maybe_unused]] uiXuiScene_s* scene) { uiGameSetDefaultInMenuCanDos(); };
    funcs->onTick = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] float seconds) {};
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Ingame_Journal_Story__GameMessageHandler(reinterpret_cast<uiXuiScenePinata_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// A sound unit of the audio options released from the ui system's scene and freed, the field cleared.
void ReleaseSfx(AudioOptions_s* self, Ptr<scene::sceneSfxUnit_s>* field) {
  scene::sceneSfxUnit_s* unit = *field;
  if (unit == nullptr) {
    return;
  }
  app::appScene_s* owner = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
  scene::sceneSfxUnitRelease(&owner->sfx, unit);
  gl::glMemFree(field->get());
  *field = nullptr;
}

}  // namespace

// JournalHowTo::CreateInstance(handle, out): a new how to (scene 51), no page and no texts yet. S_OK, or E_OUTOFMEMORY.
int32_t JournalHowTo__CreateInstance(uiXuiHandle object, void** out) {
  JournalHowTo_s* howTo = NewSceneInstance<JournalHowTo_s>(out);
  if (howTo == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&howTo->base, kSceneHowTo);
  howTo->base.scene.vtable = JournalHowToGetFuncs();
  howTo->titleText = 0;
  howTo->infoText = 0;
  howTo->page = nullptr;
  return BindSceneInstance(&howTo->base, object, out);
}
DETIP_NATIVE(sub_8260D388, JournalHowTo__CreateInstance);

// JournalHowTo::OnInit(this, init): the page taken from the init data, the how to page's title and text set, its
// picture shown in the entry viewer, the page view counted and the open ability taken away. Returns 1.
uint32_t JournalHowTo__OnInit(JournalHowTo_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  uiXuiHandle viewer = 0;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"text_EntryID", &self->titleText);  // 0x82153FF4
  uiXuiElementGetChildById(handle, u"text_Info", &self->infoText);  // 0x82154030
  const char* page = reinterpret_cast<const char*>(HowToPage(self));
  uiXuiTextElementSetText(self->titleText, uiLocTextGetText(page, "howto", "title"));  // 0x82154408, 0x82152BE8
  uiSetText(self->infoText, uiLocTextGetText(reinterpret_cast<const char*>(HowToPage(self)), "howto", "detail"));  // 0x8212FF9C
  uiXuiElementGetChildById(self->base.scene.handle, u"control_EntryViewer", &viewer);  // 0x8214F43C
  char16_t* pictureName = uiTextBuffer();
  gl::glStringUnicodeConvertAnsi2Unicode(pictureName, reinterpret_cast<const char*>(HowToPage(self) + kHowToPagePicture), kPictureNameSize);
  XuiClass_Scene___MeSetProperty(&self->base.scene, viewer, u"Visual", pictureName);  // 0x8214B3B0
  JournalCountPageView();
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityOpen, 0);
  return 1;
}
DETIP_NATIVE(sub_8260D408, JournalHowTo__OnInit);

// uiJournalGetHowToPages() (native only): the how to pages, g_uiXuiIngameJournalHowToPages on the guest: each page's
// loc text aid, then its picture's name at +kHowToPagePicture, filled by uiXuiIngameJournalHowToRegisterClasses.
uint8_t* uiJournalGetHowToPages() {
  static uint8_t pages[kHowToPageCount * kHowToPageSize] = {};
  return pages;
}

// uiXuiIngameJournalHowToRegisterClasses(): JournalHowTo registered (a XuiScene), then the how to pages copied out of
// the howToPages asset (its record uiJournalHowToPages_s) into the journal's 160 byte pages, which is closed again.
void uiXuiIngameJournalHowToRegisterClasses() {
  RegisterSceneClass(u"JournalHowTo", JournalHowTo__CreateInstance);
  char aid[128];
  game::gameAssetRefGetAidString("howToPages", aid);  // 0x82154410
  const auto* pages = static_cast<const uiJournalHowToPages_s*>(asset::assetManOpen(aid));
  uint8_t* howTo = uiJournalGetHowToPages();
  for (uint32_t page = 0; page < kHowToPageCount; ++page) {
    char* const to = reinterpret_cast<char*>(howTo + page * kHowToPageSize);
    std::memset(to, 0, kHowToPageSize);
    libcmt::strncpy_s(to, kHowToPagePicture, pages->pages[page].locText.c_str(), kHowToPagePicture - 1);
    libcmt::strncpy_s(to + kHowToPagePicture, kHowToPageSize - kHowToPagePicture, pages->pages[page].picture.c_str(), kHowToPageSize - kHowToPagePicture - 1);
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(pages));
}
DETIP_NATIVE(sub_8260D708, uiXuiIngameJournalHowToRegisterClasses);

// AudioOptions::OnDestroy(this): the sound's menu can do released, then its two sound units released. The PDB puts it
// in the how to's file; the body is the audio options'.
void AudioOptions__OnDestroy(AudioOptions_s* self) {
  uiGameCanDoRelease90();
  ReleaseSfx(self, &self->sfxA);
  ReleaseSfx(self, &self->sfxB);
}
DETIP_NATIVE(sub_82621818, AudioOptions__OnDestroy);

}  // namespace detip::native::ui
