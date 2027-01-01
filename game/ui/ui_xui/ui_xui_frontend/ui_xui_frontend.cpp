// ui_xui_frontend, native: the front end's XUI classes registered with the UI.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"

namespace detip::native::ui {

namespace {

// The classes' statics the registration fills (each class and its XuiScene base): the attract sequence (0x83D1F8C0,
// 0x83D1F8BC), the player status (0x83D1F8D8, 0x83D1F8D4), press start (0x83D1F8E0, 0x83D1F8DC), the search options
// (0x83D1F8F8, 0x83D1F8F4), the quick search (0x83D1F900, 0x83D1F8FC) and the title screen (0x83D1F908, 0x83D1F904).
// The modules that read some of them in stage 1 (the pinata script, the frontend controller) look their classes up
// themselves natively.
uiXuiClassStatics_s g_attractSequenceClass;
uiXuiClassStatics_s g_playerStatusClass;
uiXuiClassStatics_s g_pressStartClass;
uiXuiClassStatics_s g_searchOptionsClass;
uiXuiClassStatics_s g_searchQuickClass;
uiXuiClassStatics_s g_titleScreenClass;

}  // namespace

// uiXuiFrontendRegisterClasses(): the front end's scenes registered: the attract sequence (and its static data), the
// options list classes, the player status, press start and search options scenes, the search list classes, then the
// quick search and the title screen.
void uiXuiFrontendRegisterClasses() {
  static constexpr uiXuiClassRegistration_s kAttractSequence[] = {
      {u"AttractSequence", u"XuiScene", AttractSequence__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_attractSequenceClass},  // 0x8213BCBC
  };
  static constexpr uiXuiClassRegistration_s kFrontendScenes[] = {
      {u"FrontendPlayerStatus", u"XuiScene", FrontendPlayerStatus__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_playerStatusClass},  // 0x8214C02C
      {u"PressStart", u"XuiScene", PressStart__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pressStartClass},                        // 0x8214C27C
      {u"SearchOptions", u"XuiScene", SearchOptions__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_searchOptionsClass},               // 0x8214C60C
  };
  static constexpr uiXuiClassRegistration_s kSearchAndTitle[] = {
      {u"SearchQuick", u"XuiScene", SearchQuick__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_searchQuickClass},  // 0x8214C8B4
      {u"TitleScreen", u"XuiScene", TitleScreen__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_titleScreenClass},  // 0x82130F64
  };
  RegisterClasses(kAttractSequence);
  AttractSequence__InitStaticData();
  uiXuiFrontendOptionsListRegisterClasses();
  RegisterClasses(kFrontendScenes);
  uiXuiFrontendSearchListRegisterClasses();
  RegisterClasses(kSearchAndTitle);
}
DETIP_NATIVE(sub_825CDD78, uiXuiFrontendRegisterClasses);

}  // namespace detip::native::ui
