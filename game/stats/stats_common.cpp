// stats_common, native: what every stats asset has: its aid from the pinata tag, the model, icon and reaction aids, and
// its journal entry.

#include <cstring>
#include <string>

#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kUnknown = "Unknown";  // 0x8213F5FC
constexpr const char* kStatsAidFormat = "aid_statspinata_pinata_%s_%s_%d";                 // 0x8213CE00
constexpr const char* kModStatsAidFormat = "aid_statspinata_pinata_%s_%s_%s";              // native only
constexpr const char* kAidModel = "aid_model";                                             // 0x8213CE20
constexpr const char* kDefaultModelFormat = "aid_model_pinata_actor_animal_%s_default";    // 0x8212ED7C
constexpr const char* kNoTextureWarning = "aid_texture_common_notexturewarning";           // 0x820DA008
constexpr const char* kAccessoryTextFormat = "aid_loctext_pinata_text_avatar_accessories_%s";  // 0x8213CE2C
constexpr const char* kPavingText = "aid_loctext_pinata_text_avatar_paving_24";            // 0x8213CE5C
constexpr const char* kSpeechTextFormat = "aid_loctext_pinata_speech_%s_%s_%d";            // 0x8213CE88
constexpr const char* kTextFormat = "aid_loctext_pinata_text_%s_%s_%d";                    // 0x8213CEAC
constexpr const char* kModTextFormat = "aid_loctext_pinata_text_%s_%s_%s";                 // native only

// The model name kinds statsCommonGetAid checks a built aid against (the two strings at 0x82BF793C).
constexpr const char* kModelKinds[] = {"model", "accessorymodel"};

constexpr int32_t kClassAccessory = 4;
constexpr int32_t kClassPaving = 24;
constexpr int32_t kClassNoJournal = 26;
constexpr int32_t kClassSpeech = 30;
constexpr int32_t kFirstPaving = 1441;
constexpr int32_t kLastPaving = 1446;
constexpr int32_t kFirstSpeech = 1829;

// The classes whose stats may use their own model's name (stage 1 reads them as animals, plants and trees, though 30 is
// also the class statsCommonGetJournalEntryLoctextAid counts speech tags in).
constexpr int32_t kOwnModelClasses[] = {17, 30, 36};

// The buffer statsCommonGetAid copies an aid's kind into (the guest's at 0x83EB0938, which it shares with the debug
// databases' time stamp type name).
char g_modelKindBuffer[kAidTextSize];

// The first tag and the name of a tag's class: tag 1 and "Unknown" for a tag of no class.
void ClassStartAndName(int32_t tagClass, int32_t* first, const char** className) {
  *first = 1;
  *className = kUnknown;
  if (tagClass != kClassNone) {
    *first = support::supportPinataTagClassFirstTag(tagClass);
    *className = support::supportPinataTagClassName(tagClass);
  }
}

}  // namespace

// statsCommonGetStatsAidFromTag(tag, aid): "aid_statspinata_pinata_<type>_<class>_<number>", the stats aid of tag. Natively a
// mod tag's has its token for the number (tags::Token).
void statsCommonGetStatsAidFromTag(int32_t tag, char* aid) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  int32_t first = 0;
  const char* className = nullptr;
  ClassStartAndName(tagClass, &first, &className);
  const char* objType = support::supportPinataTagClassifyGetClassObjType(tagClass);
  if (const std::string& token = tags::Token(tag); !token.empty()) {
    asset::assetIdPrintf(aid, kModStatsAidFormat, objType, className, token.c_str());
    return;
  }
  asset::assetIdPrintf(aid, kStatsAidFormat, objType, className, tag - first);
}
DETIP_NATIVE(sub_8254C018, statsCommonGetStatsAidFromTag);

// statsCommonGetIsUsingOwnModel(stats): whether the stats' asset model starts with its name (0 without stats).
int32_t statsCommonGetIsUsingOwnModel(const statsCommon_s* stats) {
  if (stats == nullptr) {
    return 0;
  }
  return std::strncmp(stats->name, stats->assetModel, std::strlen(stats->name)) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8254C098, statsCommonGetIsUsingOwnModel);

// meBuildAidFromStats(stats, aid, format): format with the stats' asset model into aid. Stats of the own model classes
// that use their own model take their name instead, for every format that is not a model aid ("aid_model").
void meBuildAidFromStats(const statsCommon_s* stats, char* aid, const char* format) {
  const int32_t tagClass = support::supportPinataTagClassify(stats->ownTag);
  const char* name = stats->assetModel;
  if (tagClass == kOwnModelClasses[0] || tagClass == kOwnModelClasses[1] || tagClass == kOwnModelClasses[2]) {
    if (std::strstr(format, kAidModel) == nullptr && stats->useOwnModel != 0) {
      name = stats->name;
    }
  }
  asset::assetIdPrintf(aid, format, name);
}
DETIP_NATIVE(sub_8254C108, meBuildAidFromStats);

// statsCommonGetAid(stats, aid, format): the aid built from the stats by format, when it exists. A model aid of one of
// the two model kinds whose asset does not exist is replaced by an alternative model first. 0 (and an empty aid) when
// there is no such asset, or no stats or name.
int32_t statsCommonGetAid(const statsCommon_s* stats, char* aid, const char* format) {
  if (stats == nullptr || stats->assetModel[0] == '\0') {
    return 0;
  }
  meBuildAidFromStats(stats, aid, format);
  for (const char* kindName : kModelKinds) {
    // The aid's kind: the text after "aid_" up to the next '_'.
    uint32_t length = 0;
    for (const char* source = aid + 4; source[length] != '\0' && source[length] != '_'; ++length) {
      g_modelKindBuffer[length] = source[length];
    }
    g_modelKindBuffer[length] = '\0';
    if (gl::glStringCompareI(g_modelKindBuffer, kindName) == 0) {
      uint8_t model[kAidSize];
      asset::statsCommonGetStatsAidFromTag(aid, model);
      if (asset::assetDbExists(model) == 0) {
        support::supportPinataModelSelectAlternativeModel(aid);
      }
      break;
    }
  }
  uint8_t found[kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, found);
  if (asset::assetDbExists(found) != 0) {
    return 1;
  }
  aid[0] = '\0';
  return 0;
}
DETIP_NATIVE(sub_8254C180, statsCommonGetAid);

// statsCommonGetAidFromStats(stats, aid, format) (name proposed): statsCommonGetAid's aid as an assetId_s (cleared when
// there is none).
int32_t statsCommonGetAidFromStats(const statsCommon_s* stats, uint8_t* aid, const char* format) {
  char text[kAidTextSize];
  if (statsCommonGetAid(stats, text, format) == 0) {
    ClearAid(aid);
    return 0;
  }
  asset::statsCommonGetStatsAidFromTag(text, aid);
  return 1;
}
DETIP_NATIVE(sub_8254C2B8, statsCommonGetAidFromStats);

// stage 1 not verified yet
// statsCommonGetDefaultModelAid(tag, aid): the default animal model of tag as an assetId_s (cleared when there is
// none).
int32_t statsCommonGetDefaultModelAid(int32_t tag, uint8_t* aid) {
  char text[kAidTextSize];
  if (statsCommonGetAidFromTag(tag, text, kDefaultModelFormat) == 0) {
    ClearAid(aid);
    return 0;
  }
  asset::statsCommonGetStatsAidFromTag(text, aid);
  return 1;
}
DETIP_NATIVE(sub_8254C320, statsCommonGetDefaultModelAid);

// stage 1 not verified yet
// statsCommonGetAidFromTag(tag, aid, format): statsCommonGetAid on tag's stats, loaded for the call. A unit without
// stats keeps the reference meLoadStats gave it, as in the original.
int32_t statsCommonGetAidFromTag(int32_t tag, char* aid, const char* format) {
  statsManagerUnit_s* unit = meLoadStats(tag);
  const statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  if (stats == nullptr) {
    return 0;
  }
  const int32_t result = statsCommonGetAid(stats, aid, format);
  unit->refCount -= 1;
  return result;
}
DETIP_NATIVE(sub_8254C390, statsCommonGetAidFromTag);

// statsCommonGetReactionAssetId(stats, aid): the reaction aid; whether there is one.
int32_t statsCommonGetReactionAssetId(const statsCommon_s* stats, uint8_t* aid) {
  CopyAid(aid, stats->reactionAid);
  return AidIsSet(aid) ? 1 : 0;
}
DETIP_NATIVE(sub_8254C3F0, statsCommonGetReactionAssetId);

// statsCommonGetIconAid(stats, aid): the icon aid, or the missing texture warning when there is none or its asset does
// not exist.
void statsCommonGetIconAid(const statsCommon_s* stats, uint8_t* aid) {
  CopyAid(aid, stats->icon);
  if (!AidIsSet(aid) || asset::assetDbExists(aid) == 0) {
    asset::statsCommonGetStatsAidFromTag(kNoTextureWarning, aid);
  }
}
DETIP_NATIVE(sub_8254C480, statsCommonGetIconAid);

// statsCommonGetJournalEntryLoctextAid(stats, aid): the loctext aid of the stats' journal entry: accessories by name,
// paving tags 1441 to 1446 share one text (the original also passes the stats, which that format never reads), speech
// tags count from tag 1829, others are "_<type>_<class>_<number>", natively with a mod tag's token
// for the number.
void statsCommonGetJournalEntryLoctextAid(const statsCommon_s* stats, char* aid) {
  const int32_t tag = stats->ownTag;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (tagClass == kClassAccessory) {
    asset::assetIdPrintf(aid, kAccessoryTextFormat, stats->assetModel);
    return;
  }
  if (tagClass == kClassPaving && tag >= kFirstPaving && tag <= kLastPaving) {
    asset::assetIdPrintf(aid, kPavingText);
    return;
  }
  if (tagClass == kClassSpeech) {
    const int32_t number = support::supportPinataAnimalGetBaseTag(tag) - kFirstSpeech;
    const char* className = support::supportPinataTagClassName(kClassSpeech);
    const char* objType = support::supportPinataTagClassifyGetClassObjType(kClassSpeech);
    asset::assetIdPrintf(aid, kSpeechTextFormat, objType, className, number);
    return;
  }
  int32_t first = 0;
  const char* className = nullptr;
  ClassStartAndName(tagClass, &first, &className);
  const int32_t number = support::supportPinataAnimalGetBaseTag(tag) - first;
  const char* objType = support::supportPinataTagClassifyGetClassObjType(tagClass);
  if (const std::string& token = tags::Token(tag); !token.empty()) {
    asset::assetIdPrintf(aid, kModTextFormat, objType, className, token.c_str());
    return;
  }
  asset::assetIdPrintf(aid, kTextFormat, objType, className, number);
}
DETIP_NATIVE(sub_8254C528, statsCommonGetJournalEntryLoctextAid);

// stage 1 not verified yet
// statsCommonGetExcludeFromJournal(stats): whether the journal leaves the stats out (always for class 26).
uint32_t statsCommonGetExcludeFromJournal(const statsCommon_s* stats) {
  if (support::supportPinataTagClassify(stats->ownTag) == kClassNoJournal) {
    return 1;
  }
  return static_cast<uint32_t>(stats->excludeFromJournal);
}
DETIP_NATIVE(sub_8254C680, statsCommonGetExcludeFromJournal);

}  // namespace detip::native::stats
