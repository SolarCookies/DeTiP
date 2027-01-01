#pragma once

// ui_xui, native: the UI service every XUI call of the game goes through. There is no XUI runtime natively: our own UI
// (ui, still to come) holds a tree of elements built from the installed XUI scene json and draws it with Dear
// ImGui. This header declares what the game's XUI code asks of that tree. It is the one place the UI groups copy their
// declarations from (the ingame, frontend, journal and competition scenes), so every Xui* call reads the same
// everywhere:
//
// - An Xbox call XuiFoo becomes ui::uiXuiFoo with the same arguments in the same order. A handle (HXUIOBJ) is a
//   uiXuiHandle, a 32 bit id into our element table, 0 for none; strings are char16_t. A call that answers an HRESULT
//   answers an int32_t (negative on failure, kXuiOk on success), and a BOOL answers an int32_t.
// - The game's class instances are native structs (ui_xui_types.h): the UI keeps the pointer CreateInstance gave it for
//   each element of a registered class, and hands its messages to the class's object procedure.
// - Pointers the original hands XUI as plain words (an image path, a timeline) are host pointers here.
//
// Nothing here is defined yet: these are the functions ui has to offer.

#include <cstdint>
#include <string>
#include <string_view>

#include "core/native_ptr.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::platform {
struct XmvPlayer_s;  // a movie being played (game/net/net_deadreckoning.h)
}  // namespace detip::native::platform

namespace detip::native::movie {

using xmvPlayer_s = platform::XmvPlayer_s;  // the console's XMV player a video player drives (its +12), natively the platform's

}  // namespace detip::native::movie

namespace detip::native::ui {

// An element, scene, canvas or other object of the UI tree (HXUIOBJ). 0 is no object.
using uiXuiHandle = uint32_t;

// The results the calls answer (HRESULT values the game tests for).
inline constexpr int32_t kXuiOk = 0;
inline constexpr int32_t kXuiFail = static_cast<int32_t>(0x80004005u);          // E_FAIL
inline constexpr int32_t kXuiOutOfMemory = static_cast<int32_t>(0x8007000Eu);   // E_OUTOFMEMORY
inline constexpr int32_t kXuiInvalidArg = static_cast<int32_t>(0x80070057u);    // E_INVALIDARG
inline constexpr int32_t kXuiUnexpected = static_cast<int32_t>(0x8000FFFFu);    // E_UNEXPECTED
inline constexpr int32_t kXuiNoElement = static_cast<int32_t>(0x80300016u);     // the handle is not an element of the class

struct uiXuiClass_s;          // a registered class
struct uiXuiObject_s;         // a C++ instance of an XUI scene or element (a game class's own, or the element)
struct uiXuiTimeline_s;       // an element's timeline
struct uiXuiRenderDc_s;       // the device context the UI draws into
struct uiXuiResource_s;       // an open resource (a file of a package)
struct uiXuiHtmlText_s;       // the text of an html control
struct uiXuiHtmlScrollInfo_s; // an html control's vertical scroll info (ui_xui_class_controls_types.h)
struct uiXuiResourceManager_s;  // the game's resource transport (ui_xui_managers_types.h)

// XUIMessage: what the UI sends an element. The data block is the message's own, laid out by its id.
struct uiXuiMessage_s {
  uint32_t size;      // the bytes of the message, sizeof(uiXuiMessage_s) for the plain ones
  uint32_t id;        // uiXuiMessageId
  uint32_t handled;   // set by a handler that took it
  uint32_t dataSize;  // the bytes of the data block
  Ptr<void> data;
};

// The message ids the game sends or handles. Stage 1 names a few of them two ways (the scene file reads 12 and 13 as
// timeline messages, the list files read 0 as a timer and 11 as the current selection); the vtable slots they reach
// (the lists' OnRender, GetWantFocus, OnSetFocus and OnKillFocus) give the names used here.
enum uiXuiMessageId : uint32_t {
  kXmRender = 0,
  kXmPreRender = 1,
  kXmSkinChanged = 9,
  kXmDestroy = 10,
  kXmGetFocusable = 11,
  kXmSetFocus = 12,
  kXmKillFocus = 13,
  kXmNotify = 14,
  kXmNamedFrameStart = 15,
  kXmSize = 16,
  kXmGetShowstate = 17,
  kXmInit = 19,
  kXmNamedFrameEnd = 20,
  kXmGetBackScene = 27,
  kXmSetBackScene = 28,
  kXmTransitionStart = 29,
  kXmTransitionEnd = 30,
  kXmKeyDown = 36,
  kXmKeyRepeat = 2003,
  kXmSetCurSel = 2008,
  kXmGetItemCountAll = 2012,
  kXmInsertItems = 2013,
  kXmDeleteItems = 2014,
  kXmGetSourceText = 2015,
  kXmGetSourceImage = 2017,
  kXmSetSourceImage = 2018,
  kXmControlNavigate = 2022,
  kXmGetItemCheck = 2019,
  kXmGetItemEnable = 2024,
  kXmSetItemEnable = 2025,
  kXmGetCurSel = 2007,
  kXmGetItemControl = 2009,
};

// XUIClass: a class registered with the UI. The procedures get the element's handle, the message and the instance
// CreateInstance made for it.
using uiXuiObjectProc = int32_t (*)(uiXuiHandle object, uiXuiMessage_s* msg, void* self);
using uiXuiCreateInstanceFunc = int32_t (*)(uiXuiHandle object, void** out);
using uiXuiDestroyInstanceFunc = int32_t (*)(void* self);

// XUIElementPropVal: a property's value as XuiObjectGetProperty gives it.
struct uiXuiPropValue_s {
  uint32_t type;
  uint32_t value;          // an integer or bool
  float floatValue;
  const char16_t* text;    // a string, owned by the value until it is cleared
};

// XUIElementPropDef: one property of a registered class, a field of its instance the scene json can set, or one read
// and written through a getter and setter (id, element, value).
using uiXuiPropGetFunc = int32_t (*)(uint32_t id, uiXuiHandle object, uiXuiPropValue_s* value);
using uiXuiPropSetFunc = int32_t (*)(uint32_t id, uiXuiHandle object, const uiXuiPropValue_s* value);
struct uiXuiPropDef_s {
  uint32_t flags;
  uint32_t id;
  uint32_t offset;                        // the field's offset in the instance
  uint32_t extra;
  const char16_t* name;
  uint32_t type;                          // kXuiPropType*
  const uiXuiPropValue_s* defaultValue;   // what XuiDefault_* gave
  uint32_t custom;
  uiXuiPropGetFunc getter;                // null for a plain field
  uiXuiPropSetFunc setter;
  uint32_t reserved[2];
};

inline constexpr uint32_t kXuiPropTypeBool = 1;
inline constexpr uint32_t kXuiPropTypeInteger = 2;
inline constexpr uint32_t kXuiPropTypeString = 5;

struct uiXuiClassInfo_s {
  const char16_t* name;
  const char16_t* baseName;
  uiXuiObjectProc objectProc;
  uiXuiCreateInstanceFunc createInstance;
  uiXuiDestroyInstanceFunc destroyInstance;
  const uiXuiPropDef_s* propDefs;  // null for a class without properties
  uint32_t propCount;
};


// XUIInitParams and the typeface a font registers.
// XUI's TypefaceDescriptor: the face, the url of its font, a reserved word, the baseline adjust (XUIFONT::Init takes this
// share of the renderer's height off the font's line height, 826DBA48) and the fallback face.
struct uiXuiTypeface_s {
  const char16_t* face;
  const char16_t* url;
  uint32_t reserved;
  float baselineAdjust;
  uint32_t fallback;
};

// The image a texture url names: what the texture loader answers (XUIImageInfo).
struct uiXuiImageInfo_s {
  uint32_t width;
  uint32_t height;
  uint32_t depth;
  uint32_t mipLevels;
  uint32_t unknown_10;
  uint32_t format;
  uint32_t resourceType;
};

// The texture loader the system registers: the texture a url names and its info.
using uiXuiTextureLoaderFunc = int32_t (*)(void* context, const char16_t* url, uiXuiImageInfo_s* info, void** texture);

// Classes and objects.
int32_t uiXuiRegisterClass(const uiXuiClassInfo_s* info, uiXuiClass_s** out);
int32_t uiXuiUnregisterClass(const char16_t* name);
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
// The base class a registered class derives from, null for a root class (XUIClass's +40).
uiXuiClass_s* uiXuiClassGetBase(const uiXuiClass_s* xuiClass);
uiXuiClass_s* uiXuiGetObjectClass(uiXuiHandle object);
uiXuiHandle uiXuiDynamicCast(uiXuiHandle handle, const uiXuiClass_s* xuiClass);
int32_t uiXuiObjectFromHandle(uiXuiHandle handle, void** object);
// The object of a handle of a game class (the guest's ensure functions, CreditsBorder___MeEnsureCreditsBorder and its
// kind): the class and its base looked up by name once, then XuiObjectFromHandle. Null when the handle has none.
uiXuiObject_s* uiXuiObjectFromHandleOfClass(uiXuiHandle handle, const char16_t* className, const char16_t* baseClassName);
// The handle of an object XuiObjectFromHandle gave: its level's (a game class's instance), or the outermost built in
// level's for a built in class's element. 0 for none.
uiXuiHandle uiXuiObjectGetHandle(const uiXuiObject_s* object);
int32_t uiXuiHandleIsValid(uiXuiHandle handle);
uiXuiHandle uiXuiGetOuter(uiXuiHandle handle);
int32_t uiXuiCreateObject(const char16_t* className, uiXuiHandle* out);
void uiXuiDestroyObject(uiXuiHandle object);

// The class every element of the tree is, and the ones the game asks for by their runtime statics.
uiXuiClass_s* uiXuiElementClass();
uiXuiClass_s* uiXuiTabSceneClass();
uiXuiClass_s* uiXuiSceneClass();

// Properties.
int32_t uiXuiObjectGetPropertyId(uiXuiHandle object, const char16_t* name, uint32_t* id);
int32_t uiXuiObjectGetProperty(uiXuiHandle object, uint32_t id, uint32_t index, uiXuiPropValue_s* value);
int32_t uiXuiObjectSetProperty(uiXuiHandle object, uint32_t id, uint32_t index, const uiXuiPropValue_s* value);
int32_t uiXuiPropValueFromString(const char16_t* text, uint32_t type, uiXuiPropValue_s* value);
void uiXuiPropValueSetString(uiXuiPropValue_s* value, const char16_t* text);
void uiXuiPropValueClear(uiXuiPropValue_s* value);
// The defaults a property definition takes (XuiDefault_EmptyString, XuiDefault_False).
const uiXuiPropValue_s* uiXuiDefaultEmptyString();
const uiXuiPropValue_s* uiXuiDefaultFalse();

// Messages.
void uiXuiMessageInit(uiXuiMessage_s* msg, uint32_t id);
void uiXuiMessageExtra(uiXuiMessage_s* msg, void* data, uint32_t size);
int32_t uiXuiSendMessage(uiXuiHandle object, uiXuiMessage_s* msg);
int32_t uiXuiBroadcastMessage(uiXuiHandle object, uiXuiMessage_s* msg);
int32_t uiXuiSetTimer(uiXuiHandle object, uint32_t id, uint32_t milliseconds);

// Elements.
int32_t uiXuiElementGetChildById(uiXuiHandle element, const char16_t* id, uiXuiHandle* child);
int32_t uiXuiElementGetParent(uiXuiHandle element, uiXuiHandle* parent);
int32_t uiXuiElementGetFirstChild(uiXuiHandle element, uiXuiHandle* child);
int32_t uiXuiElementGetLastChild(uiXuiHandle element, uiXuiHandle* child);
int32_t uiXuiElementGetNext(uiXuiHandle element, uiXuiHandle* next);
const char16_t* uiXuiElementGetId(uiXuiHandle element);
int32_t uiXuiElementAddChild(uiXuiHandle element, uiXuiHandle child);
int32_t uiXuiElementIsDescendant(uiXuiHandle element, uiXuiHandle ancestor);
void uiXuiElementSetShow(uiXuiHandle element, uint32_t show);
int32_t uiXuiElementIsShown(uiXuiHandle element);
void uiXuiElementGetPosition(uiXuiHandle element, ml::mlVec* position);
void uiXuiElementSetPosition(uiXuiHandle element, const ml::mlVec* position);
// Native only: the element is placed over something in the 3D world, in the canvas units supportCamMapPosToCanvas gives
// (game/support/support_cam.cpp); the UI pass anchors it in the middle on every display to match.
void uiXuiElementSetPlacedOverWorld(uiXuiHandle element);
void uiXuiElementGetScale(uiXuiHandle element, ml::mlVec* scale);
int32_t uiXuiElementSetScale(uiXuiHandle element, const ml::mlVec* scale);
int32_t uiXuiElementSetPivot(uiXuiHandle element, const ml::mlVec* pivot);
void uiXuiElementGetRotation(uiXuiHandle element, ml::mlQuat* rotation);
void uiXuiElementSetRotation(uiXuiHandle element, const ml::mlQuat* rotation);
void uiXuiElementSetOpacity(uiXuiHandle element, float opacity);
void uiXuiElementGetBounds(uiXuiHandle element, float* width, float* height);
void uiXuiElementSetBounds(uiXuiHandle element, float width, float height);
void uiXuiElementGetFullXForm(uiXuiHandle element, ml::mlMtx44* xform);
void uiXuiElementNotifySizeChanging(uiXuiHandle element, float width, float height, uint32_t flags);
int32_t uiXuiElementTreeHasFocus(uiXuiHandle element);
int32_t uiXuiElementSetFocus(uiXuiHandle element, uint32_t user);
// XuiElementInitUserFocus(element, user, a) (sub_826B2A38): the element's outer object takes the user's focus when it
// wants it, else the first of its children that does; E_FAIL when none does. (The guest's third argument counts
// nested calls in a word only XUI reads; every caller passes 0.)
int32_t uiXuiElementInitUserFocus(uiXuiHandle element, uint32_t user);

// Timelines: an element's named frames and its play range (stage 1 pokes XUITimeline's fields; natively the timeline
// is the UI's).
struct uiXuiNamedFrame_s {
  const char16_t* name;
  uint32_t time;      // the frame
  uint32_t command;   // what the frame does when it is reached
  uint32_t target;    // the frame a goto names
};
uiXuiTimeline_s* uiXuiElementGetTimeline(uiXuiHandle element);
int32_t uiXuiElementFindNamedFrame(uiXuiHandle element, const char16_t* name, int32_t* frame);
int32_t uiXuiElementPlayTimeline(uiXuiHandle element, int32_t start, int32_t initial, int32_t end, uint32_t loop, uint32_t recurse);
uint32_t uiXuiTimelineGetNamedFrameCount(const uiXuiTimeline_s* timeline);
const uiXuiNamedFrame_s* uiXuiTimelineGetNamedFrame(const uiXuiTimeline_s* timeline, uint32_t index);
// The last named frame the timeline passed, -1 for none (XUITimeline's +64).
int32_t uiXuiTimelineGetLastNamedFrame(const uiXuiTimeline_s* timeline);
// The timeline and every track of it set to play from one frame to another (looping or not), from the start.
void uiXuiTimelinePlayRange(uiXuiTimeline_s* timeline, uint32_t from, uint32_t to, uint32_t loop);

// Controls, text and images.
int32_t uiXuiControlGetVisual(uiXuiHandle control, uiXuiHandle* visual);
int32_t uiXuiControlAttachVisual(uiXuiHandle control);
void uiXuiControlSetEnable(uiXuiHandle control, uint32_t enable);
int32_t uiXuiControlIsEnabled(uiXuiHandle control);
int32_t uiXuiControlSetText(uiXuiHandle control, const char16_t* text);
const char16_t* uiXuiControlGetText(uiXuiHandle control);
int32_t uiXuiControlSetImagePath(uiXuiHandle control, const char16_t* path);
int32_t uiXuiControlPlayVisualRange(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end);
uiXuiHandle uiXuiControlGetNavigation(uiXuiHandle control, uint32_t direction, uint32_t a, uint32_t b);
// Native only: a control's navigation (0 up, 1 down, 2 left, 3 right) as the path from its parent it names, and set to
// one, empty for none; and a figure's fill made a solid ARGB colour (ui/ui_elements.cpp).
std::u16string uiXuiControlGetNavigationPath(uiXuiHandle control, uint32_t direction);
void uiXuiControlSetNavigation(uiXuiHandle control, uint32_t direction, const char16_t* path);
void uiXuiFigureSetFillColour(uiXuiHandle figure, uint32_t argb);
int32_t uiXuiFigureSetStroke(uiXuiHandle figure, float width, uint32_t argb);
int32_t uiXuiTextElementSetText(uiXuiHandle element, const char16_t* text);
const char16_t* uiXuiTextElementGetText(uiXuiHandle element);
void uiXuiImageElementSetImagePath(uiXuiHandle element, const char16_t* path);

// Lists and containers.
int32_t uiXuiContainerGetCurSel(uiXuiHandle container, uiXuiHandle* item);
int32_t uiXuiContainerSetCurSel(uiXuiHandle container, uiXuiHandle item);
int32_t uiXuiContainerGetItemControl(uiXuiHandle container, int32_t index, uiXuiHandle* item);
int32_t uiXuiListGetCurSel(uiXuiHandle list, uiXuiHandle* item);
int32_t uiXuiListSetCurSel(uiXuiHandle list, int32_t index);
int32_t uiXuiListGetItemCount(uiXuiHandle list);
int32_t uiXuiListInsertItems(uiXuiHandle list, int32_t index, int32_t count);
int32_t uiXuiListDeleteItems(uiXuiHandle list, int32_t index, int32_t count);
uiXuiHandle uiXuiListGetItemControl(uiXuiHandle list, int32_t index);

// Html text (the speech bubbles, the html texts and the list items' texts). An html text object (XuiHTMLText, 4124
// bytes on the guest, uiXuiHtmlText_s in ui_xui_class_pinata_lists_types.h) is made and deleted natively by
// uiXuiHtmlTextCreate and uiXuiHtmlTextDestroy (ui_xui_class_pinata_htmltext.cpp), and handed to the lists as source
// text.
uiXuiHtmlText_s* uiXuiHtmlTextCreate();
void uiXuiHtmlTextDestroy(uiXuiHtmlText_s* text);
int32_t uiXuiHtmlRegister();
int32_t uiXuiHtmlUnregister();
int32_t uiXuiHtmlSetText(uiXuiHandle html, const char16_t* text);
int32_t uiXuiHtmlGetContentDims(uiXuiHandle html, float* width, float* height);
int32_t uiXuiHtmlSetVScrollPos(uiXuiHandle html, int32_t position);
int32_t uiXuiHtmlControlVScrollBy(uiXuiHandle html, int32_t lines);
int32_t uiXuiHtmlControlSetSmoothScroll(uiXuiHandle html, uint32_t type, uint32_t enable, float speed, float startDelay);
int32_t uiXuiHtmlControlGetVScrollInfo(uiXuiHandle html, int32_t* lines, int32_t* top, int32_t* visible);

// Scenes.
int32_t uiXuiSceneCreate(const char16_t* basePath, const char16_t* scenePath, void* initData, uiXuiHandle* scene);
void uiXuiSceneNavigateFirst(uiXuiHandle parent, uiXuiHandle scene, uint32_t user);
int32_t uiXuiSceneNavigateForward(uiXuiHandle current, uint32_t stayVisible, uiXuiHandle forward, uint32_t user);
int32_t uiXuiSceneNavigateBack(uiXuiHandle current, uiXuiHandle back, uint32_t user);
int32_t uiXuiSceneSetBackScene(uiXuiHandle scene, uiXuiHandle back);
uiXuiHandle uiXuiSceneGetBackScene(uiXuiHandle scene);
int32_t uiXuiScenePlayToTransition(uiXuiHandle scene);
int32_t uiXuiScenePlayFromTransition(uiXuiHandle scene);
int32_t uiXuiScenePlayBackFromTransition(uiXuiHandle scene);
void uiXuiSceneInterruptTransitions(uiXuiHandle scene);
uint32_t uiXuiTabSceneGetCount(uiXuiHandle scene);

// Resources: a package's files, opened by url (memory://, assetMan://).
int32_t uiXuiResourceOpen(const char16_t* url, uiXuiResource_s** resource);
int32_t uiXuiResourceReadAll(uiXuiResource_s* resource, void** data, uint32_t* size);
void uiXuiResourceClose(uiXuiResource_s* resource);
// The block uiXuiResourceReadAll gave freed (stage 1 XMemFree with the attributes it was made with).
void uiXuiResourceFreeData(void* data);

// The runtime: start up, skin, fonts, textures and the frame.
// XuiMessageDiscardResources(msg, data, flags): a message telling elements to let their resources go.
void uiXuiMessageDiscardResources(uiXuiMessage_s* msg, uint32_t* data, uint32_t flags);
// The render device's state reset when it is idle (the device's state object, its idle test and reset, stage 1 slots
// 192, 52 and 32 of the XUI device), and the font renderer's state (idle when nothing draws with it).
void uiXuiRenderDeviceResetIfIdle();
int32_t uiXuiFontRenderIsIdle();
void uiXuiFontRenderAttemptRestart();
int32_t uiXuiInit();
void uiXuiUninit();
int32_t uiXuiRenderCreateDc(uiXuiRenderDc_s** dc);
void uiXuiRenderDestroyDc(uiXuiRenderDc_s* dc);
int32_t uiXuiRenderGetDcSize(uiXuiRenderDc_s* dc, uint32_t* width, uint32_t* height);
int32_t uiXuiRenderBeginDraw(uiXuiRenderDc_s* dc, uint32_t clearColour, uint32_t preRender);
// Native only: a frame of the device context for a scene drawn into its own texture, the canvas rectangle (left, top,
// width, height) filling the texture, its draws handed to the render device's offscreen pass at the end.
int32_t uiXuiRenderBeginDrawOffscreen(uiXuiRenderDc_s* dc, float left, float top, float width, float height);
void uiXuiRenderEndDraw(uiXuiRenderDc_s* dc);
void uiXuiRenderPresent(uiXuiRenderDc_s* dc);
int32_t uiXuiAnimRun(float seconds);
int32_t uiXuiLoadVisualFromBinary(const char16_t* url, const char16_t* prefix);
void uiXuiFreeVisuals(const char16_t* prefix);
void uiXuiFreeUnusedTextures();
int32_t uiXuiRegisterTypeface(const uiXuiTypeface_s* typeface, uint32_t isDefault);
void uiXuiUnregisterTypeface(const char16_t* face);
void uiXuiSetTextureLoader(uiXuiTextureLoaderFunc loader, void* context);
// The game's textures the loader hands the UI, kept alive while the UI draws them.
void uiXuiTextureAddRef(void* texture);

// Added from the pinata class conversions.
// XuiGetFocus(user): the element with the focus of a user (0 to 3), or of any user for kXuiAnyUser (the guest's focus
// slots at 0x83EB07C0 and 0x83E9E1C8, which stage 1 reads inline).
inline constexpr uint32_t kXuiAnyUser = 255;
uiXuiHandle uiXuiGetFocus(uint32_t user);

// The draw scale of an element (the float at +20 of the element's object, which stage 1 writes inline after
// XuiDynamicCast to the element class and XuiObjectFromHandle).
void uiXuiElementSetDrawScale(uiXuiHandle element, float scale);

// The XUI font's substitution of an icon glyph removed (stage 1 searches the font's substitutions at 0x83E9C978 under
// the renderer's lock, 0x83D26774, and calls XuiSubstituteGlyph's removal, sub_826DB528).
void uiXuiRemoveGlyphSubstitution(uint32_t glyph);

// xuiRegisterTextIcon(glyph, getTexture, context) (sub_826E0080): the font draws the glyph with the texture the
// callback gives. The callback (context, glyph, a, width, height, flags, texture, uv) answers the glyph's size and its
// texture and uv rectangle.
using uiXuiTextIconFunc = int32_t (*)(void* context, uint32_t glyph, uint32_t a, uint16_t* width, uint16_t* height, uint16_t* flags, void** texture, float* uv);
int32_t uiXuiRegisterTextIcon(uint32_t glyph, uiXuiTextIconFunc getTexture, void* context);

// Native only: a plain text with this name in it is set smaller where its box would cut it.
void uiXuiTextKeepWhole(std::u16string_view name);

// XuiControlPlayVisualRangeEx(control, start, initial, end, recurse) (sub_826B3030): the control's visual played from
// one named frame to another.
int32_t uiXuiControlPlayVisualRangeEx(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end, uint32_t recurse);

// The XUI control class (its runtime static at 0x83E9D298), null before the UI knows it.
uiXuiClass_s* uiXuiControlClass();

// XuiDestroyBrush(brush): a brush let go (the guest calls the brush object's deleting destructor, vtable +0 with 1).
void uiXuiDestroyBrush(uiXuiHandle brush);

// XuiAttachTextureBrush(texture, brush) (sub_826E5E30): a brush of a texture the game made (natively a render
// texture), which an image presenter draws when its control hands the brush out as its source image. kXuiOk; a failure,
// and no brush, without a texture.
int32_t uiXuiAttachTextureBrush(render::TextureId texture, uiXuiHandle* brush);

// A timeline's play state (XUITimeline's +4): 1 once it stopped at its end frame.
uint32_t uiXuiTimelineGetPlayState(const uiXuiTimeline_s* timeline);


// Added from the system, managers and controls conversions (the same declarations stay in their pending headers).
// XuiRenderInitShared(device, presentParams, textureLoader) (sub_826E5A08): the UI renderer started on the game's
// device and back buffer with the texture loader (Xui::g_prender). Natively the device and buffer are the renderer's.
int32_t uiXuiRenderInitShared(uiXuiTextureLoaderFunc loader);
// Whether the UI renderer is started (Xui::g_prender, 0x83E9C218, set).
int32_t uiXuiRenderIsInitialised();
// The UI renderer let go (its Release, vtable +4) and forgotten.
void uiXuiRenderRelease();
// The xui render device (0x83E9C220): the first dc made, kept (AddRef'd) as the device. Null before.
uiXuiRenderDc_s* uiXuiRenderGetDevice();
void uiXuiRenderSetDevice(uiXuiRenderDc_s* dc);

// XuiRegisterResourceTransport(transport, out) (sub_826B9E48): the resource manager registered as a transport (the
// original hands its frame word at +0x50 as the second argument).
int32_t uiXuiRegisterResourceTransport(uiXuiResourceManager_s* transport, void* out);
// The transport of a name found in the transport list (0x83E9C208, under its lock 0x83D26700), released (its vtable
// +4) and removed (XuiTransportListFind, XuiTransportListRemove; stage 1 inlines the walk).
void uiXuiUnregisterResourceTransport(const char16_t* name);

// XuiVideoRegister() (sub_829575F8), XuiVideoUnregister() and XuiVideoSetPlayer(video, player) (sub_82956690): the
// video element class, and the XMV player a video element shows.
int32_t uiXuiVideoRegister();
void uiXuiVideoUnregister();
int32_t uiXuiVideoSetPlayer(uiXuiHandle video, movie::xmvPlayer_s* player);

// The XUI text element class (its runtime static at 0x83E9D284), null before the UI knows it.
uiXuiClass_s* uiXuiTextElementClass();

// Two words of the runtime's scene object (the XuiSceneElement class's, at +72 and +76) that XuiSystem_c::CreateScene,
// the credits, the star menu and the pip set inline after XuiDynamicCast to uiXuiSceneClass() and
// XuiObjectFromHandle. Their meaning is not known yet.
void uiXuiSceneSetUnknown48(uiXuiHandle scene, uint32_t value);
void uiXuiSceneSetUnknown4C(uiXuiHandle scene, uint32_t value);

// XMemFree(memory, the XUI allocator's attributes 0x248E0000): a string the UI handed over (a button's image path,
// which the property setter keeps and the destructor frees) given back.
void uiXuiMemFree(const void* memory);

// XuiHtmlControlGetVScrollInfo(html, info) (sub_8293CA78): the html control's vertical scroll info into the block (its
// +0 set while the layout is not settled). ui_xui_pending.h's three pointer form lacks the +0 flag the speech bubble
// tests, so this is the block form.
int32_t uiXuiHtmlControlGetVScrollInfo(uiXuiHandle html, uiXuiHtmlScrollInfo_s* info);

}  // namespace detip::native::ui
