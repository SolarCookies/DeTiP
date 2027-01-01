// scene_setup, native: entering a scene: its script, named after the scene, opened and run.

#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr const char* kAidFormat = "aid_%s_%s";
constexpr const char* kScriptType = "script";

// Where the search for the '_' that ends a scene name's type starts.
constexpr uint32_t kNameSearchStart = 5;

}  // namespace

// sceneSetupEnterScene(scene, sceneName): the scene's script (aid_script_<the name past the first '_' from its sixth
// character>) opened, put on the scene's scripts and run once; the hooks told its aid and the script (null when it
// ended at once or did not open).
void sceneSetupEnterScene(app::appScene_s* scene, const char* sceneName) {
  uint32_t start = kNameSearchStart;
  while (sceneName[start] != '_') {
    ++start;
  }
  char aid[kSceneNameSize];  // an assetId_s in its text form, as assetIdPrintf writes it (128 bytes)
  asset::assetIdPrintf(aid, kAidFormat, kScriptType, sceneName + start + 1);
  const sceneSetupScriptAidHookFunc onAid = sceneMainGetScriptAidHook();
  if (onAid != nullptr) {
    onAid(reinterpret_cast<const uint8_t*>(aid));
  }
  // Opened by its text (assetManOpen, 0x821D1C10, which hashes it), not as an 8 byte aid.
  // The script's record is its ops (script::scriptOp_s, the End op last), the first op the asset's data.
  const script::scriptOp_s* script = static_cast<const script::scriptOp_s*>(asset::assetManOpen(aid));
  if (script != nullptr) {
    script::scriptListEntry_s* entry = static_cast<script::scriptListEntry_s*>(ds::dsListInsert(&scene->scriptList));
    entry->op = script;
    entry->script = script;
    if (script::scriptListTick(scene) != 0) {
      script = nullptr;
    }
  }
  const sceneSetupScriptHookFunc onScript = sceneMainGetScriptHook();
  if (onScript != nullptr) {
    onScript(script);
  }
}
DETIP_NATIVE(sub_8226C898, sceneSetupEnterScene);

}  // namespace detip::native::scene
