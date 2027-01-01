#pragma once

// ui, the UI runtime's core: what XUI was to the game, on host data. The game's XUI layer (game/ui/ui_xui) calls
// it through the ui service functions game/ui/ui_xui/ui_xui_pending.h declares (XuiFoo becomes ui::uiXuiFoo); this
// header is the runtime's own, shared by its files and by nothing outside ui.
//
// The model follows XUI's (docs/native_progress_ui_runtime.md has the whole picture):
//
// - An element is one object of the tree (a canvas, a scene, a button, a text). It is made of a class (registered with
//   uiXuiRegisterClass, or one of XUI's own built in classes) and that class's bases, and every class of that chain is
//   one level of the element with a handle of its own, as XUI gave every class of an object an inner object. The level
//   of the most derived class is the outer one; its handle is the one XuiSceneCreate and XuiCreateObject give out.
//   XuiDynamicCast finds the level of a class, XuiObjectFromHandle gives a level's instance: what the game's
//   CreateInstance made for a game class, the element itself for a built in one.
// - Handles are XUI's: the slot's index in the low 16 bits and the slot's serial in the high 16, so a stale handle is
//   never mistaken for a new object and 0 is never a handle.
// - A message goes to the outer level first and down the chain to the root class while nobody handles it; a game class
//   answers through its object procedure (CXuiElementImplBase::_ObjectProc on the instance), a built in class through
//   BuiltInProc. An object destroyed while a message is being handled by it is only marked; it goes when the handling
//   ends (XUI's lock count at the object's +16).
// - Scenes and the skin's visuals come from the trees of their XUI package, the native record the xuipackage loader
//   gives (ui_scene_data.cpp).
//
// The UI runs on the game's main thread, as the game drove XUI; nothing here locks.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::ui {

// XUIClass: a registered class, or one of XUI's built in ones.
struct uiXuiClass_s {
  std::u16string name;
  std::u16string baseName;
  uiXuiClass_s* base = nullptr;                      // null for XuiElement, the root of every chain
  uiXuiObjectProc objectProc = nullptr;              // null for a built in class (BuiltInProc answers for it)
  uiXuiCreateInstanceFunc createInstance = nullptr;
  uiXuiDestroyInstanceFunc destroyInstance = nullptr;
  std::vector<uiXuiPropDef_s> props;                 // a copy of the game's table; names and defaults stay the game's statics
  bool builtIn = false;
  uint32_t depth = 0;                                // 0 for XuiElement, one more for each class below it
};

namespace runtime {
struct Element;
}  // namespace runtime

// XUITimeline: an element's timeline (its named frames and the range it plays). Frames run at 60 a second, as the XUI
// tool authored them.
struct uiXuiTimeline_s {
  runtime::Element* element = nullptr;
  std::vector<std::u16string> names;          // the named frames' names, owned here
  std::vector<uiXuiNamedFrame_s> namedFrames;  // in time order, each name pointing into names
  uint32_t length = 0;                         // the last frame
  float frame = 0.0f;                          // where it is
  int32_t start = 0;
  int32_t end = 0;                             // below 0 for the last frame
  int32_t notifyEnd = -1;                      // the frame whose reaching sends the end message, -1 for none
  int32_t initialOffset = 0;                   // where in the range it begins
  bool loop = false;
  bool startPending = false;                   // played, not run yet: the next run takes it to its first frame
  bool stopOnNext = false;                     // a "goto and stop" ran
  bool playOnNext = false;                     // a "goto and play" ran: the next stop command is ignored
  uint32_t playState = 1;                      // XUITimeline's +4: bit 0 stopped, bit 1 started and not told yet
  int32_t currentNamedFrame = -1;              // the next named frame it comes to, -1 past the last (XUITimeline's +64)
  std::vector<uiXuiPackageSubTimeline_s> subTimelines;  // what it animates: the element's children by Id, their keyframes
};

// The device context the UI draws into (XUI's dc): the 1280 x 720 canvas, the console's back buffer, whatever the
// window's size; the renderer's UI pass places the canvas on the frame (render/ui/ui_placement.h).
struct uiXuiRenderDc_s {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t refs = 1;
  bool drawing = false;
  ml::mlMtx44 view{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};  // the view transform (+72)
};

// An open resource (XuiResourceOpen): a reader of a registered transport, or a block of memory a memory:// url names.
struct uiXuiResourceManager_s;
struct uiXuiResourceReader_s;
struct uiXuiResource_s {
  uiXuiResourceReader_s* reader = nullptr;  // a transport's reader, released on close
  const uint8_t* memory = nullptr;          // a memory:// url's block
  uint32_t size = 0;
  uint32_t position = 0;
};

namespace runtime {

// The HRESULTs of XUI the game sees beside the ones ui_xui_pending.h names.
inline constexpr int32_t kBadHandle = static_cast<int32_t>(0x8030000Au);     // not an object, or not of the class
inline constexpr int32_t kNoParent = static_cast<int32_t>(0x8030000Bu);      // a scene to navigate has no parent
inline constexpr int32_t kNotFound = static_cast<int32_t>(0x80300017u);      // no child of that id, no visual
inline constexpr int32_t kEmptyName = static_cast<int32_t>(0x80300012u);     // a resource without a name
inline constexpr int32_t kLoadFailed = static_cast<int32_t>(0x80300013u);    // a scene or visual file not there
inline constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001u);

// XUI's own message ids the runtime sends beside those of uiXuiMessageId.
inline constexpr uint32_t kXmSetShowstate = 18;       // data: {shown}; kXmGetShowstate asks for the same
inline constexpr uint32_t kXmGetEnablestate = 2002;   // data: {enabled}
inline constexpr uint32_t kXmSetEnablestate = 2003;   // data: {enabled} (XuiControlSetEnable)
inline constexpr uint32_t kXmSetSourceText = 2016;  // data: uiXuiSourceTextData_s (the game's senders name it themselves)
inline constexpr uint32_t kXmParentChanged = 5;   // data: {1, 0, the new parent}
inline constexpr uint32_t kXmKeyUp = 37;          // kXmKeyDown's pair, the same data
inline constexpr uint32_t kXmTimer = 39;          // data: {the timer's id}
inline constexpr uint32_t kXmNavigated = 41;      // broadcast to a scene navigated to (no data)
inline constexpr uint32_t kXmInterrupt = 42;      // a running transition stopped
inline constexpr uint32_t kXmDiscardResources = 40;  // data: {the flags}
inline constexpr uint32_t kXmNavReturn = 26;      // sent to a scene navigated back to (data: {the scene left})
inline constexpr uint32_t kXmNavForward = 43;     // asked of the scene left (data: {the scene to go to}, which it may change)
inline constexpr uint32_t kXmPlayVisual = 2006;      // data: {whether the focus is given, the focus}; {0, 0} for the control's own
inline constexpr uint32_t kXmGetTopItem = 2010;      // data: {the top item}
inline constexpr uint32_t kXmSetTopItem = 2011;      // data: {the top item}
inline constexpr uint32_t kXmSetItemCheck = 2020;    // data: {the item, checked}
inline constexpr uint32_t kXmSetScrollEndState = 2023;  // data: {0 nothing more, 1 more, 2 scrolling}

// The scene behaviour of a built in scene (the fields of XUI's scene object the navigation uses: +36, +56, +64, +68,
// +72 and +76). A transition plays the scene's own timeline between its named frames (TransTo1 to EndTransTo1, by the
// index words XuiSystem_c::CreateScene and the game set); the skin's transition visuals (+40 to +52) are not kept yet.
struct SceneState {
  uiXuiHandle backScene = 0;
  uiXuiHandle navigatingTo = 0;      // the scene this one navigates forward to while its transition runs (+36)
  uint32_t transitionFlags = 0;      // bit 0: a transition runs; bit 1: a transition was asked to wait (+56)
  uint32_t transitionType = 0;       // kXuiTransition* (+64)
  uint32_t transitionAction = 0;     // 0 play, 1 hide at the end, 2 destroy at the end (+68)
  uint32_t fromIndex = 0;            // the number of the timeline ranges the out and back in transitions play (+72)
  uint32_t toIndex = 0;              // the number of those of the in and back out transitions (+76); 0 for the plain names
  uiXuiHandle focusChild = 0;        // the element under the scene that last had a user's focus (+8), given it again
  std::u16string file;               // native: the scene file it was made from (XuiSceneCreate's path), for test routes
  uiXuiHandle currentItem = 0;       // the scene's own child holding the focus as its XN_SETFOCUS notes it (also +8)
};

// XuiHtmlControl's state (ui_html.cpp): its laid out html and its scrolling.
struct HtmlState;

// XuiList's state (ui_lists.cpp): its parts, its item controls and which items they show.
struct ListState;

// XuiTabScene's state (ui_tabscene.cpp): its flags, its tabs and the one shown.
struct TabSceneState;

// XuiSlider's state (Xui::XuiSliderElement +16 to +36, ui_slider.cpp): its range, its value within it, the step a key
// moves it by and the acceleration of a held key (its delay and its rate, which CXuiSlider::SetAccel sets); XUI makes
// a slider with the range 0 to 100, the value 0 and the step 1. The runtime does not move a focused slider by keys
// yet, so the acceleration is kept and not used.
struct SliderState {
  int32_t rangeMin = 0;
  int32_t rangeMax = 100;
  int32_t value = 0;
  int32_t step = 1;
  int32_t accelDelay = 0;
  int32_t accel = 0;
};

// A value an element was given by name and the runtime keeps no field for (the scene json's other properties).
struct NamedValue {
  std::u16string name;
  uiXuiPropValue_s value{};
  std::u16string text;               // a string value's characters (value.text points here)
};

// One class level of an element.
struct Level {
  uiXuiClass_s* xuiClass = nullptr;
  uiXuiHandle handle = 0;
  void* instance = nullptr;          // what the class's CreateInstance made; null for a built in class
};

// An element of the tree.
struct Element {
  std::vector<Level> levels;         // XuiElement's level first, the outer (most derived) level last
  Element* parent = nullptr;
  std::vector<Element*> children;    // in order, the first drawn first; changed by AddChild and Unlink alone
  size_t siblingIndex = 0;           // its place among its parent's children
  std::u16string id;

  // XuiElement's properties.
  ml::mlVec position{0.0f, 0.0f, 0.0f};
  ml::mlVec scale{1.0f, 1.0f, 1.0f};
  ml::mlVec pivot{0.0f, 0.0f, 0.0f};
  ml::mlQuat rotation{0.0f, 0.0f, 0.0f, 1.0f};
  float width = 0.0f;
  float height = 0.0f;
  float opacity = 1.0f;
  float drawScale = 1.0f;            // the element object's +20
  bool shown = true;
  bool inputDisabled = false;        // XuiElementEnableInput(0), the element's +240 bit 2
  bool placedOverWorld = false;      // native: placed by the game over the 3D world (uiXuiElementSetPlacedOverWorld)

  // XuiControl's, XuiText's and XuiImage's.
  bool enabled = true;
  std::u16string text;
  std::u16string imagePath;
  uiXuiHandle imageBrush = 0;        // the image as a brush (XM_SET_SOURCE_IMAGE with a brush), 0 for none
  std::u16string visualName;         // the skin visual the control asks for (its Visual property)
  uiXuiHandle navigation[4] = {};    // left, right, up, down
  int32_t itemAssociation = -1;      // the list item a control shows (XuiControl's +12), -1 for none
  bool checked = false;              // XuiCheckbox's check state
  uint32_t scrollEndState = 0;       // XuiScrollEnd's state (XM_SET_SCROLLEND_STATE)
  SliderState slider;                // XuiSlider's

  // XuiList's, made when its parts are generated (shared, so the struct stays ui_lists.cpp's).
  std::shared_ptr<ListState> list;

  // XuiTabScene's, made from its properties when first asked for (shared, so the struct stays ui_tabscene.cpp's).
  std::shared_ptr<TabSceneState> tabScene;

  // XuiVideo's.
  movie::xmvPlayer_s* videoPlayer = nullptr;

  // XuiHtmlControl's and XuiHtmlElement's, made on first use (shared, so the struct stays ui_html.cpp's).
  std::shared_ptr<HtmlState> html;

  std::unique_ptr<uiXuiTimeline_s> timeline;
  std::unique_ptr<SceneState> scene;  // made for every element of a scene class
  std::vector<NamedValue> values;
  std::vector<uiXuiPackageProp_s> objects;  // its object and figure properties (a figure's Fill, Stroke and Points), its own copy

  uint32_t locks = 0;                // messages being handled by it (XUI's +16)
  bool destroyMarked = false;        // XuiDestroyObject ran; it goes when the last lock ends (XUI's +20 bit 0)
  bool freeing = false;              // being freed: its children go first, and a lock their messages take on it frees nothing

  uiXuiHandle Outer() const { return levels.back().handle; }
  uiXuiClass_s* Class() const { return levels.back().xuiClass; }
};

// XUI's built in classes, in the order ui_objects.cpp makes them.
enum class BuiltInKind : uint8_t {
  kElement,
  kCanvas,
  kText,
  kFigure,
  kControl,
  kVisual,
  kLabel,
  kScene,
  kButton,
  kNavButton,
  kBackButton,
  kCheckbox,
  kRadioButton,
  kRadioGroup,
  kTextPresenter,
  kGroup,
  kSound,
  kTransition,
  kListItem,
  kScrollEnd,
  kScrollBar,
  kList,
  kCommonList,
  kComboBox,
  kComboBoxList,
  kProgressBar,
  kSlider,
  kEdit,
  kCaret,
  kMessageBox,
  kImagePresenter,
  kImage,
  kTabScene,
  kNineGrid,
  kEffect,
  kTextureEffect,
  kGrayscaleEffect,
  kRecolorEffect,
  kBrightPassEffect,
  kEdgeEffect,
  kHVBlurEffect,
  kHBlurEffect,
  kVBlurEffect,
  kHtmlPresenter,
  kHtmlElement,
  kHtmlControl,
  kVideo,
  kCount,
};

// ui_objects.cpp: the handle table and the classes.
Element* ElementOf(uiXuiHandle handle);                 // null for 0, a stale handle or a freed slot
const Level* LevelOf(uiXuiHandle handle);
uiXuiHandle HandleOfObject(const void* object);       // the handle whose object (instance or built in element) it is, 0 for none
bool IsA(const uiXuiClass_s* xuiClass, const uiXuiClass_s* base);
bool ElementIsA(const Element* element, const uiXuiClass_s* base);
uiXuiClass_s* BuiltIn(BuiltInKind kind);                // a built in class, registered on first use
Element* CreateElement(uiXuiClass_s* xuiClass);         // every level's handle and instance made; null when a CreateInstance failed
int32_t Send(Element* element, uiXuiMessage_s* msg);    // through the chain, the outer level first
int32_t Bubble(Element* element, uiXuiMessage_s* msg);  // to the element, then up its parents until handled
void Destroy(Element* element);                         // XuiDestroyObject on an element
void AddChild(Element* parent, Element* child, Element* before = nullptr);
void Unlink(Element* element);
void SetValue(Element* element, std::u16string_view name, const uiXuiPropValue_s& value);
const NamedValue* FindValue(const Element* element, std::u16string_view name);
void KillTimer(uiXuiHandle object, uint32_t id);        // XuiKillTimer: the object's timer of that id stopped

// A lock on an element while one of its messages is handled: its destruction waits for the last one.
class Lock {
 public:
  explicit Lock(Element* element);
  ~Lock();
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;

 private:
  Element* element_;
};

// ui_elements.cpp: focus.
void ForgetFocus(const Element* element);               // an element going loses every user's focus
void SetUserFocus(Element* element, uint32_t user);
Element* UserFocus(uint32_t user);
uint32_t FocusUserOf(const Element* element);           // XuiElementGetFocusUser: the user whose focus it is, kXuiAnyUser for none
Element* TreeFocus(const Element* element);             // XuiElementTreeGetFocus: a user's focus on the element or under it, null for none
bool IsDescendant(const Element* ancestor, const Element* element);  // the element is under the ancestor (not the ancestor itself)

// ui_elements.cpp: layout. An element's children moved and sized by their Anchor after its size changed, and theirs.
void LayoutAnchored(Element* element, float oldWidth, float oldHeight);
ml::mlMtx44 MultiplyMatrices(const ml::mlMtx44& a, const ml::mlMtx44& b);  // a, then b
ml::mlMtx44 LocalTransform(const Element* element);      // its scale about the pivot, its rotation and its position
void AttachVisual(Element* control);                   // the skin's visual of its Visual property as its first child, sized to it
void SetVisual(Element* control, std::u16string_view name);  // the Visual property set: the old visual let go, the new one attached
// Why a control's visual is told to show its state: the visual attached or the enable state set (the focus as it is),
// or the focus just gained or lost (XUI's XM_PLAY_VISUAL and the play on focus changing).
enum class ControlVisualCause { kRefresh, kFocusGained, kFocusLost };
void PlayControlVisual(Element* control, ControlVisualCause cause);  // the visual's range for the control's state
// XUI's visual states (the table at 0x820CAD24) the lists and scroll ends play beside a control's own.
enum class ControlVisualState : uint32_t { kNormalSel = 11, kNormalSelCheck = 12, kNormalSelDisable = 13, kNormalSelCheckDisable = 14, kScrollMore = 15, kScrolling = 16, kScrollMoreDisable = 17 };
bool PlayVisualState(Element* control, ControlVisualState state);  // the state's range on the control's visual, or its fallback's; false for none

// ui_slider.cpp: XuiSlider's visual held at its value's frame of its state's range (and its thumb's range played with
// `withThumb`), and its range, value and step properties from scene data (false for another property).
void SliderShowProgress(Element* slider, bool focused, bool withThumb);
bool SliderSetProp(Element* slider, std::u16string_view name, int32_t value);

// ui_tabscene.cpp: XuiTabScene's messages (its init shows its default tab); false: the message goes on.
bool TabSceneMessage(Element* scene, uiXuiMessage_s* msg);

// ui_timelines.cpp: the timelines.
uiXuiTimeline_s* TimelineOf(Element* element);          // null for an element without one
int32_t FindNamedFrame(const uiXuiTimeline_s* timeline, std::u16string_view name);  // its index, -1 for none
void Play(uiXuiTimeline_s* timeline, int32_t start, int32_t initial, int32_t end, bool loop);
void EndTimeline(uiXuiTimeline_s* timeline);            // set to its range's end and stopped, its end message sent
void TimelinesForget(const uiXuiTimeline_s* timeline);  // a timeline going stops being run

// ui_scenes.cpp: the scenes.
void SceneStateMake(Element* element);                  // the scene state an element of a scene class gets
bool SceneTransitionMessage(Element* element, uiXuiMessage_s* msg);  // XUI's scene's answer to a transition or timeline message; true when it took it
void SceneSetFocus(Element* scene);                     // XUI's scene given a user's focus hands it on to an element under it
void BubbleSelChanged(Element* container, int32_t item, int32_t old);  // XM_NOTIFY XN_SELCHANGED bubbled from a list or scene
void SceneNotifyFocus(Element* scene, const uiXuiNotify_s& notify);  // XN_SETFOCUS from below: the child holding it current
void SceneRememberFocus(Element* focus);                // the scenes above an element that took a user's focus keep it as theirs

// ui_scene_data.cpp: the trees of an open XUI package (uiXuiPackageData_s, named by its memory:// url).
const uiXuiPackageXur_s* FindPackageFile(std::u16string_view url, std::u16string_view file);  // the url's file when `file` is empty; null when none
Element* MakeTree(const uiXuiPackageNode_s& node, std::string_view file);  // the node and its children made; null when its class could not be made
void SetPackageValue(Element* element, std::u16string_view path, const uiXuiPackageValue_s& value);  // a property by its path ("Position", "Fill.FillColor", "StopColor[1]")
Element* LoadSceneTree(std::u16string_view basePath, std::u16string_view scenePath);  // the file's root canvas, or null when the package lacks it

// ui_lists.cpp: XuiList's, XuiListItem's and XuiScrollEnd's answers to their messages, and XuiControl's keyboard
// navigation and item control lookup (Xui::XuiListElement::ObjectProc 826C8300, XuiListItemElement::ObjectProc 826C4CE8,
// the scroll end's 826AE6B8, XuiControlElement::ObjectProc 826C0AB8); true when the message was taken.
bool ListMessage(Element* list, uiXuiMessage_s* msg);
bool ListItemMessage(Element* item, uiXuiMessage_s* msg);
bool ScrollEndMessage(Element* scrollEnd, uiXuiMessage_s* msg);
bool ControlListMessage(Element* control, uiXuiMessage_s* msg);
void ListVisualChanged(Element* list);                  // the list's visual attached again: its parts made anew from it
bool ListItemPlayVisual(Element* item, ControlVisualCause cause);  // the selected item's NormalSel range; false when not the selection

// ui_scenes.cpp: _XuiSendInitializationNotification (826B14F8): XM_PARENT_CHANGED pre order, XM_INIT post order.
int32_t SendInitialization(Element* element, uiXuiHandle parent, void* initData);

// ui_html.cpp: XuiHtmlControl's answers to its messages (CXuiHtmlControl's message map: the source text set, the
// content size, scrolling, its scroll timer); true when it took the message.
bool HtmlControlMessage(Element* element, uiXuiMessage_s* msg);
bool HtmlElementMessage(Element* element, uiXuiMessage_s* msg);  // XuiHtmlElement's: its source text set and asked for

// ui_render.cpp: the render walk, XUI's element default for XM_RENDER and XM_PRE_RENDER: the message on to every shown
// child, in order.
void RenderChildren(Element* element, const uiXuiMessage_s* msg);

// ui_drawing.cpp: the device context's frame (begun, then handed to the renderer's UI pass, or for a scene drawn into
// its texture the canvas rectangle left, top, width, height mapped onto that texture and handed to the render device's
// offscreen pass), and an element rendered: its own draws, then its children.
void DrawBegin(uiXuiRenderDc_s* dc);
void DrawBeginOffscreen(uiXuiRenderDc_s* dc, float left, float top, float width, float height);
void DrawEnd(uiXuiRenderDc_s* dc);
void RenderElement(Element* element, const uiXuiMessage_s* msg);

// ui_render.cpp: urls.
bool SameNameIgnoringCase(std::u16string_view a, std::u16string_view b);
bool ParseMemory(std::u16string_view rest, uint64_t* address, uint32_t* size, std::u16string_view* file);  // "<address>,<size>[#<file>]", hex
const uiXuiPackageNode_s* FindVisual(std::u16string_view name);  // the skin's visual of that Id, null when none is loaded
// ui_render.cpp: the texture the game's loader gives for a url (natively its db::dbTexture_s), null for none.
void* LoadTexture(std::u16string_view url);
// ui_render.cpp: the texture a brush shows (uiXuiAttachTextureBrush), none for a brush that is not one.
render::TextureId BrushTexture(uiXuiHandle brush);

// Text helpers.
std::u16string ToU16(std::string_view text);
std::string ToNarrow(std::u16string_view text);
size_t Length(const char16_t* text);

}  // namespace runtime

}  // namespace detip::native::ui
