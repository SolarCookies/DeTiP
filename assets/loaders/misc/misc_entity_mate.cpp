// The misc loader's kinds of the romance maze's settings (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;
namespace scenecontrol = entity::scenecontrol;

// The Loathers' part of the settings, from the asset's loose fields (the install names none of them): +0x020 the red
// and blue scales, the laugh time, the homing rate, a word and the coin offset; +0x044 four words, the spin rate, the
// two models and the flare and beam textures, the flare's size and time; +0x084 a word and the nine animation sets;
// +0x350 the six animation cycles; +0x37C the heart's scale.
void ReadLoatherSettings(Fields& fields, scenecontrol::entitySceneControlPinataMateMiniGameLoatherSettings_s& loather) {
  float first[8] = {};
  fields.Read("unknown_020+0x0", first);
  loather.scale = first[0];
  loather.scaleSmall = first[1];
  loather.laughTime = first[2];
  loather.homingRate = first[3];
  loather.offset = {first[5], first[6], first[7]};
  fields.Read("unknown_044+0x10", loather.spinRate);
  fields.Aid("unknown_044+0x14", loather.model);
  fields.Aid("unknown_044+0x1C", loather.modelLarge);
  fields.Aid("unknown_044+0x24", loather.flareAid);
  fields.Aid("unknown_044+0x2C", loather.beamAid);
  float flare[2] = {};
  fields.Read("unknown_044+0x34", flare);
  loather.flareSize = flare[0];
  loather.flareTime = flare[1];
  fields.Aid("unknown_084+0x4", loather.animDefault);
  fields.Aid("unknown_084+0xC", loather.animColour);
  fields.Aid("unknown_084+0x14", loather.animMoving);
  fields.Aid("unknown_084+0x1C", loather.animLaugh);
  fields.Aid("unknown_084+0x24", loather.animFlash);
  fields.Aid("unknown_084+0x2C", loather.animAltDefault);
  fields.Aid("unknown_084+0x34", loather.animAltColour);
  fields.Aid("unknown_084+0x3C", loather.animAltMoving);
  fields.Aid("unknown_084+0x44", loather.animAltLaugh);
  float cycles[6] = {};
  fields.Read("unknown_350+0x0", cycles);
  loather.cycleDistance = cycles[0];
  loather.cycleShortest = cycles[1];
  loather.cycleLongest = cycles[2];
  loather.cycleColour = cycles[3];
  loather.cycleDefault = cycles[4];
  loather.cycleLaughWait = cycles[5];
  fields.Read("unknown_37C+0x0", loather.scaleLarge);
}

bool MateMiniGameSettings(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  scenecontrol::entitySceneControlPinataMateMiniGameSettings_s settings{};
  fields.Read("chargePush", settings.chargePush);
  fields.Read("endingTime", settings.endingTime);
  fields.Read("endingClockRate", settings.endingClockRate);
  fields.Read("timePenalty", settings.timePenalty);
  fields.Read("spinTime", settings.spinTime);
  fields.Read("areaDepth", settings.areaDepth);
  fields.Read("stateWait", settings.stateWait);
  fields.Read("sizeRatio", settings.sizeRatio);
  fields.Read("chainReach", settings.chainReach);
  fields.Aid("mazeAid", settings.mazeAid);
  for (uint32_t i = 0; i < 3; ++i) {
    fields.Aid("mateUnitAids", settings.mateUnitAids[i], i);
    fields.Aid("mateUnitAids2", settings.mateUnitAids2[i], i);
  }
  fields.Aid("ringAidA", settings.ringAidA);
  fields.Aid("ringAidB", settings.ringAidB);
  fields.Read("reachedCue", settings.reachedCue);
  fields.Read("lossCue", settings.lossCue);
  fields.Read("cameraY", settings.cameraY);
  fields.Read("cameraZ", settings.cameraZ);
  fields.Read("cameraPitch", settings.cameraPitch);
  fields.Read("commentaryWait", settings.commentaryWait);
  fields.Read("lineWait", settings.lineWait);
  fields.Read("bubbleTime", settings.bubbleTime);
  fields.Read("turnLimit", settings.turnLimit);
  fields.Read("slowPush", settings.slowPush);
  fields.Read("extraHeartCredit", settings.extraHeartCredit);
  fields.Read("twinHeartCredit", settings.twinHeartCredit);
  fields.Read("wildCardChance", settings.wildCardChance);
  fields.Read("followHeight", settings.followHeight);
  fields.Read("cameraDistance", settings.cameraDistance);
  fields.Read("heartTimeBonus", settings.heartTimeBonus);
  fields.Read("coinRate", settings.coinRate);
  fields.Read("twinChance", settings.twinChance);
  fields.Read("distanceScalar", settings.distanceScalar);
  for (uint32_t i = 0; i < scenecontrol::kMateMiniGameCueNames; ++i) {
    fields.Read(Fields::Item("cueNames", i, "name"), settings.cueNames[i]);
  }
  fields.Read("bubbleX", settings.bubbleX);
  fields.Read("bubbleY", settings.bubbleY);
  ReadLoatherSettings(fields, settings.loather);
  return fields.Give(std::move(settings), sizeof(settings), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"romance maze settings", MateMiniGameSettings},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityMate() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
