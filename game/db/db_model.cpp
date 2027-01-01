// db_model, native: model assets: their units by type, the runtime record of them, and loading and releasing a model.

#include "game/db/db.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/db/db_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"

namespace detip::native::db {

namespace {

constexpr const char* kNameModel = "model";                    // 0x821175D4
constexpr const char* kNameModelExtras = "modelextras";        // 0x821175DC
constexpr const char* kNameAccessoryModel = "accessorymodel";  // 0x821175E8
constexpr const char* kNameModelUnit = "modelUnit";            // 0x821175F8
constexpr const char* kNameLocUnit = "locUnit";                // 0x82117604

// The loading screen kept alive between the steps of a model initialisation: the screen updated, then the loading
// step of the active scene (appSceneGetActiveScene inlined).
void LoadingStep() {
  video::videoMainUpdateUILoadingScreen();
  app::appSceneKeepGardenTicking(app::appSceneGetActiveScene());
}

// The model types' callbacks as the Types table holds them: nullsub_1 (0x8249E9D0) for relocate, which the table's
// callers test for and call.
void NullRelocate(void*, void*, void*) {}

int32_t InitModel(void* data) {
  return meInitModel(static_cast<dbModel_s*>(data));
}

void ReleaseModel(void* data) {
  meReleaseModel(static_cast<const dbModel_s*>(data));
}

// A model type's entry of the Types table given the model callbacks. The guest also stores its own lower case name
// string over the table's (meGetTypeFromName matched it ignoring case); natively that string is the literal here.
void RegisterModelType(const char* name) {
  const int32_t type = asset::meGetTypeFromName(name);
  asset::assetType_s* entry = asset::assetTypeGet(type);
  entry->name = name;
  entry->releaseFunc = &ReleaseModel;
  entry->relocateFunc = &NullRelocate;
  entry->initFunc = &InitModel;
}

const dbModelRuntime_s* Runtime(const dbModel_s* model) {
  return model->runtime;
}

}  // namespace

// meGetUnit(model, type): the data of the unit of that type, or null.
void* meGetUnit(const dbModel_s* model, int32_t type) {
  const uint32_t count = model->numUnits;
  const dbModelUnit_s* units = model->units;
  for (uint32_t i = 0; i < count; ++i) {
    if (type == units[i].type) {
      return units[i].unit;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821FB3C0, meGetUnit);

// meGetModelUnits(model): the runtime record filled with the units by type.
void meGetModelUnits(const dbModel_s* model) {
  dbModelRuntime_s* runtime = model->runtime;
  const auto unit = [&](int32_t type) { return meGetUnit(model, type); };
  runtime->unit11 = unit(11);
  runtime->unit6 = unit(kUnitTypeTriHits);
  runtime->unit16 = unit(16);
  runtime->unit19 = unit(kUnitTypeMold);
  runtime->textures = static_cast<scenegraph::dbModelTextureUnit_s*>(unit(kUnitTypeTextures));
  runtime->unit18 = unit(18);
  runtime->unit5 = static_cast<dbExtent_s*>(unit(kUnitTypeExtent));
  runtime->unit8 = static_cast<dbJointMap_s*>(unit(kUnitTypeJointMap));
  runtime->unit3 = unit(3);
  runtime->unit17 = static_cast<dbLightVolumes_s*>(unit(kUnitTypeLightVolumes));
  runtime->locators = static_cast<dbLocator_s*>(unit(kUnitTypeLocators));
  runtime->unit4 = static_cast<dbModelVolumeList_s*>(unit(kUnitTypeVolumeList));
  runtime->scenegraph = static_cast<scenegraph::dbScenegraph_s*>(unit(kUnitTypeScenegraph));
  runtime->unit24 = static_cast<dbModelSwitches_s*>(unit(kUnitTypeSwitches));
  runtime->cleared = 0;
}
DETIP_NATIVE(sub_821FB410, meGetModelUnits);

// meInitModel(model): the init callback of a model asset: the runtime record allocated and filled, the textures, the
// scenegraph and the textures of unit 17 (the light volumes') initialised, and the garden setup when there is one,
// with the loading screen kept alive between the steps. Returns 1.
int32_t meInitModel(dbModel_s* model) {
  model->runtime = static_cast<dbModelRuntime_s*>(gl::glMemAlloc(sizeof(dbModelRuntime_s)));
  meGetModelUnits(model);
  const dbModelRuntime_s* runtime = Runtime(model);
  LoadingStep();
  if (runtime->textures != nullptr) {
    dbModelTextureUnitInit(runtime->textures, model);
  }
  LoadingStep();
  scenegraph::dbScenegraph_s* sg = runtime->scenegraph;
  if (sg != nullptr) {
    if (sg->sgRoot != nullptr) {
      scenegraph::scenegraphDrawInitModel(sg);
    }
    dbModelTextureUnitInit(&sg->textureList, model);
  }
  LoadingStep();
  if (runtime->unit17 != nullptr) {
    dbModelTextureUnitInit(&runtime->unit17->textures, model);
  }
  LoadingStep();
  if (meGetUnit(model, kUnitTypeGardenSetup) != nullptr) {
    dbGardenSetupInit(static_cast<dbGardenSetup_s*>(meGetUnit(model, kUnitTypeGardenSetup)));
  }
  LoadingStep();
  return 1;
}
DETIP_NATIVE(rex_meInitModel_821FB518, meInitModel);

// meReleaseModel(model): the release callback of a model asset: the render data and textures of the scenegraph, the
// own textures and those of unit 17 released, and the runtime record freed. The scenegraph's game side allocation is
// left at -1 (all bits set) once freed, as the guest leaves it.
void meReleaseModel(const dbModel_s* model) {
  scenegraph::dbScenegraph_s* sg = Runtime(model)->scenegraph;
  if (sg != nullptr) {
    scenegraph::meSetupGlobals(sg);
    scenegraph::meRecursiveRelease(sg->sgRoot);
    render::drawCommonResetStateNoBlock(render::renderGetDevice());
    if (sg->gamesideAllocationPtr != nullptr) {
      gl::glMemFree(sg->gamesideAllocationPtr);
      std::memset(&sg->gamesideAllocationPtr, 0xFF, sizeof(sg->gamesideAllocationPtr));
    }
    dbModelTextureUnitRelease(&sg->textureList);
  }
  scenegraph::dbModelTextureUnit_s* textures = Runtime(model)->textures;
  if (textures != nullptr) {
    dbModelTextureUnitRelease(textures);
  }
  dbLightVolumes_s* unit17 = Runtime(model)->unit17;
  if (unit17 != nullptr) {
    dbModelTextureUnitRelease(&unit17->textures);
  }
  gl::glMemFree(model->runtime);
}
DETIP_NATIVE(sub_821FB688, meReleaseModel);

// dbModelInit(): the model, modelextras and accessorymodel asset types registered with the model callbacks.
void dbModelInit() {
  RegisterModelType(kNameModel);
  RegisterModelType(kNameModelExtras);
  RegisterModelType(kNameAccessoryModel);
}
DETIP_NATIVE(sub_821FB740, dbModelInit);

// dbModel_Serialise(stream, model): every unit as an address, the runtime record, and on a read the runtime record
// filled again. Returns 1.
int32_t dbModel_Serialise(serialise::serialiseStream_s* stream, dbModel_s* model) {
  for (uint32_t i = 0; i < model->numUnits; ++i) {
    serialise::serialiseStreamRW_AddressX(stream, &model->units[i], kNameModelUnit);
  }
  if (model->runtime != nullptr) {
    dbModelRuntime_Serialise(stream, model->runtime);
  }
  if (stream->streamType == serialise::kStreamRead) {
    meGetModelUnits(model);
  }
  return 1;
}
DETIP_NATIVE(sub_821FB850, dbModel_Serialise);

// dbModelRuntime_Serialise(stream, runtime): every locator as an address, as a loop. Returns 1.
int32_t dbModelRuntime_Serialise(serialise::serialiseStream_s* stream, const dbModelRuntime_s* runtime) {
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  const dbLocator_s* locators = runtime->locators;
  if (locators != nullptr) {
    const dbLocatorUnit_s* first = LocatorUnits(locators);
    const dbLocatorUnit_s* end = first + locators->numLocators;
    for (const dbLocatorUnit_s* unit = first; unit < end; ++unit) {
      serialise::serialiseStreamRW_AddressX(stream, const_cast<dbLocatorUnit_s*>(unit), kNameLocUnit);
    }
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_821FB8E0, dbModelRuntime_Serialise);

// The units other modules read inline (native only, unmarked): the console read the runtime record at fixed offsets.
const scenegraph::dbScenegraph_s* dbModelGetScenegraph(const dbModel_s* model) {
  return Runtime(model)->scenegraph;
}

const dbLocator_s* dbModelGetLocators(const dbModel_s* model) {
  return Runtime(model)->locators;
}

const dbModelVolumeList_s* dbModelGetVolumeList(const dbModel_s* model) {
  return Runtime(model)->unit4;
}

const dbExtent_s* dbModelGetExtent(const dbModel_s* model) {
  return Runtime(model)->unit5;
}

// The width the path states give a model's path: its extent's bounding cylinder radius (the runtime's +28, its +36),
// null for a model without an extent.
const float* dbModelGetPathWidth(const dbModel_s* model) {
  const dbExtent_s* extent = Runtime(model)->unit5;
  return extent != nullptr ? &extent->boundingCylinderRadius : nullptr;
}

const dbLightVolumes_s* dbModelGetPointLights(const dbModel_s* model) {
  return Runtime(model)->unit17;
}

const dbTriHit_s* dbModelGetTriHits(const dbModel_s* model) {
  return static_cast<const dbTriHit_s*>(Runtime(model)->unit6.get());
}

const uint8_t* dbModelGetBoneMap(const dbModel_s* model) {
  const dbJointMap_s* map = Runtime(model)->unit8;
  return map != nullptr ? map->joints : nullptr;
}

const uint8_t* dbModelGetJointRemap(const dbModel_s* model) {
  return dbModelGetBoneMap(model);
}

const uint8_t* dbModelGetJointTable(const dbModel_s* model) {
  return dbModelGetBoneMap(model);
}

const dbModelSwitches_s* dbModelGetSwitches(const dbModel_s* model) {
  return Runtime(model)->unit24;
}

const float* dbModelGetExtentBoundingSphereRadius(const dbModel_s* model) {
  const dbExtent_s* extent = dbModelGetExtent(model);
  return extent != nullptr ? &extent->boundingSphereRadius : nullptr;
}

const float* dbModelGetGaitSpeed(const dbModel_s* model) {
  return dbModelGetExtentBoundingSphereRadius(model);
}

const float* dbModelGetExtentBoundingCylinder(const dbModel_s* model) {
  const dbExtent_s* extent = dbModelGetExtent(model);
  return extent != nullptr ? &extent->boundingCylinderOffset.x : nullptr;
}

const float* dbModelGetBoundsRadius(const dbModel_s* model) {
  const dbExtent_s* extent = dbModelGetExtent(model);
  return extent != nullptr ? &extent->boundingCylinderRadius : nullptr;
}

int32_t dbModelVolumeListGetCount(const dbModelVolumeList_s* list) {
  return list->count;
}

const dbModelVolume_s* dbModelVolumeListGetFirst(const dbModelVolumeList_s* list) {
  return list->count > 0 ? &list->volumes[0].unit : nullptr;
}

const dbModelVolume_s* dbModelVolumeListGetNext(const dbModelVolumeList_s* list, const dbModelVolume_s* volume) {
  const auto* record = reinterpret_cast<const dbModelVolumeRecord_s*>(volume);
  const ptrdiff_t next = record - list->volumes.get() + 1;
  return next < list->count ? &list->volumes[next].unit : nullptr;
}

bool dbModelSwitchesHas(const dbModelSwitches_s* switches, uint32_t index) {
  if (switches == nullptr || index >= switches->numSwitches) {
    return false;
  }
  return ((switches->present[index >> 3] >> (index & 7u)) & 1u) != 0;
}

}  // namespace detip::native::db
