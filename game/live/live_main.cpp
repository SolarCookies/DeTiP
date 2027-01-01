// live_main, native: the live module's start up and ticks (stage 1 game/live/live_main.cpp): thirteen sub processes
// (core, the default address, messages, the store, the post office, system link, users, search, sessions, QoS, voice,
// an idle one and the support requests) run in a fixed order through a table of functions.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"
#include "game/thread/thread.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kConnectionNotifyMask = 0x02000001u;
constexpr uint32_t kMsgLiveThreadStart = 2;  // threadMsgId_e: the live thread may tick
constexpr uint32_t kLiveThread = 1;

// The objMsg ids the module sends to every scene controller.
constexpr uint32_t kMsgLiveSignedOn = 129;
constexpr uint32_t kMsgLiveSignedOff = 130;
constexpr uint32_t kMsgLiveSignIn = 252;

// The connection notifications meLiveMainConnectionNotify tells apart.
constexpr uint32_t kNotifyIgnored = 0x80150013u;
constexpr uint32_t kNotifySignedOn = 0x001510F0u;

constexpr float kLogonTimerDone = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 8204A4A0

// liveMainExePoint_e
constexpr uint32_t kExeInit = 0;
constexpr uint32_t kExeRelease = 1;
constexpr uint32_t kExeLogon = 2;
constexpr uint32_t kExeLogoff = 3;
constexpr uint32_t kExeTick = 4;
constexpr uint32_t kExeTickPostScene = 5;
constexpr uint32_t kExeDraw = 7;

// The orders of the init, the tick and the post scene tick (the guest's 0x820EBA14, 0x820EBBE8 and 0x820EBC1C).
constexpr uint32_t kInitOrder[kLiveMainSubProcesses] = {0, 6, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12};
constexpr uint32_t kTickOrder[kLiveMainSubProcesses] = {0, 1, 2, 3, 4, 10, 5, 6, 7, 8, 9, 11, 12};
constexpr uint32_t kTickPostSceneOrder[kLiveMainSubProcesses] = {0, 1, 10, 5, 6, 7, 8, 9, 4, 3, 2, 11, 12};

// A scene message with one word after its id.
struct liveSceneMsg_s {
  obj::objMsg_s header;
  uint32_t value;
};

// The sub processes' small functions that stage 1 has no version of (IDA does not define them as functions):
// rex_Null_825CE718 and ReturnOne_8237ACF8; 0x822327B8 sets the default address (the broadcast address on port 1001);
// 0x8223E538 clears the system link mode; 0x82232E48 empties the QoS list and 0x82232F58 marks each running probe done
// once every answer of its XNQOS is complete; 0x8223D8B8 empties the support requests' list.
int32_t NullInit(const liveMainParams_s*) {
  return 0;
}

int32_t Null() {
  return 0;
}

int32_t ReturnOne() {
  return 1;
}

int32_t DefaultAddressInit(const liveMainParams_s*) {
  liveNetworkAddress_s* address = liveMsgsGetDefaultAddress();
  address->address.family = 2;
  std::memset(address->address.address, 0xFF, sizeof(address->address.address));
  address->address.port = 1001;
  address->addressSet = 1;
  return 0;
}

int32_t SystemLinkRelease() {
  meLiveSystemLinkInst_s* link = liveSystemLinkGetWorkspace();
  if (link->mode != 0) {
    link->mode = 0;
  }
  return 0;
}

int32_t QosInit(const liveMainParams_s*) {
  ds::dsLinkedListNode_s* list = liveQosGetList();
  list->prevPtr = nullptr;
  list->nextPtr = nullptr;
  return 0;
}

int32_t QosTick() {
  for (ds::dsLinkedListNode_s* node = liveQosGetList()->nextPtr; node != nullptr; node = node->nextPtr) {
    liveQosInst_s* qos = OwnerOf<liveQosInst_s>(node);
    if (qos->running != 1) {
      continue;
    }
    const int32_t count = static_cast<int32_t>(qos->count);
    int32_t complete = 0;
    for (int32_t i = 0; i < count; ++i) {
      if ((qos->qos->info[i].flags & 1) != 0) {
        ++complete;
      }
    }
    if (complete == count) {
      qos->running = 2;
    }
  }
  return 0;
}

int32_t SupportRequestInit(const liveMainParams_s*) {
  ds::dsLinkedListNode_s* list = liveSupportRequestGetList();
  list->prevPtr = nullptr;
  list->nextPtr = nullptr;
  return 0;
}

int32_t SupportRequestReleaseAll() {
  liveSupportRequestReleaseAll();
  return 0;
}

// The sub processes (the guest's table at 0x820EBA48).
constexpr liveMainSubProcessesTable_s kSubProcesses[kLiveMainSubProcesses] = {
    {liveMainInitCoreSystems, liveMainReleaseCoreSystems, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {DefaultAddressInit, Null, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {liveMsgsInit, Null, nullptr, nullptr, Null, Null, nullptr, nullptr},
    {liveMsgsStorageInit, Null, nullptr, nullptr, Null, Null, nullptr, nullptr},
    {liveMsgsPostofficeInit, liveMsgsPostofficeRelease, nullptr, nullptr, liveMsgsPostofficeTickInbox, liveMsgsPostofficeTickOutbox, liveMessagePostofficeTickThread, nullptr},
    {liveSystemLinkInit, SystemLinkRelease, nullptr, nullptr, liveSystemLinkTick, nullptr, nullptr, nullptr},
    {liveUserGroupInit, liveUserGroupRelease, nullptr, nullptr, liveUserGroupTick, nullptr, nullptr, nullptr},
    {liveSearchInstInit, liveSearchRelease, nullptr, nullptr, liveSearchTick, nullptr, nullptr, nullptr},
    {liveSessionInstInit, liveSessionInstRelease, nullptr, nullptr, liveSessionInstTick, liveSessionInstPostTick, nullptr, nullptr},
    {QosInit, liveQosRelease, nullptr, nullptr, QosTick, nullptr, nullptr, nullptr},
    {liveVoiceInit, meLiveVoiceShutdown, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {NullInit, Null, nullptr, nullptr, ReturnOne, nullptr, nullptr, nullptr},
    {SupportRequestInit, SupportRequestReleaseAll, nullptr, nullptr, liveSupportRequestTick, nullptr, nullptr, nullptr},
};

// One message, its id alone, to every scene controller.
void SendToScenes(uint32_t id) {
  obj::objMsg_s msg{};
  obj::objMsgInit(&msg, id);
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg);
}

// The cases of liveMainExecuteSubProcesses the module inlines elsewhere: every sub process that has the function and
// is (or is not) initialised, in table order, its initialised flag updated.
void ReleaseAll() {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
    const liveMainFunc fn = kSubProcesses[i].releaseFn;
    if (fn != nullptr && main->initialised[i] != 0) {
      fn();
      main->initialised[i] = 0;
    }
  }
}

void LogonAll() {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
    const liveMainFunc fn = kSubProcesses[i].logonFn;
    if (fn != nullptr && main->initialised[i] == 0) {
      fn();
      main->initialised[i] = 1;
    }
  }
}

void LogoffAll() {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
    const liveMainFunc fn = kSubProcesses[i].logoffFn;
    if (fn != nullptr && main->initialised[i] != 0) {
      fn();
      main->initialised[i] = 0;
    }
  }
}

// The tick functions of the sub processes that are initialised, in the order given. `which` picks the slot.
template <liveMainFunc liveMainSubProcessesTable_s::*which>
void TickInOrder(const uint32_t (&order)[kLiveMainSubProcesses]) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
    const uint32_t index = order[i];
    if (main->initialised[index] == 0) {
      continue;
    }
    const liveMainFunc fn = kSubProcesses[index].*which;
    if (fn != nullptr) {
      fn();
    }
  }
}

// meSetModeLiveMain(Ready), inlined: from SignedOn the scenes are told and every sub process logged off.
void SetModeReady() {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  const uint32_t state = main->state;
  if (state == kMainStateReady) {
    return;
  }
  if (state == kMainStateSignedOn) {
    SendToScenes(kMsgLiveSignedOff);
    LogoffAll();
  }
  main->state = kMainStateReady;
}

// The connection notify's callback, as the notify module calls it.
void ConnectionNotify(const game::gameNotifyData_s* data) {
  meLiveMainConnectionNotify(data);
}

}  // namespace

const liveMainSubProcessesTable_s* liveMainGetSubProcesses() {
  return kSubProcesses;
}

// liveMainInit(params): the workspace reset, the connection notify set up, every sub process initialised, the live
// thread told to start ticking, and the module Ready.
int32_t liveMainInit(const liveMainParams_s* params) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  main->counter = 0;
  main->tickEnabled = 1;
  main->state = kMainStateUnInitialised;
  main->logonTimer = 0.0f;
  main->network = params->logonNumber;
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&main->connectionNotify), 1, kConnectionNotifyMask, ConnectionNotify, nullptr);
  liveMainExecuteSubProcesses(kExeInit, params);
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgLiveThreadStart, kLiveThread, &msg);
  thread::threadMsgSend(msg);
  SetModeReady();
  return 0;
}
DETIP_NATIVE(sub_8222DC30, liveMainInit);

// liveMainTick(canTick) (the beta's liveMainTick, which took nothing): while canTick, the logon timer runs down by the
// frame time and stops at 0. The sub processes tick in the tick order with tickEnabled showing canTick.
int32_t liveMainTick(int32_t canTick) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  if (canTick != 0) {
    const float timer = main->logonTimer;
    if (timer > 0.0f) {
      const float left = timer - app::appGetDeltaTick();
      main->logonTimer = left;
      if (!(left > 0.0f)) {
        main->logonTimer = 0.0f;
      }
    }
  }
  main->tickEnabled = canTick;
  TickInOrder<&liveMainSubProcessesTable_s::tickFn>(kTickOrder);
  main->tickEnabled = 1;
  return 0;
}
DETIP_NATIVE(sub_8222DD88, liveMainTick);

// liveMainTickPostScene(canTick): the sub processes' post scene ticks, in their own order.
int32_t liveMainTickPostScene(int32_t canTick) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  main->tickEnabled = canTick;
  TickInOrder<&liveMainSubProcessesTable_s::tickPostSceneFn>(kTickPostSceneOrder);
  main->tickEnabled = 1;
  return 0;
}
DETIP_NATIVE(sub_8222DE48, liveMainTickPostScene);

// liveMainExecuteSubProcesses(exePoint, params): one function of every sub process. Init runs in the init order and
// passes params, the ticks in their own orders, the rest in table order; init and logon skip a sub process that is
// initialised, the others one that is not. Returns 0.
int32_t liveMainExecuteSubProcesses(uint32_t exePoint, const liveMainParams_s* params) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  switch (exePoint) {
    case kExeInit:
      for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
        const uint32_t index = kInitOrder[i];
        const liveMainInitFunc fn = kSubProcesses[index].initFn;
        if (fn != nullptr && main->initialised[index] == 0) {
          fn(params);
          main->initialised[index] = 1;
        }
      }
      break;
    case kExeRelease:
      ReleaseAll();
      break;
    case kExeLogon:
      LogonAll();
      break;
    case kExeLogoff:
      LogoffAll();
      break;
    case kExeTick:
      TickInOrder<&liveMainSubProcessesTable_s::tickFn>(kTickOrder);
      break;
    case kExeTickPostScene:
      TickInOrder<&liveMainSubProcessesTable_s::tickPostSceneFn>(kTickPostSceneOrder);
      break;
    case kExeDraw:
      for (uint32_t i = 0; i < kLiveMainSubProcesses; ++i) {
        if (main->initialised[i] != 0 && kSubProcesses[i].drawFn != nullptr) {
          kSubProcesses[i].drawFn();
        }
      }
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_8222DEC8, liveMainExecuteSubProcesses);

// liveMainInitCoreSystems(params): XNet started with 64K socket buffers, Winsock 2.2 and Xbox Live. Returns 0.
int32_t liveMainInitCoreSystems(const liveMainParams_s* params) {
  platform::online::NetStartup(64, 64);
  platform::online::WinsockStartup(0x202);
  platform::online::OnlineStartup();
  return 0;
}
DETIP_NATIVE(sub_8222E1D0, liveMainInitCoreSystems);

// liveMainReleaseCoreSystems(): Xbox Live, Winsock and XNet shut down. Returns 0.
int32_t liveMainReleaseCoreSystems() {
  platform::online::OnlineCleanup();
  platform::online::WinsockCleanup();
  platform::online::NetCleanup();
  return 0;
}
DETIP_NATIVE(sub_8222E238, liveMainReleaseCoreSystems);

// meSetModeLiveMain(mode): leaving SignedOn tells the scenes and logs every sub process off. UnInitialised releases
// every sub process, then logs off and releases them all thirteen more times; SignedOn tells the scenes and logs every
// sub process on. Returns 0.
int32_t meSetModeLiveMain(uint32_t mode) {
  liveMainWorkspace_s* main = liveMainGetWorkspace();
  if (main->state == mode) {
    return 0;
  }
  if (main->state == kMainStateSignedOn) {
    SendToScenes(kMsgLiveSignedOff);
    LogoffAll();
  }
  main->state = mode;
  if (mode == kMainStateUnInitialised) {
    ReleaseAll();
    for (uint32_t pass = 0; pass < kLiveMainSubProcesses; ++pass) {
      LogoffAll();
      ReleaseAll();
    }
  } else if (mode == kMainStateSignedOn) {
    SendToScenes(kMsgLiveSignedOn);
    LogonAll();
  }
  return 0;
}
DETIP_NATIVE(sub_8222E268, meSetModeLiveMain);

// meLiveMainConnectionNotify(notification): a sign on makes the module SignedOn. Anything else but the ignored
// notification makes it Ready, marks both session instances as having lost their connection, and once the logon timer
// has run out asks the scenes to sign in again when the default user is signed in.
void meLiveMainConnectionNotify(const game::gameNotifyData_s* notification) {
  const uint32_t code = notification->data;
  if (code == kNotifyIgnored) {
    return;
  }
  if (code == kNotifySignedOn) {
    meSetModeLiveMain(kMainStateSignedOn);
    return;
  }
  SetModeReady();
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    liveSessionInst_s* inst = SessionInst(key);
    if (inst != nullptr) {
      inst->lostConnection = 1;
    }
  }
  if (!(liveMainGetWorkspace()->logonTimer < kLogonTimerDone)) {
    return;
  }
  if (platform::online::UserGetSigninState(static_cast<uint32_t>(liveUserGroupGetWorkspace()->defaultUser)) == 0) {
    return;
  }
  liveSceneMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgLiveSignIn);
  msg.value = 0;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_8222E448, meLiveMainConnectionNotify);

}  // namespace detip::native::live
