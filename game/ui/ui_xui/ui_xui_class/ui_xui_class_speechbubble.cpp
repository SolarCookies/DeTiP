// ui_xui_class_speechbubble, native: XuiClass_SpeechBubble, an html control that shows a character's speech a page at
// a time, and the XDK html control helpers the link placed beside it, which build their messages and send them through
// the UI service.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_pending.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kXmSetSmoothScroll = 2035;  // XM_SET_SMOOTH_SCROLL
constexpr uint32_t kXmGetContentDims = 2046;   // XM_GET_CONTENT_DIMS
constexpr uint32_t kXmVScroll = 2047;          // XM_VSCROLL

constexpr uint32_t kKeyLeftTrigger = 22534;    // VK_PAD_LTRIGGER
constexpr uint32_t kKeyRightTrigger = 22535;   // VK_PAD_RTRIGGER

constexpr int32_t kLinePixels = 35;            // the height of a line of speech
constexpr uint32_t kCallbackTold = 3;          // the state the callbacks are told once one was
constexpr float kScrollSpeed = 2.0f;           // 0x40000000 at 0x820E6F80

// The html control's message map (rex_Null): nothing handled.
int32_t NullDispatch(void*, uiXuiMessage_s*) {
  return 0;
}

}  // namespace

// XuiClass_SpeechBubble::DispatchMessageMap(this, msg): XM_INIT makes the bubble's element its html text's, XM_DESTROY
// lets the html text's textures go, and a key press stops the pending scroll (the triggers are taken as handled). S_OK.
int32_t XuiClass_SpeechBubble__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiSpeechBubble_s* self = static_cast<uiXuiSpeechBubble_s*>(instance);
  const uint32_t id = msg->id;
  if (id == kXmInit) {
    self->html.element = self->impl.handle;
    return kXuiOk;
  }
  if (id == kXmDestroy) {
    XuiHTMLText___MeClearTextureCache(&self->html);
    return kXuiOk;
  }
  if (id == kXmKeyDown) {
    const uint32_t key = *static_cast<const uint32_t*>(msg->data.get());
    if (key >= kKeyLeftTrigger && key <= kKeyRightTrigger) {
      msg->handled = 1;
    }
    self->scrollPending = 0;
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82294430, XuiClass_SpeechBubble__DispatchMessageMap);

// XuiClass_SpeechBubble::scalar_deleting_dtor(this, flags): its html text destroyed, and freed when bit 0 of flags is
// set. Returns this.
void* XuiClass_SpeechBubble__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiSpeechBubble_s* self = static_cast<uiXuiSpeechBubble_s*>(instance);
  self->impl.vtable = &XuiClass_SpeechBubbleGetFuncs()->impl;
  XuiHTMLText__dtor(&self->html);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_822944E0, XuiClass_SpeechBubble__scalar_deleting_dtor);

// XuiClass_SpeechBubble::_MeShownAllText(this): whether a measured bubble shows the end of its text (its vertical scroll
// info settled and at the last page).
uint32_t XuiClass_SpeechBubble___MeShownAllText(uiXuiSpeechBubble_s* self) {
  if (self->measured == 0) {
    return 0;
  }
  uiXuiHtmlScrollInfo_s info = {};
  uiXuiHtmlControlGetVScrollInfo(self->impl.handle, &info);
  if (info.busy != 0) {
    return 0;
  }
  return info.position == info.lastPosition ? 1u : 0u;
}
DETIP_NATIVE(sub_82294640, XuiClass_SpeechBubble___MeShownAllText);

// XuiClass_SpeechBubble::SetSpeechText(this, text): the text's icon tokens expanded into the bubble's html, shown from
// the top, its timers restarted and its scroll pending.
void XuiClass_SpeechBubble__SetSpeechText(uiXuiSpeechBubble_s* self, const char16_t* text) {
  uiXuiHtmlText_s* html = &self->html;
  uiTextExpandIconTokens(html, text, 0, 1, 0, 0);
  uiSetText(self->impl.handle, html->html);
  XuiHtmlSetVScrollPos(self->impl.handle, 0);
  self->scrollTime = 0;
  self->startShowTimer = self->startShowTime;
  self->scrollPending = 1;
  self->endShowTimer = self->endShowTime;
  self->measured = 0;
  self->state = kXuiSpeechBubbleWaiting;
}
DETIP_NATIVE(sub_822946A8, XuiClass_SpeechBubble__SetSpeechText);

// XuiHtmlGetContentDims(hObj, dims): the html control's content size into dims when the query succeeds. The query's
// result (S_OK on success).
int32_t XuiHtmlGetContentDims(uiXuiHandle object, uiXuiContentDims_s* dims) {
  uiXuiMessage_s msg;
  uiXuiContentDims_s data;
  XuiMessageGetContentDims(&msg, &data);
  const int32_t result = uiXuiSendMessage(uiXuiGetOuter(object), &msg);
  if (result < 0) {
    return result;
  }
  *dims = data;
  return kXuiOk;
}
DETIP_NATIVE(sub_82294A70, XuiHtmlGetContentDims);

// XuiMessageGetContentDims(msg, data): an XM_GET_CONTENT_DIMS message with its 16 bytes of data. Returns what
// XuiMessageExtra returns (the data).
void* XuiMessageGetContentDims(uiXuiMessage_s* msg, uiXuiContentDims_s* data) {
  uiXuiMessageInit(msg, kXmGetContentDims);
  return XuiMessageExtra(msg, data, sizeof(uiXuiContentDims_s));
}
DETIP_NATIVE(sub_82294AF0, XuiMessageGetContentDims);

// uiSetText(hObj, text): an XM_SET_SOURCE_TEXT with the text sent to the control's outer object. The send's result.
// The speech bubble hands its html text, whose html is its first field, as the text.
int32_t uiSetText(uiXuiHandle object, const char16_t* text) {
  uiXuiMessage_s msg;
  uiXuiSourceTextData_s data;
  XuiMessageSetSourceText_825BA1D0(&msg, &data, 0, 0, 0, text);
  return uiXuiSendMessage(uiXuiGetOuter(object), &msg);
}
DETIP_NATIVE(sub_82294B28, uiSetText);

// XuiHtmlSetVScrollPos(hObj, pos): an XM_VSCROLL to `pos` sent to the control's outer object. The send's result.
int32_t XuiHtmlSetVScrollPos(uiXuiHandle object, int32_t position) {
  uiXuiMessage_s msg;
  int32_t data;
  XuiMessageVScroll(&msg, &data, position);
  return uiXuiSendMessage(uiXuiGetOuter(object), &msg);
}
DETIP_NATIVE(sub_82294B80, XuiHtmlSetVScrollPos);

// XuiMessageVScroll(msg, data, pos): an XM_VSCROLL message with its 4 bytes of data. Returns what XuiMessageExtra
// returns (the data).
void* XuiMessageVScroll(uiXuiMessage_s* msg, int32_t* data, int32_t position) {
  uiXuiMessageInit(msg, kXmVScroll);
  void* result = XuiMessageExtra(msg, data, sizeof(*data));
  *data = position;
  return result;
}
DETIP_NATIVE(sub_82294BC8, XuiMessageVScroll);

// XuiHtmlControlSetSmoothScroll(hObj, speed, unused, end): smooth vertical scrolling switched on at `speed`, from 0 to
// `end`, sent to the control itself. The send's result.
int32_t XuiHtmlControlSetSmoothScroll(uiXuiHandle object, float speed, [[maybe_unused]] float unused, float end) {
  uiXuiMessage_s msg;
  uiXuiSmoothScroll_s data;
  XuiMessageSetSmoothScroll(&msg, &data, 0, 1, speed, 0.0f, end);
  return uiXuiSendMessage(object, &msg);
}
DETIP_NATIVE(sub_82294C18, XuiHtmlControlSetSmoothScroll);

// XuiMessageSetSmoothScroll(msg, data, orientation, enable, speed, start, end): an XM_SET_SMOOTH_SCROLL message with its
// 24 bytes of data: vertical, on, the speed, a start of 0 and the end (the orientation, enable and start given are not
// read).
void XuiMessageSetSmoothScroll(uiXuiMessage_s* msg, uiXuiSmoothScroll_s* data, [[maybe_unused]] uint32_t orientation, [[maybe_unused]] uint32_t enable, float speed, [[maybe_unused]] float start, float end) {
  uiXuiMessageInit(msg, kXmSetSmoothScroll);
  XuiMessageExtra(msg, data, sizeof(uiXuiSmoothScroll_s));
  data->speed = speed;
  data->end = end;
  data->orientation = 0;
  data->enable = 1;
  data->start = 0.0f;
}
DETIP_NATIVE(sub_82294C68, XuiMessageSetSmoothScroll);

// XuiHtmlControlSetSmoothScroll(hObj), the folded copy: smooth vertical scrolling switched on at speed 2, sent to the
// control itself. The send's result.
int32_t XuiHtmlControlSetSmoothScroll2(uiXuiHandle object) {
  uiXuiMessage_s msg;
  uiXuiSmoothScroll_s data;
  XuiMessageSetSmoothScroll2(&msg, &data);
  return uiXuiSendMessage(object, &msg);
}
DETIP_NATIVE(sub_8260C8A0, XuiHtmlControlSetSmoothScroll2);

// XuiMessageSetSmoothScroll(msg, data), the folded copy: vertical, on, speed 2, from 0 to 2.
void XuiMessageSetSmoothScroll2(uiXuiMessage_s* msg, uiXuiSmoothScroll_s* data) {
  uiXuiMessageInit(msg, kXmSetSmoothScroll);
  XuiMessageExtra(msg, data, sizeof(uiXuiSmoothScroll_s));
  data->orientation = 0;
  data->enable = 1;
  data->speed = kScrollSpeed;
  data->start = 0.0f;
  data->end = kScrollSpeed;
}
DETIP_NATIVE(sub_8260C900, XuiMessageSetSmoothScroll2);

// XuiClass_SpeechBubble::OnInit(this, init, params): the bubble takes the init block's lines shown and callbacks and
// the params' times and speeds, smooth scrolling at the slow speed; a text given is shown, and when all of it shows at
// once the all shown callback is told (and dropped). The bubble is initialised.
void XuiClass_SpeechBubble__OnInit(uiXuiSpeechBubble_s* self, const uiXuiSpeechBubbleInit_s* init, const uiXuiSpeechBubbleParams_s* params) {
  self->linesShown = init->linesShown;
  self->startShowTime = params->startShowTimeSecs;
  self->endShowTime = params->endShowTimeSecs;
  const float speed = params->slowScrollSpeed;
  self->slowScrollSpeed = speed;
  self->fastScrollSpeed = params->fastScrollSpeed;
  XuiHtmlControlSetSmoothScroll(self->impl.handle, speed, 0.0f, speed);
  self->state = 0;
  self->finished = init->finished;
  self->finishedContext = init->finishedContext;
  self->mayFinish = init->mayFinish;
  self->mayFinishContext = init->mayFinishContext;
  self->allShown = init->allShown;
  self->allShownContext = init->allShownContext;
  const char16_t* text = init->text;
  if (text != nullptr) {
    XuiClass_SpeechBubble__SetSpeechText(self, text);
    if (self->allShown != nullptr && XuiClass_SpeechBubble___MeShownAllText(self) != 0) {
      self->allShown(self->allShownContext, self->callbackState);
      self->allShown = nullptr;
      self->callbackState = kCallbackTold;
    }
  }
  self->initialised = 1;
}
DETIP_NATIVE(sub_82294548, XuiClass_SpeechBubble__OnInit);

// uiXuiClassSpeechBubbleParams_Serialise(stream, params): the structure's size set when not known yet, then its four
// floats. Returns 1.
int32_t uiXuiClassSpeechBubbleParams_Serialise(serialise::serialiseStream_s* stream, uiXuiSpeechBubbleParams_s* params) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(uiXuiSpeechBubbleParams_s));
  serialise::RWFloat(stream, &params->startShowTimeSecs, "startShowTimeSecs");
  serialise::RWFloat(stream, &params->endShowTimeSecs, "endShowTimeSecs");
  serialise::RWFloat(stream, &params->slowScrollSpeed, "slowScrollSpeed");
  serialise::RWFloat(stream, &params->fastScrollSpeed, "fastScrollSpeed");
  return 1;
}
DETIP_NATIVE(sub_822948E8, uiXuiClassSpeechBubbleParams_Serialise);

// XuiClass_SpeechBubble::OnTick(this, step): measured on its first tick; then it waits out its start timer and scrolls a
// page (holding instead when the scroll was stopped), scrolls until all its text shows, holds for its end timer and
// finishes (when the may finish callback agrees), telling the finished callback. Whenever all its text shows, the all
// shown callback is told once. The timers end once they are no longer 0 or more, so a NaN timer ends at once, as the
// original's compares have it.
void XuiClass_SpeechBubble__OnTick(uiXuiSpeechBubble_s* self, float step) {
  if (self->measured == 0) {
    uiXuiContentDims_s dims = {};
    XuiHtmlGetContentDims(self->impl.handle, &dims);
    self->lineHeight = kLinePixels;
    self->measured = 1;
    const int32_t height = dims.height;
    self->contentHeight = height;
    self->contentWidth = dims.width;
    const int32_t shown = self->linesShown;
    const int32_t lines = height / kLinePixels;
    self->linesHidden = lines > shown ? lines - shown : 0;
  } else {
    const uint32_t state = self->state;
    if (state == kXuiSpeechBubbleWaiting) {
      const float left = self->startShowTimer - step;
      self->startShowTimer = left;
      if (!(left >= 0.0f)) {
        if (self->scrollPending == 0) {
          self->state = kXuiSpeechBubbleHolding;
        } else {
          uiXuiHtmlScrollInfo_s info = {};
          uiXuiHtmlControlGetVScrollInfo(self->impl.handle, &info);
          uiXuiHtmlControlVScrollBy(self->impl.handle, info.lastPosition - info.position);
          self->state = kXuiSpeechBubbleScrolling;
        }
      }
    } else if (state == kXuiSpeechBubbleScrolling) {
      if (self->scrollPending == 0 || XuiClass_SpeechBubble___MeShownAllText(self) != 0) {
        self->state = kXuiSpeechBubbleHolding;
      }
    } else if (state == kXuiSpeechBubbleHolding) {
      const float left = self->endShowTimer - step;
      self->endShowTimer = left;
      if (!(left >= 0.0f)) {
        if (self->mayFinish == nullptr || self->mayFinish(self->mayFinishContext) != 0) {
          if (self->finished != nullptr) {
            self->finished(self->finishedContext, self->callbackState);
            self->callbackState = kCallbackTold;
          }
          self->state = kXuiSpeechBubbleFinished;
        }
      }
    }
  }
  if (self->allShown != nullptr && XuiClass_SpeechBubble___MeShownAllText(self) != 0) {
    self->allShown(self->allShownContext, self->callbackState);
    self->allShown = nullptr;
    self->callbackState = kCallbackTold;
  }
}
DETIP_NATIVE(sub_82294738, XuiClass_SpeechBubble__OnTick);

const uiXuiElementFuncs_s* XuiClass_SpeechBubbleGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClass_SpeechBubble__DispatchMessageMap;
    funcs->deletingDestructor = XuiClass_SpeechBubble__scalar_deleting_dtor;
    return funcs;
  }();
  return table;
}

const uiXuiImplFuncs_s* CXuiHtmlControlImplGetFuncs() {
  static const uiXuiImplFuncs_s* const table = [] {
    uiXuiImplFuncs_s* funcs = New<uiXuiImplFuncs_s>();
    funcs->objectProc = CXuiElementImplBase__ObjectProc;
    funcs->dispatchMessageMap = NullDispatch;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
