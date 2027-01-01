// ui_xui_ingame_avatar_meter, native: AvatarMeter, the meter shown over an avatar.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr float kRaisedOffset = -50.0f;
constexpr float kSettledLow = 0.49f;   // 0x3EFAE148
constexpr float kSettledHigh = 0.51f;  // 0x3F028F5C
constexpr uint32_t kTextChars = 2048;

// The kinds of meter: the happiness slider, the watering slider and countdown, a counter, a time left.
constexpr int32_t kKindHappy = 1;
constexpr int32_t kKindWater = 2;
constexpr int32_t kKindCount = 3;
constexpr int32_t kKindTime = 4;

// The player stats the watering meter asks for before it starts its countdown.
constexpr uint32_t kStatWatering = 9032;
constexpr uint32_t kStatWateringDone = 9161;

// The line the character says when the watering countdown runs out.
constexpr uint32_t kCharacterWatering = 383;
constexpr uint32_t kLineWateringDone = 198;

// The species whose counter shows no contents' name.
constexpr int32_t kTagPlainCountA = 173;
constexpr int32_t kTagPlainCountB = 174;

// vtbl_AvatarMeter: the avatar display's table with the meter's init, y offset and update.
const uiAvatarDisplayVtable_s* AvatarMeterVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table = *AvatarDisplay_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarMeter__OnInit(SceneAs<uiAvatarMeter_s>(scene), static_cast<const uiAvatarMeterInit_s*>(params)); };
    table.getYOffset = +[](uiAvatarDisplay_s* display) { return AvatarMeter___MeGetYOffset(reinterpret_cast<uiAvatarMeter_s*>(display)); };
    table.updateDisplay = +[](uiAvatarDisplay_s* display) { AvatarMeter__UpdateDisplay(reinterpret_cast<uiAvatarMeter_s*>(display)); };
  });
}

}  // namespace

// AvatarMeter::CreateInstance(hObj, out): a new avatar meter (scene 1). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarMeter__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarMeter_s>(object, out, 1, AvatarMeterVtable(), [](uiAvatarMeter_s* scene) {
    scene->happyMeter = 0;
    scene->waterMeter = 0;
    scene->textMeter = 0;
  });
}
DETIP_NATIVE(sub_825E0590, AvatarMeter__CreateInstance);

// AvatarMeter::_MeGetYOffset(this): -50 for a counter, else 0.
float AvatarMeter___MeGetYOffset(uiAvatarMeter_s* self) {
  return self->kind == kKindCount ? kRaisedOffset : 0.0f;
}
DETIP_NATIVE(sub_825E09A8, AvatarMeter___MeGetYOffset);

// AvatarMeter::OnInit(this, init): the three meters found, the display set up, then the one of the meter's kind shown
// and kept as the slider with init's range. A watering meter counts a second down when the player has started
// watering but not finished. Ends with the update. Returns 1.
uint32_t AvatarMeter__OnInit(uiAvatarMeter_s* self, const uiAvatarMeterInit_s* init) {
  const uiXuiHandle handle = self->display.scene.scene.handle;
  uiXuiElementGetChildById(handle, u"happyMeter", &self->happyMeter);
  uiXuiElementGetChildById(self->display.scene.scene.handle, u"waterMeter", &self->waterMeter);
  uiXuiElementGetChildById(self->display.scene.scene.handle, u"textMeter", &self->textMeter);
  AvatarDisplay__OnInit(&self->display, &init->display);
  self->value = 0;
  self->display.heightMode = 3;
  const int32_t kind = init->kind;
  self->kind = kind;
  const auto show = [self](uint32_t happy, uint32_t water, uint32_t text) {
    XuiElementSetShow(self->happyMeter, happy);
    XuiElementSetShow(self->waterMeter, water);
    XuiElementSetShow(self->textMeter, text);
  };
  switch (kind) {
    case kKindHappy:
      show(1, 0, 0);
      self->slider = &self->happyMeter;
      break;
    case kKindWater:
      show(0, 1, 0);
      self->slider = &self->waterMeter;
      self->countdown = 0.0f;
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatWatering, player::playerInstGetCurrentPlayer()) != 0) {
        if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatWateringDone, player::playerInstGetCurrentPlayer()) == 0) {
          self->countdown = 1.0f;
        }
      }
      break;
    case kKindCount:
      show(0, 0, 1);
      self->display.heightMode = 3;
      self->display.sideMode = 1;
      self->slider = nullptr;
      break;
    case kKindTime:
      show(0, 0, 1);
      self->slider = nullptr;
      break;
    default:
      break;
  }
  const uiXuiHandle* slider = self->slider;
  if (slider != nullptr) {
    CXuiSlider__SetRange(slider, init->min, init->max);
  }
  self->display.scene.scene.takesFocus = 0;
  reinterpret_cast<const uiAvatarDisplayVtable_s*>(self->display.scene.scene.vtable.get())->updateDisplay(&self->display);
  return 1;
}
DETIP_NATIVE(sub_825E0610, AvatarMeter__OnInit);

// AvatarMeter::UpdateDisplay(this): a happiness meter eases its opacity toward one half by half a step a frame; a
// watering meter counts down and has the character say line 198 when it runs out. Then the meter's value is set.
void AvatarMeter__UpdateDisplay(uiAvatarMeter_s* self) {
  const int32_t kind = self->kind;
  if (kind == kKindWater) {
    const float countdown = self->countdown;
    if (countdown > 0.0f) {
      const float left = countdown - app::appGetDeltaTick();
      self->countdown = left;
      if (!(left > 0.0f)) {
        game::gameEventSendCharacterFromTable(kCharacterWatering, kLineWateringDone, nullptr, nullptr, nullptr, 1);
      }
    }
  } else if (kind == kKindHappy) {
    // The element's opacity. Retail quirk: when the handle has no element object the original reads a frame word it
    // cleared or never wrote; natively that reads as 0.
    void* object = ElementObjectOfClass(self->display.scene.scene.handle, uiXuiElementClass());
    const float opacity = object != nullptr ? uiXuiElementObjectGetOpacity(object) : 0.0f;
    if (opacity < kSettledLow || opacity > kSettledHigh) {
      const float offset = 0.5f - opacity;
      const float step = app::appGetDeltaTick() * 0.5f;
      const float beyond = std::fabs(offset) - step;
      const float move = beyond >= 0.0f ? step : 0.0f;
      const float toward = offset >= 0.0f ? move : -move;
      const float eased = toward + opacity;
      uiXuiElementSetOpacity(self->display.scene.scene.handle, beyond >= 0.0f ? eased : 0.5f);
    }
  }
  AvatarMeter___MeSetMeterValue(self);
}
DETIP_NATIVE(sub_825E0850, AvatarMeter__UpdateDisplay);

// AvatarMeter::_MeSetMeterValue(this): the value from the juice's meter callback (0 without one) goes to the slider; a
// counter shows "count/max" of the juice's meter maximum (with the crate's contents' name, or nothing for a weapon)
// while the avatar can be interacted with, a time meter "N s left", a happiness meter flashes fully opaque when the
// value changes. The value is kept.
void AvatarMeter___MeSetMeterValue(uiAvatarMeter_s* self) {
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(self->display.avatar);
  const pinatajuice::pinatajuiceGetMeterValueFunc callback = pinatajuice::pinatajuiceInstGetGetMeterValue(juice);
  int32_t value = 0;
  if (callback != nullptr) {
    value = static_cast<int32_t>(callback(juice->avatar));
  }
  const uiXuiHandle* slider = self->slider;
  if (slider != nullptr) {
    CXuiSlider__SetValue(slider, value);
  }
  const int32_t kind = self->kind;
  char16_t* buffer = uiTextBuffer();
  if (kind == kKindHappy) {
    if (self->value != value) {
      uiXuiElementSetOpacity(self->display.scene.scene.handle, 1.0f);
    }
  } else if (kind == kKindCount) {
    avatar::avatarInst_s* avatar = self->display.avatar;
    const int32_t maximum = pinatajuice::JuiceOf(avatar)->display.meterMax;
    if (maximum <= 0 || pinataobj::pinataobjGetInteractionPossible(avatar) == 0) {
      uiXuiTextElementSetText(self->textMeter, u"");
    } else {
      avatar::avatarInst_s* crate = self->display.avatar;
      bool plainCount = (entity::CrateOf(crate)->properties & entity::kCratePropertyHostOnly) != 0;
      if (!plainCount) {
        const int32_t species = crate->_pinata.tag;
        plainCount = species == kTagPlainCountA || species == kTagPlainCountB;
      }
      if (plainCount) {
        gl::glStringUnicodePrintf(buffer, kTextChars, u"%d/%d", value, maximum);
      } else {
        const int32_t tag = entity::entityAvatarPinataCrateStorageGetTag(crate, 0);
        if (tag == 1) {
          gl::glStringUnicodePrintf(buffer, kTextChars, u"");
        } else {
          gl::glStringUnicodePrintf(buffer, kTextChars, u"%s %d/%d", pinataobj::pinataobjGetLocName(tag), value, maximum);
        }
      }
      uiXuiTextElementSetText(self->textMeter, buffer);
    }
  } else if (kind == kKindTime) {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"%ds left", value);
    uiXuiTextElementSetText(self->textMeter, buffer);
  }
  self->value = value;
}
DETIP_NATIVE(sub_825E09D0, AvatarMeter___MeSetMeterValue);

}  // namespace detip::native::ui
