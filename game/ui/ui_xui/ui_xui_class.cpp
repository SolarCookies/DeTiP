// ui_xui_class, native: the game's base XUI classes (button, dynamic texture, list, speech bubble, message box, scene)
// made for the UI and registered with it, the object procedure every class shares, and the shared text buffers.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr float kButtonPressScale = 0.4f;  // 0x3ECCCCCD at 0x820C9F6C, the seconds before a press holds
constexpr uint32_t kMessageBoxScene = 148;

// The shared text buffers (g_uiTextBuffer at 0x83E9F4B0 and the name buffer at 0x83E9ECB0).
char16_t g_textBuffer[kUiTextBufferSize];
char g_nameBuffer[kUiTextBufferSize];

// The button's property table (0x83E9CD20, four entries, built on the first call; the built flag is 0x83E9CD1C).
uiXuiPropDef_s g_buttonPropDefs[4];
bool g_buttonPropDefsBuilt = false;

// An image path property of the button: a string at its field, with the image path getter and setter.
void ButtonImagePathProp(uiXuiPropDef_s* entry, uint32_t id, uint32_t offset, const char16_t* name) {
  entry->id = id;
  entry->offset = offset;
  entry->extra = 0;
  entry->name = name;
  entry->type = kXuiPropTypeString;
  entry->defaultValue = uiXuiDefaultEmptyString();
  entry->custom = 0;
  entry->getter = XuiClass_Button_c__GetImagePath;
  entry->setter = XuiClass_Button_c___MeSetImagePath;
  entry->reserved[0] = 0;
  entry->reserved[1] = 0;
}

// The start of every CreateInstance: the out pointer cleared and the instance allocated cleared (its size asked for,
// the answer unused), as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h). Null
// when out of memory.
template <typename T>
T* AllocInstance(void** out) {
  *out = nullptr;
  T* instance = static_cast<T*>(gl::glMemAllocCleared(sizeof(T)));
  gl::glMemGetAllocSize(instance);
  return instance;
}

// One class of the base registration: its names, factory functions and the statics its _MeEnsure looks up.
struct BaseClass {
  const char16_t* name;
  const char16_t* baseName;
  uiXuiCreateInstanceFunc createInstance;
  uiXuiDestroyInstanceFunc destroyInstance;
  uiXuiClass_s** classStatic;
  uiXuiClass_s** baseClassStatic;
};

// The statics the registration fills (0x83A5506C and 0x82C54BF4 the button's, then 0x83A56070 to 0x83A56094). The
// button's and the scene's are read through XuiClass_Button_cClass and XuiClass_SceneClass; the registration writes
// these copies as the guest wrote its statics.
uiXuiClass_s* g_baseClassStatics[6][2];

}  // namespace

char16_t* uiTextBuffer() {
  return g_textBuffer;
}

char* uiNameBuffer() {
  return g_nameBuffer;
}

// XuiClass_Button_c::CreateInstance(hObj, out): a new button: 32 idle key states, no images, both users 255, a press
// that holds after 0.4 seconds. S_OK, or E_OUTOFMEMORY.
int32_t XuiClass_Button_c__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiButton_s* button = AllocInstance<uiXuiButton_s>(out);
  if (button == nullptr) {
    return kXuiOutOfMemory;
  }
  button->impl.handle = 0;
  button->impl.vtable = &XuiClass_Button_cGetFuncs()->impl;
  button->flash = 0;
  button->effect = 0;
  for (uiXuiButtonState_s& state : button->states) {
    state.time = 0.0f;
    state.mode = 3;
    state.released = 0;
    state.refused = 0;
  }
  button->pressKey = 0;
  button->userKnown = 0;
  button->unknown_20C = 0;
  button->user = 255;
  button->pressUser = 255;
  button->keyframesFound = 0;
  button->visualWithoutKeyframes = 0;
  button->holdTime = kButtonPressScale;
  button->acceptAllInput = 0;
  button->data = nullptr;
  button->holdable = 0;
  button->hasKeyframes = 1;
  button->hasHold = 0;
  button->keepPress = 0;
  button->imagePaths[0] = nullptr;
  button->imagePaths[1] = nullptr;
  button->imagePaths[2] = nullptr;
  button->impl.handle = object;
  *out = button;
  return kXuiOk;
}
DETIP_NATIVE(sub_82294CE8, XuiClass_Button_c__CreateInstance);

// XuiClass_Button_c::_GetPropDef(count): the button's property table, built on the first call: the three image paths
// and AcceptAllInput (a bool defaulting to false). Four entries.
const uiXuiPropDef_s* XuiClass_Button_c___GetPropDef(uint32_t* count) {
  if (!g_buttonPropDefsBuilt) {
    g_buttonPropDefsBuilt = true;
    uiXuiPropDef_s* entry0 = &g_buttonPropDefs[0];
    uiXuiPropDef_s* entry1 = &g_buttonPropDefs[1];
    uiXuiPropDef_s* entry2 = &g_buttonPropDefs[2];
    uiXuiPropDef_s* entry3 = &g_buttonPropDefs[3];
    // The first entry's flags are never written (a static, so zero); the others' are cleared.
    ButtonImagePathProp(entry0, 0, static_cast<uint32_t>(offsetof(uiXuiButton_s, imagePaths[0])), u"ImagePath_1");
    entry1->flags = 0;
    ButtonImagePathProp(entry1, 1, static_cast<uint32_t>(offsetof(uiXuiButton_s, imagePaths[1])), u"ImagePath_2");
    entry2->flags = 0;
    ButtonImagePathProp(entry2, 2, static_cast<uint32_t>(offsetof(uiXuiButton_s, imagePaths[2])), u"ImagePath_3");
    entry3->flags = 0;
    entry3->id = 3;
    entry3->offset = static_cast<uint32_t>(offsetof(uiXuiButton_s, acceptAllInput));
    entry3->extra = 0;
    entry3->name = u"AcceptAllInput";
    entry3->type = kXuiPropTypeBool;
    entry3->defaultValue = uiXuiDefaultFalse();
    entry3->custom = 0;
    entry3->getter = nullptr;
    entry3->setter = nullptr;
    entry3->reserved[0] = 0;
    entry3->reserved[1] = 0;
  }
  *count = 4;
  return g_buttonPropDefs;
}
DETIP_NATIVE(sub_82294DE0, XuiClass_Button_c___GetPropDef);

// XuiClass_DynamicTexture_c::CreateInstance(hObj, out): a new dynamic texture on the XUI system, its position and
// orientation cleared and its scale 1. S_OK, or E_OUTOFMEMORY.
int32_t XuiClass_DynamicTexture_c__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiDynamicTexture_s* texture = AllocInstance<uiXuiDynamicTexture_s>(out);
  if (texture == nullptr) {
    return kXuiOutOfMemory;
  }
  texture->impl.handle = 0;
  texture->impl.vtable = &XuiClass_DynamicTexture_cGetFuncs()->impl;
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  texture->brush = 0;
  texture->scale = 1.0f;
  texture->system = system;
  texture->texture = render::TextureId{};
  texture->width = 0;
  texture->height = 0;
  texture->model = nullptr;
  texture->draw = nullptr;
  texture->unknown_64 = 0;
  texture->position[1] = 0.0f;
  texture->position[0] = 0.0f;
  texture->impl.handle = object;
  texture->orientation[2] = 0.0f;
  *out = texture;
  texture->orientation[1] = 0.0f;
  texture->orientation[0] = 0.0f;
  return kXuiOk;
}
DETIP_NATIVE(sub_82294FA0, XuiClass_DynamicTexture_c__CreateInstance);

// XuiClassList_c::Register(hObj, out): the list class's CreateInstance: a new list. S_OK, or E_OUTOFMEMORY.
int32_t XuiClassList_c__Register(uiXuiHandle object, void** out) {
  uiXuiList_s* memory = AllocInstance<uiXuiList_s>(out);
  if (memory == nullptr) {
    return kXuiOutOfMemory;
  }
  uiXuiList_s* list = XuiClassList_c__XuiClassList_c(memory);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  list->handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82295060, XuiClassList_c__Register);

// XuiClass_SpeechBubble::CreateInstance(hObj, out): a new speech bubble: an html control with its html text, then the
// bubble's own fields. S_OK, or E_OUTOFMEMORY.
int32_t XuiClass_SpeechBubble__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiSpeechBubble_s* bubble = AllocInstance<uiXuiSpeechBubble_s>(out);
  if (bubble == nullptr) {
    return kXuiOutOfMemory;
  }
  bubble->impl.handle = 0;
  bubble->impl.vtable = CXuiHtmlControlImplGetFuncs();
  XuiHTMLText__XuiHTMLText(&bubble->html);
  bubble->initialised = 0;
  bubble->measured = 0;
  bubble->contentWidth = 0;
  bubble->contentHeight = 0;
  bubble->impl.vtable = &XuiClass_SpeechBubbleGetFuncs()->impl;
  bubble->startShowTime = 0.0f;
  bubble->unknown_1034 = 0;
  bubble->endShowTime = 0.0f;
  bubble->lineHeight = 0;
  bubble->startShowTimer = 0.0f;
  bubble->linesShown = 0;
  bubble->endShowTimer = 0.0f;
  bubble->scrollPending = 1;
  bubble->scrollTime = 0;
  bubble->callbackState = 3;
  bubble->impl.handle = object;
  *out = bubble;
  return kXuiOk;
}
DETIP_NATIVE(sub_822950D0, XuiClass_SpeechBubble__CreateInstance);

// uiXuiClassRegisterBaseClasses(): the six base classes registered with the UI, each followed by the lookups its
// _MeEnsure would make (the class and its base class by name into their statics). Only the button has properties.
void uiXuiClassRegisterBaseClasses() {
  const BaseClass kBaseClasses[] = {
      {u"XuiClass_Button_c", u"XuiButton", XuiClass_Button_c__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_baseClassStatics[0][0], &g_baseClassStatics[0][1]},
      {u"XuiClass_DynamicTexture_c", u"XuiControl", XuiClass_DynamicTexture_c__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_baseClassStatics[1][0], &g_baseClassStatics[1][1]},
      {u"XuiClassList_c", u"XuiList", XuiClassList_c__Register, JournalVillageGossipList__DestroyInstance, &g_baseClassStatics[2][0], &g_baseClassStatics[2][1]},
      {u"XuiClass_Scene", u"XuiScene", XuiClass_Scene__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_baseClassStatics[3][0], &g_baseClassStatics[3][1]},
      {u"XuiClass_MessageBox", u"XuiScene", XuiClass_MessageBox__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_baseClassStatics[4][0], &g_baseClassStatics[4][1]},
      {u"XuiClass_SpeechBubble", u"XuiHtmlControl", XuiClass_SpeechBubble__CreateInstance, XuiClassPinataGamerTag__DestroyInstance, &g_baseClassStatics[5][0], &g_baseClassStatics[5][1]},
  };
  bool first = true;
  for (const BaseClass& base : kBaseClasses) {
    uiXuiClassInfo_s info{};
    info.name = base.name;
    info.baseName = base.baseName;
    info.objectProc = CXuiElementImplBase___ObjectProc;
    info.createInstance = base.createInstance;
    info.destroyInstance = base.destroyInstance;
    if (first) {
      info.propDefs = XuiClass_Button_c___GetPropDef(&info.propCount);
      first = false;
    }
    uiXuiClass_s* handle = nullptr;
    uiXuiRegisterClass(&info, &handle);
    *base.classStatic = uiXuiFindClass(base.name);
    *base.baseClassStatic = uiXuiFindClass(base.baseName);
  }
}
DETIP_NATIVE(sub_82295198, uiXuiClassRegisterBaseClasses);

// XuiClass_MessageBox::CreateInstance(hObj, out): a new message box, a scene of id 148. S_OK, or E_OUTOFMEMORY.
int32_t XuiClass_MessageBox__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiScene_s* box = AllocInstance<uiXuiScene_s>(out);
  if (box == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene__XuiClass_Scene(box, static_cast<int32_t>(kMessageBoxScene));
  box->vtable = XuiClass_MessageBoxGetFuncs();
  box->handle = object;
  *out = box;
  return kXuiOk;
}
DETIP_NATIVE(sub_822954F8, XuiClass_MessageBox__CreateInstance);

// XuiClass_Scene::CreateInstance(hObj, out): a new scene; only its vtable and handle are set, as on the guest (its
// constructor is not run). S_OK, or E_OUTOFMEMORY.
int32_t XuiClass_Scene__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiScene_s* scene = AllocInstance<uiXuiScene_s>(out);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  scene->handle = 0;
  scene->vtable = XuiClass_SceneGetFuncs();
  scene->handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_82295570, XuiClass_Scene__CreateInstance);

// CXuiElementImplBase::_ObjectProc(hObj, msg, pvThis): every class's object procedure: the instance's first vtable
// slot (its ObjectProc) on the message.
int32_t CXuiElementImplBase___ObjectProc([[maybe_unused]] uiXuiHandle object, uiXuiMessage_s* msg, void* self) {
  const uiXuiImplFuncs_s* funcs = static_cast<uiXuiElementImpl_s*>(self)->vtable;
  return funcs->objectProc(self, msg);
}
DETIP_NATIVE(sub_822955E0, CXuiElementImplBase___ObjectProc);

const uiXuiSceneFuncs_s* XuiClass_MessageBoxGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_SceneGetFuncs());
    funcs->onInit = XuiClass_MessageBox__OnInit;
    funcs->onDestroy = XuiClass_MessageBox__OnDestroy;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
