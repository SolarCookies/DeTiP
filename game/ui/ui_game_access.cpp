// ui_game_access, native: words of the ui game's and the ui system's statics that more than one module reads, each
// module under the name its pending header declares, over one piece of storage (the link stubs gave every name a block
// of its own, so what one module wrote the next never saw). They are not stage 1 functions, so none is marked.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_game_state_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiSystemPinataGuideSfx_s;   // the avatar the guide speaks through
struct uiSystemPinataGuideText_s;  // the guide text's scene, speaker and alert

namespace {

constexpr int32_t kNoClass = 46;  // no class on offer

// The shop's special offer (0x83DBDC94 and 0x82BD43C4): the tag on offer (1 for all), its rate, the class rate and the
// class on offer. Nothing is on offer until a vision card says so.
struct ShopOffer {
  int32_t tag = 0;
  float rate = 1.0f;
  float classRate = 1.0f;
  int32_t classOnOffer = kNoClass;
};
ShopOffer g_shopOffer;

uiPauseMenuFlags_s g_pauseMenuFlags = {};

// The alerts' subject line delays (0x83D1F944): how long a subject shows while more wait, and how long it shows.
float g_subjectLineDelays[2] = {};

// The wedges a level of the experience bar takes (0x83D1FB40).
uint32_t g_experienceBarWedges = 0;

// The default speech bubble settings (0x83D2167C, 16 bytes), from speechbubbleParams.
alignas(float) uint8_t g_speechBubbleParams[16] = {};

// The pads' huds (from 0x83E9A1BC, one ever pushed) and their count (0x83E9A1C0).
constexpr uint32_t kPadHuds = 4;
Ptr<uiXuiScene_s> g_padHuds[kPadHuds];
uint8_t g_padHudCount = 0;

// The ui system's words past its struct: the cursor a new bag belongs to (+480), how the credits ended (+20772), the
// saving screen's close request (+19116) and the splash screens' without a back button (+20780).
Ptr<cursor::cursorInst_s> g_bagCursor;
uint32_t g_creditsExit = 0;
int32_t g_savingCloseRequest = 0;
int32_t g_splashNoInput = 0;

// The last bag item chosen in each bag shop, by the shop less 39 (shops 39 to 45; the words at 0x83DBD6A4): the bag
// display's selection writes it and a new bag of the shop puts that item first.
constexpr uint32_t kBagShops = 7;
int32_t g_lastBagItems[kBagShops] = {};

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The text buffers (ui_xui_class.cpp's)
// ---------------------------------------------------------------------------------------------------------------------

char16_t* uiGetTextBuffer() {
  return uiTextBuffer();
}

char16_t* uiGetSharedTextBuffer() {
  return uiTextBuffer();
}

char16_t* uiGetAlertNameBuffer() {
  return uiTextBuffer();
}

char* uiGetNarrowTextBuffer() {
  return uiNameBuffer();
}

// ---------------------------------------------------------------------------------------------------------------------
// The shop's offer
// ---------------------------------------------------------------------------------------------------------------------

int32_t* uiGameShopGetOfferTag() {
  return &g_shopOffer.tag;
}

float* uiGameShopGetOfferRate() {
  return &g_shopOffer.rate;
}

float* uiGameShopGetOfferClassRate() {
  return &g_shopOffer.classRate;
}

int32_t* uiGameShopGetOfferClass() {
  return &g_shopOffer.classOnOffer;
}

int32_t uiGameShopGetTagOnOffer() {
  return g_shopOffer.tag;
}

float uiGameShopGetDiscountRate() {
  return g_shopOffer.rate;
}

float uiGameShopGetClassDiscountRate() {
  return g_shopOffer.classRate;
}

int32_t uiGameShopGetDiscountClass() {
  return g_shopOffer.classOnOffer;
}

// ---------------------------------------------------------------------------------------------------------------------
// The menus' and the bars' words
// ---------------------------------------------------------------------------------------------------------------------

uiPauseMenuFlags_s* uiGameGetPauseMenuFlags() {
  return &g_pauseMenuFlags;
}

int32_t* uiGameGetOptionsChanged() {
  return &g_pauseMenuFlags.optionsChanged;
}

int32_t* uiGameGetCrateHeldAbility() {
  return &g_pauseMenuFlags.optionsChanged;
}

float* uiGetSubjectLineDelaysToFill() {
  return g_subjectLineDelays;
}

const float* uiGetSubjectLineDelays() {
  return g_subjectLineDelays;
}

uint32_t* uiGetExperienceBarWedgesPerLevel() {
  return &g_experienceBarWedges;
}

uint32_t uiGameGetExperienceBarWedgesPerLevel() {
  return g_experienceBarWedges;
}

uint8_t* uiGetSpeechBubbleDefaultParams() {
  return g_speechBubbleParams;
}

uint8_t uiGamePadHudGetCount() {
  return g_padHudCount;
}

void uiGamePadHudSetCount(uint8_t count) {
  g_padHudCount = count;
}

uiXuiScene_s* uiGamePadHudGet(uint32_t pad) {
  return pad < kPadHuds ? g_padHuds[pad].get() : nullptr;
}

void uiGamePadHudSet(uint32_t pad, uiXuiScene_s* hud) {
  if (pad < kPadHuds) {
    g_padHuds[pad] = hud;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The ui system's words
// ---------------------------------------------------------------------------------------------------------------------

cursor::cursorInst_s* uiSystemInstGetBagCursor() {
  return g_bagCursor;
}

void uiSystemInstSetBagCursor(cursor::cursorInst_s* cursor) {
  g_bagCursor = cursor;
}

int32_t* uiGameGetLastBagItem(uint32_t index) {
  return &g_lastBagItems[index];
}

void uiSystemInstSetCreditsExit(uint32_t how) {
  g_creditsExit = how;
}

int32_t& uiSystemInstSavingCloseRequest() {
  return g_savingCloseRequest;
}

int32_t uiSystemInstGetSplashNoInput() {
  return g_splashNoInput;
}

// The pinata ui system's state (ui_system_types.h): the guide's alerts, its tune and the button press effect.
ds::dsList2_s* uiSystemPinataGetGuideAlerts() {
  return &uiSystemPinataGetState()->guideAlerts;
}

uint32_t* uiSystemPinataGetTuneScene() {
  return &uiSystemPinataGetState()->guideTune;
}

scene::sceneSfxUnit_s* uiSystemPinataGetTuneUnit() {
  return &uiSystemPinataGetState()->guideSfx;
}

const char* uiSystemPinataGetTuneCue(uint32_t on) {
  const uiSystemPinataState_s* const state = uiSystemPinataGetState();
  return on != 0 ? state->guideIntroCue : state->guideLineCue;
}

float uiSystemPinataGetTuneVolume() {
  return uiSystemPinataGetState()->guideVolume;
}

float* uiSystemPinataGetTuneFade() {
  return &uiSystemPinataGetState()->guideTimer;
}

float uiSystemPinataGetTuneFadeStart() {
  return uiSystemPinataGetState()->guideInterval;
}

float uiSystemPinataGetPressEffectLength() {
  return uiSystemPinataGetState()->guideParam2;
}

const float* uiSystemPinataGetPressEffectOpacityKeys() {
  return uiSystemPinataGetState()->pressEffectOpacityKeys;
}

const float* uiSystemPinataGetPressEffectScaleKeys() {
  return uiSystemPinataGetState()->pressEffectScaleKeys;
}

// The avatar the guide speaks through (+196) as the journal names it, and the guide text's three words (+556).
uiSystemPinataGuideSfx_s** uiSystemPinataGetGuideSfx() {
  return reinterpret_cast<uiSystemPinataGuideSfx_s**>(&uiSystemPinataGetState()->guideSpeaking);
}

app::appScene_s* uiSystemPinataGuideSfxGetScene(const uiSystemPinataGuideSfx_s* guide) {
  return reinterpret_cast<const avatar::avatarInst_s*>(guide)->scene;
}

uiSystemPinataGuideText_s* uiSystemPinataGetGuideText() {
  return reinterpret_cast<uiSystemPinataGuideText_s*>(&uiSystemPinataGetState()->guideTextScene);
}

// The sound channel the speaker's lines play on (the avatar's +1564).
scene::sceneSfxUnit_s* uiSystemPinataGuideSfxGetUnit(uiSystemPinataGuideSfx_s* guide) {
  constexpr uint32_t kSpeechChannel = 7;
  return &reinterpret_cast<avatar::avatarInst_s*>(guide)->_sfx.channelData[kSpeechChannel].sfxUnit;
}

}  // namespace detip::native::ui
