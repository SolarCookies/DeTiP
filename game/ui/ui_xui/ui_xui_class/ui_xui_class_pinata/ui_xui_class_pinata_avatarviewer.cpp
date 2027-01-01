// ui_xui_class_pinata_avatarviewer, native: XuiClassPinataAvatarViewer_c, the control that shows a pinata avatar in a
// scene (the journal's and the shop's avatar viewport): its message map, construction and destruction, the avatar it
// is asked to view, its animation, colour cycle, input, framing and display overrides, its avatar creation, and the XDK
// helpers the link placed beside it. Its init and destructor (the render target and its brush) were never decompiled
// in stage 1 and are converted from the IDB here; its tick is ui_xui_class_pinata_avatarviewer_ida.cpp.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/anim/anim.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_colourcycle.h"
#include "game/entity/entity_body_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/render/render_device.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

namespace fpu = ml::fpu;

using avatar::avatarInst_s;

constexpr uint32_t kXmSetSourceText = 2016;  // XM_SET_SOURCE_TEXT

constexpr int32_t kTagClassBase = 36;        // a tag of this class shows its base tag
constexpr int32_t kBaseTagOffset = 589;
constexpr int32_t kTagClassNone = 46;
constexpr int32_t kTagClassLast = 44;
constexpr int32_t kTagKindActor = 1;
constexpr int32_t kTagKindAvatar = 3;
constexpr int32_t kTagBird = 385;            // flies instead of standing
constexpr int32_t kTagChameleon = 69;        // cycles its colours
constexpr int32_t kTagFertiliser = 2151;
constexpr int32_t kTagSweetieFirst = 1441;   // the disco paving, whose colours come from the table below
constexpr int32_t kTagSweetieLast = 1446;
constexpr int32_t kTagProduceFirst = 723;    // the produce with a colour texture, to 725
constexpr int32_t kTagProduceLast = 725;
constexpr int32_t kTagSwitchAfter = 1133;    // tags 1134 to 1153 turn model switch 17 off
constexpr int32_t kTagSwitchBefore = 1154;
constexpr uint32_t kSwitchState = 17;
constexpr int32_t kClassAccessory = 4;
constexpr int32_t kClassPlant = 5;
constexpr int32_t kClassTree = 6;
constexpr int32_t kClassBag = 38;
constexpr int32_t kClassBigger = 18;         // drawn without the three quarter scale, as the accessories
constexpr int32_t kNoTag = 1;                // the tag a killed avatar leaves
constexpr int32_t kNoAnim = -1;
constexpr uint32_t kStatPlantFirst = 14;     // the auto player stats a plant needs (14 to 16), a tree's are 4 later
constexpr uint32_t kStatTreeOffset = 4;
constexpr uint32_t kJournalGrowing = 2;
constexpr uint32_t kJournalCycling = 3;
constexpr uint32_t kSpawnFlags = 3;
constexpr int32_t kBudgetExceptionNone = 46;
constexpr uint32_t kPadManagerPlayer = 1;    // the pad manager whose top pad the viewer reads
constexpr uint32_t kButtonPrevious = 0x100;
constexpr uint32_t kButtonNext = 0x200;
constexpr uint32_t kPlayModeOnce = 1;
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kBufferAlign = 8;         // the offscreen rectangle's sides are rounded up to this
constexpr uint32_t kTextureAlign = 32;       // and the render target's to this
constexpr uint32_t kTargetFormat = 0x18280186u;   // D3DFMT_A8R8G8B8, the render target's format
constexpr uint32_t kTargetType = 3;               // a texture
constexpr uint32_t kLabelSize = 32;          // what sprintf_s is told the label buffer holds

constexpr float kOneThirtieth = std::bit_cast<float>(0x3D088889u);   // 0x821612F4
constexpr float kExtentScale = std::bit_cast<float>(0x3F8CCCCDu);    // 0x8212E10C: 1.1
constexpr float kNonActorScale = 0.75f;                              // 0x8212BF74
constexpr float kAccessoryScale = std::bit_cast<float>(0x3FB33333u); // 0x8212D028: 1.4
constexpr float kStickTurn = std::bit_cast<float>(0xBD4CCCCDu);      // 0x82161888: -0.05
constexpr float kIdleTurn = std::bit_cast<float>(0x3C75C28Fu);       // 0x82161BAC: 0.015
constexpr float kExtentsTime = 250.0f;                               // 0x82161734, which supportAnimGetMinMaxExtents ignores
constexpr float kTrim = std::bit_cast<float>(0x3DB851ECu);           // 0x82161CDC: 0.09
constexpr float kReferenceWidth = 368.0f;                            // 0x82161C88
constexpr float kPerReferenceWidth = std::bit_cast<float>(0x3B321643u);   // 0x82161C84: 1 / 368
constexpr float kReferenceHeight = 333.0f;                           // 0x82161C80
constexpr float kPerReferenceHeight = std::bit_cast<float>(0x3B44CE08u);  // 0x82161C7C: 1 / 333
constexpr float kConsoleWidth = 1280.0f;                             // the console's output viewport, always this size
constexpr float kConsoleHeight = 720.0f;

// The labels of the animations (0x8212D034 and on), and their empty suffix (0x820A0E08).
constexpr const char* kLabelRest = "rest";
constexpr const char* kLabelStand = "stand";
constexpr const char* kLabelFly = "fly";
constexpr const char* kLabelFertStand = "fertstand";
constexpr const char* kLabelBagStand = "bagstand";
constexpr const char* kLabelWobble = "wobble";
constexpr const char* kLabelDefault = "default";
constexpr const char* kLabelActive = "active";
constexpr const char* kLabelOn = "on";
constexpr const char* kAnimSuffix = "";

// The kind of avatar each tag class is (ClassTypes, 0x820D36F0, constant data): 1 an actor, 2 a cursor's, 3 an avatar.
constexpr int32_t kTagKinds[kTagClassLast + 1] = {1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3};

// The disco paving's colours as the viewer shows them (0x82BD67C8, constant data), by the slab's colour index plus its
// tag's place from 1441.
constexpr uint32_t kSweetieColours[12] = {0x2D3CFFFFu, 0xFF1400FFu, 0x14FF14FFu, 0xFFFF0AFFu, 0xFFFFFFFFu, 0xFF3CFFFFu, 0x05FFFFFFu, 0xFF8C14FFu, 0xAAFF46FFu, 0xFFB464FFu, 0x8CC8FFFFu, 0x6419FFFFu};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(cam::camMainWorkspace_s, outputViewport) + offsetof(cam::camViewport_s, w) == 544);
#endif

// The kind of a tag class, 0 for one the table does not have.
int32_t TagKind(int32_t tagClass) {
  return tagClass >= 0 && tagClass <= kTagClassLast ? kTagKinds[tagClass] : 0;
}

// An integer as the generated code turns it into a float: through a 64 bit integer and a rounding to single.
float ToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// A random animation from 1 to count (through the original's float steps), 0 for a count of 0.
int32_t RandomAnim(int32_t count) {
  float value = 0.0f;
  if (count != 0) {
    const float countF = ToFloat(count);
    const float unit = ml::RandomUnit();
    const int32_t scaled = static_cast<int32_t>(unit * countF);
    value = ToFloat(static_cast<int32_t>(static_cast<uint32_t>(scaled) + 1u));
  }
  return fpu::ConvertToInt32TowardZero(static_cast<double>(value));
}

// A current display value moved towards its wanted value by its rate (a step a console frame) over `frames` console
// frames, stopping on it.
void StepTowards(float* current, float target, float rate, float frames) {
  const float value = *current;
  if (value == target) {
    return;
  }
  const float step = rate * frames;
  float next = value + step;
  if (step > 0.0f) {
    next = std::min(next, target);
  } else if (next < target) {
    next = target;
  }
  *current = next;
}

// A side of the output viewport, as meUpdateOutputViewport leaves it: its width or its height.
int32_t ViewportWidth() {
  cam::meUpdateOutputViewport();
  return cam::camMainGetWorkspace()->outputViewport.w;
}

int32_t ViewportHeight() {
  cam::meUpdateOutputViewport();
  return cam::camMainGetWorkspace()->outputViewport.h;
}

// A fixed place across or down the output viewport as the original's data and code give it, a share of the console's
// 1280 by 720, made the share of this output viewport that is as many pixels from the edge. The viewer's buffer keeps
// its size in canvas units whatever the resolution, so without this an avatar slides out of it as the resolution grows.
float ShareAcross(float consoleShare) {
  return consoleShare * kConsoleWidth / ToFloat(ViewportWidth());
}

float ShareDown(float consoleShare) {
  return consoleShare * kConsoleHeight / ToFloat(ViewportHeight());
}

// The body of the viewer's avatar (an actor's).
actor::actorBodyInst_s* AvatarBody(const uiXuiAvatarViewer_s* self) {
  return actor::ActorOf(self->avatar.get())->body;
}

// The stats of the tag the viewer shows, null without them.
const stats::statsCommon_s* ViewerStats(const uiXuiAvatarViewer_s* self) {
  const stats::statsManagerUnit_s* unit = self->stats;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The avatar viewer overrides of the avatar's stats.
static_assert(sizeof(uiXuiAvatarViewerOverrides_s) == sizeof(stats::statsCommonAvatarViewer_s));
const uiXuiAvatarViewerOverrides_s* ViewerOverrides(const uiXuiAvatarViewer_s* self) {
  return reinterpret_cast<const uiXuiAvatarViewerOverrides_s*>(stats::statsCommonAvatarViewerGetAvatarViewerStats(self->avatar, self->tag));
}

// The do nothing slots of the viewer's table: nullsub_1 and ReturnOne.
void NullViewer(uiXuiAvatarViewer_s*) {}
void NullViewerWord(uiXuiAvatarViewer_s*, uint32_t) {}
int32_t OneViewer(uiXuiAvatarViewer_s*) {
  return 1;
}

}  // namespace

// XuiClassPinataAvatarViewer_c::DispatchMessageMap(this, msg): init and the tick handled with the message's data and
// handled flag, the source image asked for (answered with the render target's brush at the block's +20), a focus change
// (message 12, its word) passed to the class's slot +0x0C. Returns what the handler returns, else 0.
int32_t XuiClassPinataAvatarViewer_c__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiAvatarViewer_s* self = static_cast<uiXuiAvatarViewer_s*>(instance);
  const uint32_t id = msg->id;
  if (id == kXmInit) {
    return XuiClassPinataAvatarViewer_c___MeOnInit(self, msg->data.get(), &msg->handled);
  }
  if (id == kXmGetSourceImage) {
    static_cast<uiXuiSourceData_s*>(msg->data.get())->brush = self->brush;
    msg->handled = 1;
    return 0;
  }
  if (id == kXmSetFocus) {
    self->vtable->onSetFocus(self, *static_cast<const uint32_t*>(msg->data.get()));
    return 0;
  }
  if (id == kXuiGameTick) {
    return XuiClassPinataAvatarViewer_c___MeOnGhouliesTick(self, msg, &msg->handled);
  }
  return 0;
}
DETIP_NATIVE(sub_825B72B0, XuiClassPinataAvatarViewer_c__DispatchMessageMap);

// XuiClassPinataAvatarViewer_c::scalar_deleting_dtor(this, flags): destroyed, and freed when bit 0 of flags is set.
// Returns this.
void* XuiClassPinataAvatarViewer_c__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiAvatarViewer_s* self = static_cast<uiXuiAvatarViewer_s*>(instance);
  XuiClassPinataAvatarViewer_c__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825B74F0, XuiClassPinataAvatarViewer_c__scalar_deleting_dtor);

// XuiClassPinataAvatarViewer_c::ViewPinataObject(this, tag, subTag, callback, user): the viewer set to show a tag (a
// class 36 tag shows its base tag, whose class it keeps): the current avatar killed, the tag's stats bundles loaded and
// the avatar wanted, the callback told once it is made. Returns 1.
uint32_t XuiClassPinataAvatarViewer_c__ViewPinataObject(uiXuiAvatarViewer_s* self, int32_t tag, int32_t subTag, uiXuiAvatarViewerCreatedFunc callback, void* user) {
  self->created = callback;
  self->createdUser = user;
  if (self->avatar != nullptr) {
    XuiClassPinataAvatarViewer_c___MeKillAvatar(self);
  }
  self->subTag = subTag;
  if (support::supportPinataTagClassify(tag) == kTagClassBase) {
    const int32_t baseTag = tag - kBaseTagOffset;
    self->tag = baseTag;
    self->baseClass = support::supportPinataTagClassify(baseTag);
  } else {
    self->tag = tag;
  }
  char name[kAidTextSize];
  uint8_t aid[stats::kAidSize];
  stats::statsCommonGetStatsAidFromTag(self->tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &self->bundle.unit, 0, 0);
  self->wantAvatar = 1;
  return 1;
}
DETIP_NATIVE(sub_825B8CE0, XuiClassPinataAvatarViewer_c__ViewPinataObject);

// XuiMessageSetSourceText(msg, data, iItem, iData, bItemData, szText): the XDK inline of XM_SET_SOURCE_TEXT: the message
// with its 40 bytes of data, the text kept and the item words cleared. Named after its address natively, as the html
// text's file has another copy of it.
void XuiMessageSetSourceText_825BA1D0(uiXuiMessage_s* msg, uiXuiSourceTextData_s* data, [[maybe_unused]] uint32_t item, [[maybe_unused]] uint32_t index, [[maybe_unused]] uint32_t isItemData, const void* text) {
  uiXuiMessageInit(msg, kXmSetSourceText);
  uiXuiMessageExtra(msg, data, static_cast<uint32_t>(sizeof(uiXuiSourceTextData_s)));
  data->text = text;
  data->item = 0;
  data->index = 0;
  data->isItemData = 0;
}
DETIP_NATIVE(sub_825BA1D0, XuiMessageSetSourceText_825BA1D0);

// The CXuiElement wrapper the link placed here (IDA: CXuiControl::SetText)(element, xform): the full transform of the
// element of the handle at `element` (CXuiElement::GetFullXForm). kXuiNoElement when the handle is not an element.
int32_t CXuiControl__SetText(const uiXuiHandle* element, ml::mlMtx44* xform) {
  const uiXuiHandle handle = *element;
  if (handle == 0) {
    return kXuiNoElement;
  }
  const uiXuiClass_s* elementClass = uiXuiElementClass();
  if (elementClass == nullptr) {
    return kXuiNoElement;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, elementClass);
  if (cast == 0) {
    return kXuiNoElement;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return kXuiNoElement;
  }
  uiXuiElementGetFullXForm(cast, xform);
  return kXuiOk;
}
DETIP_NATIVE(sub_825BA230, CXuiControl__SetText);

// XuiClassPinataAvatarViewer_c::XuiClassPinataAvatarViewer_c(this): no avatar, no animations, lighting on, the
// display values at rest (scale 8, the default rotation tilted) and the load unit and journal cleared. Returns this.
uiXuiAvatarViewer_s* XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c(uiXuiAvatarViewer_s* self) {
  self->handle = 0;
  self->vtable = XuiClassPinataAvatarViewer_cGetFuncs();
  self->enableLighting = 1;
  self->system = uiSystemInstGetXuiSystem();
  gl::glMemClear1(&self->bundle, 0, static_cast<uint32_t>(sizeof(self->bundle)));
  self->wantAvatar = 0;
  self->created = nullptr;
  self->createdUser = nullptr;
  self->sceneAvatar = nullptr;
  self->brush = 0;
  self->avatar = nullptr;
  self->stats = nullptr;
  gl::glMemClear1(&self->journal, 0, static_cast<uint32_t>(sizeof(self->journal)));
  self->catalystInfo = nullptr;
  self->playingRest = 0;
  self->unlocked = 1;
  self->standAnimCount = kNoAnim;
  self->restAnimCount = kNoAnim;
  self->currentScale = 1.0f;
  self->restAnim = kNoAnim;
  self->standAnim = kNoAnim;
  self->animTicker = 0.0f;
  self->colourDisplacement = -1;
  self->renderTarget = render::TextureId{};
  self->bufferWidth = 0;
  self->bufferHeight = 0;
  self->currentRotation = {};
  self->offsetCorrectionUsed = {};
  self->current = {};
  self->scaleRate = std::bit_cast<float>(0x3E567750u);  // 0x821616B0
  self->wantedScale = 8.0f;                             // 0x82152408
  self->wantedRotation = {};
  self->offsetCorrectionGiven = {};
  self->wanted = {};
  self->unknown_110 = std::bit_cast<float>(0x3D567750u);          // 0x821616AC
  self->defaultRotation.x = std::bit_cast<float>(0xBDB2B8C3u);    // 0x821616A8
  self->defaultRotation.y = std::bit_cast<float>(0x3EDF66F3u);    // 0x821616A4
  self->defaultRotation.z = 0.0f;
  self->autoRotation = {};
  self->autoRotate = 0;
  self->offsetCorrectionX = std::bit_cast<float>(0x3CF837B5u);    // 0x821616A0
  self->offsetCorrectionY = 0.0f;
  self->timeSinceInput = 0.0f;
  self->resetDuration = 8.0f;
  return self;
}
DETIP_NATIVE(sub_825B7378, XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c);

namespace {

// A side in canvas units as the whole number of pixels it covers, rounded up to a multiple of `align`.
int32_t RoundUpSide(float side, uint32_t align) {
  const auto pixels = static_cast<int32_t>(side);
  const int32_t remainder = pixels & static_cast<int32_t>(align - 1);
  return remainder != 0 ? pixels + (static_cast<int32_t>(align) - remainder) : pixels;
}

}  // namespace

// XuiClassPinataAvatarViewer_c::_MeOnInit(this, data, handled) (0x825B75E0): the render target the avatar is drawn into
// made the size the element covers on screen (its bounds by its full transform's scale; the rectangle drawn rounded up
// to 8 pixels a side, the texture to 32), the avatar's centre placed in the middle of that rectangle (the offset
// correction, as a share of the output viewport, moved by the stats' own correction), the control's text cleared and
// the target's brush made the control's image. The original also cleared the new texture through a lock; a render
// texture starts cleared. Always 0.
int32_t XuiClassPinataAvatarViewer_c___MeOnInit(uiXuiAvatarViewer_s* self, [[maybe_unused]] void* data, [[maybe_unused]] uint32_t* handled) {
  ml::mlMtx44 xform;
  CXuiControl__SetText(&self->handle, &xform);
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(self->handle, &width, &height);
  const float screenWidth = xform.m[0][0] * width;
  const float screenHeight = xform.m[1][1] * height;
  self->offsetCorrectionUsed.y = (screenHeight * 0.5f) / ToFloat(ViewportHeight());
  self->offsetCorrectionUsed.x = (screenWidth * 0.5f) / ToFloat(ViewportWidth());
  self->offsetCorrectionUsed.x += (screenWidth / ToFloat(ViewportWidth())) * self->offsetCorrectionX;
  self->offsetCorrectionUsed.y += (screenHeight / ToFloat(ViewportHeight())) * self->offsetCorrectionY;
  self->offsetCorrectionGiven = self->offsetCorrectionUsed;
  self->bufferWidth = static_cast<uint32_t>(RoundUpSide(screenWidth, kBufferAlign));
  self->bufferHeight = static_cast<uint32_t>(RoundUpSide(screenHeight, kBufferAlign));
  self->rect[0] = 0;
  self->rect[1] = 0;
  self->rect[2] = static_cast<int32_t>(self->bufferWidth);
  self->rect[3] = static_cast<int32_t>(self->bufferHeight);
  const auto textureWidth = static_cast<uint32_t>(RoundUpSide(screenWidth, kTextureAlign));
  const auto textureHeight = static_cast<uint32_t>(RoundUpSide(screenHeight, kTextureAlign));
  self->renderTarget = render::CreateGameTexture(textureWidth, textureHeight, 1, 1, 0, kTargetFormat, 0, kTargetType);
  uiSetText(self->handle, u"");
  uiXuiAttachTextureBrush(self->renderTarget, &self->brush);
  XuiControlSetImageBrush(self->handle, self->brush);
  return 0;
}
DETIP_NATIVE(sub_825B75E0, XuiClassPinataAvatarViewer_c___MeOnInit);

// XuiClassPinataAvatarViewer_c::dtor(this) (0x825B7548): the avatar killed, the scene avatar taken out of its scene
// (unless it is being deleted), the render target released and the brush let go.
void XuiClassPinataAvatarViewer_c__dtor(uiXuiAvatarViewer_s* self) {
  self->vtable = XuiClassPinataAvatarViewer_cGetFuncs();
  if (self->avatar != nullptr) {
    XuiClassPinataAvatarViewer_c___MeKillAvatar(self);
  }
  avatarInst_s* sceneAvatar = self->sceneAvatar;
  if (sceneAvatar != nullptr) {
    if (sceneAvatar->deleteListNode.prevPtr == nullptr) {
      scene::meRecursiveRemove(sceneAvatar->tickTreeNode.childPtr, sceneAvatar);
      scene::meRemoveInst(sceneAvatar);
    }
    self->sceneAvatar = nullptr;
  }
  render::Release(self->renderTarget);
  self->renderTarget = render::TextureId{};
  if (self->brush != 0) {
    uiXuiDestroyBrush(self->brush);
  }
}
DETIP_NATIVE(sub_825B7548, XuiClassPinataAvatarViewer_c__dtor);

// XuiClassPinataAvatarViewer_c::_MeKillAvatar(this): the avatar taken out of its scene (a plant's or tree's journal
// lists and catalyst unit freed and the avatar removed unless it is being deleted; a chameleon's colour cycle cleared),
// the stats unit and bundles let go and the tag back to none. The animation counts are reset either way. The original
// destroys the journal's lists and lets the stats unit go without checking them; natively missing ones are left alone.
void XuiClassPinataAvatarViewer_c___MeKillAvatar(uiXuiAvatarViewer_s* self) {
  avatarInst_s* avatar = self->avatar;
  if (avatar != nullptr) {
    const int32_t kind = self->baseClass;
    if (kind == kClassPlant || kind == kClassTree) {
      support::supportPinataBifJournalData_s* journal = &self->journal;
      for (ds::dsList2_s* list : {journal->catalysts.get(), journal->defaults.get()}) {
        if (list != nullptr) {
          ds::dsList2Destruct(list);
          gl::glMemFree(list);
        }
      }
      journal->catalysts = nullptr;
      journal->defaults = nullptr;
      if (avatar->deleteListNode.prevPtr == nullptr) {
        scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
        scene::meRemoveInst(avatar);
      }
      const void* info = self->catalystInfo;
      if (info != nullptr) {
        asset::assetManCloseUnitX(asset::meFindUnitByData(info));
        self->catalystInfo = nullptr;
      }
      gl::glMemClear1(journal, 0, static_cast<uint32_t>(sizeof(*journal)));
    } else {
      if (self->tag == kTagChameleon) {
        entity::entityBodyPinataAnimalColourCycleClear(&self->colourCycle, avatar);
      }
      scene::sceneAvatarRemoveInstX(self->avatar);
    }
    stats::statsManagerUnit_s* unit = self->stats;
    self->avatar = nullptr;
    // statsManagerClose, inlined.
    if (unit != nullptr) {
      --unit->refCount;
    }
    self->stats = nullptr;
    self->tag = kNoTag;
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&self->bundle.unit);
    gl::glMemClear1(&self->bundle, 0, static_cast<uint32_t>(sizeof(self->bundle)));
  }
  self->restAnimCount = kNoAnim;
  self->standAnimCount = kNoAnim;
  self->restAnim = kNoAnim;
  self->standAnim = kNoAnim;
}
DETIP_NATIVE(sub_825B8148, XuiClassPinataAvatarViewer_c___MeKillAvatar);

// XuiClassPinataAvatarViewer_c::_MeApplyCurrentAnimToAvatar(this): the current rest or stand animation (a bird's fly,
// a bag's or the fertiliser's stand) set on the avatar, its drawing parameters and overrides taken again, the steps
// towards them set for 30 ticks and the time to the next animation drawn from 2 to 6 seconds. Returns whether the
// animation was set.
uint32_t XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(uiXuiAvatarViewer_s* self) {
  const int32_t tagClass = self->baseClass;
  if (tagClass == kTagClassNone) {
    return 0;
  }
  const int32_t kind = TagKind(tagClass);
  char* label = uiNameBuffer();
  bool set;
  if (kind == kTagKindActor) {
    label[0] = 0;
    const int32_t tag = self->tag;
    actor::actorBodyInst_s* body = AvatarBody(self);
    const char* name;
    int32_t number;
    if (tag == kTagBird) {
      name = kLabelFly;
      number = self->standAnim;
    } else if (self->baseClass == kClassBag) {
      number = self->standAnim;
      name = tag == kTagFertiliser ? kLabelFertStand : kLabelBagStand;
    } else if (self->playingRest != 0) {
      number = self->restAnim;
      name = kLabelRest;
    } else {
      name = kLabelStand;
      number = self->standAnim;
    }
    avatar::avatarAnimTableGetLabel(name, number, kAnimSuffix, label);
    set = actor::actorBodyAnimSetAnimSafe(body, label) != nullptr;
  } else if (kind == kTagKindAvatar) {
    label[0] = 0;
    if (self->playingRest != 0) {
      avatar::avatarAnimTableGetLabel(kLabelRest, self->restAnim, kAnimSuffix, label);
    } else {
      avatar::avatarAnimTableGetLabel(kLabelStand, self->standAnim, kAnimSuffix, label);
    }
    set = avatar::avatarAnimTableSetAnimSafe(self->avatar, label, kAnimSuffix) != nullptr;
  } else {
    return 0;
  }
  XuiClassPinataAvatarViewer_c___MeGetAvatarDrawingParams(self, &self->wanted, &self->wantedScale);
  XuiClassPinataAvatarViewer_c___MeApplyDisplayParmasManualOverrides(self, 0, 1);
  const float scaleStep = self->wantedScale - self->currentScale;
  const float xStep = self->wanted.x - self->current.x;
  const float yStep = self->wanted.y - self->current.y;
  self->scaleRate = scaleStep * kOneThirtieth;
  self->rates[1] = yStep * kOneThirtieth;
  self->rates[0] = xStep * kOneThirtieth;
  const float unit = ml::RandomUnit();
  self->timeTilNextAnim = unit * 4.0f + 2.0f;
  return set ? 1u : 0u;
}
DETIP_NATIVE(sub_825B8280, XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar);

// XuiClassPinataAvatarViewer_c::_MeSetAnimRandom(this): a switch between resting and standing (resting only when the
// avatar has rest animations, standing only with stand animations) to a random animation of the kind, applied.
// Returns what applying returns, 0 without animations or for a bird.
uint32_t XuiClassPinataAvatarViewer_c___MeSetAnimRandom(uiXuiAvatarViewer_s* self) {
  const int32_t restCount = self->restAnimCount;
  if (restCount == kNoAnim && self->standAnimCount == kNoAnim) {
    return 0;
  }
  if (self->tag == kTagBird) {
    return 0;
  }
  const uint32_t resting = self->playingRest == 0 ? 1u : 0u;
  self->playingRest = resting;
  if (resting != 0 && restCount == kNoAnim) {
    self->playingRest = 0;
  }
  if (self->playingRest == 0 && self->standAnimCount == kNoAnim) {
    self->playingRest = 1;
  }
  if (self->playingRest != 0) {
    const int32_t anim = restCount == 0 ? 0 : RandomAnim(self->restAnimCount);
    self->playingRest = 1;
    self->restAnim = anim;
    return XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
  }
  const int32_t standCount = self->standAnimCount;
  if (standCount == kNoAnim) {
    return 0;
  }
  const int32_t anim = standCount == 0 ? 0 : RandomAnim(self->standAnimCount);
  self->playingRest = 0;
  self->standAnim = anim;
  return XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
}
DETIP_NATIVE(sub_825B84C0, XuiClassPinataAvatarViewer_c___MeSetAnimRandom);

// XuiClassPinataAvatarViewer_c::_MeSetAnimNext(this): the next animation of the kind playing, past the last one over to
// the first of the other kind (or back to the first when there is none), applied. Returns what applying returns, 0
// without animations or for a bird.
uint32_t XuiClassPinataAvatarViewer_c___MeSetAnimNext(uiXuiAvatarViewer_s* self) {
  const int32_t restCount = self->restAnimCount;
  if (restCount == kNoAnim && self->standAnimCount == kNoAnim) {
    return 0;
  }
  if (self->tag == kTagBird) {
    return 0;
  }
  if (self->playingRest != 0) {
    const int32_t anim = self->restAnim + 1;
    self->restAnim = anim;
    if (anim > restCount) {
      const int32_t standCount = self->standAnimCount;
      if (standCount > 0) {
        self->playingRest = 0;
        self->standAnim = standCount != 0 ? 1 : 0;
      } else {
        self->restAnim = restCount != 0 ? 1 : 0;
      }
    }
    return XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
  }
  const int32_t standCount = self->standAnimCount;
  if (standCount == kNoAnim) {
    return 0;
  }
  const int32_t anim = self->standAnim + 1;
  self->standAnim = anim;
  if (anim > standCount) {
    if (restCount > kNoAnim) {
      self->playingRest = 1;
      self->restAnim = restCount != 0 ? 1 : 0;
    } else {
      self->standAnim = standCount != 0 ? 1 : 0;
    }
  }
  return XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
}
DETIP_NATIVE(sub_825B86E8, XuiClassPinataAvatarViewer_c___MeSetAnimNext);

// XuiClassPinataAvatarViewer_c::_MeCreateAnimationAid(this, aid): the asset id of the avatar's current animation: an
// avatar's by the name of its stream 0, an actor's from its animation table by the current label (with the body's
// postfix, then without). Without an entry the original copies the id from guest address 0; natively it is cleared.
void XuiClassPinataAvatarViewer_c___MeCreateAnimationAid(uiXuiAvatarViewer_s* self, uint8_t* aid) {
  const int32_t tagClass = self->baseClass;
  if (tagClass != 0 && tagClass != 2) {
    const char* name = avatar::avatarAnimGetAnimationNameForStream(self->avatar, 0);
    char copy[kAidTextSize];
    libcmt::strncpy_s(copy, kAidTextSize, name, kAidTextSize - 1);
    asset::statsCommonGetStatsAidFromTag(copy, aid);
    return;
  }
  actor::actorBodyInst_s* body = AvatarBody(self);
  char* label = uiNameBuffer();
  label[0] = 0;
  if (self->tag == kTagBird) {
    libcmt::sprintf_s(label, kLabelSize, "%s%s", kLabelFly, kAnimSuffix);
  } else if (self->playingRest != 0) {
    avatar::avatarAnimTableGetLabel(kLabelRest, self->restAnim, kAnimSuffix, label);
  } else {
    avatar::avatarAnimTableGetLabel(kLabelStand, self->standAnim, kAnimSuffix, label);
  }
  const char* postfix = body->_anim.animPostfixSet != 0 ? body->_anim.animPostfix : nullptr;
  avatarInst_s* table = body->actor;
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(table, label, postfix);
  if (entry == nullptr && postfix != nullptr) {
    entry = avatar::avatarAnimTableGetAnimTableEntry(table, label, nullptr);
  }
  if (entry != nullptr) {
    std::memcpy(aid, entry->animName, sizeof(entry->animName));
  } else {
    std::memset(aid, 0, sizeof(entry->animName));
  }
}
DETIP_NATIVE(sub_825B9178, XuiClassPinataAvatarViewer_c___MeCreateAnimationAid);

// XuiClassPinataAvatarViewer_c::_MeCustomDraw(this, invBasis, pass, view): a pinata's accessories drawn with it (only
// for class 0, when it wears any), the pass as the draw flags.
void XuiClassPinataAvatarViewer_c___MeCustomDraw(uiXuiAvatarViewer_s* self, [[maybe_unused]] const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view) {
  if (self->baseClass != 0) {
    return;
  }
  avatarInst_s* avatar = self->avatar;
  pinataactor::pinataactorAccessories_s* accessories = &pinataactor::PinataActorOf(avatar)->accessoryWorkspace;
  const ds::dsList_s* list = accessories->list;
  if (list == nullptr || list->listSize == 0) {
    return;
  }
  // The draw parameters built in the original's frame: the pass and the render device, no mode or light. The original
  // gives no render state either; natively the accessories need the viewer's.
  scene::sceneObjDrawParams_s params{};
  params.pass = pass;
  params.device = render::renderGetDevice();
  params.state = view;
  pinataactor::pinataactorAccessoryDraw(accessories, &params, 1, 1);
}
DETIP_NATIVE(sub_825B9308, XuiClassPinataAvatarViewer_c___MeCustomDraw);

// XuiClassPinataAvatarViewer_c::_MeTickColourCycle(this): a chameleon's colour cycle ticked and drawn (unless a colour
// displacement is set) and its variant's colour displacement applied; a disco paving slab (tags 1441 to 1446) given
// its colour. The original writes the slab's juice fields without checking for a juice; natively one without is left
// alone.
void XuiClassPinataAvatarViewer_c___MeTickColourCycle(uiXuiAvatarViewer_s* self) {
  const int32_t tag = self->tag;
  if (tag == kTagChameleon) {
    if (self->colourDisplacement == -1) {
      entity::entityBodyPinataAnimalColourCyclePreAnimUpdate(&self->colourCycle, self->avatar);
      entity::entityBodyPinataAnimalColourCycleDraw(&self->colourCycle, self->avatar);
    }
    avatarInst_s* avatar = self->avatar;
    const int32_t variant = entity::EntityAnimalBodyOf(actor::ActorOf(avatar)->body)->variantColour;
    if (variant > -1) {
      avatar::avatarModelSetColourDisplacementForVariant(avatar, entity::EntityAnimalBodyOf(actor::ActorOf(avatar)->body)->variantColour, 1.0f);
    }
    return;
  }
  if (tag < kTagSweetieFirst || tag > kTagSweetieLast) {
    return;
  }
  avatarInst_s* avatar = self->avatar;
  const uint32_t colour = kSweetieColours[entity::PavingOf(avatar)->alternativeColourIndex + static_cast<uint32_t>(avatar->_pinata.tag - kTagSweetieFirst)];
  pinatajuice::pinatajuiceInst_s* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice == nullptr) {
    return;
  }
  juice->colour.rgb = colour;
  juice->colour.persistentRGB = 1;
  pinatajuice::pinatajuiceColourApply(static_cast<pinatajuice::pinatajuiceInst_s*>(self->avatar->_teamData.get()));
  static_cast<pinatajuice::pinatajuiceInst_s*>(self->avatar->_teamData.get())->colour.blend = 1.0f;
}
DETIP_NATIVE(sub_825B9388, XuiClassPinataAvatarViewer_c___MeTickColourCycle);

// XuiClassPinataAvatarViewer_c::_MeInterpolateTowardsWantedValues(this): the scale and position moved one step towards
// their wanted values (z with x's rate). The original steps once a frame; natively it steps by the frame's length in
// console frames.
void XuiClassPinataAvatarViewer_c___MeInterpolateTowardsWantedValues(uiXuiAvatarViewer_s* self) {
  const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  StepTowards(&self->currentScale, self->wantedScale, self->scaleRate, frames);
  StepTowards(&self->current.x, self->wanted.x, self->rates[0], frames);
  StepTowards(&self->current.y, self->wanted.y, self->rates[1], frames);
  StepTowards(&self->current.z, self->wanted.z, self->rates[0], frames);
}
DETIP_NATIVE(sub_825B9490, XuiClassPinataAvatarViewer_c___MeInterpolateTowardsWantedValues);

// XuiClassPinataAvatarViewer_c::_MeProcessPlayerInput(this): with the pad on top of the player pad manager: button
// 0x100 steps back through the animations, 0x200 on to the next; the sub stick turns the avatar while lighting is on
// (stopping the idle turn), and after the reset time without input the avatar turns on its own again. With no pad
// pushed the original reads its frame out of low guest memory; natively no buttons and a still stick.
void XuiClassPinataAvatarViewer_c___MeProcessPlayerInput(uiXuiAvatarViewer_s* self) {
  const pad::padInfo_s* pad = pad::padManagerGetTopPad(kPadManagerPlayer);
  const auto pressed = [&] { return pad != nullptr ? pad::padInfoGetCurrentPagePressed(pad) : 0u; };
  const float stick = pad != nullptr ? pad::padInfoGetCurrentPageSubStickX(pad) : 0.0f;
  const int32_t restCount = self->restAnimCount;
  if (restCount != kNoAnim && self->standAnimCount != kNoAnim) {
    const int32_t standCount = self->standAnimCount;
    if ((pressed() & kButtonPrevious) == kButtonPrevious && self->tag != kTagBird) {
      if (self->playingRest != 0) {
        const int32_t anim = self->restAnim - 1;
        self->restAnim = anim;
        if (!(anim > 0)) {
          if (standCount > kNoAnim) {
            self->playingRest = 0;
            self->standAnim = standCount;
          } else {
            self->restAnim = restCount;
          }
        }
      } else {
        const int32_t anim = self->standAnim - 1;
        self->standAnim = anim;
        if (!(anim > 0)) {
          if (restCount > kNoAnim) {
            self->restAnim = restCount;
            self->playingRest = 1;
          } else {
            self->standAnim = standCount;
          }
        }
      }
      XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
    }
    if ((pressed() & kButtonNext) == kButtonNext) {
      XuiClassPinataAvatarViewer_c___MeSetAnimNext(self);
    }
  }
  if (stick != 0.0f && self->enableLighting != 0) {
    if (self->autoRotate != 0) {
      self->autoRotation.x = 0.0f;
      self->autoRotate = 0;
      self->autoRotation.y = 0.0f;
      self->autoRotation.z = 0.0f;
    }
    self->timeSinceInput = 0.0f;
    self->autoRotation.y = stick * kStickTurn;
    return;
  }
  if (self->autoRotate != 0) {
    return;
  }
  const float waited = self->avatar->_timer.secs + self->timeSinceInput;
  self->timeSinceInput = waited;
  const float reset = self->resetDuration;
  self->autoRotation = {};
  if (!(waited > reset)) {
    return;
  }
  self->timeSinceInput = 0.0f;
  self->autoRotation.x = 0.0f;
  self->autoRotate = 1;
  self->autoRotation.z = 0.0f;
  self->autoRotation.y = kIdleTurn;
}
DETIP_NATIVE(sub_825B95A8, XuiClassPinataAvatarViewer_c___MeProcessPlayerInput);

// XuiClassPinataAvatarViewer_c::_MeTickAnimation(this): the avatar's animation streams watched: a stream played once
// that ended, or (counting down the time to the next animation) a looping one that passed its cycle, asks for a new
// animation; a paused stream has its pause count lowered and the mixer marked to blend again. A random animation follows
// when the viewer plays them (vtable +0x14).
void XuiClassPinataAvatarViewer_c___MeTickAnimation(uiXuiAvatarViewer_s* self) {
  bool finished = false;
  if (self->standAnimCount == kNoAnim && self->restAnimCount == kNoAnim) {
    return;
  }
  anim::animMixer_s* mixer = self->avatar->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  for (uint32_t index = 0; index < mixer->numStreams; ++index) {
    const anim::animCtrl_s* stream = mixer->streamUnits.get()[index].anCtrl;
    if (stream == nullptr) {
      continue;
    }
    if (anim::animGetPlayMode(&stream->state.header) == kPlayModeOnce) {
      const anim::animCtrl_s* ctrl = mixer->streamUnits.get()[index].anCtrl;
      if (ctrl == nullptr || anim::animMixerIsStreamAtEnd(ctrl) != 0) {
        finished = true;
      }
      continue;
    }
    self->timeTilNextAnim -= self->avatar->_timer.secs;
    if (!(self->timeTilNextAnim > 0.0f)) {
      anim::animCtrl_s* ctrl = mixer->streamUnits.get()[index].anCtrl;
      if (ctrl != nullptr && anim::animCtrlIsJustPassedCycle(ctrl, 0.0f) != 0) {
        finished = true;
      }
    }
    const anim::animCtrl_s* paused = mixer->streamUnits.get()[index].anCtrl;
    if (paused == nullptr || paused->paused == 0) {
      continue;
    }
    anim::animCtrl_s* again = mixer->streamUnits.get()[index].anCtrl;
    if (again != nullptr) {
      again->paused = static_cast<uint8_t>(again->paused + 255);
    }
    mixer->dirty = 1;
    mixer->blendThresholdIsDirty = 1;
  }
  if (self->vtable->playsRandomAnims(self) != 0 && finished) {
    XuiClassPinataAvatarViewer_c___MeSetAnimRandom(self);
  }
}
DETIP_NATIVE(sub_825B97A0, XuiClassPinataAvatarViewer_c___MeTickAnimation);

// XuiClassPinataAvatarViewer_c::SetColourDisplacement(this, index): the avatar's colour displacement switched to
// `index` (a chameleon's cleared first, the model's default blend dropped and the previous index faded out).
void XuiClassPinataAvatarViewer_c__SetColourDisplacement(uiXuiAvatarViewer_s* self, uint32_t index) {
  avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    return;
  }
  if (self->tag == kTagChameleon) {
    avatar::avatarModelClearColourDisplacement(avatar);
  }
  model::modelInst_s* model = self->avatar->_model.draw;
  if (model != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(model, kLabelDefault, 0.0f);
  }
  const int32_t previous = self->colourDisplacement;
  if (previous != -1) {
    // The original leaves the 0 of the blend above in f1 for this call.
    avatar::avatarModelSetColourDisplacementByIndex(self->avatar, static_cast<uint32_t>(previous) & 0xFFu, 0.0f);
    self->colourDisplacement = -1;
  }
  avatar::avatarModelSetColourDisplacementByIndex(self->avatar, index & 0xFFu, 1.0f);
  self->colourDisplacement = static_cast<int32_t>(index);
}
DETIP_NATIVE(sub_825B9AB0, XuiClassPinataAvatarViewer_c__SetColourDisplacement);

// XuiClassPinataAvatarViewer_c::_MeGetMinMaxExtentOfAvatarFromOrigin(this, min, max, centre): the avatar's extents by
// its tag class: from its animation's bounding volumes, from its bounding sphere, or (a plant or tree) from its model's
// bounding cylinder around its position.
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentOfAvatarFromOrigin(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre) {
  const uint32_t tagClass = static_cast<uint32_t>(self->baseClass);
  if (tagClass > static_cast<uint32_t>(kTagClassLast)) {
    return;
  }
  switch (tagClass) {
    case 0: case 2: case 14: case 23: case 30: case 37: case 38:
      XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingVolumes(self, min, max, centre, 1);
      return;
    case 1: case 3: case 8: case 11: case 20: case 26: case 31:
      return;
    case 5: case 6:
      break;
    default:
      XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingSphere(self, min, max, centre);
      return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(self->avatar, &pos);
  // The cylinder's offset x, y and z, its height and radius.
  const float* cylinder = db::dbModelGetExtentBoundingCylinder(gl::glModelGetDbModel(self->avatar->_model.draw));
  const float x = pos.x + cylinder[0];
  const float y = pos.y + cylinder[1];
  const float height = cylinder[3];
  const float radius = cylinder[4];
  centre->z = cylinder[2] + pos.z;
  centre->x = x;
  centre->y = height * 0.5f + y;
  const float minX = x - radius;
  const float maxY = y + height;
  *min = {minX, y, centre->z - radius};
  *max = {centre->x + radius, maxY, radius + centre->z};
}
DETIP_NATIVE(sub_825B9B60, XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentOfAvatarFromOrigin);

// XuiClassPinataAvatarViewer_c::_MeGetMinMaxExtentsFromBoundingSphere(this, min, max, centre): a cube around the
// avatar's bounding sphere (its radius scaled by the avatar's scales, 0 without one), centred on the sphere.
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingSphere(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre) {
  avatarInst_s* avatar = self->avatar;
  float radius = 0.0f;
  const db::dbModel_s* model = avatar->_model.model;
  if (model != nullptr) {
    const float* sphere = db::dbModelGetExtentBoundingSphereRadius(model);
    if (sphere != nullptr) {
      radius = std::fabs((avatar->_model.scale.z * avatar->scale.z) * *sphere);
    }
  }
  ml::mlVec sphereCentre;
  ml::mlVec pos;
  avatar::avatarExtentGetBoundingSphereRadius(avatar, &sphereCentre);
  avatar::avatarPosGet(avatar, &pos);
  const ml::mlVec place = sphereCentre + pos;
  *centre = place;
  *min = {place.x - radius, centre->y - radius, centre->z - radius};
  *max = {centre->x + radius, radius + centre->y, centre->z + radius};
}
DETIP_NATIVE(sub_825B9D38, XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingSphere);

// XuiClassPinataAvatarViewer_c::_MeGetMinMaxExtentsFromBoundingVolumes(this, min, max, centre, a): the extents over the
// current animation's bounding volumes (when its asset exists) with their middle as the centre; an empty max becomes
// 1, 1, 1.
void XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingVolumes(uiXuiAvatarViewer_s* self, ml::mlVec* min, ml::mlVec* max, ml::mlVec* centre, [[maybe_unused]] uint32_t a) {
  uint8_t aid[stats::kAidSize];
  XuiClassPinataAvatarViewer_c___MeCreateAnimationAid(self, aid);
  if (asset::assetDbExists(aid) != 0) {
    support::supportAnimGetMinMaxExtents(self->avatar, aid, min, max, kExtentsTime, self->drawnScale);
    *centre = (*max - *min) * 0.5f + *min;
  }
  if (max->x == 0.0f && max->y == 0.0f && max->z == 0.0f) {
    *max = {1.0f, 1.0f, 1.0f};
  }
}
DETIP_NATIVE(sub_825B9E28, XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentsFromBoundingVolumes);

// XuiClassPinataAvatarViewer_c::_MeGetAvatarDrawingParams(this, offset, scale): the stats' drawn scale kept, the
// avatar's matrix back to the original, its extents and scale worked out, and the offset of its centre in screen units
// (the viewport's side by the unit size). An accessory is drawn larger. Without stats the original reads the drawn
// scale at guest address 652; natively it is 0.
void XuiClassPinataAvatarViewer_c___MeGetAvatarDrawingParams(uiXuiAvatarViewer_s* self, ml::mlVec* offset, float* scale) {
  const stats::statsCommon_s* stats = ViewerStats(self);
  avatarInst_s* avatar = self->avatar;
  self->drawnScale = stats != nullptr ? stats::statsCommonGetAvatarViewerScale(stats) : 0.0f;
  if (&self->originalMtx != &avatar->_mtx.basis) {
    avatar->_mtx.basis = self->originalMtx;
  }
  XuiClassPinataAvatarViewer_c___MeGetMinMaxExtentOfAvatarFromOrigin(self, &self->minOffset, &self->maxOffset, &self->offset);
  const float drawnScale = XuiClassPinataAvatarViewer_c___MeGetScale(self, &self->minOffset, &self->maxOffset);
  *scale = drawnScale;
  const bool square = self->unitSize == self->unitSizeX;
  const int32_t side = square ? ViewportWidth() : ViewportHeight();
  const float units = ToFloat(side) * self->unitSize;
  *offset = self->offset * units;
  if (self->baseClass == kClassAccessory) {
    *scale *= kAccessoryScale;
  }
}
DETIP_NATIVE(sub_825B9F10, XuiClassPinataAvatarViewer_c___MeGetAvatarDrawingParams);

// XuiClassPinataAvatarViewer_c::_MeGetScale(this, min, max): the avatar's width (the larger of x and z) and height
// kept, the unit sizes of the render buffer worked out, and the scale that fits the avatar (the smaller of the two
// fits, by the drawn scale; three quarters for all but classes 4 and 18).
float XuiClassPinataAvatarViewer_c___MeGetScale(uiXuiAvatarViewer_s* self, const ml::mlVec* min, const ml::mlVec* max) {
  const float spanX = max->x - min->x;
  const float depth = max->z - min->z;
  const float width = std::max(spanX, depth);
  const uint32_t bufferWidth = self->bufferWidth;
  const uint32_t bufferHeight = self->bufferHeight;
  const float height = max->y - min->y;
  self->dimensions = {width, height};
  const float scaledWidth = width * kExtentScale;
  const float scaledHeight = height * kExtentScale;
  self->dimensionsScaled = {scaledWidth, scaledHeight};
  float fit = ToFloat(bufferWidth) / scaledWidth;
  const float fitHeight = ToFloat(bufferHeight) / scaledHeight;
  const int32_t viewportWidth = ViewportWidth();
  self->unitSizeX = (ToFloat(self->bufferWidth) / ToFloat(viewportWidth)) / self->dimensionsScaled.x;
  const int32_t viewportHeight = ViewportHeight();
  const float unitY = (ToFloat(self->bufferHeight) / ToFloat(viewportHeight)) / self->dimensionsScaled.y;
  self->unitSizeY = unitY;
  self->unitSize = fit < fitHeight ? self->unitSizeX : unitY;
  fit = std::min(fitHeight, fit);
  float result = self->drawnScale * fit;
  const int32_t tagClass = self->baseClass;
  if (tagClass != kClassBigger && tagClass != kClassAccessory) {
    result *= kNonActorScale;
  }
  return result;
}
DETIP_NATIVE(sub_825BA040, XuiClassPinataAvatarViewer_c___MeGetScale);

namespace {

// A screen value of the stats (made for a reference buffer of 368 by 333) scaled to the viewer's buffer side.
float ToBuffer(float value, float perReference, float side) {
  return (value * perReference) * side;
}

// A position override: the current value (the stats' with `reset`, else kept) and the wanted value set, both scaled
// from the reference buffer side to the viewer's (the current one only with `reset`).
void OverridePosition(const uiXuiAvatarViewerOverride_s& override, float* current, float* wanted, uint32_t bufferSide, float reference, float perReference, uint32_t reset) {
  if (override.on == 0) {
    return;
  }
  const float value = reset != 0 ? override.value : *current;
  *current = value;
  const float side = ToFloat(bufferSide);
  const float target = override.value;
  *wanted = target;
  if (side == reference) {
    return;
  }
  if (reset != 0) {
    *current = ToBuffer(value, perReference, side);
  }
  *wanted = ToBuffer(target, perReference, side);
}

}  // namespace

// XuiClassPinataAvatarViewer_c::_MeApplyDisplayParmasManualOverrides(this, reset, a): the avatar viewer overrides of
// the avatar's stats applied: its rotation, offset correction (the accessory viewer's own when it has one), position
// and scale, each from the reference buffer of 368 by 333 to the viewer's (the scale by its smaller side). With `reset`
// the current values jump to them, else only the wanted ones move. The offset corrections are shares of the console's
// output viewport, natively made shares of this one (ShareAcross, ShareDown). Returns the overrides.
const uiXuiAvatarViewerOverrides_s* XuiClassPinataAvatarViewer_c___MeApplyDisplayParmasManualOverrides(uiXuiAvatarViewer_s* self, uint32_t reset, [[maybe_unused]] uint32_t a) {
  const uiXuiAvatarViewerOverrides_s* stats = ViewerOverrides(self);
  const float accessoryX = ShareAcross(stats->accessoryOffsetX.value);
  const int32_t accessoryHasX = stats->accessoryOffsetX.on;
  const float accessoryY = ShareDown(stats->accessoryOffsetY.value);
  const int32_t accessoryHasY = stats->accessoryOffsetY.on;
  const bool resetting = reset != 0;
  float* const currentRotation[3] = {&self->currentRotation.x, &self->currentRotation.y, &self->currentRotation.z};
  float* const wantedRotation[3] = {&self->wantedRotation.x, &self->wantedRotation.y, &self->wantedRotation.z};
  for (uint32_t axis = 0; axis < 3; ++axis) {
    if (stats->rotation[axis].on != 0) {
      *currentRotation[axis] = resetting ? stats->rotation[axis].value : *currentRotation[axis];
      *wantedRotation[axis] = stats->rotation[axis].value;
    }
  }
  const bool accessoryViewer = self->subTag != 0;
  if (accessoryViewer && accessoryHasX != 0) {
    self->offsetCorrectionUsed.x = accessoryX;
    self->offsetCorrectionGiven.x = accessoryX;
  } else if (stats->offsetX.on != 0) {
    const uint32_t bufferWidth = self->bufferWidth;
    const float given = ShareAcross(stats->offsetX.value);
    self->offsetCorrectionUsed.x = given;
    self->offsetCorrectionGiven.x = given;
    const float width = ToFloat(bufferWidth);
    if (width != kReferenceWidth) {
      const float current = self->offsetCorrectionUsed.x;
      const float wanted = self->offsetCorrectionGiven.x;
      self->offsetCorrectionUsed.x = ToBuffer(current, kPerReferenceWidth, width);
      self->offsetCorrectionGiven.x = ToBuffer(wanted, kPerReferenceWidth, width);
    }
  }
  if (accessoryViewer && accessoryHasY != 0) {
    self->offsetCorrectionUsed.y = accessoryY;
    self->offsetCorrectionGiven.y = accessoryY;
  } else if (stats->offsetY.on != 0) {
    const uint32_t bufferHeight = self->bufferHeight;
    const float given = ShareDown(stats->offsetY.value);
    self->offsetCorrectionUsed.y = given;
    self->offsetCorrectionGiven.y = given;
    const float height = ToFloat(bufferHeight);
    if (height != kReferenceHeight) {
      const float current = self->offsetCorrectionUsed.y;
      self->offsetCorrectionUsed.y = ToBuffer(current, kPerReferenceHeight, height);
      self->offsetCorrectionGiven.y = ToBuffer(given, kPerReferenceHeight, height);
    }
  }
  OverridePosition(stats->position[0], &self->current.x, &self->wanted.x, self->bufferWidth, kReferenceWidth, kPerReferenceWidth, reset);
  OverridePosition(stats->position[1], &self->current.y, &self->wanted.y, self->bufferHeight, kReferenceHeight, kPerReferenceHeight, reset);
  OverridePosition(stats->position[2], &self->current.z, &self->wanted.z, self->bufferWidth, kReferenceWidth, kPerReferenceWidth, reset);
  if (stats->scale.on == 0) {
    return stats;
  }
  const float value = resetting ? stats->scale.value : self->currentScale;
  const uint32_t bufferWidth = self->bufferWidth;
  self->currentScale = value;
  const float target = stats->scale.value;
  self->wantedScale = target;
  const float width = ToFloat(bufferWidth);
  if (width == kReferenceWidth && ToFloat(self->bufferHeight) == kReferenceHeight) {
    return stats;
  }
  const uint32_t bufferHeight = self->bufferHeight;
  if (bufferWidth < bufferHeight) {
    if (resetting) {
      self->currentScale = ToBuffer(value, kPerReferenceWidth, width);
    }
    self->wantedScale = ToBuffer(target, kPerReferenceWidth, width);
    return stats;
  }
  if (resetting) {
    self->currentScale = ToBuffer(value, kPerReferenceHeight, ToFloat(bufferHeight));
  }
  self->wantedScale = ToBuffer(target, kPerReferenceHeight, ToFloat(bufferHeight));
  return stats;
}
DETIP_NATIVE(sub_825B8D80, XuiClassPinataAvatarViewer_c___MeApplyDisplayParmasManualOverrides);

namespace {

// The rest and stand animation counts of the avatar (the viewer's, read again for the second).
void CountRestAndStand(uiXuiAvatarViewer_s* self, avatarInst_s* avatar) {
  self->restAnimCount = avatar::avatarAnimTableGetAnimCount(avatar, kLabelRest);
  self->standAnimCount = avatar::avatarAnimTableGetAnimCount(self->avatar, kLabelStand);
}

// A plant's or tree's journal started: the streams killed and the default and catalyst animations paused at the
// journal's state (cycling with the catalyst when the player has all three stats of it, else growing).
void StartJournal(uiXuiAvatarViewer_s* self, int32_t tag, bool tree) {
  const uint32_t firstStat = kStatPlantFirst + (tree ? kStatTreeOffset : 0u);
  bool unlocked = true;
  for (uint32_t stat = firstStat; stat < firstStat + 3; ++stat) {
    if (support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player::playerInstGetCurrentPlayer()) == 0) {
      unlocked = false;
      break;
    }
  }
  support::supportPinataBifJournalData_s* journal = &self->journal;
  if (unlocked) {
    const uint32_t* info = static_cast<const uint32_t*>(self->catalystInfo.get());
    const uint32_t catalyst = info != nullptr ? info[0] : 0u;
    avatarInst_s* avatar = self->avatar;
    if (avatar == nullptr) {
      return;
    }
    journal->timer = 0.0f;
    journal->state = static_cast<int32_t>(kJournalCycling);
    support::meKillStreams(avatar);
    journal->catalyst = catalyst;
    journal->stage = 0;
    support::meStartAndPauseDefaultAnimations(avatar, journal);
    support::meStartAndPauseCatalystAnimations(avatar, journal);
    return;
  }
  avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    return;
  }
  journal->timer = 0.0f;
  journal->state = static_cast<int32_t>(kJournalGrowing);
  support::meKillStreams(avatar);
  journal->stage = 0;
  journal->catalyst = 0;
  support::meStartAndPauseDefaultAnimations(avatar, journal);
  support::meStartAndPauseCatalystAnimations(avatar, journal);
}

// The animations of a class that has none: no counts, no animation.
void NoAnims(uiXuiAvatarViewer_s* self) {
  self->restAnimCount = kNoAnim;
  self->standAnimCount = kNoAnim;
  self->restAnim = kNoAnim;
  self->standAnim = kNoAnim;
}

// The avatar's animations by its tag class: the rest and stand counts it plays from (-1 for none), a single animation
// set for the classes that only have one, the journal started for plants and trees. Without stats the original reads a
// class 42 avatar's animation set at guest address 840; natively it is the default set.
void SetUpAnimations(uiXuiAvatarViewer_s* self, int32_t tag, const stats::statsCommon_s* stats) {
  const uint32_t tagClass = static_cast<uint32_t>(self->baseClass);
  if (tagClass > static_cast<uint32_t>(kTagClassLast)) {
    return;
  }
  avatarInst_s* avatar = self->avatar;
  switch (tagClass) {
    case 0:
    case 2: {
      avatarInst_s* actor = AvatarBody(self)->actor;
      if (self->tag == kTagBird) {
        self->standAnimCount = avatar::avatarAnimTableGetAnimCount(actor, kLabelFly);
      } else {
        self->restAnimCount = avatar::avatarAnimTableGetAnimCount(actor, kLabelRest);
        self->standAnimCount = avatar::avatarAnimTableGetAnimCount(AvatarBody(self)->actor, kLabelStand);
      }
      self->restAnim = kNoAnim;
      self->standAnim = kNoAnim;
      return;
    }
    case 5:
    case 6:
      StartJournal(self, tag, tagClass != static_cast<uint32_t>(kClassPlant));
      return;
    case 13:
      if (support::supportPinataTagIsGate(tag) != 0) {
        CountRestAndStand(self, avatar);
      } else {
        self->restAnimCount = kNoAnim;
        self->standAnimCount = kNoAnim;
      }
      self->restAnim = kNoAnim;
      self->standAnim = kNoAnim;
      return;
    case 18:
    case 41:
    case 43:
      NoAnims(self);
      avatar::avatarAnimTableSetAnimSafe(avatar, tagClass == 43 ? kLabelWobble : kLabelDefault, nullptr);
      return;
    case 38: {
      const int32_t shown = self->tag;
      self->restAnimCount = kNoAnim;
      self->standAnimCount = avatar::avatarAnimTableGetAnimCount(avatar, shown == kTagFertiliser ? kLabelFertStand : kLabelBagStand);
      self->restAnim = kNoAnim;
      self->standAnim = kNoAnim;
      return;
    }
    case 42: {
      self->restAnim = kNoAnim;
      self->restAnimCount = kNoAnim;
      const uint32_t set = stats != nullptr ? stats::statsCommonGetViewerAnimSet(stats) : 0u;
      if (set == 0) {
        self->standAnimCount = avatar::avatarAnimTableGetAnimCount(avatar, kLabelDefault);
      } else if (set == 1) {
        self->standAnimCount = avatar::avatarAnimTableGetAnimCount(avatar, kLabelActive);
      } else if (set < 3) {
        if (avatar->_anim.table != nullptr) {
          self->standAnimCount = avatar::avatarAnimTableGetAnimCount(avatar, kLabelOn);
        } else {
          self->standAnimCount = kNoAnim;
        }
      }
      self->standAnim = kNoAnim;
      return;
    }
    case 1:
    case 3:
    case 8:
    case 11:
    case 20:
    case 26:
    case 31:
      return;
    default:
      // Accessories, props and the rest of the avatars: rest and stand only with an animation table.
      if (avatar->_anim.table != nullptr) {
        CountRestAndStand(self, avatar);
      } else {
        self->restAnimCount = kNoAnim;
        self->standAnimCount = kNoAnim;
      }
      self->restAnim = kNoAnim;
      self->standAnim = kNoAnim;
      if (tag > kTagSwitchAfter && tag < kTagSwitchBefore) {
        avatar::avatarModelSetSwitchState(self->avatar, kSwitchState, 0);
      }
      return;
  }
}

// The accessory avatar of class 4: its model from the stats' first accessory, made through avatar params at the
// origin with no rotation and scale 1, in the scene workspace.
avatarInst_s* CreateAccessoryAvatar(const stats::statsCommon_s* stats, app::appScene_s* sceneWorkspace) {
  uint8_t aid[stats::kAidSize];
  char name[kAidTextSize];
  avatar::avatarParams_s params;
  stats::statsAvatarAccessoryGetModelAid(stats::StatsAs<stats::statsAvatarAccessory_s>(stats), 1, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  avatar::avatarParamsInit(&params);
  params.objParams.scene = sceneWorkspace;
  params.position.x = 0.0f;
  params.position.y = 0.0f;
  params.position.z = 0.0f;
  params.rotation = {};
  params.scale = 1.0f;
  avatar::avatarParamsSetModelAid(&params, aid);
  return reinterpret_cast<avatarInst_s*>(obj::objFactoryNewInstX(&params.objParams));
}

// _MeSetAnimDefault, inlined: the animation to start with once the counts are known (an accessory viewer never rests).
// A bird and an avatar whose stand count is 0 stand at 0, else one whose rest count is 0 rests at 0, and any other
// stands at 1; the animation is then applied. Nothing without either count.
void MeSetAnimDefault(uiXuiAvatarViewer_s* self) {
  if (self->subTag != 0) {
    self->restAnimCount = kNoAnim;
  }
  const int32_t restCount = self->restAnimCount;
  if (restCount == kNoAnim && self->standAnimCount == kNoAnim) {
    return;
  }
  if (self->tag == kTagBird || self->standAnimCount == 0) {
    self->standAnim = 0;
    self->playingRest = 0;
  } else if (restCount == 0) {
    self->restAnim = 0;
    self->playingRest = 1;
  } else {
    self->standAnim = 1;
    self->playingRest = 0;
  }
  XuiClassPinataAvatarViewer_c___MeApplyCurrentAnimToAvatar(self);
}

// The display values reset to the avatar's drawing parameters: the steps towards them set for 30 ticks, the current
// scale, position and offset correction jumped to the wanted ones, the rotations cleared and the manual overrides
// applied. An accessory with neither a y offset nor a y position override has 0.09 taken off its y offset
// correction, kept within 0 to 1 (mlFloatClipRange, inlined as two fsel).
void ResetDisplayValues(uiXuiAvatarViewer_s* self) {
  XuiClassPinataAvatarViewer_c___MeGetAvatarDrawingParams(self, &self->wanted, &self->wantedScale);
  const float wantedScale = self->wantedScale;
  const float scaleStep = wantedScale - self->currentScale;
  const float wantedX = self->wanted.x;
  const float xStep = wantedX - self->current.x;
  const float yStep = self->wanted.y - self->current.y;
  self->currentScale = wantedScale;
  self->scaleRate = scaleStep * kOneThirtieth;
  self->rates[0] = xStep * kOneThirtieth;
  self->rates[1] = yStep * kOneThirtieth;
  self->current.x = wantedX;
  self->current.y = self->wanted.y;
  self->current.z = self->wanted.z;
  self->offsetCorrectionUsed = self->offsetCorrectionGiven;
  self->currentRotation = {};
  self->wantedRotation = {};
  XuiClassPinataAvatarViewer_c___MeApplyDisplayParmasManualOverrides(self, 1, 1);
  if (self->baseClass != kClassAccessory) {
    return;
  }
  const uiXuiAvatarViewerOverrides_s* stats = ViewerOverrides(self);
  if (stats->offsetY.on != 0 || stats->position[1].on != 0) {
    return;
  }
  const float trim = ShareDown(kTrim);
  const float used = self->offsetCorrectionUsed.y - trim;
  const float given = self->offsetCorrectionGiven.y - trim;
  self->offsetCorrectionUsed.y = std::min(std::max(0.0f, used), 1.0f);
  self->offsetCorrectionGiven.y = std::min(std::max(0.0f, given), 1.0f);
}

}  // namespace

// XuiClassPinataAvatarViewer_c::_MeCreateAvatar(this, tag): the avatar of a usable tag made in the viewer's scene (a
// class 36 tag shows its base): an accessory through avatar params, a plant or tree with its growth journal, anything
// else through spawn_supportPinataCreateGeneralEx. Its net sync is settled, the garden budget exception cleared, its
// matrix kept, it is made private to the scene, its animations counted and the first one applied, its display values
// reset, the chameleon's colour cycle started, the creation callback told and the model's LOD kept at full detail.
// Returns 1, or 0 for a tag that can not be used.
uint32_t XuiClassPinataAvatarViewer_c___MeCreateAvatar(uiXuiAvatarViewer_s* self, int32_t tag) {
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return 0;
  }
  self->tag = tag;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  self->baseClass = tagClass;
  app::appScene_s* sceneWorkspace = uiXuiSystemGetSceneWorkspace(self->system, 0);
  if (tagClass == kTagClassBase) {
    const int32_t baseTag = tag - kBaseTagOffset;
    self->tag = baseTag;
    self->baseClass = support::supportPinataTagClassify(baseTag);
  }
  garden::gardenBudgetSetException(self->tag, self->baseClass);
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  self->stats = unit;
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  const int32_t shownClass = self->baseClass;
  if (shownClass == kClassAccessory) {
    self->avatar = CreateAccessoryAvatar(stats, sceneWorkspace);
  } else if (shownClass > kClassAccessory && shownClass <= kClassTree) {
    self->avatar = support::supportPinataBifJournalCreatePlant(sceneWorkspace, self->tag, &self->journal);
    self->catalystInfo = support::supportPinataBifGetCatalystItemsInfo(stats);
  } else {
    // The guest reads the tag in r7 and the flags in r10; stage 1 passed them one register early.
    self->avatar = spawn::spawn_supportPinataCreateGeneralEx(sceneWorkspace, nullptr, nullptr, 0, tag, 0, 0, kSpawnFlags, 1.0f, 0.0f);
  }

  avatarInst_s* avatar = self->avatar;
  avatar->objectInstance._netsync.properties |= 1u;
  avatar->objectInstance._netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&avatar->objectInstance);
  garden::gardenBudgetSetException(kNoTag, kBudgetExceptionNone);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&self->bundle.unit);
  gl::glMemClear1(&self->bundle, 0, static_cast<uint32_t>(sizeof(self->bundle)));
  const ml::mlMtx44* matrix = &self->avatar->_mtx.basis;
  if (matrix != &self->originalMtx) {
    self->originalMtx = *matrix;
  }

  // avatarInstSetPrivateStatus, inlined: the avatar made private to the viewer's scene and taken out of the scene's
  // avatar list, then put in the scene's membrane.
  avatarInst_s* created = self->avatar;
  ds::dsLinkedListNode_s* node = &created->avatarListNode;
  created->scene = sceneWorkspace;
  created->privateFlag = 1;
  ds::dsLinkedListNode_s* previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  avatar::avatarModelMembraneSceneInsert(self->avatar);
  if (tag >= kTagProduceFirst && tag <= kTagProduceLast) {
    entity::entityAvatarPinataProduceSetColourTexture(self->avatar);
  }

  SetUpAnimations(self, tag, stats);
  MeSetAnimDefault(self);
  ResetDisplayValues(self);
  if (self->subTag == 0) {
    // StartAutomaticRotation, inlined: a turn of 0.015 a console frame about y.
    self->autoRotation.x = 0.0f;
    self->autoRotation.z = 0.0f;
    self->autoRotate = 1;
    self->autoRotation.y = kIdleTurn;
  }
  if (self->tag == kTagChameleon) {
    entity::entityBodyPinataAnimalColourCycleConstruct(&self->colourCycle, self->avatar);
  }
  if (self->created != nullptr) {
    self->created(self->handle, self->createdUser);
  }
  model::modelInst_s* model = self->avatar->_model.draw;
  if (model != nullptr) {
    scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(model);
    scenegraph->lodDistanceOverride = 1.0f;
    scenegraph->useLodDistanceOverride = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825B7870, XuiClassPinataAvatarViewer_c___MeCreateAvatar);

const uiXuiAvatarViewerFuncs_s* XuiClassPinataAvatarViewer_cGetFuncs() {
  static const uiXuiAvatarViewerFuncs_s* const table = [] {
    uiXuiAvatarViewerFuncs_s* funcs = New<uiXuiAvatarViewerFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClassPinataAvatarViewer_c__DispatchMessageMap;
    funcs->onAvatarCreated = NullViewer;
    funcs->onSetFocus = NullViewerWord;
    funcs->customDraw = XuiClassPinataAvatarViewer_c___MeCustomDraw;
    funcs->playsRandomAnims = OneViewer;
    funcs->deletingDestructor = XuiClassPinataAvatarViewer_c__scalar_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
