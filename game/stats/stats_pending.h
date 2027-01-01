#pragma once

// stats, native: what the native stats code calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when the pinata tags, the asset manager, the asset database, the asset
// references, the string compares, the C runtime's printf, the player and the avatar go native. Guest data the stats
// code reads straight out of other modules (the class and tag name tables, the player workspace, the avatar instance)
// is declared as accessors, with the address or offset each stands for. An aid is an assetId_s of kAidSize bytes, an
// aid text a buffer of kAidTextSize bytes.

#include <cstdint>

#include "game/asset/asset.h"  // the asset manager, database and id functions
#include "game/stats/stats_types.h"

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag, stats::kClassNone for none.
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTagClassifyGetClassObjType(tagClass) (sub_825A07B8): the object type name of a class ("actor",
// "avatar" and so on).
const char* supportPinataTagClassifyGetClassObjType(int32_t tagClass);

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8): the base tag of an animal's variant tag.
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// supportPinataTagGetShortestName(tag) (sub_825A1B58): the shortest name of tag.
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataModelSelectAlternativeModel(aid) (sub_82587198): the model aid text replaced by its alternative model.
void supportPinataModelSelectAlternativeModel(char* aid);

// supportAnimCalculateForwardMoveSpeed(aid) (sub_82286688): how far the animation an aid text names moves forward for
// each second of its length.
float supportAnimCalculateForwardMoveSpeed(const char* aid);

// The first tag of a class: the word for tagClass in the guest table at 0x820D3538 (IDA calls it ClassNamesLowerCase).
int32_t supportPinataTagClassFirstTag(int32_t tagClass);

// The name of a class: ClassNames[tagClass] (the guest table at 0x82BA3C20).
const char* supportPinataTagClassName(int32_t tagClass);

// The name of a tag: Me_tag2String[tag - 1] (the guest table at 0x82BA18B8, which starts at tag 1).
const char* supportPinataTagName(int32_t tag);

// The name of a requirement: the guest table at 0x82BA6D68, by reqAnimalSet_e.
const char* supportPinataReqName(uint32_t req);

}  // namespace detip::native::support

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes); false with aidText empty when no table has it.
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::gl {

// glStringCompareI(str1, str2) (sub_822271E0): strcmp ignoring case.
int32_t glStringCompareI(const char* str1, const char* str2);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes.
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::player {

// playerInstWorkspace_s.justForFunFlag (the guest word at 0x83DBED4C + 0x34): nonzero in the just for fun mode.
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

// The stats unit of an actor (the avatarInst_s word at +2768), null without one.
stats::statsManagerUnit_s* avatarInstGetActorStatsUnit(const avatarInst_s* object);

// The stats unit of an object that is no actor (the avatarInst_s word at +2468), null without one.
stats::statsManagerUnit_s* avatarInstGetObjectStatsUnit(const avatarInst_s* object);

}  // namespace detip::native::avatar
