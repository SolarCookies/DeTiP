// entity mind pinata animal sfx, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_sfx.cpp): the animal's idle sounds: up to three from its sound database, one at a random
// time while it stands still.
//
// The sound database is a raw record of its asset (entityMindPinataAnimalSfxDatabase_s): the native asset loader fills
// it from the installed json.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_sfx.h"

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

// The sound channel the idle sounds play on.
constexpr uint32_t kSfxChannel = 1;

// The node type of a cue name in the database's save.
constexpr uint32_t kNodeCue = 9012;

}  // namespace

// entityMindPinataAnimalSfxConstruct(mind, params): the sound database the parameters name opened and its sounds
// counted (up to three, ending at the first empty name); with any, the first sound waits a random time between the
// database's first delays.
void entityMindPinataAnimalSfxConstruct(entityMindPinataAnimalInst_s* mind, const entityMindPinataAnimalParams_s* params) {
  if (asset::IsAid(params->sfxDatabaseAid)) {
    const entityMindPinataAnimalSfxDatabase_s* const data = static_cast<const entityMindPinataAnimalSfxDatabase_s*>(asset::assetManOpen(params->sfxDatabaseAid));
    mind->_sfx.data = data;
    if (data != nullptr) {
      for (uint32_t i = 0; i < kAnimalSfxCues && data->cues[i][0] != 0; ++i) {
        ++mind->_sfx.numSounds;
      }
    }
  }
  if (mind->_sfx.numSounds == 0 || mind->_sfx.data == nullptr) {
    return;
  }
  const float unit = AnimalRandomUnit();
  const entityMindPinataAnimalSfxDatabase_s* const data = mind->_sfx.data;
  const float low = data->initialTimeMin;
  const float range = data->initialTimeMax - low;
  mind->_sfx.timer = low + range * unit;
}
DETIP_NATIVE(sub_823989D8, entityMindPinataAnimalSfxConstruct);

// entityMindPinataAnimalSfxTick(mind): while the body takes no input changes (its input not ignored this frame, not
// disabled and its disable timer at 0), the sound timer counts down (avatarTimerCountDown, inlined); when it runs out,
// a random one of the sounds plays and the next waits a random time between the database's repeat delays.
void entityMindPinataAnimalSfxTick(entityMindPinataAnimalInst_s* mind) {
  if (mind->_sfx.numSounds == 0) {
    return;
  }
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  const actor::actorBodyInst_s* const body = ActorPart(actor)->body;
  if (body->_input.ignoreThisFrame != 0 || body->_input.disableCount != 0 || body->_input.disableTimer != 0.0f || !WordIsSet(mind->_sfx.timer)) {
    return;
  }
  if (CountDown(mind->_sfx.timer, actor->_timer.secs) != 0.0f) {
    return;
  }
  const float unit = AnimalRandomUnit();
  const float count = static_cast<float>(mind->_sfx.numSounds);
  const int32_t index = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * count));
  const char* const sound = mind->_sfx.data->cues[static_cast<uint32_t>(index) & 0x01FFFFFFu];
  avatar::avatarSfxRequestExecDefault(AnimalActor(mind), kSfxChannel, sound, 0, 0, 0, 1.0f);
  const entityMindPinataAnimalSfxDatabase_s* const data = mind->_sfx.data;
  const float nextUnit = AnimalRandomUnit();
  const float low = data->repeatTimeMin;
  const float range = data->repeatTimeMax - low;
  mind->_sfx.timer = low + range * nextUnit;
}
DETIP_NATIVE(sub_82398AF0, entityMindPinataAnimalSfxTick);

// entityMindPinataAnimalSfxDatabase_Serialise(stream, sfxDatabase): the sound database (400 bytes): initialTimeMin,
// initialTimeMax, repeatTimeMin, repeatTimeMax, then each cue's name as a structure of its own.
int32_t entityMindPinataAnimalSfxDatabase_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalSfxDatabase_s* sfxDatabase) {
  using namespace serialise;
  SetSize(stream, sizeof(entityMindPinataAnimalSfxDatabase_s));
  RWFloat(stream, &sfxDatabase->initialTimeMin, "initialTimeMin");
  RWFloat(stream, &sfxDatabase->initialTimeMax, "initialTimeMax");
  RWFloat(stream, &sfxDatabase->repeatTimeMin, "repeatTimeMin");
  RWFloat(stream, &sfxDatabase->repeatTimeMax, "repeatTimeMax");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kAnimalSfxCues; ++i) {
    char* const cue = sfxDatabase->cues[i];
    SerialiseMember(stream, cue, kAnimalSfxCueSize, "cues", kNodeCue, 1, [&] {
      SetSize(stream, kAnimalSfxCueSize);
      RWString(stream, cue, kAnimalSfxCueSize, "text");
    });
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82398C70, entityMindPinataAnimalSfxDatabase_Serialise);

}  // namespace detip::native::entity
