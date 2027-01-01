#pragma once

// support_pinata_animal, native: the functions of the animal support files (the animal's anger, dragon, evolve,
// happiness, imap, mate, scare, special ability and tricks, the anim table, accessory, callout, gossip, memory, queue and
// speech phrase list), by the source file they mirror (stage 1 game/support/support_pinata). Each is marked with its
// guest symbol where it is defined.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/fx/fx_types.h"
#include "game/scene/scene_pinata_target.h"
#include "game/entity/entity_mind_types.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;
struct actorMindPinataMemory_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animTable_s;

}  // namespace detip::native::anim

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::ds {

struct dsList2_s;
struct dsList_s;

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityBodyPinataAnimalDragonTexture_s;
struct entityBodyPinataAnimalInst_s;
struct entityStatePinataSpecialParams_s;

}  // namespace detip::native::entity

namespace detip::native::imap {

struct imapInst_s;

}  // namespace detip::native::imap

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::obj {

struct objInst_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerHistory_s;
struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// The animal mind of an entity mind, as the imap file names it.
using entity::EntityAnimalMindOf;

// support_pinata/support_pinata_accessory.cpp
uint32_t supportPinataAccessoryDoesAccessoryMatchActor(int32_t actorTag, int32_t accessoryTag, uint32_t checkUsable);
uint32_t supportPinataAccessoryGetAccessoryPos(int32_t tag, int32_t pos);
int32_t supportPinataAccessoryGetModelAid(char* name, int32_t accessoryTag, int32_t actorTag);
model::modelInst_s* supportPinataAccessoryCreateModelFromDbModel(db::dbModel_s* model, int32_t accessoryTag, int32_t actorTag);

// support_pinata/support_pinata_animal.cpp
uint32_t supportPinataAnimalGetVariantType(avatar::avatarInst_s* actor);
avatar::avatarInst_s* supportPinataAnimalFindClosestHomeMeetingRequirements(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalGetHomeListMeetingRequirements(avatar::avatarInst_s* actor, ds::dsList2_s* list);
uint32_t supportPinataAnimalIsPositionInTrap(avatar::avatarInst_s* actor, const ml::mlVec* pos);
int32_t supportPinataAnimalCanEatAvatarEx(avatar::avatarInst_s* actor, avatar::avatarInst_s* food, uint32_t data);
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t reason);
void supportPinataAnimalSetBlendShapesForFrown(avatar::avatarInst_s* avatar);
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);
uint32_t supportPinataAnimalIsVariant(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalCopyAppearance(avatar::avatarInst_s* from, avatar::avatarInst_s* to);
uint32_t supportPinataAnimalIsStillPlaying(avatar::avatarInst_s* actor);
void supportPinataAnimalSetWildAbilities(avatar::avatarInst_s* actor);
int32_t meDoesHomeMeetAnimalRequirementsCallback(void* context, avatar::avatarInst_s* home);

// support_pinata/support_pinata_animal/support_pinata_animal_anger.cpp
int32_t supportPinataAnimalAngerIndirectIsEligable(avatar::avatarInst_s* source, avatar::avatarInst_s* actor, uint32_t reason, float* anger);
void supportPinataAnimalDinosaurSetSwitches(avatar::avatarInst_s* actor, uint32_t switch0, uint32_t switch1, uint32_t switch2);
void supportPinataAnimalDinosaurCopySwitches(avatar::avatarInst_s* to, avatar::avatarInst_s* from);
void supportPinataAnimalDinosaurPackSwitches(uint8_t* buffer, avatar::avatarInst_s* actor, uint32_t* bit);
void supportPinataAnimalDinosaurApplySwitches(avatar::avatarInst_s* actor, const uint32_t* values);
void supportPinataAnimalDinosaurSetColour(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t colour);
void supportPinataAnimalDinosaurSetColourIndex(avatar::avatarInst_s* actor, uint32_t index);
uint32_t supportPinataAnimalAngerIndirectReaction(avatar::avatarInst_s* actor, float anger);

// support_pinata/support_pinata_animal/support_pinata_animal_dragon.cpp
uint32_t supportPinataAnimalDinosaurGetColourIndex(avatar::avatarInst_s* actor);
void meDinosaurLoadTexture(avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* unit, const char* swapName);
void meDinosaurSetTextures(avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* face, entity::entityBodyPinataAnimalDragonTexture_s* body, entity::entityBodyPinataAnimalDragonTexture_s* tail, entity::entityBodyPinataAnimalDragonTexture_s* eliteFace, entity::entityBodyPinataAnimalDragonTexture_s* eliteBody, entity::entityBodyPinataAnimalDragonTexture_s* eliteTail, uint32_t colour);
void meDinosaurReleaseTexture(avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* unit);
void supportPinataAnimalDinosaurReleaseTextures(avatar::avatarInst_s* avatar);
void supportPinataAnimalDinosaurSetBodyTextureName(uint32_t unused, char* name);
void supportPinataAnimalDragonSetupSwitches(avatar::avatarInst_s* avatar, uint32_t group, uint32_t count);
void supportPinataAnimalDragonRandomiseSwitches(avatar::avatarInst_s* avatar);
void supportPinataAnimalDragonSetSwitches(avatar::avatarInst_s* avatar, uint32_t group1, uint32_t group2, uint32_t group3, uint32_t group4, uint32_t group5);
void supportPinataAnimalDragonCopySwitches(avatar::avatarInst_s* to, avatar::avatarInst_s* from);
void supportPinataAnimalDragonPackSwitches(uint8_t* buffer, avatar::avatarInst_s* actor, uint32_t* bit);

// support_pinata/support_pinata_animal/support_pinata_animal_evolve.cpp
bool supportPinataAnimalMayChange(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalEvolveGetTypePossible(avatar::avatarInst_s* actor);
int32_t supportPinataAnimalEvolve_meCheckRequirements(avatar::avatarInst_s* actor, player::playerInst_s* player, player::playerHistory_s* progress, uint32_t id);
void meLoadTextureVariant(avatar::avatarInst_s* avatar, const char* format, const char* speciesName, entity::entityBodyPinataAnimalDragonTexture_s* variant);
void supportPinataAnimalSetTextureVariant(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t variant);
uint32_t supportPinataAnimalGetTextureVariantIndex(avatar::avatarInst_s* actor);
void supportPinataAnimalSetTextureVariantForTag(uint32_t variant, avatar::avatarInst_s* avatar, int32_t tag, entity::entityBodyPinataAnimalDragonTexture_s* unit);
int32_t supportPinataAnimalGetTextureVariant(avatar::avatarInst_s* actor);
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// support_pinata/support_pinata_animal/support_pinata_animal_happiness.cpp
int32_t supportPinataAnimalGetVariantTagOfBase(int32_t tag);
int32_t supportPinataAnimalHappinessIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t reason, float* happiness);
void supportPinataAnimalHappinessDirectReaction(avatar::avatarInst_s* actor, float amount);

// support_pinata/support_pinata_animal/support_pinata_animal_imap.cpp
void supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(actor::actorMindInst_s* mind);
uint32_t supportPinataAnimalIMapBuildFeedingGround(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, Ptr<imap::imapInst_s>* resultOut, ds::dsList2_s* data);
uint32_t supportPinataAnimalIMapBuildSleepingGround(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, Ptr<imap::imapInst_s>* resultOut, ds::dsList2_s* data);

// support_pinata/support_pinata_animal/support_pinata_animal_mate.cpp
uint32_t supportPinataAnimalMateCanParticipate(avatar::avatarInst_s* actor, avatar::avatarInst_s* partner);
uint32_t meMateCheckGardenSpace(uint32_t* full);
uint32_t meMateIsMateInScene(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalMateIsPossible(avatar::avatarInst_s* actor, avatar::avatarInst_s* partner, uint32_t* full);

// support_pinata/support_pinata_animal/support_pinata_animal_scare.cpp
int32_t supportPinataAnimalScareDirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t reason, float* scare);
void supportPinataAnimalScareDirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float amount);
int32_t supportPinataAnimalScareIndirectIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t reason, float* scare);
void supportPinataAnimalScareIndirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float amount);
int32_t supportPinataAnimalScareNaturalFearIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t reason, float* scare);
void supportPinataAnimalScareNaturalFearReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, float amount);
void supportPinataTagGetIconAid(int32_t tag, uint8_t* aid);
uint32_t meHasNaturalFearOf(avatar::avatarInst_s* actor, avatar::avatarInst_s* other);

// support_pinata/support_pinata_animal/support_pinata_animal_specialability.cpp
uint32_t supportPinataSpecialAbilityUse(const entity::entityStatePinataSpecialParams_s* params, actor::actorBodyInst_s* body, avatar::avatarInst_s* target, uint32_t notify);
int32_t supportPinataSpecialAbilityIsTargetSuitable(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
uint32_t supportPinataSpecialAbilityConditionsValid(avatar::avatarInst_s* actor);
fx::effectBase* supportPinataSpecialAbilityCreateEffect(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t* handle);
avatar::avatarInst_s* supportPinataSpecialAbilitySelectSuitableTarget(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor);
int32_t supportPinataSpecialAbilityGetAbilityId(avatar::avatarInst_s* actor);
uint32_t supportPinataSpecialAbilityDoAbility(avatar::avatarInst_s* actor);
int32_t supportPinataSpecialAbilityCanProduceRequirementsCheck(avatar::avatarInst_s* actor, uint32_t ignoreHappiness);
uint32_t meIsSpecialAbilityTargetFree(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
int32_t jSupportPinataSpecialAbilityIsTargetSuitable(void* context, avatar::avatarInst_s* target);

// support_pinata/support_pinata_animal/support_pinata_animal_tricks.cpp
uint32_t supportPinataAnimalTricksShouldDoAutoTrick(avatar::avatarInst_s* actor, avatar::avatarInst_s* data);
uint32_t supportPinataAnimalTricksSelectRandomLearntTrick(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalTricksIsTrickPerformer(avatar::avatarInst_s* actor);

// support_pinata/support_pinata_animtable.cpp
supportPinataAnimTableClassGroup_s* supportPinataAnimTableGetClassGroup(int32_t tagClass);
anim::animTable_s* supportPinataAnimTableGetReference(int32_t tag);
void supportPinataAnimTableDiscardReference(int32_t tag);

// support_pinata/support_pinata_animtable/support_pinata_animtable_classgroup.cpp
void _supportPinataAnimTableClassGroupCleanUp(supportPinataAnimTableClassGroup_s* group);
uint32_t _supportPinataAnimTableClassGroupDoesClassInstanceExist(const supportPinataAnimTableClassGroup_s* group, int32_t tag);
supportPinataAnimTableClassInstance_s* _supportPinataAnimTableClassGroupGetClassInstance(const supportPinataAnimTableClassGroup_s* group, int32_t tag);
void meRemoveInstanceAtIndex(supportPinataAnimTableClassGroup_s* group, uint32_t index);

// support_pinata/support_pinata_animtable/support_pinata_animtable_classinstance.cpp
void meSetInstanceSlot(ds::dsList_s* list, uint32_t index, const Ptr<supportPinataAnimTableClassInstance_s>* src);
anim::animTable_s* meBuildTable(int32_t tag, const anim::animTableAsset_s* asset);

// support_pinata/support_pinata_callout.cpp
uint32_t supportPinataCallout_meRegisterAvatarCalloutAsset(avatar::avatarInst_s* avatar);
uint32_t supportPinataCallout_meRegisterActorCalloutAsset(avatar::avatarInst_s* actor);

// support_pinata/support_pinata_gossip.cpp
avatar::avatarInst_s* meFindFlaggedEntryValue(const scene::scenePinataTargetHandle_s* owner);
uint32_t IsUserOnlineReady(uint32_t user);
uint32_t IsUserOnlineAndNotFriendsOnly(uint32_t user);
uint32_t meGetGossip(int32_t tag, player::playerInst_s* player, char* out, uint32_t any);
uint32_t meSelectGossipAid(int32_t tag, player::playerInst_s* player, const char* list, char* out, uint32_t any);

// support_pinata/support_pinata_memory.cpp
void supportPinataMemoryAddExperience(avatar::avatarInst_s* pinata, uint32_t kind, uint32_t unused, uint32_t b);
void supportPinataMemoryAddExperienceEx(avatar::avatarInst_s* pinata, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b, uint32_t needed, uint32_t kept, uint32_t replace);
actor::actorMindPinataMemory_s* supportPinataMemoryGetFirstMemory(actor::actorMindInst_s* memories, int32_t kind);
actor::actorMindPinataMemory_s* supportPinataMemoryGetNextMemory(actor::actorMindPinataMemory_s* memory, int32_t kind);
uint32_t supportPinataMemoryGetCount(actor::actorMindInst_s* memories, int32_t kind);
actor::actorMindPinataMemory_s* supportPinataMemory_meAddPinataMemory(actor::actorMindInst_s* memories, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b);
uint32_t supportPinataMemory_meSupportPinataMemoryCanAddMemory(avatar::avatarInst_s* pinata);

// support_pinata/support_pinata_queue.cpp
void supportPinataQueueJoin(ds::dsList2_s* queue, avatar::avatarInst_s* avatar, uint32_t priority);
int32_t supportPinataQueue_Serialise(serialise::serialiseStream_s* stream, ds::dsList2_s* queue);
void supportPinataRewardPlayerForAction(uint32_t kind, uint32_t key, cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t remote);

// support_pinata/support_pinata_speechphraselist.cpp
void supportPinataSpeechphraseListInit(int32_t tag, const char* pattern);
void supportPinataSpeechphraseListRelease(int32_t tag);
void supportPinataSpeechphraseListInitShopkeeperList(int32_t tag);
const char* supportPinataSpeechphraseListGetPhrase(int32_t tag, uint32_t index);
uint32_t supportPinataSpeechphraseListGetPhraseId(int32_t tag, uint32_t avoid);
asset::assetIdArray_s* supportPinataSpeechphraseListGetShopkeeperList();  // native only: the list of tags 1830 to 1839
asset::assetIdArray_s* supportPinataSpeechphraseListGetHelperList();  // native only: the list of tags 398 and 399
uint32_t supportPinataSpadeTickActionQueue(avatar::avatarInst_s* spade, Ptr<ds::dsList2_s>* queue);

}  // namespace detip::native::support
