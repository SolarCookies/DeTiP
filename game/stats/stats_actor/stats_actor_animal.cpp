// stats_actor_animal, native: an animal's mate data and the loctext of its requirements.

#include <string>

#include "game/modding/variants/variant_meals.h"
#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kJustForFun = "justforfun_";  // 0x8213CC18
constexpr const char* kEmpty = "";                  // 0x820A0E08
const std::string kModAnimal = "animal_";           // before a mod species' token, native only
constexpr const char* kReqLoctextFormat = "aid_loctext_pinata_text_reqspinata_actor_%s_%s%s";  // 0x8213CC24

// The assetId_s of a requirement's loctext by the name the asset has for the animal ("animal_worm"); 0 when it does not exist.
int32_t ReqLoctextNamed(const char* animal, uint32_t req, uint8_t* aid, uint32_t justForFun) {
  char text[kAidTextSize];
  asset::assetIdPrintf(text, kReqLoctextFormat, animal, justForFun != 0 ? kJustForFun : kEmpty, support::supportPinataReqName(req));
  const char* const changed = modding::variants::VariantTextsFor(text);  // native only: a mod's variants change what is asked for
  asset::statsCommonGetStatsAidFromTag(changed != nullptr ? changed : text, aid);
  return asset::assetDbExists(aid) != 0 ? 1 : 0;
}

}  // namespace

// statsActorAnimalGetMateData(stats, tag): the mate data for a mate of tag, or null.
const statsActorAnimal_MateData_s* statsActorAnimalGetMateData(const statsActorAnimal_s* stats, int32_t tag) {
  if (stats->actorCommon.common.ownTag == tag) {
    return &stats->mateData;
  }
  for (const statsActorAnimal_MateDataSpec_s& mate : stats->mateDataSpecials) {
    if (mate.partnerTag == tag) {
      return &mate.mateData;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8254A578, statsActorAnimalGetMateData);

// stage 1 not verified yet
// statsActorAnimalGetMateAid(stats, aid, tag) (name proposed): the aid for a mate of tag into aid; nothing for a tag
// the animal does not mate with.
void statsActorAnimalGetMateAid(const statsActorAnimal_s* stats, uint8_t* aid, int32_t tag) {
  if (stats->actorCommon.common.ownTag == tag) {
    CopyAid(aid, stats->mateAid);
    return;
  }
  for (const statsActorAnimal_MateDataSpec_s& mate : stats->mateDataSpecials) {
    if (mate.partnerTag == tag) {
      CopyAid(aid, mate.mateAid);
      return;
    }
  }
}
DETIP_NATIVE(sub_8254A5D0, statsActorAnimalGetMateAid);

// statsActorAnimalIsSpecialTag(stats) (name proposed): whether the animal's tag is one of 19 tags between 3 and 138
// (the original's jump table).
int32_t statsActorAnimalIsSpecialTag(const statsActorAnimal_s* stats) {
  switch (stats->actorCommon.common.ownTag) {
    case 3: case 10: case 26: case 34: case 53: case 55: case 77: case 83: case 88: case 90:
    case 93: case 95: case 100: case 119: case 129: case 131: case 134: case 137: case 138:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8254A6A8, statsActorAnimalIsSpecialTag);

// stage 1 not verified yet
// statsActorAnimalGetReqLoctextAid(stats, req, aid, justForFun) (name proposed): the assetId_s of the loctext of
// requirement req for the animal ("..._<tag>_[justforfun_]<req>"); 0 (and a cleared aid) when it does not exist. Natively a mod
// species has one of its own for a requirement its mod wrote, and its base's for the rest.
int32_t statsActorAnimalGetReqLoctextAid(const statsActorAnimal_s* stats, uint32_t req, uint8_t* aid, uint32_t justForFun) {
  const int32_t tag = stats->actorCommon.common.ownTag;
  if (const std::string& token = tags::Token(tag); !token.empty() && ReqLoctextNamed((kModAnimal + token).c_str(), req, aid, justForFun) != 0) {
    return 1;
  }
  if (ReqLoctextNamed(support::supportPinataTagName(tags::BehaviourTag(tag)), req, aid, justForFun) != 0) {
    return 1;
  }
  ClearAid(aid);
  return 0;
}
DETIP_NATIVE(sub_8254A900, statsActorAnimalGetReqLoctextAid);

// stage 1 not verified yet
// statsActorAnimalGetReqLoctextAidForMode(stats, req, aid) (name proposed): the requirement's loctext aid; in the just
// for fun mode its own text comes first where there is one (requirements 0 and 1 try 1 then 5, 5 tries 5, 10 tries 10).
int32_t statsActorAnimalGetReqLoctextAidForMode(const statsActorAnimal_s* stats, uint32_t req, uint8_t* aid) {
  if (player::playerInstGetJustForFunFlag() != 0 && req <= 10) {
    switch (req) {
      case 0:
      case 1:
        if (statsActorAnimalGetReqLoctextAid(stats, 1, aid, 1) != 0) {
          return 1;
        }
        [[fallthrough]];
      case 5: {
        const int32_t result = statsActorAnimalGetReqLoctextAid(stats, 5, aid, 1);
        if (result != 0) {
          return result;
        }
        break;
      }
      case 10: {
        const int32_t result = statsActorAnimalGetReqLoctextAid(stats, 10, aid, 1);
        if (result != 0) {
          return result;
        }
        return statsActorAnimalGetReqLoctextAid(stats, 10, aid, 0);
      }
      default:
        break;
    }
  }
  return statsActorAnimalGetReqLoctextAid(stats, req, aid, 0);
}
DETIP_NATIVE(sub_8254A9B8, statsActorAnimalGetReqLoctextAidForMode);

}  // namespace detip::native::stats
