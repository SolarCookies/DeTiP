// support_pinata_bif_journal, native: the growing plants and trees shown in the journal: the plant avatar made from its
// stats and spec, its parts' anim data, and the default and catalyst animations it plays in turn. The model aid format
// buffer the original shares at 0x83E9ECB0 is a buffer of this file (meGetModelAidFormat returns it).

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace world;

namespace fpu = ml::fpu;

namespace {

constexpr int32_t kKindTree = 5;
constexpr int32_t kKindCatalystOnly = 3;

constexpr int32_t kStateGrowing = 2;
constexpr int32_t kStateCycling = 3;
constexpr uint32_t kAdvanceNext = 1;
constexpr uint32_t kAdvanceDone = 2;
constexpr float kStagePause = 5.0f;  // 0x820E6E90

// The stream start params meStartStream sets.
constexpr float kStreamInfluence = std::bit_cast<float>(0xC1200000u);  // 0x82BF7BFC, -10
constexpr float kStreamTween = 0.5f;                                   // 0x820CC70C
constexpr float kStreamFade = std::bit_cast<float>(0x3C23D70Au);       // 0x820E62A4, 0.01
constexpr uint32_t kBlendDefault = 32;
constexpr uint32_t kBlendPlant = 33;  // the plant kinds (1 to 4)
constexpr uint32_t kBlendTree = 34;
constexpr uint32_t kPlayMode = 1;
constexpr uint32_t kTerminateMode = 64;

// The tag classes of a plant and a tree, the class with no name and a plant the journal shows with flowers whatever
// its flags.
constexpr int32_t kTagClassBifPlant = 5;
constexpr int32_t kTagClassBifTree = 6;
constexpr int32_t kTagClassNone = 46;
constexpr int32_t kTagSpecialPlant = 1066;

// The model aid formats, built in the shared buffer (0x83E9ECB0, 2048 bytes).
constexpr uint32_t kAidFormatSize = 2048;
constexpr char kAidFormatJournal[] = "aid_model_pinata_%s_default*";    // 0x8213B354
constexpr char kAidFormatClass[] = "aid_model_pinata_%s_%s_%s_default*";  // 0x8213B374
constexpr char kAidFormatSuffix[] = "%s";                                // 0x8212E204
constexpr char kTagClassNoneName[] = "Unknown";                          // 0x8213F5FC

// The origin and the zero rotation the journal's plant is made with (mlVecConstOrigin 0x820EB760, zeroRot 0x8211A2EC).
constexpr ml::mlVec kOrigin = {};
constexpr ml::mlRot_s kZeroRot = {};

// The item handlers of a bif spec by item type (0x820E8D68, which the original reaches through the pointer at
// 0x82BDA61C; the same table bif_spec.cpp keeps), with null where the guest has nullsub_1.
constexpr bif::bifSpecItemHandlerFunc kItemHandlers[bif::dbBifSpecItem_MAX] = {
    nullptr,                               // 0 the end
    bif::meHandleItemChildSectionBegin,    // 1
    bif::meHandleItemChildSectionEnd,      // 2
    bif::meHandleItemBranchTemplate,       // 3
    bif::meHandleItemBranch,               // 4
    bif::meHandleItemFruitPointTemplate,   // 5
    bif::meHandleItemFruitPoint,           // 6
    bif::meHandleItemHead,                 // 7
    bif::meHandleItemHeadTemplate,         // 8
    bif::meHandleItemPerchPath,            // 9
    nullptr,                               // 10
    nullptr,                               // 11
    nullptr,                               // 12
    nullptr,                               // 13
    bif::meHandleItemVegBoostTemplate,     // 14
    bif::meHandleItemVegBoost,             // 15
    bif::meHandleItemBudTemplate,          // 16
    bif::meHandleItemBud,                  // 17
    bif::meHandleItemVegetableTemplate,    // 18
    bif::meHandleItemVegetable,            // 19
};

// The shared model aid format buffer.
char* AidFormatBuffer() {
  static char buffer[kAidFormatSize];
  return buffer;
}

// A plant's or tree's stats record's bif common part (the record of either kind starts with it).
const supportPinataBifStats_s* BifStats(const stats::statsCommon_s* stats) {
  return stats::StatsAs<supportPinataBifStats_s>(stats);
}

// The model aid format of a tag class: "aid_model_pinata_<objtype>_<class name>_%s_default*", in the shared buffer.
void PrintClassAidFormat(int32_t tagClass) {
  const char* const name = tagClass == kTagClassNone ? kTagClassNoneName : supportPinataTagClassName(tagClass);
  const char* const objType = supportPinataTagClassifyGetClassObjType(tagClass);
  libcmt::sprintf_s(AidFormatBuffer(), kAidFormatSize, kAidFormatClass, objType, name, kAidFormatSuffix);
}

// The controller of a mixer stream, null when it is not running.
anim::animCtrl_s* MixerStream(const anim::animMixer_s* mixer, uint32_t stream) {
  return mixer->streamUnits.get()[stream].anCtrl;
}

// The part anims of a journal list.
supportPinataBifJournalPartAnim_s* PartsBegin(const ds::dsList2_s* list) {
  return reinterpret_cast<supportPinataBifJournalPartAnim_s*>(list->base.get());
}

supportPinataBifJournalPartAnim_s* PartsEnd(const ds::dsList2_s* list) {
  return reinterpret_cast<supportPinataBifJournalPartAnim_s*>(list->top.get());
}

// The stream of a part anim started (meStartStream) with the journal's kind and speed.
void StartPartStream(avatar::avatarInst_s* avatar, const supportPinataBifJournalData_s* journal, const supportPinataBifJournalPartAnim_s* part, uint32_t start) {
  supportPinataBifJournal_meStartStream(avatar, part->stream, part, start, journal->kind, journal->speed);
}

// A running stream of the mixer freed, and the mixer marked dirty either way.
void FreeStream(anim::animMixer_s* mixer, uint32_t stream) {
  if (MixerStream(mixer, stream) != nullptr) {
    anim::meFreeStream(mixer, stream, 1);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

}  // namespace

// supportPinataBifJournalAddPartDataToJournalData(journal, stream, stage, aid, alone, catalyst): a part anim (its aid,
// stream, growth stage and whether it plays alone) added to the journal's catalyst or default parts.
void supportPinataBifJournalAddPartDataToJournalData(supportPinataBifJournalData_s* journal, uint32_t stream, uint32_t group, const uint8_t* aid, uint32_t a, uint32_t b) {
  supportPinataBifJournalPartAnim_s block;
  block.stage = static_cast<int32_t>(group);
  block.stream = stream;
  if (block.aid != aid) {
    std::memcpy(block.aid, aid, sizeof(block.aid));
  }
  block.alone = static_cast<int32_t>(a);
  block.unknown_14 = 0;
  ds::dsList2_s* const list = b != 0 ? journal->catalysts.get() : journal->defaults.get();
  ds::dsList2InsertAndSetBlock(list, &block);
}
DETIP_NATIVE(sub_82571538, supportPinataBifJournalAddPartDataToJournalData);

// supportPinataBifJournalCreatePlant(scene, tag, journal): the journal's plant avatar made for the tag, the journal's
// part lists made and filled from the plant's spec (each item by its handler), and its kind, stages and speed set from
// the stats. Retail quirks: the stats unit is closed without a null check, and a tag that is no plant or tree opens the
// spec of an aid it never set (natively an empty aid).
avatar::avatarInst_s* supportPinataBifJournalCreatePlant(app::appScene_s* scene, int32_t tag, supportPinataBifJournalData_s* journal) {
  uint8_t specAid[avatar::kAidSize] = {};
  auto* const spec = static_cast<bif::bifSpecInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecInst_s))));
  spec->parents.prevPtr = nullptr;
  spec->parents.nextPtr = nullptr;
  bif::bifSpecInstReset(spec);
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* const stats = UnitStats(unit);
  avatar::avatarInst_s* const avatar = meCreatePlantJournalAvatar(scene, tag, stats, 1, &kOrigin, &kZeroRot);
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(supportPinataBifJournalPartAnim_s)), 0, 0);
  journal->catalysts = list;
  list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(supportPinataBifJournalPartAnim_s)), 0, 0);
  journal->defaults = list;
  journal->speed = BifStats(stats)->journalAnimCycleDurScale;
  const int32_t tagClass = supportPinataTagClassify(tag);
  if (tagClass == kTagClassBifPlant) {
    const stats::statsAvatarBifPlant_s* plant = stats::StatsAs<stats::statsAvatarBifPlant_s>(stats);
    stats::statsAvatarBifPlantGetSpecAid(plant, specAid);
    journal->stages = plant->bifcommon.numGrowthStages;
    const uint32_t flags = plant->plantMask;
    int32_t kind = 0;
    if ((flags & kBifStatsPlantFlowers) != 0 || tag == kTagSpecialPlant) {
      kind = 1;
    } else if ((flags & kBifStatsPlantVegetable) != 0) {
      kind = 2;
    } else if ((flags & kBifStatsPlantWeed) != 0) {
      kind = 3;
    } else if ((flags & kBifStatsPlantWaterFlower) != 0) {
      kind = 4;
    }
    if (kind != 0) {
      journal->kind = kind;
    }
  } else if (tagClass == kTagClassBifTree) {
    stats::statsAvatarBifTreeGetSpecAid(stats::StatsAs<stats::statsAvatarBifTree_s>(stats), specAid);
    const int32_t stages = BifStats(stats)->numGrowthStages;
    journal->kind = kKindTree;
    journal->stages = stages - 1;
  }
  const auto* const data = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(specAid));
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  auto* const counter = static_cast<bif::bifSpecAnimCounter_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecAnimCounter_s))));
  counter->nextStream = 0;
  counter->mixer = mixer;
  spec->animCounter = counter;
  int32_t items = 0;
  if (data != nullptr) {
    for (const bif::dbBifSpecItem_s* item = data; item->common.itemEnum != bif::dbBifSpecItem_Null; item = bif::dbBifSpecItemNext(item)) {
      ++items;
    }
  }
  const int32_t read = spec->itemsHandled;
  if (read < items) {
    uint32_t left = static_cast<uint32_t>(items - read);
    const bif::dbBifSpecItem_s* item = data;
    do {
      const bif::bifSpecItemHandlerFunc handler = kItemHandlers[item->common.itemEnum];
      if (handler != nullptr) {
        handler(spec, item, journal);
      }
      ++spec->itemsHandled;
      item = bif::dbBifSpecItemNext(item);
    } while (--left != 0);
  }
  journal->stage = 0;
  asset::assetManCloseData(data);
  gl::glMemFree(spec);
  gl::glMemFree(counter);
  StatsClose(unit);
  return avatar;
}
DETIP_NATIVE(sub_825715E0, supportPinataBifJournalCreatePlant);

// supportPinataBifJournalStartPlantAnimating(avatar, journal, state, catalyst): the journal's animating state set and,
// for the growing or cycling states, the plant's streams restarted from the first stage.
void supportPinataBifJournalStartPlantAnimating(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal, int32_t state, uint32_t catalyst) {
  journal->timer = 0.0f;
  journal->state = state;
  if (state < kStateGrowing || state > kStateCycling) {
    return;
  }
  meKillStreams(avatar);
  journal->catalyst = catalyst;
  journal->stage = 0;
  meStartAndPauseDefaultAnimations(avatar, journal);
  meStartAndPauseCatalystAnimations(avatar, journal);
}
DETIP_NATIVE(sub_82571858, supportPinataBifJournalStartPlantAnimating);

// supportPinataBifJournalTickPlantAnimating(avatar, journal): the plant's stages played one after another; at the
// last, after a pause, the animation starts over (counted down by the avatar's step; a growing plant clamps the timer
// at 0 and waits while it is 0).
void supportPinataBifJournalTickPlantAnimating(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal) {
  const int32_t state = journal->state;
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  if (state != kStateGrowing && state != kStateCycling) {
    return;
  }
  if (journal->timer == 0.0f) {
    const uint32_t advance = meAdvanceDefaultAnimation(mixer, journal);
    if (advance == kAdvanceNext) {
      meTickDefaultAnimations(avatar, journal);
      return;
    }
    if (advance != kAdvanceDone) {
      return;
    }
  }
  if (state == kStateCycling) {
    journal->timer -= avatar->_timer.secs;
    if (journal->timer > 0.0f) {
      return;
    }
  } else {
    if (std::bit_cast<uint32_t>(journal->timer) == 0) {
      return;
    }
    const float timer = journal->timer - avatar->_timer.secs;
    journal->timer = std::max(timer, 0.0f);
    if (!(journal->timer == 0.0f)) {
      return;
    }
  }
  supportPinataBifJournalStartPlantAnimating(avatar, journal, journal->state, journal->catalyst);
}
DETIP_NATIVE(sub_825718C0, supportPinataBifJournalTickPlantAnimating);

// meCreatePlantJournalAvatar(scene, tag, stats, a, pos, rot): the plant avatar of the journal made with rot as its
// rotation (at the origin, pos is not read) and its model from the stats and its class's aid format, and for a plant
// or tree a mixer with a stream per spec anim. Its model is made fully visible.
avatar::avatarInst_s* meCreatePlantJournalAvatar(app::appScene_s* scene, int32_t tag, const stats::statsCommon_s* stats, [[maybe_unused]] uint32_t a, [[maybe_unused]] const ml::mlVec* pos, const ml::mlRot_s* rot) {
  uint8_t specAid[avatar::kAidSize] = {};
  uint8_t modelAid[avatar::kAidSize];
  avatar::avatarParams_s params;
  const int32_t tagClass = supportPinataTagClassify(tag);
  AidFormatBuffer()[0] = '\0';
  PrintClassAidFormat(tagClass);
  stats::statsCommonGetAidFromStats(stats, modelAid, AidFormatBuffer());
  avatar::avatarParamsInit(&params);
  params.rotation.y = rot->y;
  params.rotation.r = rot->r;
  params.objParams.scene = scene;
  params.position = {};
  params.scale = 1.0f;
  params.rotation.p = rot->p;
  std::memcpy(params.modelAid, modelAid, sizeof(params.modelAid));
  auto* const avatar = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params.objParams));
  if (tagClass == kTagClassBifPlant || tagClass == kTagClassBifTree) {
    if (tagClass == kTagClassBifTree) {
      stats::statsAvatarBifTreeGetSpecAid(stats::StatsAs<stats::statsAvatarBifTree_s>(stats), specAid);
    } else {
      stats::statsAvatarBifPlantGetSpecAid(stats::StatsAs<stats::statsAvatarBifPlant_s>(stats), specAid);
    }
    const uint32_t anims = supportPinataBifSpecGetNumAnims(specAid) & 0xFFFFu;
    anim::animMixer_s* const mixer = avatar->_anim.mixer;
    if (mixer != nullptr) {
      anim::animMixerFree(mixer);
      avatar->_anim.mixer = nullptr;
    }
    avatar::avatarAnimAllocMixer(avatar, anims);
  }
  model::modelInst_s* const model = avatar->_model.draw;
  if (model != nullptr) {
    *model::glModelGetFadeAmount(model) = 1.0f;
    *model::glModelGetFadeOn(model) = 1;
  }
  return avatar;
}
DETIP_NATIVE(sub_825719D8, meCreatePlantJournalAvatar);

// supportPinataBifJournal_meStartStream(avatar, stream, anim, start, kind, speed): the part anim's stream started on the
// plant's mixer (blended by the bif kind) at the anim's length times speed, and paused once more unless start is 0. A
// stream already running is only unpaused once (with start 0), or left alone.
void supportPinataBifJournal_meStartStream(avatar::avatarInst_s* avatar, uint32_t stream, const supportPinataBifJournalPartAnim_s* anim, uint32_t start, int32_t kind, float speed) {
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  if (MixerStream(mixer, stream) != nullptr) {
    if (start != 0) {
      return;
    }
    anim::animCtrl_s* const running = MixerStream(mixer, stream);
    if (running != nullptr) {
      running->paused = static_cast<uint8_t>(running->paused + 255);
    }
    mixer->blendThresholdIsDirty = 1;
    mixer->dirty = 1;
    return;
  }
  anim::animMixerStreamParams_s params;
  std::memset(params.eventTableAid, 0, sizeof(params.eventTableAid));
  params.influence = kStreamInfluence;
  params.blendMode = kBlendDefault;
  params.tweenTime = kStreamTween;
  params.duration = 0.0f;
  params.anim = nullptr;
  params.events = nullptr;
  if (kind > 0) {
    if (kind <= 4) {
      params.blendMode = kBlendPlant;
    } else if (kind == kKindTree) {
      params.blendMode = kBlendTree;
    }
  }
  params.startCycle = 0.0f;
  params.dataPtr = nullptr;
  params.terminateMode = kTerminateMode;
  params.playMode = kPlayMode;
  params.fadeTime = kStreamFade;
  anim::animMixerStartStream(mixer, stream, &params, anim->aid, nullptr);
  const anim::animCtrl_s* const started = MixerStream(mixer, stream);
  float duration = 0.0f;
  if (started != nullptr) {
    duration = anim::animGetSpeedAsDuration(&started->state.header);
  }
  avatar::animMixerSetStreamCycleTime(mixer, stream, duration * speed);
  if (start == 0) {
    return;
  }
  anim::animCtrl_s* const playing = MixerStream(mixer, stream);
  if (playing != nullptr) {
    playing->paused = static_cast<uint8_t>(playing->paused + 1);
  }
  mixer->blendThresholdIsDirty = 1;
  mixer->dirty = 1;
}
DETIP_NATIVE(sub_82571B98, supportPinataBifJournal_meStartStream);

// meKillStreams(avatar): every running stream of the plant's mixer killed (the mixer marked dirty for each stream).
void meKillStreams(avatar::avatarInst_s* avatar) {
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  const int32_t count = static_cast<int32_t>(mixer->numStreams);
  for (int32_t stream = 0; stream < count; ++stream) {
    FreeStream(mixer, static_cast<uint32_t>(stream));
  }
}
DETIP_NATIVE(sub_82571D10, meKillStreams);

// meStartAndPauseDefaultAnimations(avatar, journal): the first default part anim started running, and the others that
// play alone started paused.
void meStartAndPauseDefaultAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal) {
  const ds::dsList2_s* const list = journal->defaults;
  supportPinataBifJournalPartAnim_s* const first = PartsBegin(list);
  supportPinataBifJournalPartAnim_s* const end = PartsEnd(list);
  StartPartStream(avatar, journal, first, 0);
  for (supportPinataBifJournalPartAnim_s* part = first + 1; part < end; ++part) {
    if (part->alone != 0) {
      StartPartStream(avatar, journal, part, 1);
    }
  }
}
DETIP_NATIVE(sub_82571D78, meStartAndPauseDefaultAnimations);

// meStartAndPauseCatalystAnimations(avatar, journal): every catalyst part anim started paused, running only for the
// shown catalyst's stage.
void meStartAndPauseCatalystAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal) {
  const ds::dsList2_s* const list = journal->catalysts;
  supportPinataBifJournalPartAnim_s* const end = PartsEnd(list);
  for (supportPinataBifJournalPartAnim_s* part = PartsBegin(list); part < end; ++part) {
    uint32_t start = 1;
    if (journal->catalyst != 0 && journal->stage == part->stage) {
      start = 0;
    }
    StartPartStream(avatar, journal, part, start);
  }
}
DETIP_NATIVE(sub_82571DF8, meStartAndPauseCatalystAnimations);

// meAdvanceDefaultAnimation(mixer, journal) (name proposed): once the current stage's default anim is at its end, the
// journal moves to the next stage (killing the anim unless it plays alone or the stage was the last): 1, or 2 with a
// pause of 5 after the last stage; 0 while it still plays.
uint32_t meAdvanceDefaultAnimation(anim::animMixer_s* mixer, supportPinataBifJournalData_s* journal) {
  const ds::dsList2_s* const list = journal->defaults;
  supportPinataBifJournalPartAnim_s* const end = PartsEnd(list);
  const int32_t stage = journal->stage;
  supportPinataBifJournalPartAnim_s* part = PartsBegin(list);
  for (; part < end; ++part) {
    if (stage == part->stage) {
      break;
    }
  }
  if (part >= end) {
    return 0;
  }
  const anim::animCtrl_s* const stream = MixerStream(mixer, part->stream);
  if (stream != nullptr && anim::animMixerIsStreamAtEnd(stream) == 0) {
    return 0;
  }
  if (MixerStream(mixer, part->stream) == nullptr) {
    return 0;
  }
  const int32_t next = journal->stage + 1;
  journal->stage = next;
  if (part->alone == 0 && next < journal->stages) {
    anim::animMixerKillStream(mixer, part->stream);
  }
  if (journal->stage < journal->stages) {
    return kAdvanceNext;
  }
  journal->stage = 0;
  journal->timer = kStagePause;
  return kAdvanceDone;
}
DETIP_NATIVE(sub_82571E70, meAdvanceDefaultAnimation);

// meTickDefaultAnimations(avatar, journal): the current stage's default anims unpaused; with a catalyst shown, its
// stage's catalyst anims too (for the catalyst only kind, only the list's last one, the others of the stage freed).
void meTickDefaultAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal) {
  const ds::dsList2_s* const defaults = journal->defaults;
  supportPinataBifJournalPartAnim_s* const defaultsEnd = PartsEnd(defaults);
  for (supportPinataBifJournalPartAnim_s* part = PartsBegin(defaults); part < defaultsEnd; ++part) {
    if (journal->stage == part->stage) {
      StartPartStream(avatar, journal, part, 0);
    }
  }
  if (journal->catalyst == 0) {
    return;
  }
  const ds::dsList2_s* const catalysts = journal->catalysts;
  supportPinataBifJournalPartAnim_s* const end = PartsEnd(catalysts);
  supportPinataBifJournalPartAnim_s* part = PartsBegin(catalysts);
  if (journal->kind == kKindCatalystOnly) {
    const supportPinataBifJournalPartAnim_s* const last = end - 1;
    for (; part < end; ++part) {
      if (part->stage != journal->stage) {
        continue;
      }
      if (last == part) {
        StartPartStream(avatar, journal, last, 0);
        continue;
      }
      FreeStream(avatar->_anim.mixer, part->stream);
    }
    return;
  }
  for (; part < end; ++part) {
    if (part->stage == journal->stage) {
      StartPartStream(avatar, journal, part, 0);
    }
  }
}
DETIP_NATIVE(sub_82571F78, meTickDefaultAnimations);

// meGetModelAidFormat(tag, journal): the model aid format of the tag's class (or the journal's own one), in the shared
// format buffer, which is returned.
const char* meGetModelAidFormat(int32_t tag, uint32_t journal) {
  AidFormatBuffer()[0] = '\0';
  const int32_t tagClass = supportPinataTagClassify(tag);
  if (journal != 0) {
    libcmt::sprintf_s(AidFormatBuffer(), kAidFormatSize, kAidFormatJournal, kAidFormatSuffix);
  } else {
    PrintClassAidFormat(tagClass);
  }
  return AidFormatBuffer();
}
DETIP_NATIVE(sub_82576268, meGetModelAidFormat);

}  // namespace detip::native::support
