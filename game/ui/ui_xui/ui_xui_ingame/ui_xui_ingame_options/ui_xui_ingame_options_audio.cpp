// ui_xui_ingame_options_audio, native: AudioOptions (scene 89), three sliders for the sound effects, music and speech
// volumes, each moved volume given to its audio category and its sample cue played; and the XDK slider helpers
// CXuiSlider::SetAccel and SetStep, which the stage 1 file holds.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_howto.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 89;

// The saved volumes' slots (desc::descAudioVolumesGet).
constexpr uint32_t kVolumeSfx = 0;
constexpr uint32_t kVolumeSpeech = 1;
constexpr uint32_t kVolumeMusic = 2;

// The audio settings' sample cues (audioMainSettings_s.testCues): sound effects, music, speech.
constexpr uint32_t kTestCueSfx = 0;
constexpr uint32_t kTestCueMusic = 1;
constexpr uint32_t kTestCueSpeech = 2;

constexpr const char* kCategorySfx = "Sfx";        // 0x82113F08
constexpr const char* kCategoryMusic = "Music";    // 0x82113F0C
constexpr const char* kCategorySpeech = "Speech";  // 0x82113F14

constexpr int32_t kSliderMin = 0;
constexpr int32_t kSliderMax = 100;
constexpr int32_t kSliderStep = 1;
constexpr int32_t kSliderAccel = 20;

constexpr float kSliderToVolume = 0.01f;  // 0x820E62A4

// The can do counters the options count a visit to (the counter at +0x90 and every hold of the set).
constexpr uint32_t kCanDoOptions = 144 / sizeof(int32_t);

constexpr uint32_t kCueSize = 128;

constexpr uint32_t kNotifyValueChanged = 11;
constexpr uint32_t kMsgCloseRequest = 660;

// A close request (660): its reason (+4, nonzero when it is refused) and the answer (+12).
struct OptionsCloseMsg_s {
  obj::objMsg_s head;
  int32_t reason;     // +4
  uint32_t unknown_08;
  uint32_t answer;    // +12
};

// The slider value of a saved volume: volume * 100, toward zero.
int32_t SliderValue(uint32_t slot) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(desc::descAudioVolumesGet()[slot] * 100.0f));
}

// The volume of a slider value: value * 0.01, held to 0..1 (a NaN stays).
float VolumeOfSlider(int32_t value) {
  const float volume = static_cast<float>(value) * kSliderToVolume;
  if (volume < 0.0f) {
    return 0.0f;
  }
  if (volume > 1.0f) {
    return 1.0f;
  }
  return volume;
}

// A sound unit made for a slider's sample.
scene::sceneSfxUnit_s* NewSfxUnit() {
  auto* unit = static_cast<scene::sceneSfxUnit_s*>(gl::glMemAlloc(sizeof(scene::sceneSfxUnit_s)));
  scene::sceneSfxUnitInit(unit);
  return unit;
}

// vtbl_AudioOptions (0x82156A28): the pinata scene's table with the audio options' message map, init, destroy,
// navigation and message handler.
const uiXuiSceneFuncs_s* AudioOptionsFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = AudioOptions__DispatchMessageMap;
    table.onInit = +[](uiXuiScene_s* scene, void*) { return AudioOptions__OnInit(SceneAs<uiAudioOptions_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { AudioOptions__OnDestroy(SceneAs<AudioOptions_s>(scene)); };
    table.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, uiXuiHandle) { return AudioOptions__OnControlNavigate(SceneAs<uiAudioOptions_s>(scene), target); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AudioOptions__GameMessageHandler(SceneAs<uiAudioOptions_s>(scene), msg); };
  });
}

// The journal how to's stand in reads the same two sound units.
static_assert(offsetof(uiAudioOptions_s, sfxUnitSfx) == offsetof(AudioOptions_s, sfxA) && offsetof(uiAudioOptions_s, sfxUnitSpeech) == offsetof(AudioOptions_s, sfxB));

}  // namespace

// AudioOptions::CreateInstance(handle, out): a new audio options scene (scene 89), sliders and sound units not set up
// yet. kXuiOk, or kXuiOutOfMemory.
int32_t AudioOptions__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAudioOptions_s>(object, out, kSceneId, AudioOptionsFuncs(), [](uiAudioOptions_s* self) {
    self->sliderSfx = 0;
    self->sliderMusic = 0;
    self->sliderSpeech = 0;
    self->sfxUnitSfx = nullptr;
    self->sfxUnitSpeech = nullptr;
  });
}
DETIP_NATIVE(sub_82621550, AudioOptions__CreateInstance);

// AudioOptions::DispatchMessageMap(this, msg): a slider's value changed notify goes to OnNotifyValueChanged, the rest
// to XuiClass_Scene.
int32_t AudioOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kNotifyValueChanged) {
      return static_cast<int32_t>(AudioOptions__OnNotifyValueChanged(static_cast<uiAudioOptions_s*>(self), notify->source, static_cast<const int32_t*>(notify->extra.get()), &msg->handled));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_826215D8, AudioOptions__DispatchMessageMap);

// AudioOptions::OnInit(this): the three sliders found, the labels given their loc text, each slider set to 0..100 in
// steps of 1 with an acceleration of 20 and to its volume, the current can do set's options visit counted, and the two
// sound units made. Returns 1.
uint32_t AudioOptions__OnInit(uiAudioOptions_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"slider_Sfx", &self->sliderSfx);        // 0x82156990
  uiXuiElementGetChildById(handle, u"slider_Music", &self->sliderMusic);    // 0x821569A8
  uiXuiElementGetChildById(handle, u"slider_Speech", &self->sliderSpeech);  // 0x821569C4
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"titleLabel", nullptr);   // 0x82150E9C
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"sfxLabel", nullptr);     // 0x821569E0
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"musicLabel", nullptr);   // 0x821569F4
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"speechLabel", nullptr);  // 0x82156A0C
  CXuiSlider__SetRange(&self->sliderSfx, kSliderMin, kSliderMax);
  CXuiSlider__SetRange(&self->sliderMusic, kSliderMin, kSliderMax);
  CXuiSlider__SetRange(&self->sliderSpeech, kSliderMin, kSliderMax);
  CXuiSlider__SetStep(&self->sliderSfx, kSliderStep);
  CXuiSlider__SetStep(&self->sliderMusic, kSliderStep);
  CXuiSlider__SetStep(&self->sliderSpeech, kSliderStep);
  CXuiSlider__SetAccel(&self->sliderSfx, 0, kSliderAccel);
  CXuiSlider__SetAccel(&self->sliderMusic, 0, kSliderAccel);
  CXuiSlider__SetAccel(&self->sliderSpeech, 0, kSliderAccel);
  CXuiSlider__SetValue(&self->sliderSfx, SliderValue(kVolumeSfx));
  CXuiSlider__SetValue(&self->sliderSpeech, SliderValue(kVolumeSpeech));
  CXuiSlider__SetValue(&self->sliderMusic, SliderValue(kVolumeMusic));
  uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
  const int32_t current = sets->currentSet;
  if (current == 0 || current == 1) {
    uiGameCanDoSet_s& set = sets->sets[current];
    set.counts[kCanDoOptions] += 1;
    set.holdCount += 1;
  }
  self->sfxUnitSfx = NewSfxUnit();
  self->sfxUnitSpeech = NewSfxUnit();
  return 1;
}
DETIP_NATIVE(sub_82621608, AudioOptions__OnInit);

// AudioOptions::GameMessageHandler(this, msg): the pinata scene's handling, then a close request (660) is refused when
// it carries a reason (its answer cleared) and closes the scene otherwise.
void AudioOptions__GameMessageHandler(uiAudioOptions_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
  if (msg->id != kMsgCloseRequest) {
    return;
  }
  auto* close = reinterpret_cast<OptionsCloseMsg_s*>(msg);
  if (close->reason != 0) {
    close->answer = 0;
    return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_826218B8, AudioOptions__GameMessageHandler);

// AudioOptions::OnNotifyValueChanged(this, source, value, handled): while the scene runs, the moved slider's volume is
// stored and given to its audio category, its sample cue copied and the options marked changed, and the sample played
// in the ui's scene when the slider has a sound unit not already playing. Returns 0.
uint32_t AudioOptions__OnNotifyValueChanged(uiAudioOptions_s* self, uiXuiHandle source, const int32_t* value, uint32_t* handled) {
  char cue[kCueSize];
  cue[0] = '\0';
  if (self->scene.scene.state != 0) {
    return 0;
  }
  scene::sceneSfxUnit_s* unit = nullptr;
  uint32_t slot = 0;
  const char* category = nullptr;
  uint32_t testCue = 0;
  if (source == self->sliderSfx) {
    slot = kVolumeSfx;
    category = kCategorySfx;
    testCue = kTestCueSfx;
  } else if (source == self->sliderMusic) {
    slot = kVolumeMusic;
    category = kCategoryMusic;
    testCue = kTestCueMusic;
  } else if (source == self->sliderSpeech) {
    slot = kVolumeSpeech;
    category = kCategorySpeech;
    testCue = kTestCueSpeech;
  }
  if (category != nullptr) {
    const float level = VolumeOfSlider(*value);
    desc::descAudioVolumesGet()[slot] = level;
    audio::audioCategorySetVolume(category, level, 0.0f);
    // strncpy_s(cue, 128, name, 127): at most 127 characters, always ended.
    const char* name = audio::audioMainSettings()->testCues[testCue].c_str();
    const size_t length = strnlen(name, kCueSize - 1);
    std::memcpy(cue, name, length);
    cue[length] = '\0';
    if (category == kCategorySfx) {
      unit = self->sfxUnitSfx;
    } else if (category == kCategorySpeech) {
      unit = self->sfxUnitSpeech;
    }
    *uiGameGetOptionsChanged() = 1;
  }
  if (cue[0] == '\0' || unit == nullptr) {
    return 0;
  }
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  if (scene::sceneSfxUnitIsActiveOrPending(&scene->sfx, unit) != 0) {
    return 0;
  }
  app::appScene_s* playScene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  scene::sceneSfxUnitRequestPlay(&playScene->sfx, unit, 0, nullptr, cue, 0, nullptr, 1.0f);
  return 0;
}
DETIP_NATIVE(sub_82621920, AudioOptions__OnNotifyValueChanged);

// AudioOptions::OnControlNavigate(this, navigate): the short down sound played in the ui's scene. Returns navigate.
uiXuiHandle AudioOptions__OnControlNavigate(uiAudioOptions_s* self, uiXuiHandle navigate) {
  uiSystemPinataPlayShortDownSfx(XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system));
  return navigate;
}
DETIP_NATIVE(sub_82621B88, AudioOptions__OnControlNavigate);

// CXuiSlider::SetAccel(slider, unused, accel): the slider's acceleration set and its acceleration delay cleared (the
// second argument is never read). kXuiOk, or kXuiNoElement without a slider.
int32_t CXuiSlider__SetAccel(const uiXuiHandle* slider, int32_t unused, int32_t accel) {
  void* object = ElementObjectOfClass(*slider, uiXuiSliderClass());
  if (object == nullptr) {
    return kXuiNoElement;
  }
  uiXuiSliderElementSetAccelFields(object, 0, accel);
  return kXuiOk;
}
DETIP_NATIVE(sub_82621BC8, CXuiSlider__SetAccel);

// CXuiSlider::SetStep(slider, step): the slider's step set to 1 (every caller asks for 1, which the compiler folded
// in; the argument is never read). kXuiOk, or kXuiNoElement without a slider.
int32_t CXuiSlider__SetStep(const uiXuiHandle* slider, int32_t step) {
  void* object = ElementObjectOfClass(*slider, uiXuiSliderClass());
  if (object == nullptr) {
    return kXuiNoElement;
  }
  uiXuiSliderElementSetStepField(object, kSliderStep);
  return kXuiOk;
}
DETIP_NATIVE(sub_82621C58, CXuiSlider__SetStep);

}  // namespace detip::native::ui
