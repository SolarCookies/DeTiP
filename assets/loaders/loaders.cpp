// The loader registry (loader.h): every installed asset type the native game can load, one line each. A loader lives
// in its own file, <type>.cpp named by index.csv's type column, which defines the Loader declared here with extern.

#include "assets/loaders/loader.h"

#include <vector>

#include "core/native_alloc.h"

namespace detip::native::assets {

extern const Loader kLoaderAccessorymodel;  // accessorymodel.cpp
extern const Loader kLoaderAction;  // action.cpp
extern const Loader kLoaderAidlist;  // aidlist.cpp
extern const Loader kLoaderCallout;  // callout.cpp
extern const Loader kLoaderInterruptmethods;  // interruptmethods.cpp
extern const Loader kLoaderLoctext;  // loctext.cpp
extern const Loader kLoaderMarker;  // marker.cpp
extern const Loader kLoaderMisc;     // misc.cpp
extern const Loader kLoaderModel;    // model.cpp
extern const Loader kLoaderModelextras;  // modelextras.cpp
extern const Loader kLoaderObjparams;  // objparams.cpp
extern const Loader kLoaderReqspinata;  // reqspinata.cpp
extern const Loader kLoaderScript;  // script.cpp
extern const Loader kLoaderStatspinata;  // statspinata.cpp
extern const Loader kLoaderTexture;  // texture.cpp
extern const Loader kLoaderXcuelist; // xcuelist.cpp
extern const Loader kLoaderXlsdata;  // xlsdata.cpp
extern const Loader kLoaderXuicachefile;  // xuicachefile.cpp
extern const Loader kLoaderXuipackage;  // xuipackage.cpp
extern const Loader kLoaderXuiloadlist;  // xuiloadlist.cpp
extern const Loader kLoaderUimenuitems;  // uimenuitems.cpp
extern const Loader kLoaderFont;  // font.cpp
extern const Loader kLoaderFontcacheabc;  // fontcacheabc.cpp
extern const Loader kLoaderFontcachesbm;  // fontcachesbm.cpp
extern const Loader kLoaderSkeleton;  // skeleton.cpp
extern const Loader kLoaderAnimtable;  // animtable.cpp
extern const Loader kLoaderAnimevents;  // animevents.cpp
extern const Loader kLoaderTurningcircle;  // turningcircle.cpp
extern const Loader kLoaderExpression;  // expression.cpp
extern const Loader kLoaderFxemitter;   // fxemitter.cpp
extern const Loader kLoaderFxparticle;  // fxparticle.cpp
extern const Loader kLoaderFxrumble;    // fxrumble.cpp
extern const Loader kLoaderFxcamshake;  // fxcamshake.cpp
extern const Loader kLoaderGardenfeature;  // gardenfeature.cpp
extern const Loader kLoaderBifspecpinata;  // bifspecpinata.cpp
extern const Loader kLoaderAnim;  // anim.cpp
extern const Loader kLoaderScripttable;  // scripttable.cpp
extern const Loader kLoaderStatetable;  // statetable.cpp
extern const Loader kLoaderTaggroup;  // taggroup.cpp
extern const Loader kLoaderPip;  // pip.cpp
extern const Loader kLoaderCutscene;  // cutscene.cpp
extern const Loader kLoaderCutsceneevents;  // cutsceneevents.cpp
extern const Loader kLoaderVincedata;  // vincedata.cpp
extern const Loader kLoaderXenontv;  // xenontv.cpp
extern const Loader kLoaderEntrypoint;  // entrypoint.cpp
extern const Loader kLoaderScriptpinata;  // scriptpinata.cpp
extern const Loader kLoaderActorgoals;  // actorgoals.cpp

std::span<const Loader* const> Loaders() {
  static const std::vector<const Loader*> loaders = {
      // One line per loader, &kLoader<Type>, its Loader declared above this function with extern (loader.h).
      &kLoaderAccessorymodel,
      &kLoaderAction,
      &kLoaderAidlist,
      &kLoaderCallout,
      &kLoaderInterruptmethods,
      &kLoaderLoctext,
      &kLoaderMarker,
      &kLoaderMisc,
      &kLoaderModel,
      &kLoaderModelextras,
      &kLoaderObjparams,
      &kLoaderReqspinata,
      &kLoaderScript,
      &kLoaderStatspinata,
      &kLoaderTexture,
      &kLoaderXcuelist,
      &kLoaderXlsdata,
      &kLoaderXuicachefile,
      &kLoaderXuipackage,
      &kLoaderXuiloadlist,
      &kLoaderUimenuitems,
      &kLoaderFont,
      &kLoaderFontcacheabc,
      &kLoaderFontcachesbm,
      &kLoaderSkeleton,
      &kLoaderAnimtable,
      &kLoaderAnimevents,
      &kLoaderTurningcircle,
      &kLoaderExpression,
      &kLoaderFxemitter,
      &kLoaderFxparticle,
      &kLoaderFxrumble,
      &kLoaderFxcamshake,
      &kLoaderGardenfeature,
      &kLoaderBifspecpinata,
      &kLoaderAnim,
      &kLoaderScripttable,
      &kLoaderStatetable,
      &kLoaderTaggroup,
      &kLoaderPip,
      &kLoaderCutscene,
      &kLoaderCutsceneevents,
      &kLoaderVincedata,
      &kLoaderXenontv,
      &kLoaderEntrypoint,
      &kLoaderScriptpinata,
      &kLoaderActorgoals,
  };
  return loaders;
}

const Loader* FindLoader(std::string_view type) {
  for (const Loader* loader : Loaders()) {
    if (loader->type == type) {
      return loader;
    }
  }
  return nullptr;
}

void ReleaseLoaded(Loaded& loaded) {
  if (loaded.data != nullptr) {
    if (loaded.release != nullptr) {
      loaded.release(loaded.data);
    } else {
      Free(loaded.data);
    }
  }
  loaded = Loaded{};
}

}  // namespace detip::native::assets
