#pragma once

// pinataactor accessories, speech and net sync, native: the functions of a pinata actor's accessories, its speech bank
// and phrases, and the parts of its net sync messages that do not pack network bits, by the source file they mirror.
// Each is marked with its guest symbol where it is defined.
//
// Not native, and why:
// - pinataactor_accessory.cpp: mePinataactorAccessorySendMessageWithTag, pinataactorAccessoryHandleLiveMsgNew,
//   mePinataactorAccessorySendMessage, mePinataactorAccessorySendRemoveMessage and
//   pinataactorAccessoryHandleLiveMsgRemove pack or unpack guest network bits and send or take live messages; the
//   sends are pending (pinataactor_accessory_pending.h).
// - pinataactor_netsync.cpp: every live message send and handler of the file (HandleDirectedTowards,
//   HandleDirectedTowardsPos, SendHealth, HandleHealth, SendToHost, SendResidency, SendVariantColour, SendBurning,
//   SendTinkerFX, HandleTinkerFX, SendReadyToProduce, SendEvolveStuff, HandleEvolveStuff, HandleTrailFx, SendPosToHost,
//   SendFlagWithKey, SendFlag154, SendFlagToHost, SendTwoFlags, HandleTwoFlags, SendFlag157, SendTargetTag, SendSplash)
//   that is still pending. The create's and update's packers, unpackers and sizes, and versions 1 and 2's, are native
//   (pinataactor_netsync.h).

#include <cstdint>

#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::pinataactor {

// pinataactor_accessory.cpp
uint32_t pinataactorAccessoryAddEx(avatar::avatarInst_s* actor, int32_t tag, float fadeTimer, float scale, uint32_t animated, uint32_t temporary, int32_t colour);
uint32_t pinataactorAccessoryRemove(avatar::avatarInst_s* actor, int32_t tag);
uint32_t pinataactorAccessoryExplode(avatar::avatarInst_s* actor, int32_t tag);
uint32_t pinataactorAccessoryExplodeAll(avatar::avatarInst_s* actor);
uint32_t pinataactorAccessoryHasFreeSlot(avatar::avatarInst_s* actor);
int32_t pinataactorAccessoryHasAccessory(avatar::avatarInst_s* actor, int32_t tag);
int32_t pinataactorAccessoryGetAccessoryInSamePos(avatar::avatarInst_s* actor, int32_t tag, int32_t colour);
int32_t pinataactorAccessoryGetBonus(avatar::avatarInst_s* actor, uint32_t bonus);
int32_t meAccessoryGetBonus(avatar::avatarInst_s* actor, uint32_t bonus);
void meAccessoryUpdateBonuses(avatar::avatarInst_s* actor);
void pinataactorAccessoryRemoveAll(avatar::avatarInst_s* actor, uint32_t addHappyMeterEvent, uint32_t fromNetwork);
uint32_t meAccessoryUnmarkBody(avatar::avatarInst_s* actor, int32_t tag);
int32_t pinataactorAccessoryTypeInTransit_Serialise(serialise::serialiseStream_s* stream, pinataactorAccessoryTypeInTransit_s* inTransit);
int32_t pinataactorAccessoryGetAccessoryInPos(pinataactorAccessories_s* accessories, int32_t pos, int32_t* colour);
void meRemoveAllAccessories(pinataactorAccessories_s* accessories, uint32_t addHappyMeterEvent);
void pinataactorAccessoryCopyAll(const pinataactorAccessories_s* from, pinataactorAccessories_s* to, uint32_t copyEverything);
uint32_t meGetBitCentre(const pinataactorAccessory_s* accessory, const avatar::avatarInst_s* avatar, uint32_t switchIdx, ml::mlVec* pos, float* scale);
uint32_t meGetModelAid(const pinataactorAccessories_s* accessories, const stats::statsCommon_s* stats, uint8_t* aid);
uint32_t meRemoveAccessory(pinataactorAccessories_s* accessories, pinataactorAccessory_s* accessory, uint32_t addHappyMeterEvent);
uint32_t meExplodeAccessory(pinataactorAccessories_s* accessories, pinataactorAccessory_s* accessory);
int32_t meAccessoryComparePos(const pinataactorAccessory_s* a, const pinataactorAccessory_s* b);
void pinataactorAccessoryTick(pinataactorAccessories_s* accessories);
uint32_t pinataactorAccessoryDraw(pinataactorAccessories_s* accessories, const scene::sceneObjDrawParams_s* drawParams, uint32_t tickMembranes, uint32_t isAvatarViewer);
uint32_t meAddAccessory(pinataactorAccessories_s* accessories, int32_t tag, float fadeTimer, float scale, uint32_t animated, uint32_t temporary, int32_t colour);
int32_t supportPinataActorAccessory_Serialise(serialise::serialiseStream_s* stream, pinataactorAccessory_s* accessory);
ds::dsList_s* pinataactorGetAccessoryList(const avatar::avatarInst_s* actor);  // native only

// pinataactor_speechbank/pinataactor_speechbank_inst.cpp
void pinataactorSpeechbankInstClearPriority(pinataactorSpeechbankInst_s* bank, uint32_t priority);
void pinataactorSpeechbankInstRemoveType0(pinataactorSpeechbankInst_s* bank, uint32_t priority);
void pinataactorSpeechbankInstAddPhrase(pinataactorSpeechbankInst_s* bank, const char* phrase, int32_t repetitions, uint32_t priority, uint32_t nextStrategy, int32_t type);
void pinataactorSpeechbankInstGetRandomPhrase(pinataactorSpeechbankInst_s* bank, char* phraseDest, uint32_t* nextStrategy, uint32_t* isGossip, int32_t type);
speechbankEntry_s* meGetRandomEntryOfTypeFromList(ds::dsList_s* list, int32_t type);
int32_t pinataactorSpeechbankInst_Serialise(serialise::serialiseStream_s* stream, pinataactorSpeechbankInst_s* bank);
int32_t speechbankEntry_Serialise(serialise::serialiseStream_s* stream, speechbankEntry_s* entry);

// pinataactor_speechphrase/pinataactor_speechphrase_inst.cpp
pinataactorSpeechPhrase_s* pinataactorSpeechPhraseInit(const char* aid);
void pinataactorSpeechPhraseRelease(pinataactorSpeechPhrase_s* phrase);
void pinataactorSpeechPhraseStartSpeaking(pinataactorSpeechPhrase_s* phrase, avatar::avatarInst_s* talker, uint32_t is3D);
uint32_t pinataactorSpeechPhraseTick(pinataactorSpeechPhrase_s* phrase, float secs);
uint32_t pinataactorSpeechPhraseIsAudioActive(pinataactorSpeechPhrase_s* phrase);
void MePlayAudio(pinataactorSpeechPhrase_s* phrase);
void MeSpeechCuePreparedCallback(uint32_t token, uint32_t handle, void* data);
void MeSpeechCueStoppedCallback(uint32_t token, uint32_t handle, void* data);

// pinataactor_netsync.cpp
void pinataactorNetSyncNotifyInserted(avatar::avatarInst_s* actor);
uint32_t _pinataactorNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
avatar::avatarInst_s* _pinataactorNetSyncCreateExecute(obj::objInst_s* obj, pinataactorNetSyncCreateParams_s* params);
uint32_t _pinataactorNetSyncGetUpdateParamsSize(const obj::objNetSyncCreateParams_s* params);
avatar::avatarInst_s* _pinataactorNetSyncUpdateExecute(avatar::avatarInst_s* obj, pinataactorNetSyncUpdateParams_s* params);
void meSetStuffForFrozenOnOff(avatar::avatarInst_s* actor, uint32_t on);
void meSetStuffForBurningOnOff(avatar::avatarInst_s* actor, uint32_t burning);

// pinataactor_donetsync.cpp
uint32_t pinataActorDOV1NetSyncIsPest(const pinataactorDOV1CreateParams_s* params);
avatar::avatarInst_s* _pinataactorDOV1NetSyncCreateExecute(obj::objInst_s* obj, pinataactorDOV1CreateParams_s* params);

// pinataactor_dov2netsync.cpp
uint32_t _pinataactorDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t pinataActorDOV2NetSyncIsPest(const pinataactorDOV2CreateParams_s* params);
avatar::avatarInst_s* _pinataactorDOV2NetSyncCreateExecute(obj::objInst_s* obj, pinataactorDOV2CreateParams_s* params);

}  // namespace detip::native::pinataactor

namespace detip::native::support {

// A speech phrase as the juice's speech events see it (the same object as pinataactor::pinataactorSpeechPhrase_s).
struct supportPinataSpeechPhrase_s;

// The speech events tag of a phrase: its asset's events tag. The guest reads it inline.
const char* supportPinataSpeechPhraseGetEventsTag(const supportPinataSpeechPhrase_s* phrase);

}  // namespace detip::native::support
