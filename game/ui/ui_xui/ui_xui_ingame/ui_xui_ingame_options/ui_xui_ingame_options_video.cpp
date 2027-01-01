// ui_xui_ingame_options_video, native: VideoOptions (scene 88), a TV type chooser and the brightness and contrast
// sliders, which set the display's gamma and mark the profile's options changed.

#include <cstdint>

#include "core/native.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 88;

constexpr int32_t kTvTypeCount = 5;
constexpr uint32_t kTvTypeCustom = 4;

constexpr int32_t kSliderMin = 80;
constexpr int32_t kSliderMax = 120;
constexpr int32_t kSliderStep = 1;
constexpr int32_t kSliderAccel = 50;

constexpr float kSliderToSetting = 0.01f;  // 0x820E62A4

// The can do counters the options count a visit to (the counter at +0x90 and every hold of the set).
constexpr uint32_t kCanDoOptions = 144 / sizeof(int32_t);

constexpr uint32_t kNotifyValueChanged = 11;
constexpr uint32_t kMsgButton = 295;
constexpr uint32_t kMsgCloseRequest = 660;
constexpr int32_t kButtonChangeType = 80;
constexpr uint32_t kAbilityChangeType = 80;

// A close request (660): its reason (+4, nonzero when it is refused) and the answer (+12).
struct OptionsCloseMsg_s {
  obj::objMsg_s head;
  int32_t reason;     // +4
  uint32_t unknown_08;
  uint32_t answer;    // +12
};

// The slider value of a setting: setting * 100, toward zero.
int32_t SliderValue(float setting) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(setting * 100.0f));
}

// The setting of a slider value: value * 0.01.
float SettingOfSlider(int32_t value) {
  return static_cast<float>(value) * kSliderToSetting;
}

// vtbl_VideoOptions (0x82156BA8): the pinata scene's table with the video options' message map, init, destroy,
// navigation and message handler.
const uiXuiSceneFuncs_s* VideoOptionsFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = VideoOptions__DispatchMessageMap;
    table.onInit = +[](uiXuiScene_s* scene, void*) { return VideoOptions__OnInit(SceneAs<uiVideoOptions_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { VideoOptions__OnDestroy(SceneAs<uiVideoOptions_s>(scene)); };
    table.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle to, uiXuiHandle from) { return VideoOptions__OnControlNavigate(SceneAs<uiVideoOptions_s>(scene), to, from); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { VideoOptions__GameMessageHandler(SceneAs<uiVideoOptions_s>(scene), msg); };
  });
}

}  // namespace

// VideoOptions::CreateInstance(handle, out): a new video options scene (scene 88). kXuiOk, or kXuiOutOfMemory.
int32_t VideoOptions__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiVideoOptions_s>(object, out, kSceneId, VideoOptionsFuncs(), [](uiVideoOptions_s* self) {
    self->chooserTv = 0;
    self->sliderBrightness = 0;
    self->sliderContrast = 0;
    self->settingSlider = 0;
  });
}
DETIP_NATIVE(sub_82621CE8, VideoOptions__CreateInstance);

// VideoOptions::DispatchMessageMap(this, msg): a value changed notify goes to OnNotifyValueChanged while the scene runs
// (0 otherwise), the rest to XuiClass_Scene.
int32_t VideoOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kNotifyValueChanged) {
      auto* options = static_cast<uiVideoOptions_s*>(self);
      if (options->scene.scene.state != 0) {
        return 0;
      }
      return static_cast<int32_t>(VideoOptions__OnNotifyValueChanged(options, notify->source, static_cast<const int32_t*>(notify->extra.get())));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82621D70, VideoOptions__DispatchMessageMap);

// VideoOptions::OnInit(this): the chooser and sliders found, the TV type's text set, the labels given their loc text,
// each slider set to 80..120 in steps of 1 with an acceleration of 50 and to its setting, and the current can do set's
// options visit counted. Returns 1.
uint32_t VideoOptions__OnInit(uiVideoOptions_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"chooser_TV", &self->chooserTv);                // 0x82156AE0
  uiXuiElementGetChildById(handle, u"slider_Brightness", &self->sliderBrightness);  // 0x82156AF8
  uiXuiElementGetChildById(handle, u"slider_Contrast", &self->sliderContrast);      // 0x82156B1C
  VideoOptions__SetTVText(self, *draw::drawGammaTvType());
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"titleLabel", nullptr);       // 0x82150E9C
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"typeLabel", nullptr);        // 0x82156B3C
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"brightnessLabel", nullptr);  // 0x82156B50
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"contrastLabel", nullptr);    // 0x82156B70
  CXuiSlider__SetRange(&self->sliderBrightness, kSliderMin, kSliderMax);
  CXuiSlider__SetRange(&self->sliderContrast, kSliderMin, kSliderMax);
  CXuiSlider__SetStep(&self->sliderBrightness, kSliderStep);
  CXuiSlider__SetStep(&self->sliderContrast, kSliderStep);
  CXuiSlider__SetAccel(&self->sliderBrightness, 0, kSliderAccel);
  CXuiSlider__SetAccel(&self->sliderContrast, 0, kSliderAccel);
  CXuiSlider__SetValue(&self->sliderBrightness, SliderValue(*draw::drawGammaBrightness()));
  CXuiSlider__SetValue(&self->sliderContrast, SliderValue(*draw::drawGammaContrast()));
  uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
  const int32_t current = sets->currentSet;
  if (current == 0 || current == 1) {
    uiGameCanDoSet_s& set = sets->sets[current];
    set.counts[kCanDoOptions] += 1;
    set.holdCount += 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82621DE8, VideoOptions__OnInit);

// VideoOptions::GameMessageHandler(this, msg): the pinata scene's handling, then the change type button (80): while the
// TV chooser has the focus the TV type steps on (its brightness applied when that changes anything), the brightness
// slider follows without touching the settings, the TV text is updated and the options marked changed; the button is
// answered either way. A close request (660) is refused when it carries a reason and closes the scene otherwise.
void VideoOptions__GameMessageHandler(uiVideoOptions_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
  const uint32_t id = msg->id;
  if (id == kMsgButton) {
    auto* button = reinterpret_cast<uiXuiButtonActionMsg_s*>(msg);
    if (button->action == nullptr || *button->action != kButtonChangeType) {
      return;
    }
    if (uiXuiElementHasFocus(self->chooserTv) != 0) {
      uint32_t* tvType = draw::drawGammaTvType();
      float* brightness = draw::drawGammaBrightness();
      const int32_t type = static_cast<int32_t>(*tvType);
      const int32_t next = static_cast<int32_t>(static_cast<uint32_t>(type) + 1u) % kTvTypeCount;
      const float preset = draw::drawGammaTvBrightness()[next];
      const bool same = type == next && *brightness == preset;
      if (!same) {
        *tvType = static_cast<uint32_t>(next);
        *brightness = preset;
        draw::meUpdate();
      }
      self->settingSlider = 1;
      CXuiSlider__SetValue(&self->sliderBrightness, SliderValue(*brightness));
      self->settingSlider = 0;
      VideoOptions__SetTVText(self, *tvType);
      *uiGameGetOptionsChanged() = 1;
    }
    button->handled = 1;
    return;
  }
  if (id != kMsgCloseRequest) {
    return;
  }
  auto* close = reinterpret_cast<OptionsCloseMsg_s*>(msg);
  if (close->reason != 0) {
    close->answer = 0;
    return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_82621F98, VideoOptions__GameMessageHandler);

// VideoOptions::OnControlNavigate(this, to, from): the short down sound played, and the change type ability on only
// while the navigation lands on the TV chooser (or, going nowhere, stays on it). Returns to.
uiXuiHandle VideoOptions__OnControlNavigate(uiVideoOptions_s* self, uiXuiHandle to, uiXuiHandle from) {
  uint32_t onChooser = 1;
  if (to != 0 || from != self->chooserTv) {
    onChooser = to == self->chooserTv ? 1u : 0u;
  }
  uiSystemPinataPlayShortDownSfx(XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system));
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityChangeType, onChooser);
  return to;
}
DETIP_NATIVE(sub_826220E0, VideoOptions__OnControlNavigate);

// VideoOptions::OnNotifyValueChanged(this, source, value): the player's brightness (the TV type turning custom) or
// contrast stored and applied when it changed, and the options marked changed; the TV text follows a brightness slider
// either way. The brightness is left alone while the code sets its slider. Returns 0.
uint32_t VideoOptions__OnNotifyValueChanged(uiVideoOptions_s* self, uiXuiHandle source, const int32_t* value) {
  if (source == self->sliderBrightness) {
    if (self->settingSlider == 0) {
      float* current = draw::drawGammaBrightness();
      const float brightness = SettingOfSlider(*value);
      if (!(*current == brightness)) {
        *current = brightness;
        *draw::drawGammaTvType() = kTvTypeCustom;
        draw::meUpdate();
      }
      *uiGameGetOptionsChanged() = 1;
    }
    VideoOptions__SetTVText(self, *draw::drawGammaTvType());
    return 0;
  }
  if (source == self->sliderContrast) {
    float* current = draw::drawGammaContrast();
    const float contrast = SettingOfSlider(*value);
    if (!(*current == contrast)) {
      *current = contrast;
      draw::meUpdate();
    }
    *uiGameGetOptionsChanged() = 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82622148, VideoOptions__OnNotifyValueChanged);

// VideoOptions::OnDestroy(this): the options' can do hold released (a jump to uiGameCanDoRelease90).
void VideoOptions__OnDestroy(uiVideoOptions_s* self) {
  uiGameCanDoRelease90();
}
DETIP_NATIVE(sub_82621F90, VideoOptions__OnDestroy);

}  // namespace detip::native::ui
