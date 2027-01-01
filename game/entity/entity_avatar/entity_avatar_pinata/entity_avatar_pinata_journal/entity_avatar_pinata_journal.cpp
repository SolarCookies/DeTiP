// entity_avatar_pinata_journal, native: the journal, the book in the garden whose pages show what the player has
// unlocked: its class, its page turning and the texture overrides its pages are drawn with.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal/entity_avatar_pinata_journal.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal/entity_avatar_pinata_journal_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/obj/obj.h"
#include "game/render/render_device.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdJournal = 58;  // objDefId_e of the class
constexpr int32_t kTurnDelayFrames = 2;

// The animation of each mode.
constexpr const char* kAnimOpenInto = "openinto";          // 0x8212DEA0
constexpr const char* kAnimOpen = "open";                  // 0x8212D454
constexpr const char* kAnimTurnPageBack = "turnpageback";  // 0x8212DEB8
constexpr const char* kAnimTurnPage = "turnpage";          // 0x8212DEAC
constexpr const char* kAnimOpenOutOf = "openoutof";        // 0x8212DEC8
constexpr const char* kAnimClosed = "closed";              // 0x8212DA48

constexpr uint32_t kNodeOverrides = 0xB3BF;  // a pair of override pointers

// The model textures the journal overrides: the covers, then this spread's colour and shadow and the next spread's.
constexpr const char* kTexCover = "override-col_cov";        // 0x8212DE38
constexpr const char* kTexCoverBack = "override-col_cov02";    // 0x8212DE4C
constexpr const char* kTexPage = "override-col";              // 0x8212DE60
constexpr const char* kTexPageShadow = "override_sha";        // 0x8212DE70
constexpr const char* kTexNextPage = "override-col02";        // 0x8212DE80
constexpr const char* kTexNextPageShadow = "override_sha02";  // 0x8212DE90

// The blank page's texture (the D3D texture at 0x83DBD940 and the dbTexture_s around it at 0x83A58804): 32 by 32,
// transparent black, made by each journal's constructor and let go by its destructor. Natively a render texture, which
// starts cleared as the original's memset of its locked surface leaves it.
constexpr uint32_t kBlankSide = 32;
constexpr uint32_t kBlankFormat = 0x18280186;  // D3DFMT_A8R8G8B8
constexpr uint32_t kBlankTypeTexture = 3;

struct BlankPage {
  render::TextureId d3d{};
  db::dbTexture_s texture{};
};

BlankPage& Blank() {
  static BlankPage blank;
  return blank;
}

void ReplaceTexture(gl::glModelTexOverride_s* override, void* texture) {
  gl::glModelTexOverrideReplaceTexture(override, texture, 0u);
}

// An override given back its model's own texture and freed (the destructor's, inlined for the pages on the guest).
void FreeOverride(Ptr<gl::glModelTexOverride_s>& override) {
  gl::glModelTexOverride_s* const owned = override;
  ReplaceTexture(owned, nullptr);
  gl::glMemFree(owned);
  override = nullptr;
}

// The texture an override shows.
void* OverrideTexture(const gl::glModelTexOverride_s* override) {
  return const_cast<void*>(gl::glModelTexOverrideGetTexture(override));
}

void* BlankTexture() {
  return &Blank().texture;
}

// The cover that shows: the back one while the flip flop is set.
gl::glModelTexOverride_s* ShownCover(const entityAvatarPinataJournalInst_s* part) {
  return part->coverFlipFlop != 0 ? part->cover.second.get() : part->cover.first.get();
}

// The listener told of an event, when the journal has one.
void Notify(const entityAvatarPinataJournalInst_s* part, uint32_t event) {
  entityAvatarPinataJournalListener listener = part->listener;
  if (listener != nullptr) {
    listener(event, part->extra);
  }
}

// A pair of override pointers as a structure of its own, of which only the size is serialised; a failed begin or end
// fails it.
void SerialiseOverrides(serialise::serialiseStream_s* stream, entityAvatarPinataJournalOverrides_s* pair, const char* name) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, pair, name, kNodeOverrides, 1u) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataJournalOverrides_s)));
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, pair, static_cast<uint32_t>(sizeof(entityAvatarPinataJournalOverrides_s)));
}

void Tick(avatarInst_s* journal) {
  entityAvatarPinataJournal_meInstTick(journal);
}

}  // namespace

// entityAvatarPinataJournal_meGetSize(sizeInfo) (name proposed): a journal's instance and parameter sizes (3832 and
// 616 bytes on the guest).
void entityAvatarPinataJournal_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataJournalInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8234C728, entityAvatarPinataJournal_meGetSize);

// entityAvatarPinataJournalClassFuncGet() (IDA: entityAvatarPinataJournal_ClassFuncInit): the journal's function table,
// the pinata avatar's with the journal's own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataJournalClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataJournalInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataJournal_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataJournal_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataJournal_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<pinataavatar::_pinataavatarMessageHandler>;  // j__pinataavatarMessageHandler on the guest
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8234C740, entityAvatarPinataJournalClassFuncGet);

// entityAvatarPinataJournal_meInstConstruct(journal, params, fromStream): no listener and the front cover showing; the
// six texture overrides made on the model; the blank page texture made, put on both covers; no page turning; and the
// journal closed. Returns 1.
uint32_t entityAvatarPinataJournal_meInstConstruct(avatarInst_s* journal, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  part->listener = nullptr;
  part->extra = nullptr;
  part->coverFlipFlop = 0;
  model::modelInst_s* const model = journal->_model.draw;
  part->cover.first = gl::glModelTexOverrideAlloc(model, kTexCover);
  part->cover.second = gl::glModelTexOverrideAlloc(model, kTexCoverBack);
  part->page[0].first = gl::glModelTexOverrideAlloc(model, kTexPage);
  part->page[0].second = gl::glModelTexOverrideAlloc(model, kTexPageShadow);
  part->page[1].first = gl::glModelTexOverrideAlloc(model, kTexNextPage);
  part->page[1].second = gl::glModelTexOverrideAlloc(model, kTexNextPageShadow);
  BlankPage& blank = Blank();
  blank.d3d = render::CreateGameTexture(kBlankSide, kBlankSide, 1u, 1u, 0u, kBlankFormat, 0u, kBlankTypeTexture);
  db::dbTextureCreateDbTextureFromExistingD3DTexture(blank.d3d, &blank.texture);
  ReplaceTexture(part->cover.first, &blank.texture);
  ReplaceTexture(part->cover.second, &blank.texture);
  part->turnDelay = 0;
  part->turnLeft = nullptr;
  part->turnRight = nullptr;
  entityAvatarPinataJournal_meSetJournalMode(journal, kJournalModeClosed);
  return 1;
}
DETIP_NATIVE(sub_8234C7D8, entityAvatarPinataJournal_meInstConstruct);

// entityAvatarPinataJournal_meInstDestruct(journal): each override given back its model's texture and freed, and the
// blank page texture let go.
void entityAvatarPinataJournal_meInstDestruct(avatarInst_s* journal) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  FreeOverride(part->cover.first);
  FreeOverride(part->cover.second);
  for (entityAvatarPinataJournalOverrides_s& pair : part->page) {
    FreeOverride(pair.first);
    FreeOverride(pair.second);
  }
  BlankPage& blank = Blank();
  db::dbTextureReleaseDbTexture(&blank.texture);
  render::Release(blank.d3d);
  blank.d3d = {};
}
DETIP_NATIVE(sub_8234C958, entityAvatarPinataJournal_meInstDestruct);

// entityAvatarPinataJournal_meInstTick(journal): the journal's animation followed (opening and turning end open,
// closing ends closed); while turning forward, the turned page shows its new textures once its delay is up (the delay
// then keeps counting below zero, as the original does). Then its overrides are updated and it ticks as a pinata avatar.
void entityAvatarPinataJournal_meInstTick(avatarInst_s* journal) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  switch (part->mode) {
    case kJournalModeTurnForward:
      if (part->turnDelay == 0) {
        ReplaceTexture(part->page[0].first, part->turnLeft);
        ReplaceTexture(part->page[0].second, part->turnRight);
        part->turnDelay = 0;
        part->turnLeft = nullptr;
        part->turnRight = nullptr;
      }
      --part->turnDelay;
      [[fallthrough]];
    case kJournalModeOpening:
    case kJournalModeTurnBack:
      if (avatar::avatarAnimIsStreamAtEnd(journal, 0u) != 0) {
        entityAvatarPinataJournal_meSetJournalMode(journal, kJournalModeOpen);
      }
      break;
    case kJournalModeClosing:
      if (avatar::avatarAnimIsStreamAtEnd(journal, 0u) != 0) {
        entityAvatarPinataJournal_meSetJournalMode(journal, kJournalModeClosed);
      }
      break;
    default:
      break;
  }
  entityAvatarPinataJournalRefreshOverrides(journal);
  pinataavatar::pinataavatarInstTick(journal);
}
DETIP_NATIVE(sub_8234CAC8, entityAvatarPinataJournal_meInstTick);

// entityAvatarPinataJournalSetNextPage(journal, texture, unused, step): a page step: 0 opens the journal on the page
// whose left side is `texture` (the rest blank), 1 turns to a page whose new left texture is `texture` (shown after two
// frames, the next pages taking this page's), 2 puts `texture` on the next left page and turns back. The overrides are
// refreshed after.
void entityAvatarPinataJournalSetNextPage(avatarInst_s* journal, void* texture, [[maybe_unused]] uint32_t a, uint32_t flip) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  if (flip < 3) {
    int32_t mode;
    if (flip == 0) {
      ReplaceTexture(part->page[0].first, texture);
      ReplaceTexture(part->page[0].second, nullptr);
      ReplaceTexture(part->page[1].first, BlankTexture());
      ReplaceTexture(part->page[1].second, BlankTexture());
      ReplaceTexture(ShownCover(part), BlankTexture());
      mode = kJournalModeOpening;
    } else if (flip == 1) {
      part->turnLeft = texture;
      part->turnRight = nullptr;
      part->turnDelay = kTurnDelayFrames;
      ReplaceTexture(part->page[1].first, OverrideTexture(part->page[0].first));
      ReplaceTexture(part->page[1].second, OverrideTexture(part->page[0].second));
      mode = kJournalModeTurnForward;
    } else {
      ReplaceTexture(part->page[1].first, texture);
      ReplaceTexture(part->page[1].second, nullptr);
      mode = kJournalModeTurnBack;
    }
    entityAvatarPinataJournal_meSetJournalMode(journal, mode);
  }
  entityAvatarPinataJournalRefreshOverrides(journal);
}
DETIP_NATIVE(sub_8234CF70, entityAvatarPinataJournalSetNextPage);

// entityAvatarPinataJournal_meSetJournalMode(journal, mode): the journal into a mode. Leaving opening blanks both
// covers; leaving a page turn or closing blanks the next pages (a turn back first gives this page the next page's
// textures); the listener hears each of those (event 5). Entering a mode plays its animation: opening blanks the cover
// that shows and is event 0, open 1, the turns 2, closing (the next pages taking this page's, this page blanked) 3,
// closed 4.
void entityAvatarPinataJournal_meSetJournalMode(avatarInst_s* journal, int32_t mode) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  switch (part->mode) {
    case kJournalModeOpening:
      ReplaceTexture(part->cover.first, BlankTexture());
      ReplaceTexture(part->cover.second, BlankTexture());
      Notify(part, kJournalEventModeLeft);
      break;
    case kJournalModeTurnBack:
      ReplaceTexture(part->page[0].first, OverrideTexture(part->page[1].first));
      ReplaceTexture(part->page[0].second, OverrideTexture(part->page[1].second));
      [[fallthrough]];
    case kJournalModeTurnForward:
    case kJournalModeClosing:
      ReplaceTexture(part->page[1].first, BlankTexture());
      ReplaceTexture(part->page[1].second, BlankTexture());
      Notify(part, kJournalEventModeLeft);
      break;
    default:
      break;
  }
  part->mode = mode;
  switch (mode) {
    case kJournalModeOpening:
      avatar::PlayAnim(journal, kAnimOpenInto);
      ReplaceTexture(ShownCover(part), BlankTexture());
      Notify(part, kJournalEventOpening);
      break;
    case kJournalModeOpen:
      avatar::PlayAnim(journal, kAnimOpen);
      Notify(part, kJournalEventOpen);
      break;
    case kJournalModeTurnForward:
      avatar::PlayAnim(journal, kAnimTurnPageBack);
      Notify(part, kJournalEventTurning);
      break;
    case kJournalModeTurnBack:
      avatar::PlayAnim(journal, kAnimTurnPage);
      Notify(part, kJournalEventTurning);
      break;
    case kJournalModeClosing:
      avatar::PlayAnim(journal, kAnimOpenOutOf);
      ReplaceTexture(part->page[1].first, OverrideTexture(part->page[0].first));
      ReplaceTexture(part->page[1].second, OverrideTexture(part->page[0].second));
      ReplaceTexture(part->page[0].first, BlankTexture());
      ReplaceTexture(part->page[0].second, BlankTexture());
      Notify(part, kJournalEventClosing);
      break;
    case kJournalModeClosed:
      avatar::PlayAnim(journal, kAnimClosed);
      Notify(part, kJournalEventClosed);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8234CBC0, entityAvatarPinataJournal_meSetJournalMode);

// entityAvatarPinataJournalInst_Serialise(stream, journal): its mode, its cover overrides, coverFlipFlop, its two pairs
// of page overrides (serialised as a loop) and the listener's extra word. The override pairs only have their size
// serialised.
int32_t entityAvatarPinataJournalInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* journal) {
  using namespace serialise;
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataJournalInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  SerialiseOverrides(stream, &part->cover, "cover");
  RWBool(stream, &part->coverFlipFlop, "coverFlipFlop");
  stream->isSerialisingLoop = 1;
  for (entityAvatarPinataJournalOverrides_s& pair : part->page) {
    SerialiseOverrides(stream, &pair, "page");
  }
  stream->isSerialisingLoop = 0;
  RWPointer(stream, &part->extra, "extra");
  return 1;
}
DETIP_NATIVE(sub_8234D158, entityAvatarPinataJournalInst_Serialise);

// entityAvatarPinataJournalRefreshOverrides(journal): every cover and page override moved on to the avatar's step time
// (0 out of a scene).
void entityAvatarPinataJournalRefreshOverrides(avatarInst_s* journal) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  const float time = journal->scene != nullptr ? journal->_timer.secs : 0.0f;
  gl::glModelTexOverrideUpdate(part->cover.first, time);
  gl::glModelTexOverrideUpdate(part->cover.second, time);
  for (entityAvatarPinataJournalOverrides_s& pair : part->page) {
    gl::glModelTexOverrideUpdate(pair.first, time);
    gl::glModelTexOverrideUpdate(pair.second, time);
  }
}
DETIP_NATIVE(sub_8234D0A0, entityAvatarPinataJournalRefreshOverrides);

// The journal's fields its scene controller reads and writes inline (entitySceneControlPinataJournal; native only,
// unmarked).
int32_t entityAvatarPinataJournalGetMode(const avatarInst_s* journal) {
  return JournalOf(const_cast<avatarInst_s*>(journal))->mode;
}

gl::glModelTexOverride_s* entityAvatarPinataJournalGetCoverOverride(avatarInst_s* journal, uint32_t index) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  return index == 0 ? part->cover.first.get() : part->cover.second.get();
}

gl::glModelTexOverride_s* entityAvatarPinataJournalGetPageOverride(avatarInst_s* journal, uint32_t spread, uint32_t index) {
  entityAvatarPinataJournalOverrides_s& pair = JournalOf(journal)->page[spread];
  return index == 0 ? pair.first.get() : pair.second.get();
}

uint32_t entityAvatarPinataJournalGetCoverFlipFlop(const avatarInst_s* journal) {
  return JournalOf(const_cast<avatarInst_s*>(journal))->coverFlipFlop;
}

void entityAvatarPinataJournalSetCoverFlipFlop(avatarInst_s* journal, uint32_t flipFlop) {
  JournalOf(journal)->coverFlipFlop = flipFlop;
}

void entityAvatarPinataJournalSetListener(avatarInst_s* journal, entityAvatarPinataJournalListener listener, void* extra) {
  entityAvatarPinataJournalInst_s* part = JournalOf(journal);
  part->listener = listener;
  part->extra = extra;
}

// Whether the blank page texture is made (the word at 0x83DBD940 set) and the texture.
uint32_t entityAvatarPinataJournalHasBlankTexture() {
  return Blank().d3d ? 1u : 0u;
}

void* entityAvatarPinataJournalGetBlankTexture() {
  return BlankTexture();
}

// The journal's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first journal is made.
void entityAvatarPinataJournalInstall() {
  obj::objDefSetClassFuncGet(kDefIdJournal, entityAvatarPinataJournalClassFuncGet);
}

}  // namespace detip::native::entity
