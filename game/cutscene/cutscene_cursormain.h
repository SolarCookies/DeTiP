#pragma once

// cutscene_cursormain, native: the scene's cursor workspace (stage 1 game/cutscene/cutscene_inst.cpp keeps it, as it
// sits between the cutscene functions in the retail build; it is the cursor module's).

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorMain_s;

cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// The same workspace as the ui and the competition lobby read it inline (scene +18944, then +2280). Native only.
cursorMain_s* appSceneGetCursorMain(const app::appScene_s* scene);

// The same workspace and its shown cursor (its +20) as the garden reads them inline. Native only.
struct cursorInst_s;
cursorMain_s* sceneGetCursorMain(app::appScene_s* scene);
cursorInst_s* sceneGetCursor(const app::appScene_s* scene);

}  // namespace detip::native::cursor
