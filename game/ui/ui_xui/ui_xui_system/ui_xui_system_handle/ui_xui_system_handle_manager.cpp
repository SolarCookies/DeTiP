// ui_xui_system_handle_manager, native: the xui handle manager's walk over its 150 handle lists, and the shared video's
// status callback that sits next to it.

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_managers_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSharedVideoTimer = 0x0B0B0B0B;  // the timer the video's owner kills when the video starts

// The movie player's states the status callback acts on (IXMediaXmvPlayer's status; 1 and 7 as the shared video names
// them, the names of 3, 4 and 5 taken from what the callback does with them).
constexpr int32_t kStatusUninitialised = 1;
constexpr int32_t kStatusPlaying = 3;
constexpr int32_t kStatusPaused = 4;
constexpr int32_t kStatusStopping = 5;
constexpr int32_t kStatusStopped = 7;

}  // namespace

// XuiHandleManager_c::IterateAllAssets(this, callback, context): the callback run over the nodes of each of the 150
// handle lists that have a node list, each walk opened and closed (held back changes made at its end).
void XuiHandleManager_c__IterateAllAssets(uiXuiHandleManager_s* self, ds::dsListIterateFunc callback, void* context) {
  for (Ptr<uiXuiHandleList_s>& slot : self->lists) {
    uiXuiHandleList_s* list = slot;
    if (list == nullptr) {
      continue;
    }
    const ds::dsList_s* nodes = list->list;
    if (nodes == nullptr) {
      continue;
    }
    ++list->iterating;
    ds::dsListIterateAll(nodes, callback, context);
    uiXuiSystemHandleList_c___meIterateEnd(list);
  }
}
DETIP_NATIVE(sub_82297EB0, XuiHandleManager_c__IterateAllAssets);

// sharedVideoStatusCallback(video): the movie player's status (uninitialised without an XMV player) acted on: finished
// or stopped end a playing video and call its draw callback, playing starts it (with the owner's timer killed when one
// was wanted, and the frame count cleared), paused and stopping stop it.
void sharedVideoStatusCallback(uiSharedVideo_s* video) {
  if (video == nullptr || video->player == nullptr || video->owner == nullptr) {
    return;
  }
  int32_t status = 0;
  platform::XmvPlayer_s* xmv = movie::moviePlayerWmvGetXmvPlayer(video->player);
  if (xmv == nullptr) {
    status = kStatusUninitialised;
  } else {
    platform::XmvPlayerGetStatus(xmv, &status);
  }
  switch (status) {
    case kStatusUninitialised:
    case kStatusStopped: {
      uint32_t* playing = movie::moviePlayerWmvGetPlaying(video->player);
      if (*playing == 0) {
        return;
      }
      *playing = 0;
      if (!video->drawCallback) {
        return;
      }
      video->drawCallback(video->drawArgument);
      return;
    }
    case kStatusPlaying: {
      uint32_t* timerWanted = movie::moviePlayerWmvGetTimerWanted(video->player);
      if (*timerWanted != 0) {
        *timerWanted = 0;
        uiXuiSetTimer(*video->owner, kSharedVideoTimer, 0);
        video->frame = 0;
      }
      *movie::moviePlayerWmvGetPlaying(video->player) = 1;
      return;
    }
    case kStatusPaused:
    case kStatusStopping:
      *movie::moviePlayerWmvGetPlaying(video->player) = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82297F18, sharedVideoStatusCallback);

}  // namespace detip::native::ui
