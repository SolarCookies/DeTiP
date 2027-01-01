// actor_vpad, native: an actor's virtual pad: its pad info updated (and fed the values set for it by hand), and the
// kind of pad it reads (local, remote, a multiplayer pad, or every pad).

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kPadKindLocal = 1;
constexpr uint32_t kPadKindRemote = 2;
constexpr uint32_t kPadKindMultiplayer = 3;
constexpr uint32_t kPadKindAll = 4;

constexpr char kNameMultiplayer[] = "scene multiplayer";  // 0x82122D84
constexpr char kNameReadAll[] = "ACTOR READ ALL";         // 0x82111134

}  // namespace

// actorVPadTick(actor): a local or remote pad updated; when values were set by hand, its current frame takes them (the
// sticks, the buttons, the triggers) once.
void actorVPadTick(avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  pad::padInfo_s* pad = self->_vpad.pad;
  const int32_t kind = pad::padInfoGetKind(pad);
  if (kind > 0 && kind <= static_cast<int32_t>(kPadKindRemote)) {
    pad::padInfoUpdate(pad);
  }
  actorNetSync_s* netsync = &self->_netsync;
  if (netsync->manual == 0) {
    return;
  }
  pad::padInfo_s* manualPad = self->_vpad.pad;
  netsync->manual = 0;
  // The original finds the pad's current frame again for each store.
  pad::padInfoGetCurrentFrameSticks(manualPad)[0] = netsync->manualSticks[0];
  pad::padInfoGetCurrentFrameSticks(manualPad)[1] = netsync->manualSticks[1];
  pad::padInfoGetCurrentFrameSticks(manualPad)[2] = netsync->manualSticks[2];
  pad::padInfoGetCurrentFrameSticks(manualPad)[3] = netsync->manualSticks[3];
  pad::padInfoSetButtonsManual(manualPad, netsync->manualButtons);
  pad::padInfoGetCurrentFrameTriggers(manualPad)[0] = netsync->manualTriggers[0];
  pad::padInfoGetCurrentFrameTriggers(manualPad)[1] = netsync->manualTriggers[1];
}
DETIP_NATIVE(sub_821BFAD0, actorVPadTick);

// actorVPadSetPad(actor, kind): the old pad released (taken out of the multiplayer pads or the pad manager first), and
// a pad of the kind made: 1 local, 2 remote, 3 a multiplayer pad, 4 every pad (pushed on the pad manager); none for
// other kinds.
void actorVPadSetPad(avatar::avatarInst_s* actor, uint32_t kind) {
  Ptr<pad::padInfo_s>* slot = &ActorOf(actor)->_vpad.pad;
  pad::padInfo_s* pad = *slot;
  if (pad != nullptr) {
    const int32_t oldKind = pad::padInfoGetKind(pad);
    if (oldKind == static_cast<int32_t>(kPadKindMultiplayer)) {
      scene::sceneMultiplayerRemovePad(app::appSceneGetMultiplayer(avatar::avatarInstGetScene(actor)), pad);
    } else if (oldKind == static_cast<int32_t>(kPadKindAll)) {
      pad::padManagerPop(pad);
    }
    pad::padInfoRelease(*slot);
    *slot = nullptr;
  }
  if (kind - kPadKindLocal > kPadKindAll - kPadKindLocal) {
    return;
  }
  pad::padInfoInit(slot, kind, 0);
  if (kind == kPadKindMultiplayer) {
    scene::sceneMultiplayerAddPad(app::appSceneGetMultiplayer(avatar::avatarInstGetScene(actor)), *slot, kNameMultiplayer);
  } else if (kind == kPadKindAll) {
    pad::padManagerPush(*slot, kNameReadAll);
  }
}
DETIP_NATIVE(sub_821BFBB8, actorVPadSetPad);

}  // namespace detip::native::actor
