// audiosystem, native (stage 1 lib/fwaudio/audiosystem.cpp): AudioSystem_c, the engine at the root of fwaudio. It is
// started once from the game's audioInitData (Init: the callbacks and sizes copied in, the managers fetched, the cue
// maps made, XAudio and X3DAudio started, the global workspace created), loads the game's audio projects (Load: the
// cue engine opened on the first, then each project's wave banks and sound banks made), and ticks them (Tick: the
// queued notifications handled, then the wave banks, the workspaces and the categories, then the engine's work). It
// keeps the cue list (the cue infos by token), the cue instances by the engine's cue, the workspace of each sound
// handle, the loud sound events for the game, the global variables' last values, and the print functions and debug
// displays every part of fwaudio reports through.
//
// XACT is the cue engine (cue::Engine, made with New and opened on the installed audio folder): its notifications reach
// audioSystemNotificationCallback, which queues copies of them in a pool of 1024 under the queue's lock, and
// NotificationTick hands them on. XAudio is the mixer (platform::audio): its start with the library's effect table and
// the master bus standing for the mastering voice. Virtual calls on the singletons are direct calls; the audio
// system's own vtable (0x82094A88) was read in the XEX: +0x10 Tick, +0x40 GetWorkspaceOwningCue, +0x4C SetDebugLevel
// (stage 1 names it InitDSP).
//
// The engine reads the installed waves itself, so XACT's file I/O pair (audioSystemReadFile and
// audioSystemOverlappedResult, or the game's override pair) is no longer handed to it; both functions are kept, on the
// game's file callbacks, and InitXACT still warns when the game gave no file callbacks.
//
// The std::map and std::string code the compiler made for this file is in audiosystem_std.cpp.

#include <algorithm>
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_content.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiocategory.h"
#include "lib/fwaudio/audiosystem.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/cueinfo.h"
#include "lib/fwaudio/cueinstance.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/source.h"
#include "lib/fwaudio/sourcemanager.h"
#include "lib/fwaudio/submix.h"
#include "lib/linkedlist/linkedlist.h"
#include "platform/platform_audio.h"
#include "platform/platform_files.h"

namespace detip::native::fwaudio {

namespace {

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr int32_t kNoWorkspaceId = -1;
constexpr int32_t kNoSource = -1;

// AudioSystem_c's status (+0x5C).
constexpr uint32_t kStatusNeverStarted = 0;
constexpr uint32_t kStatusIdle = 1;
constexpr uint32_t kStatusRunning = 2;
constexpr uint32_t kStatusShuttingDown = 3;

// The notification types RegisterNotifications asks the engine for, in its order.
constexpr cue::NotificationType kNotifications[] = {cue::NotificationType::kWaveBankPrepared, cue::NotificationType::kCuePrepared, cue::NotificationType::kCuePlay, cue::NotificationType::kMarker, cue::NotificationType::kCueStop};

// The tick ShutDownXACT and Unload run, and the one the workspaces get while shutting down.
constexpr float kShutDownTick = 1.0f;           // 0x82000AB0
constexpr float kWorkspaceShutDownTick = 0.0f;  // 0x820941D8

// The workspace id that stops the sounds of every workspace.
constexpr uint32_t kAllWorkspaces = 0xFFFFFFFFu;
constexpr uint32_t kStopImmediately = 1;

// The engine failing to open, as the original's messages print XACT's HRESULT (E_FAIL).
constexpr int32_t kEngineFailed = static_cast<int32_t>(0x80004005u);

// The installed audio folder under the content root.
constexpr const char* kAudioFolder = "audio";

// The cue engine's reader of the installed json: through the asset cache's bytes, where reading ahead puts them.
std::optional<std::string> ReadInstalledText(const std::filesystem::path& file, std::string* why) {
  const assets::ContentBytes bytes = assets::ContentRead(file, why);
  return bytes ? std::optional<std::string>(bytes.Text()) : std::nullopt;
}

// The Win32 errors of the file I/O pair.
constexpr uint32_t kErrorIoIncomplete = 996;
constexpr uint32_t kErrorIoPending = 997;

// The wave bank state and the cue instance state audioSystemOverlappedResult tests (7 each; stage 1 names the first
// "ready").
constexpr AudioWavebankState kPumpWavebankState = AudioWavebankState::kUnloading;
constexpr int32_t kPumpCueInstanceState = kCueInstanceStopped;

// What AudioSystem_c starts with: the system volume (0x82B9CD38), the next sound handle, XAudio's channel count and
// the assert level.
constexpr float kStartVolume = 1.0f;
constexpr uint32_t kFirstSoundHandle = 1;
constexpr uint32_t kStartMaxChannels = 16;
constexpr uint32_t kStartAssertLevel = 3;

// X3DAudio's channel azimuths (radians, bits of the XEX): one channel's at +0, two channels' at +1, four channels' at +3
// and six channels' at +7.
constexpr float kAngleZero = 0.0f;                                         // 0x820941D8
constexpr float kAngleQuarter = std::bit_cast<float>(0x3F490FDBu);        // 0x821613E4: pi / 4
constexpr float kAngleHalf = std::bit_cast<float>(0x3FC90FDBu);           // 0x82161234: pi / 2
constexpr float kAngleThreeQuarters = std::bit_cast<float>(0x4016CBE4u);  // 0x821613E8: 3 pi / 4
constexpr float kAngleFiveQuarters = std::bit_cast<float>(0x407B53D2u);   // 0x82094A7C: 5 pi / 4
constexpr float kAngleThreeHalves = std::bit_cast<float>(0x4096CBE4u);    // 0x82161470: 3 pi / 2
constexpr float kAngleSevenQuarters = std::bit_cast<float>(0x40AFEDE0u);  // 0x82094A80: 7 pi / 4
constexpr float kAngleFull = std::bit_cast<float>(0x40C90FDBu);           // 0x82161148: 2 pi
constexpr float kChannelAzimuths[13] = {kAngleZero, kAngleThreeHalves, kAngleHalf, kAngleSevenQuarters, kAngleQuarter, kAngleFiveQuarters, kAngleThreeQuarters, kAngleSevenQuarters, kAngleQuarter, kAngleZero, kAngleFull, kAngleFiveQuarters, kAngleThreeQuarters};

// What Init sets up: the DVD packet when the game gives none, X3DAudio's speakers (SPEAKER_5POINT1) and the speed of
// sound (343.5, 0x82161930) the distance scale multiplies.
constexpr uint16_t kDefaultDvdPacketSectors = 64;
constexpr uint32_t kSpeakerMask = 0x3F;
constexpr float kSpeedOfSound = std::bit_cast<float>(0x43ABC000u);

// XAudio's start: the hardware threads it runs on (the second and third).
constexpr uint8_t kXAudioThreadUsage = 6;

// audioInitData's defaults: the distance curve's ends (0.01 at 0x82049DF0, 250 at 0x82161734), the speaker layout's
// angles (45, 135, 225 and 315 degrees: 0x82094294, 0x821616F0, 0x821616EC, 0x821616E8) and the sizes the game
// overrides.
constexpr float kInitDistanceMinimum = std::bit_cast<float>(0x3C23D70Au);
constexpr float kInitDistanceMaximum = std::bit_cast<float>(0x437A0000u);
constexpr float kInitFrontLeft = std::bit_cast<float>(0x42340000u);
constexpr float kInitFrontRight = std::bit_cast<float>(0x43070000u);
constexpr float kInitRearRight = std::bit_cast<float>(0x43610000u);
constexpr float kInitRearLeft = std::bit_cast<float>(0x439D8000u);
constexpr uint16_t kInitDvdPacketSectors = 80;
constexpr uint32_t kInitMaxChannels = 16;
constexpr uint32_t kInitSubmixStages = 3;
constexpr uint32_t kInitReverbVoiceFlags = 2;

// The debug display's text: where, in what colour and at what scale (0x82B9CD0C: x, colour, y, scale).
constexpr float kDebugTextX = std::bit_cast<float>(0x3F19999Au);  // 0.6
constexpr uint8_t kDebugTextColour[4] = {0xFF, 0xFF, 0xFF, 0xFF};
constexpr float kDebugTextY = std::bit_cast<float>(0x420C0000u);      // 35
constexpr float kDebugTextScale = std::bit_cast<float>(0x41C80000u);  // 25
constexpr uint32_t kDebugBytes = 1024;
constexpr uint32_t kVariableLineBytes = 512;
constexpr uint32_t kMessageBytes = 1024;

// The speaker configuration XAudio reports: the analog output in the low half, the digital one in the high half.
constexpr uint32_t kAnalogSurround = 1;
constexpr uint32_t kAnalogMono = 2;
constexpr uint32_t kAnalogStereoBypass = 3;
constexpr uint32_t kDigitalDolby = 0x10000;
constexpr uint32_t kDigitalWma = 0x20000;

// The cue list printout's header comes back every so many rows.
constexpr int32_t kTableRowsPerHeader = 50;

// The texts.
constexpr const char* kInfoTagText = "[AUDIO INFO] ";        // 0x820952F0
constexpr const char* kWarningTagText = "[AUDIO WARNING] ";  // 0x82095300
constexpr const char* kErrorTagText = "[AUDIO ERROR] ";      // 0x82095314
constexpr const char* kNewlineText = "\n";                   // 0x821185D4
constexpr const char* kPercentS = "%s";                      // 0x8212E204
// The severity names AudioSystemError puts after the tag, by level (0x82B9CCF8).
constexpr const char* kSeverityNames[] = {"SEV: Minor, ", "SEV: Normal, ", "SEV: Major, ", "SEV: Fatal, "};  // 0x820941C8, 0x820941B8, 0x820941A8, 0x82094198

constexpr const char* kNoSliderCueMessage = "AudioSystem_c::IsCueAttachedToSlider - Cound not find the cue with ID 0x%.x";  // 0x82094558
constexpr const char* kNoChannelCueMessage = "AudioSystem_c::GetSoundChannelNum - Cound not find the cue with ID 0x%.x";    // 0x820945A8
constexpr const char* kHandleWrapMessage = "AudioSystem_c::GetNextSoundHandle - Sound handle wrapped around.";                // 0x820946D8
constexpr const char* kOutOfMemoryMessage = "Out of memory.";                                                                  // 0x8209471C
constexpr const char* kRegisterFailedMessage = "AudioSystem_c::RegisterNotification: Failed to register notification %d! %x";      // 0x82094BA0
constexpr const char* kUnregisterFailedMessage = "AudioSystem_c::UnregisterNotification: Failed to unregister notification %d! %x";  // 0x82094BF0
constexpr const char* kUnknownCueMessage = "AudioSystem_c::ProcessCueNotification: received a notification (%d) for an unknown cue? (0x%08x)";  // 0x82094C40
constexpr const char* kUnknownStatusMessage = "AudioSystem_c::Tick: unknown system m_status!";                                    // 0x82095170
constexpr const char* kNoHandlerMessage = "AudioSystem_c::NotificationTick: need to write a notification handler for %d!";       // 0x82094E68
constexpr const char* kPoolFullMessage = "audioSystemNotificationCallback: %d is not enough notifications!";                     // 0x82094DB0
constexpr const char* kEarlyDestroyMessage = "audioSystemNotificationCallback - destroyed notification received early for %s (%d). ";  // 0x82094D58
constexpr const char* kEarlyDestroyUnknownMessage = "audioSystemNotificationCallback - destroyed notification received early for an unknown cue. ";  // 0x82094CF8
constexpr const char* kAuditionMessage = "If you've not just connected the XACT GUI for auditioning, be very afraid.\n";          // 0x82094CA8
constexpr const char* kCueStateMessage = "AudioSystem_c::ShutDownXACT: XACT Cue 0x%08x has state %d";                            // 0x82095134
constexpr const char* kXAudioInitMessage = "AudioSystem_c::InitXAudio - XAudioInitialise failed - Error code: %d";               // 0x82094B58
constexpr const char* kMasteringVoiceMessage = "AudioSystem_c::InitXAudio - XAudioGetMasteringVoice failed - Error code: %d";    // 0x82094B08
constexpr const char* kSetNoIndexMessage = "AudioSystem_c::GlobalVariableSetValue: couldn't get index of Global Variable \"%s\"";  // 0x820951A0
constexpr const char* kSetFailedMessage = "AudioSystem_c::GlobalVariableSetValue: could not set global _variable \"%s\" %x";      // 0x820951F8
constexpr const char* kGetNoIndexMessage = "AudioSystem_c::GlobalVariableGetValue: couldn't get index of Global Variable \"%s\"";  // 0x82095248
constexpr const char* kNoSettingsMessage = "AudioSystem_c::InitXACT - Initialising the audio, but the supplied XGS doesn't exist!";  // 0x82094F88
constexpr const char* kSettingsMemoryMessage = "AudioSystem_c::InitXACT - Could not allocate memory for the XGS! (size %d)";      // 0x82094FE0
constexpr const char* kSynchronousIoMessage = "Audio File Open and File Read functions not supplied, file IO will be synchronous.";  // 0x820950A8
constexpr const char* kCreateEngineMessage = "AudioSystem_c::InitXACT: XACTCreateEngine failed! %x!";                            // 0x8209502C
constexpr const char* kInitializeMessage = "AudioSystem_c::InitXACT: IXACTEngine::Initialize failed! %x!";                       // 0x82095064
constexpr const char* kReinitMessage = "AudioSystem_c::Init - Trying to re-initialise the audio engine.";                        // 0x82094EB8
constexpr const char* kNoInitDataMessage = "AudioSystem_c::Init - The pointer to the _initData structure cannot be NULL.";       // 0x82094EF8
constexpr const char* kNoGameTimeMessage = "No Game Time callback supplied, likely to just get silence!";                          // 0x82094F48
constexpr const char* kVariableFormat = "%s:    %.2f\n";                                                                         // 0x82094530
constexpr const char* kAnalogSurroundText = "Analog Surround";                                                                   // 0x82094E24
constexpr const char* kAnalogMonoText = "Analog Mono";                                                                           // 0x82094E34
constexpr const char* kAnalogStereoBypassText = "Analog Stereo Bypass";                                                          // 0x82094E40
constexpr const char* kAnalogUnknownText = "Analog Unknown";                                                                     // 0x82094E58
constexpr const char* kDolbyDigitalText = "Dolby Digital";                                                                       // 0x82094DF4
constexpr const char* kDigitalWmaProText = "Digital Wma Pro";                                                                    // 0x82094E04
constexpr const char* kDigitalUnknownText = "Digital Unknown";                                                                   // 0x82094E14
constexpr const char* kNoCueMessage = "AudioSystem_c::GetCueInfo - Could not find the cue with ID 0x%.x";                         // 0x82094690
constexpr const char* kNoMissingSoundMessage = "AudioSystem_c::GetCueInfo - Cound not find the defined missing sound ID 0x%.x";   // 0x82094640
constexpr const char* kNoCueErrorMessage = "AudioSystem_c::GetCueInfo - Cound not find the cue with ID 0x%.x";                    // 0x820945F8
constexpr const char* kResourcesFormat = "Current Audio Resources: %d wavebanks, %d soundbanks, %d cues, %d workspaces\n";        // 0x820944E0
constexpr const char* kWorkspaceFormat = "Workspace 0x%08x: %d cue instances, %d submix voices, %d clusters, %d sound sources, %d listeners%s\n";  // 0x82094478
constexpr const char* kNoText = "";                                                                                              // 0x820A0E08
constexpr const char* kPausedText = ", (paused)";                                                                                // 0x8209446C
constexpr const char* kTitleFormat = "<STRONG>Audio System</STRONG>\n";                                                         // 0x82094A5C
constexpr const char* kSystemVolumeFormat = "System Volume: %.2f (%.2fdB)\n";                                                   // 0x82094A3C
constexpr const char* kSystemDistanceFormat = "System Distance Scalar: %.2f\n";                                                 // 0x82094A1C
constexpr const char* kWorkspaceIdFormat = "<STRONG>Workspace ID: %d<STRONG>\n";                                                // 0x8209497C
constexpr const char* kWorkspaceVolumeFormat = "Workspace Volume: %.2f (%.2fdB)\n";                                             // 0x820949A0
constexpr const char* kWorkspaceDistanceFormat = "Workspace Distance Scalar: %.2f\n";                                           // 0x820949C4
constexpr const char* kWorkspaceCuesFormat = "Number of Cues Currently Playing in Workspace: %d\n";                              // 0x820949E8
constexpr float kMutedVolume = 0.0f;                                                                                             // 0x820941D8
constexpr const char* kCuesPlayedFormat = "Number of cues played so far: %d\n";                                                 // 0x82094958
constexpr const char* kTableOpen = "<TABLE width=\"100%%\">";                                                                    // 0x82094940
constexpr const char* kTableClose = "</TABLE>\n";                                                                                // 0x8209472C
constexpr const char* kRowOpen = "<TR>";                                                                                         // 0x82094738
constexpr const char* kRowClose = "</TR>";                                                                                       // 0x82094844
constexpr const char* kHeaderIndex = "<TD align=\"center\"><STRONG>Idx</STRONG></TD>";                                          // 0x82094740
constexpr const char* kHeaderName = "<TD><STRONG>Cue Name</STRONG></TD>";                                                       // 0x8209478C
constexpr const char* kHeaderId = "<TD align=\"center\"><STRONG>Cue Id</STRONG></TD>";                                          // 0x820947B0
constexpr const char* kHeaderMinDistance = "<TD align=\"center\"><STRONG>Min Distance</STRONG></TD>";                           // 0x820948D0
constexpr const char* kHeaderMaxDistance = "<TD align=\"center\"><STRONG>Max Distance</STRONG></TD>";                           // 0x82094908
constexpr const char* kHeaderSliders = "<TD align=\"center\"><STRONG>Sliders</STRONG></TD>";                                    // 0x820947E0
constexpr const char* kHeaderFlags = "<TD align=\"center\"><STRONG>Flags</STRONG></TD>";                                        // 0x82094814
constexpr const char* kCellIndex = "<TD align=\"centre\">%d</TD>";                                                               // 0x82094770
constexpr const char* kCellName = "<TD>%s</TD>";                                                                                 // 0x8209484C
constexpr const char* kCellId = "<TD align=\"center\">0x%08x</TD>";                                                              // 0x82094858
constexpr const char* kCellFloat = "<TD align=\"center\">%.2f</TD>";                                                             // 0x82094878
constexpr const char* kCellOpen = "<TD align=\"center\">";                                                                       // 0x82094898
constexpr const char* kCellClose = "</TD>";                                                                                      // 0x820948AC
constexpr const char* kCellNumber = "<TD align=\"center\">%d</TD>";                                                              // 0x820948B4
constexpr const char* kSourceVoicesFormat = "Active Voices - Source: %d (%d XMA, %d PCM)\n";                                   // 0x8209443C
constexpr const char* kMaxSourceVoicesFormat = "Max Active Voices - Source: %d (%d XMA, %d PCM)\n";                            // 0x82094408
constexpr const char* kSubmixVoicesFormat = "Active Voices - Submix: %d\n";                                                    // 0x820943EC
constexpr const char* kMaxSubmixVoicesFormat = "Max Active Voices - Submix: %d\n";                                             // 0x820943CC
constexpr const char* kTotalVoicesFormat = "Active Voices - TOTAL: %d\n";                                                      // 0x820943B0
constexpr const char* kMaxTotalVoicesFormat = "Max Active Voices - TOTAL: %d\n";                                               // 0x82094390
constexpr const char* kXmaSamplesFormat = "%d XMA samples ready, %d used\n";                                                   // 0x82094370
constexpr const char* kMaxXmaSamplesFormat = "Max %d XMA samples ready, %d used\n";                                            // 0x8209434C
constexpr const char* kFramesFormat = "%d frames processed (in %d ticks, %d ticks/sec)\n";                                     // 0x82094318
constexpr const char* kMinFramesFormat = "Min %d frames processed (in max %d ticks\n";                                         // 0x820942EC
constexpr const char* kTicksFormat = "Num Ticks MIN: %d, AVE: %d, MAX: %d\n";                                                  // 0x820942C4
constexpr const char* kMaxTicksFormat = "Max Num Ticks MIN: %d, AVE: %d, MAX: %d\n";                                           // 0x82094298

// fwaudio's debug switches (the bytes 0x82C11164 to 0x82C11174): the XEX leaves each at zero and nothing writes them.
constexpr bool kDebugSwitchOff = false;

AudioSystem_c* System() {
  return AudioSystemGlobal();
}

// The pointer AudioSystem_c::Instance keeps (0x82C11160).
AudioSystem_c*& InstanceSlot() {
  static AudioSystem_c* system = nullptr;
  return system;
}

bool CueListLoaded() {
  return System()->status == kStatusRunning;
}

// The node of a key in a cue map, null at the end.
template <typename Map>
typename Map::Node* FindNode(Map* map, typename Map::Key key) {
  msstd::msMapIterator_s<Map> found;
  std__Tree_uint_uint__find(&found, map, &key);
  return found.node == map->head.get() ? nullptr : found.node;
}

// The token of the cue list node an iterator reaches, -1 at the end.
uint32_t CueIdAt(const audioCueInfoIterator_s& it) {
  return it.node == it.container->head.get() ? kNone : it.node->key;
}

// The frame callback's frame, nothing without a callback.
bool ReadFrame(const AudioSystem_c* self, audioGameTime_s* time) {
  if (!self->gameTimeCallback) {
    return false;
  }
  self->gameTimeCallback(time);
  return true;
}

// The cue list emptied of the infos `match` picks, each destroyed (AudioCueInfo_c's destructor, then fwaudio's delete)
// and erased (std::_Tree::erase, the folded copy of audiopathmanager.cpp on the shared code).
template <typename Match>
void DestroyCueInfos(Match match) {
  audioCueInfoIterator_s it = {System()->cueInfos, System()->cueInfos->head->left};
  while (it.node != System()->cueInfos->head.get()) {
    AudioCueInfo_c* info = it.node->value;
    if (!match(info)) {
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
      continue;
    }
    if (info != nullptr) {
      AudioCueInfo_c__dtor(info);
      AudioSpecialEffect_c__operator_delete(info);
    }
    it.node = msstd::tree::EraseNode(System()->cueInfos.get(), it.node);
  }
}

// One of the system's maps freed (std::_Tree::_Tidy, the folded copy of audiopathmanager.cpp on the shared code, then
// the game's operator delete) and its pointer cleared.
template <typename Map>
void FreeMap(Ptr<Map>& field) {
  if (Map* map = field) {
    msstd::tree::Destroy(map);
    Free(map);
  }
  field = nullptr;
}

// One of the system's maps made (the game's operator new and the map's _Init), an out of memory report when it was not.
template <typename Map>
void MakeMap(AudioSystem_c* self, Ptr<Map>& field) {
  Map* map = static_cast<Map*>(Allocate(sizeof(Map)));
  if (map != nullptr) {
    std__Tree__Tmap_traits_int_AudioPathManager_c_NodeInfo_map__Init(map);
  }
  field = map;
  if (map == nullptr) {
    AudioSystem_c__OutOfMemory(self, 0);
  }
}

// A callback word of the init data that fwaudio_init_types.h does not type as a function yet. audioInitData's
// constructor clears each of them and the game sets none, so it is copied as null; a word cannot be a host function.
template <typename P>
Fn<P> UntypedCallback(uint32_t word) {
  (void)word;
  return nullptr;
}

// The notification queue's pool (0x82C07160) and the index the next search starts from (0x82C0715C).
AudioNotificationEntry_s* NotificationPool() {
  static AudioNotificationEntry_s* const pool = NewArray<AudioNotificationEntry_s>(kNotificationPoolEntries);
  return pool;
}

uint32_t& NotificationNext() {
  static uint32_t next = 0;
  return next;
}

// The queue's entry of a link (the link is its first field).
AudioNotificationEntry_s* EntryOf(linkedlist::linkedlist* link) {
  return reinterpret_cast<AudioNotificationEntry_s*>(link);
}

void LockNotifications(AudioSystem_c* self) {
  self->notificationLock->lock();
}

void UnlockNotifications(AudioSystem_c* self) {
  self->notificationLock->unlock();
}

// A queued notification handed on, as the original passes it.
void ProcessQueued(AudioSystem_c* self, AudioNotificationEntry_s* entry) {
  AudioSystem_c__ProcessCueNotification(self, &entry->notification);
}

// An entry given back to the pool, under the queue's lock.
void ReleaseEntry(AudioSystem_c* self, AudioNotificationEntry_s* entry) {
  LockNotifications(self);
  entry->inUse = 0;
  UnlockNotifications(self);
}

// RegisterNotification and UnregisterNotification: the engine asked for the type's notifications for every cue, or to
// stop; a warning when it refuses.
void Notification(AudioSystem_c* self, cue::NotificationType type, bool wanted) {
  if (self->engine == nullptr) {
    return;
  }
  cue::Engine& engine = *self->engine;
  const cue::Result result = wanted ? engine.RegisterNotification(type) : engine.UnregisterNotification(type);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(System(), wanted ? kRegisterFailedMessage : kUnregisterFailedMessage, static_cast<int32_t>(type), static_cast<int32_t>(result));
  }
}

// The cue info made for the cue list entered under its token; an out of memory report when it was not made.
void EnterCueInfo(AudioSystem_c* self, AudioCueInfo_c* info) {
  if (info == nullptr) {
    AudioSystem_c__OutOfMemory(self, 0);
    return;
  }
  *msstd::tree::Index(self->cueInfos.get(), info->token) = info;
}

// XAudio's handle of a file, as XACT hands it to its file callbacks.
uint32_t FileHandle(const void* file) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(file));
}

// The mastering voice's effect chain made on the master bus, as XAudioInitialize did from its init. A status.
int32_t MakeMasterEffects(const AudioEffectChain_s* chain) {
  const platform::audio::BusId master = platform::audio::MasterBus();
  std::vector<std::shared_ptr<platform::audio::BusEffect>> effects;
  for (uint32_t index = 0; index < chain->count; ++index) {
    std::shared_ptr<platform::audio::BusEffect> effect;
    const int32_t status = platform::audio::CreateBusEffect(master, chain->inits[index], &effect);
    if (status < 0) {
      return status;
    }
    if (!effect) {
      return platform::audio::kEffectFailed;
    }
    effects.push_back(std::move(effect));
  }
  platform::audio::SetBusEffects(master, std::move(effects));
  return platform::audio::kEffectOk;
}

// The global variable map's value for name, made when missing (std::map::operator[] on a std::string key made for it
// and freed afterwards); use(slot) runs on it.
template <typename Use>
void WithVariableSlot(AudioSystem_c* self, const char* name, Use use) {
  msstd::msString_s key;
  msstd::std__basic_string_char__basic_string(&key, name);
  use(std__map_string_float__operator_index(self->globalVariables, &key));
  msstd::std__basic_string_char___Tidy(&key, true, 0);
}

// The message tags (0x82C111A8, 0x82C111C4, 0x82C111E0), std::strings their dynamic initializers make.
msstd::msString_s& InfoTag() {
  static msstd::msString_s tag{};
  return tag;
}

msstd::msString_s& WarningTag() {
  static msstd::msString_s tag{};
  return tag;
}

msstd::msString_s& ErrorTag() {
  static msstd::msString_s tag{};
  return tag;
}

// The guest made the tags at start up; natively their initializers run before the first message that is tagged.
void MakeTags() {
  static const bool made = [] {
    dynamic_initializer_for_MessageInfoTag();
    dynamic_initializer_for_MessageWarningTag();
    dynamic_initializer_for_MessageErrorTag();
    return true;
  }();
  (void)made;
}

void Tidy(msstd::msString_s* string) {
  msstd::std__basic_string_char___Tidy(string, true, 0);
}

// The message in format formatted with the arguments into a 1 KB buffer (cut there) and handed to callback as "%s".
void SendFormatted(AudioMessageFunc callback, const msstd::msString_s* format, va_list args) {
  char buffer[kMessageBytes];
  if (std::vsnprintf(buffer, kMessageBytes, msstd::StringData(format), args) < 0) {
    buffer[kMessageBytes - 1] = 0;
  }
  callback(kPercentS, buffer);
}

// The format with a new line after it, and the tag (and severity name) before it when the system tags its messages,
// made into message.
void BuildMessage(AudioSystem_c* self, msstd::msString_s* message, const char* format, const msstd::msString_s* tag, const char* severity) {
  msstd::std__basic_string_char___Tidy(message, false, 0);
  if (self->tagMessages != 0) {
    msstd::msString_s tagged;
    msstd::msString_s formatted;
    msstd::msString_s line;
    const msstd::msString_s* front = tag;
    if (severity != nullptr) {
      msstd::std__operator_plus_char(&tagged, tag, severity);
      front = &tagged;
    }
    msstd::std__operator_plus_char(&formatted, front, format);
    msstd::std__operator_plus_char(&line, &formatted, kNewlineText);
    msstd::std__basic_string_char__assign_basic_string_uint_uint(message, &line, 0, msstd::kNpos);
    Tidy(&line);
    Tidy(&formatted);
    if (severity != nullptr) {
      Tidy(&tagged);
    }
    return;
  }
  msstd::msString_s text;
  msstd::msString_s line;
  msstd::std__basic_string_char__basic_string(&text, format);
  msstd::std__operator_plus_char(&line, &text, kNewlineText);
  msstd::std__basic_string_char__assign_basic_string_uint_uint(message, &line, 0, msstd::kNpos);
  Tidy(&line);
  Tidy(&text);
}

// AudioSystem_c::PrintInfo, PrintWarning and PrintError, which differ only in their tag: nothing without the game's
// message callback.
void PrintTagged(AudioSystem_c* self, const char* format, msstd::msString_s& (*tag)(), va_list args) {
  if (!self->messageCallback) {
    return;
  }
  if (self->tagMessages != 0) {
    MakeTags();
  }
  msstd::msString_s message;
  BuildMessage(self, &message, format, &tag(), nullptr);
  SendFormatted(self->messageCallback, &message, args);
  Tidy(&message);
}

// The audio system's text callback handed a line, when there is one.
void ShowText(AudioSystem_c* self, AudioSystemTextLine_s* line) {
  if (AudioSystemTextFunc show = self->showText) {
    show(line);
  }
}

// A white line of a debug display, at whatever place the original's frame held (natively zero).
AudioSystemTextLine_s WhiteLine() {
  AudioSystemTextLine_s line{};
  line.colour[3] = 0xFF;
  line.colour[1] = 0xFF;
  line.colour[2] = 0xFF;
  line.colour[0] = 0xFF;
  return line;
}

// Every workspace of the workspace manager's map, in order.
template <typename Visit>
void ForEachWorkspace(Visit visit) {
  audioWorkspaceMap_s* map = &AudioWorkspaceManager_c__Instance()->workspaces;
  msstd::msMapIterator_s<audioWorkspaceMap_s> it = {map, map->head->left};
  while (it.node != map->head.get()) {
    visit(it.node->value.get());
    std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
  }
}

// A number a %d of the performance display prints: the low word, signed.
int32_t DisplayNumber(uint64_t value) {
  return static_cast<int32_t>(static_cast<uint32_t>(value));
}

// The most of each voice counter seen so far (0x82C1122C) and the extremes of the driver's performance (0x82C111FC).
platform::audio::VoiceCounters& VoiceMaxima() {
  static platform::audio::VoiceCounters maxima;
  return maxima;
}

platform::audio::DriverPerformance& PerformanceExtremes() {
  static platform::audio::DriverPerformance extremes;
  return extremes;
}

// The most of a counter kept: replaced unless the most so far is above it.
void KeepMost(int32_t& most, int32_t value) {
  most = std::max(value, most);
}

void KeepMost(uint64_t& most, uint64_t value) {
  most = std::max(value, most);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The accessors and debug switches the other groups read (native only)

AudioGameObjectFunc AudioSystem_c__GameObjectCallback(const AudioSystem_c* self) {
  return self->gameObjectCallback;
}

AudioReverbTypeFunc AudioSystem_c__ReverbTypeCallback(const AudioSystem_c* self) {
  return self->reverbTypeCallback;
}

AudioMultiListenerFunc AudioSystem_c__MultiListenerCallback(const AudioSystem_c* self) {
  return self->multiListenerCallback;
}

AudioOcclusionFunc AudioSystem_c__OcclusionCallback(const AudioSystem_c* self) {
  return self->occlusionCallback;
}

AudioSecondaryEffectsFunc AudioSystem_c__SecondaryEffectsCallback(const AudioSystem_c* self) {
  return self->secondaryEffectsCallback;
}

// The game's debug label and shape callbacks (+0x174, +0x17C) handed a draw record; nothing when the game set none.
void AudioSystem_c__DrawDebugText(AudioSystem_c* self, audioPathDebugDraw_s* draw) {
  if (AudioDebugDrawFunc callback = self->debugTextCallback) {
    callback(draw);
  }
}

void AudioSystem_c__DrawDebugShape(AudioSystem_c* self, audioPathDebugDraw_s* draw) {
  if (AudioDebugDrawFunc callback = self->debugShapeCallback) {
    callback(draw);
  }
}

bool AudioDebugShow3DInfo() {  // 0x82C11164
  return kDebugSwitchOff;
}

bool AudioDebugShow3DSpheres() {  // 0x82C11165
  return kDebugSwitchOff;
}

bool AudioDebugShowPaths() {  // 0x82C11167
  return kDebugSwitchOff;
}

bool AudioDebugShowSourceCounts() {  // 0x82C11168
  return kDebugSwitchOff;
}

bool AudioDebugShowSubmixCounts() {  // 0x82C11169
  return kDebugSwitchOff;
}

bool AudioDebugShowReverbInfo() {  // 0x82C1116B
  return kDebugSwitchOff;
}

bool AudioDebugShowCueInfo() {  // 0x82C1116C
  return kDebugSwitchOff;
}

bool AudioDebugShowSourceInfo() {  // 0x82C1116D
  return kDebugSwitchOff;
}

bool AudioDebugShowMarkerInfo() {  // 0x82C1116E
  return kDebugSwitchOff;
}

bool AudioDebugShowSubmixInfo() {  // 0x82C1116F
  return kDebugSwitchOff;
}

// Also GetCueInfo's switch for its warning about a missing cue.
bool AudioDebugShowTransferInfo() {  // 0x82C11170
  return kDebugSwitchOff;
}

bool AudioDebugShowOcclusionInfo() {  // 0x82C11172
  return kDebugSwitchOff;
}

// Also the switch that stops AudioSystem_c::Tick.
bool AudioDebugSoundsDisabled() {  // 0x82C11173
  return kDebugSwitchOff;
}

bool AudioDebugShowSpecialEffectInfo() {  // 0x82C11174
  return kDebugSwitchOff;
}

// ---------------------------------------------------------------------------------------------------------------------
// AudioSystem_c

// AudioSystem_i's scalar deleting destructor(self, flags): given back through the game's operator delete when flags
// has bit 0. Returns self.
AudioSystem_c* AudioSystem_i__scalar_deleting_dtor(AudioSystem_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A4A340, AudioSystem_i__scalar_deleting_dtor);

// AudioSystem_c::GetCueToken(self, cue): the token of the sound a cue plays, -1 when it has no workspace or source.
uint32_t AudioSystem_c__GetCueToken(AudioSystem_c* self, uint32_t cue) {
  const int32_t workspace = AudioSystem_c__GetWorkspaceOwningCue(self, cue);
  if (workspace == kNoWorkspaceId) {
    return kNone;
  }
  const int32_t source = AudioSoundSourceManager_c__FindSoundSourceForSound(AudioSoundSourceManager_c__GetManager(static_cast<uint32_t>(workspace)), cue);
  if (source == kNoSource) {
    return kNone;
  }
  return AudioSoundSourceManager_c__GetSoundID(AudioSoundSourceManager_c__GetManager(static_cast<uint32_t>(workspace)), source, cue);
}
DETIP_NATIVE(sub_82A4A3C8, AudioSystem_c__GetCueToken);

// AudioSystem_c::GetFrameNumber(self): the game's frame number from the frame callback, 0 without one.
uint32_t AudioSystem_c__GetFrameNumber(AudioSystem_c* self) {
  audioGameTime_s time{};
  return ReadFrame(self, &time) ? time.frame : 0;
}
DETIP_NATIVE(sub_82A4A430, AudioSystem_c__GetFrameNumber);

// AudioSystem_c::GetFrameTimeInSecs(self): the frame's seconds from the frame callback, 0 without one.
float AudioSystem_c__GetFrameTimeInSecs(AudioSystem_c* self) {
  audioGameTime_s time{};
  return ReadFrame(self, &time) ? time.seconds : 0.0f;
}
DETIP_NATIVE(sub_82A4A470, AudioSystem_c__GetFrameTimeInSecs);

// AudioSystem_c::GetFrameTimeInFrames(self): the frame's length in frames from the frame callback, 0 without one.
float AudioSystem_c__GetFrameTimeInFrames(AudioSystem_c* self) {
  audioGameTime_s time{};
  return ReadFrame(self, &time) ? time.rate : 0.0f;
}
DETIP_NATIVE(sub_82A4A4B0, AudioSystem_c__GetFrameTimeInFrames);

// audioInitData::audioInitData(self): the defaults the game's init data starts from: no callbacks, the speaker layout
// angles 45, 135, 225 and 315 degrees, a distance curve from 0.01 to 250, and sizes and switches the game overrides.
// Returns self.
audioInitData_s* audioInitData__audioInitData(audioInitData_s* self) {
  for (float& speaker : self->speakerFloats) {
    speaker = 0.0f;
  }
  self->distanceScale = 1.0f;
  self->distanceCurveMinimum = kInitDistanceMinimum;
  self->distanceCurveMaximum = kInitDistanceMaximum;
  self->alloc = nullptr;
  self->wavebankTimeOut = 0.0f;
  self->free = nullptr;
  self->maxCueDeferTime = 0.0f;
  self->allocAligned = nullptr;
  self->dspSettings[0] = 0.0f;
  self->freeAligned = nullptr;
  self->fileOpen = nullptr;
  self->fileRead = nullptr;
  self->fileClose = nullptr;
  self->fileTick = nullptr;
  self->xactReadFile = nullptr;
  self->xactOverlappedResult = nullptr;
  self->dspSettings[1] = kInitFrontLeft;
  self->dspSettings[2] = kInitFrontRight;
  self->dspSettings[3] = kInitRearRight;
  self->dvdPacketSizeSectors = kInitDvdPacketSectors;
  self->dspSettings[4] = kInitRearLeft;
  self->xaudioMaxChannels = kInitMaxChannels;
  self->submixStages = kInitSubmixStages;
  self->reverbVoiceFlags = kInitReverbVoiceFlags;
  self->submixVoice3DConnectionModel = kNone;
  self->xaudioEffects = 0;
  self->submixVoiceCount = 0;
  self->loudnessThreshold = -1;
  self->debugLevel = kNone;
  self->listenerCallback = nullptr;
  self->callback60 = 0;
  self->callback64 = 0;
  self->callback68 = 0;
  self->callback6C = 0;
  self->gameTimeCallback = nullptr;
  self->callback74 = 0;
  self->loudnessCallback = nullptr;
  self->callback7C = 0;
  self->callback80 = 0;
  self->callback84 = 0;
  self->callback88 = 0;
  self->cullByDistance = 1;
  self->useDistanceSlider = 0;
  self->flag9C = 1;
  self->useDoppler = 0;
  self->useReverb = 1;
  self->flag9F = 1;
  self->loadWavebanksOnRequest = 0;
  self->wavebankMemoryLimit = 0;
  self->flagAC = 0;
  self->settingB0 = 0;
  self->settingB4 = 0;
  self->settingB8 = 0;
  self->fallbackCue = 0;
  self->maxCuesToPreparePerFrame = 0;
  self->flagDC = 0;
  self->gameObjectCallback = nullptr;
  return self;
}
DETIP_NATIVE(sub_82A4A690, audioInitData__audioInitData);

// audioSystemReadComplete(file, bytes, request): the game's read done; the bytes read stored in XACT's request.
void audioSystemReadComplete(uint32_t file, uint32_t bytes, void* request) {
  (void)file;
  static_cast<AudioXactOverlapped_s*>(request)->transferred = bytes;
}
DETIP_NATIVE(sub_82A4A7F0, audioSystemReadComplete);

// AudioSystem_c::GetFirstCueID(self): the token of the first cue of the list, -1 before the list is loaded or when it
// is empty.
uint32_t AudioSystem_c__GetFirstCueID(AudioSystem_c* self) {
  if (!CueListLoaded()) {
    return kNone;
  }
  audioCueInfoMap_s* map = self->cueInfos;
  const audioCueInfoMap_s::Node* first = map->head->left;
  if (first == map->head.get()) {
    return kNone;
  }
  return first->key;
}
DETIP_NATIVE(sub_82A4B3D0, AudioSystem_c__GetFirstCueID);

// AudioSystem_c::GetRandomCueID(self): the token of a cue picked at random from the list (the end, -1, among the picks),
// -1 before it is loaded.
uint32_t AudioSystem_c__GetRandomCueID(AudioSystem_c* self) {
  if (!CueListLoaded()) {
    return kNone;
  }
  const int32_t steps = maths::mathRandInRange(0, static_cast<int32_t>(self->cueInfos->size));
  audioCueInfoIterator_s it = {self->cueInfos, self->cueInfos->head->left};
  std__Advance__Tree_uint_AudioCueInfo_cPtr_const_iterator_int(&it, steps);
  return CueIdAt(it);
}
DETIP_NATIVE(sub_82A4B428, AudioSystem_c__GetRandomCueID);

// AudioSystem_c::GetCue(self, token): the AudioCueInfo_c of the token, null for none. It reads the cue list of the
// audio system every part of fwaudio reaches, not of self.
AudioCueInfo_c* AudioSystem_c__GetCue(AudioSystem_c* self, uint32_t token) {
  (void)self;
  audioCueInfoMap_s* map = System()->cueInfos;
  if (map == nullptr) {
    return nullptr;
  }
  const audioCueInfoMap_s::Node* node = FindNode(map, token);
  return node != nullptr ? node->value.get() : nullptr;
}
DETIP_NATIVE(sub_82A4B7E8, AudioSystem_c__GetCue);

// AudioSystem_c::GetCueInstanceByXACTCue(self, cue): the AudioCueInstance_c playing an engine cue, null for none.
AudioCueInstance_c* AudioSystem_c__GetCueInstanceByXACTCue(AudioSystem_c* self, cue::CueId cue) {
  const audioCueInstanceMap_s::Node* node = FindNode(self->cueInstances.get(), cue);
  return node != nullptr ? node->value.get() : nullptr;
}
DETIP_NATIVE(sub_82A4B888, AudioSystem_c__GetCueInstanceByXACTCue);

// AudioSystem_c::ClearAllAudioEvents(self): every queued audio event given back through the game's operator delete and
// erased.
void AudioSystem_c__ClearAllAudioEvents(AudioSystem_c* self) {
  audioEventVector_s* events = &self->events;
  msstd::msVectorIterator_s<audioEventVector_s> it = {events, events->first};
  while (it.element != events->last.get()) {
    Free(it.element->get());
    std__vector_AudioSoundSourceManager_c_ListenerInfoPtr__erase(&it, events, it);
  }
}
DETIP_NATIVE(sub_82A4B920, AudioSystem_c__ClearAllAudioEvents);

// AudioSystem_c::GetNextCueID(self, token): the token of the cue after the given one in the list, -1 at the end, for
// an unknown token, or before the list is loaded.
uint32_t AudioSystem_c__GetNextCueID(AudioSystem_c* self, uint32_t token) {
  if (!CueListLoaded()) {
    return kNone;
  }
  audioCueInfoIterator_s it;
  std__Tree_uint_uint__find(&it, self->cueInfos.get(), &token);
  if (it.node == self->cueInfos->head.get()) {
    return kNone;
  }
  std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
  return CueIdAt(it);
}
DETIP_NATIVE(sub_82A4B9E0, AudioSystem_c__GetNextCueID);

// AudioSystem_c::CuesAreFromSameFamily(self, a, b): whether both cues exist and come from the same sound bank under
// the same engine name.
bool AudioSystem_c__CuesAreFromSameFamily(AudioSystem_c* self, uint32_t a, uint32_t b) {
  const AudioCueInfo_c* first = AudioSystem_c__GetCue(self, a);
  const AudioCueInfo_c* second = AudioSystem_c__GetCue(self, b);
  if (first == nullptr || second == nullptr) {
    return false;
  }
  if (static_cast<int32_t>(first->bankId) != static_cast<int32_t>(second->bankId)) {
    return false;
  }
  return msstd::std__basic_string_char__compare(&first->markerName, 0, first->markerName.size, msstd::StringData(&second->markerName), second->markerName.size) == 0;
}
DETIP_NATIVE(sub_82A4BC68, AudioSystem_c__CuesAreFromSameFamily);

// AudioSystem_c::GetWorkspaceOwningCue(self, cue): the workspace a sound handle plays in, -1 for none.
int32_t AudioSystem_c__GetWorkspaceOwningCue(AudioSystem_c* self, uint32_t cue) {
  audioCueWorkspaceMap_s* map = self->cueWorkspaces;
  if (map == nullptr) {
    return kNoWorkspaceId;
  }
  const audioCueWorkspaceMap_s::Node* node = FindNode(map, cue);
  return node != nullptr ? node->value : kNoWorkspaceId;
}
DETIP_NATIVE(sub_82A4BD08, AudioSystem_c__GetWorkspaceOwningCue);

// AudioSystem_c::UnRegisterCue(self, handle): the sound handle's workspace entry erased. Retail quirk: the found
// iterator is erased unchecked, so an unknown handle erases the end (the invalid iterator error, which stops the
// program natively).
void AudioSystem_c__UnRegisterCue(AudioSystem_c* self, uint32_t handle) {
  audioCueWorkspaceMap_s* map = self->cueWorkspaces;
  msstd::msMapIterator_s<audioCueWorkspaceMap_s> found;
  std__Tree_uint_uint__find(&found, map, &handle);
  msstd::tree::EraseNode(map, found.node);
}
DETIP_NATIVE(sub_82A4C468, AudioSystem_c__UnRegisterCue);

// AudioSystem_c::UnregisterXactCue(self, cue): the engine cue's instance entry erased (the same quirk for an unknown
// cue).
void AudioSystem_c__UnregisterXactCue(AudioSystem_c* self, cue::CueId cue) {
  audioCueInstanceMap_s* map = self->cueInstances;
  msstd::msMapIterator_s<audioCueInstanceMap_s> found;
  std__Tree_uint_uint__find(&found, map, &cue);
  msstd::tree::EraseNode(map, found.node);
}
DETIP_NATIVE(sub_82A4C4B8, AudioSystem_c__UnregisterXactCue);

// AudioSystem_c::IsCueAttachedToSlider(self, token, slider): whether the cue uses the variable of the slider's hash,
// false (with a warning) for an unknown cue.
bool AudioSystem_c__IsCueAttachedToSlider(AudioSystem_c* self, uint32_t token, uint32_t slider) {
  const audioCueInfoMap_s::Node* node = FindNode(self->cueInfos.get(), token);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self, kWarningLevel, kNoSliderCueMessage, token);
    return false;
  }
  return AudioCueInfo_c__IsSliderPresent(node->value, slider);
}
DETIP_NATIVE(sub_82A4CD90, AudioSystem_c__IsCueAttachedToSlider);

// AudioSystem_c::GetSoundChannelNum(self, token): the channels of the cue's sound. Retail quirk: for an unknown cue it
// warns and then reads the count through a null info (guest address 0xA0); natively that reads as 0.
int32_t AudioSystem_c__GetSoundChannelNum(AudioSystem_c* self, uint32_t token) {
  const audioCueInfoMap_s::Node* node = FindNode(self->cueInfos.get(), token);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self, kWarningLevel, kNoChannelCueMessage, token);
    return 0;
  }
  return node->value->channels;
}
DETIP_NATIVE(sub_82A4CE40, AudioSystem_c__GetSoundChannelNum);

// AudioSystem_c::GetNextSoundHandle(self): the next sound handle, an error when the handles wrap.
uint32_t AudioSystem_c__GetNextSoundHandle(AudioSystem_c* self) {
  const uint32_t handle = self->nextSoundHandle;
  self->nextSoundHandle = handle + 1;
  if (handle + 1 == 0) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kHandleWrapMessage);
  }
  return handle;
}
DETIP_NATIVE(sub_82A4D030, AudioSystem_c__GetNextSoundHandle);

// AudioSystem_c::OutOfMemory(self, message): the game's out of memory callback, then an error with the message. The
// guest's second argument is a message text (none for "Out of memory."); every caller passes none, and a number cannot
// be a text natively, so the callback is told none and the error is "Out of memory.".
void AudioSystem_c__OutOfMemory(AudioSystem_c* self, uint32_t size) {
  (void)size;
  if (AudioOutOfMemoryFunc callback = self->outOfMemoryCallback) {
    callback(self, nullptr);
  }
  AudioSystem_c__AudioSystemError(self, kErrorLevel, kOutOfMemoryMessage);
}
DETIP_NATIVE(sub_82A4D078, AudioSystem_c__OutOfMemory);

// AudioSystem_c::SetDebugLevel(self, level), vtable slot 0x4C: the debug level, after the sound sources' do nothing
// call.
void AudioSystem_c__SetDebugLevel(AudioSystem_c* self, int32_t level) {
  AudioSoundSourceMulti_c__Nothing();
  self->debugLevel = level;
}
DETIP_NATIVE(sub_82A4DC30, AudioSystem_c__SetDebugLevel);

// AudioSystem_c::GetGlobalDistanceScalar(self), vtable slot 0x20.
float AudioSystem_c__GetGlobalDistanceScalar(AudioSystem_c* self) {
  return self->distanceScalar;
}
DETIP_NATIVE(sub_82A4DC70, AudioSystem_c__GetGlobalDistanceScalar);

// AudioSystem_c::SetGlobalDistanceScalar(self, scalar), vtable slot 0x1C.
void AudioSystem_c__SetGlobalDistanceScalar(AudioSystem_c* self, float scalar) {
  self->distanceScalar = scalar;
}
DETIP_NATIVE(sub_82A4DC78, AudioSystem_c__SetGlobalDistanceScalar);

// AudioSystem_c::SetGlobalWorkspace(self, workspace), vtable slot 0x2C.
void AudioSystem_c__SetGlobalWorkspace(AudioSystem_c* self, int32_t workspace) {
  self->globalWorkspace = workspace;
}
DETIP_NATIVE(sub_82A4DC80, AudioSystem_c__SetGlobalWorkspace);

// AudioSystem_c::GetGlobalWorkspace(self), vtable slot 0x30.
int32_t AudioSystem_c__GetGlobalWorkspace(AudioSystem_c* self) {
  return self->globalWorkspace;
}
DETIP_NATIVE(sub_82A4DC88, AudioSystem_c__GetGlobalWorkspace);

// AudioSystem_c::SetErrorSeverityAssertLevel(self, level), vtable slot 0x50.
void AudioSystem_c__SetErrorSeverityAssertLevel(AudioSystem_c* self, uint32_t level) {
  self->assertLevel = level;
}
DETIP_NATIVE(sub_82A4DC90, AudioSystem_c__SetErrorSeverityAssertLevel);

// AudioSystem_c::Instance(): the audio system, made with the game's operator new on first use (null when that fails).
AudioSystem_c* AudioSystem_c__Instance() {
  if (InstanceSlot() != nullptr) {
    return InstanceSlot();
  }
  auto* system = static_cast<AudioSystem_c*>(Allocate(sizeof(AudioSystem_c)));
  if (system != nullptr) {
    system = AudioSystem_c__AudioSystem_c(system);
  }
  InstanceSlot() = system;
  return system;
}
DETIP_NATIVE(sub_82A4DC98, AudioSystem_c__Instance);

// AudioSystem_c::RegisterNotification(self, type): the engine's notifications of the type for every cue asked for (a
// warning when it refuses).
void AudioSystem_c__RegisterNotification(AudioSystem_c* self, cue::NotificationType type) {
  Notification(self, type, true);
}
DETIP_NATIVE(sub_82A4DE10, AudioSystem_c__RegisterNotification);

// AudioSystem_c::UnregisterNotification(self, type): no longer asked for (a warning when the engine refuses).
void AudioSystem_c__UnregisterNotification(AudioSystem_c* self, cue::NotificationType type) {
  Notification(self, type, false);
}
DETIP_NATIVE(sub_82A4DEB0, AudioSystem_c__UnregisterNotification);

// AudioSystem_c::ProcessCueNotification(self, notification): a cue notification handed to the cue instance playing the
// cue, a warning (its type and the cue's index) for an unknown cue.
void AudioSystem_c__ProcessCueNotification(AudioSystem_c* self, const cue::Notification* notification) {
  (void)self;
  if (AudioCueInstance_c* instance = AudioSystem_c__GetCueInstanceByXACTCue(System(), notification->cue)) {
    AudioCueInstance_c__ProcessNotification(instance, notification);
    return;
  }
  AudioSystem_c__PrintWarning(System(), kUnknownCueMessage, static_cast<int32_t>(notification->type), notification->cue.index);
}
DETIP_NATIVE(sub_82A4DF50, AudioSystem_c__ProcessCueNotification);

// AudioSystem_c::AddAudioEvent(self, event): a loud sound event queued for the game.
void AudioSystem_c__AddAudioEvent(AudioSystem_c* self, AudioLoudSoundEvent_s* event) {
  const Ptr<AudioLoudSoundEvent_s> queued = event;
  std__vector_int__push_back(&self->events, &queued);
}
DETIP_NATIVE(sub_82A4DFC0, AudioSystem_c__AddAudioEvent);

// AudioSystem_c::GetAudioEvents(self, out), vtable slot 0x34: out emptied and made a copy of the queued events.
void AudioSystem_c__GetAudioEvents(AudioSystem_c* self, audioEventVector_s* out) {
  msstd::vector::Clear(out);
  std__vector_AudioSoundbank_cPtr__operator_assign(out, &self->events);
}
DETIP_NATIVE(sub_82A4DFF0, AudioSystem_c__GetAudioEvents);

// AudioSystem_c::RegisterNotifications(self): the cue and wave bank notifications fwaudio reacts to asked for.
void AudioSystem_c__RegisterNotifications(AudioSystem_c* self) {
  for (const cue::NotificationType type : kNotifications) {
    AudioSystem_c__RegisterNotification(self, type);
  }
}
DETIP_NATIVE(sub_82A4E438, AudioSystem_c__RegisterNotifications);

// AudioSystem_c::UnregisterNotifications(self).
void AudioSystem_c__UnregisterNotifications(AudioSystem_c* self) {
  for (const cue::NotificationType type : kNotifications) {
    AudioSystem_c__UnregisterNotification(self, type);
  }
}
DETIP_NATIVE(sub_82A4E498, AudioSystem_c__UnregisterNotifications);

// AudioSystem_c::RegisterCue(self, handle, workspace): the sound handle's workspace recorded.
void AudioSystem_c__RegisterCue(AudioSystem_c* self, uint32_t handle, uint32_t workspace) {
  *msstd::tree::Index(self->cueWorkspaces.get(), handle) = static_cast<int32_t>(workspace);
}
DETIP_NATIVE(sub_82A4E6B0, AudioSystem_c__RegisterCue);

// AudioSystem_c::RegisterXactCue(self, cue, instance): the instance playing an engine cue recorded.
void AudioSystem_c__RegisterXactCue(AudioSystem_c* self, cue::CueId cue, AudioCueInstance_c* instance) {
  *msstd::tree::Index(self->cueInstances.get(), cue) = instance;
}
DETIP_NATIVE(sub_82A4E6F0, AudioSystem_c__RegisterXactCue);

// AudioSystem_c::RegisterCueInfo(self, entry), vtable slot 0x18: a cue the game describes itself entered in the cue
// list (made with fwaudio's operator new).
void AudioSystem_c__RegisterCueInfo(AudioSystem_c* self, const AudioCueEntry_s* entry) {
  auto* info = static_cast<AudioCueInfo_c*>(AudioWavebank_c__operator_new(sizeof(AudioCueInfo_c)));
  if (info != nullptr) {
    info = AudioCueInfo_c__AudioCueInfo_c_AudioCueEntry(info, entry);
  }
  EnterCueInfo(self, info);
}
DETIP_NATIVE(sub_82A4E730, AudioSystem_c__RegisterCueInfo);

// AudioSystem_c::RegisterCueInfo(self, cue, bank, owner): a cue of a sound bank's record entered in the cue list.
void AudioSystem_c__RegisterCueInfo_audioDatabaseCue(AudioSystem_c* self, const audioDatabaseCue_s* cue, AudioSoundbank_c* bank, uint32_t owner) {
  auto* info = static_cast<AudioCueInfo_c*>(AudioWavebank_c__operator_new(sizeof(AudioCueInfo_c)));
  if (info != nullptr) {
    info = AudioCueInfo_c__AudioCueInfo_c_audioDatabaseCue_AudioSoundbank_c_int(info, cue, bank, owner);
  }
  EnterCueInfo(self, info);
}
DETIP_NATIVE(sub_82A4E7B8, AudioSystem_c__RegisterCueInfo_audioDatabaseCue);

// AudioSystem_c::Load(self, project, path, projectId), vtable slot 0x08: the engine started on the project's global
// settings when it is waiting for them (the project becoming the one whose unload shuts it down), then the project's
// wave banks (from the folder path) and sound banks made, owned by projectId.
void AudioSystem_c__Load(AudioSystem_c* self, const audioDatabaseProject_s* project, const char* path, uint32_t projectId) {
  if (self->status == kStatusIdle) {
    AudioSystem_c__InitXACT(self, project->xgsData, project->xgsSize, projectId);
  }
  AudioWavebankManager_c__CreateWavebanks(self->wavebanks, project->wavebanks, project->numWavebanks, path, projectId);
  AudioSoundbankManager_c__CreateSoundbanks(self->soundbanks, project->soundbanks, project->numSoundbanks, projectId);
}
DETIP_NATIVE(sub_82A4F008, AudioSystem_c__Load);

// AudioSystem_c::~AudioSystem_c(self): the system destroyed and its event vector freed.
void AudioSystem_c__dtor(AudioSystem_c* self) {
  self->vtable = nullptr;
  AudioSystem_c__Destroy(self);
  msstd::vector::Tidy(&self->events);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A4FA48, AudioSystem_c__dtor);

// AudioSystem_c's scalar deleting destructor(self, flags): given back through the game's operator delete when flags
// has bit 0. Returns self.
AudioSystem_c* AudioSystem_c__scalar_deleting_dtor(AudioSystem_c* self, uint32_t flags) {
  AudioSystem_c__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A4FA98, AudioSystem_c__scalar_deleting_dtor);

// The message tags' dynamic initializers: each tag made and its destructor registered. What atexit returns.
int32_t dynamic_initializer_for_MessageInfoTag() {
  msstd::std__basic_string_char__basic_string(&InfoTag(), kInfoTagText);
  return std::atexit(dynamic_atexit_destructor_for_MessageInfoTag);
}
DETIP_NATIVE(sub_82B16FD8, dynamic_initializer_for_MessageInfoTag);

int32_t dynamic_initializer_for_MessageWarningTag() {
  msstd::std__basic_string_char__basic_string(&WarningTag(), kWarningTagText);
  return std::atexit(dynamic_atexit_destructor_for_MessageWarningTag);
}
DETIP_NATIVE(sub_82B17018, dynamic_initializer_for_MessageWarningTag);

int32_t dynamic_initializer_for_MessageErrorTag() {
  msstd::std__basic_string_char__basic_string(&ErrorTag(), kErrorTagText);
  return std::atexit(dynamic_atexit_destructor_for_MessageErrorTag);
}
DETIP_NATIVE(sub_82B17058, dynamic_initializer_for_MessageErrorTag);

// The tags' atexit destructors.
void dynamic_atexit_destructor_for_MessageInfoTag() {
  Tidy(&InfoTag());
}
DETIP_NATIVE(sub_82B1C7B0, dynamic_atexit_destructor_for_MessageInfoTag);

void dynamic_atexit_destructor_for_MessageWarningTag() {
  Tidy(&WarningTag());
}
DETIP_NATIVE(sub_82B1C7C8, dynamic_atexit_destructor_for_MessageWarningTag);

void dynamic_atexit_destructor_for_MessageErrorTag() {
  Tidy(&ErrorTag());
}
DETIP_NATIVE(sub_82B1C7E0, dynamic_atexit_destructor_for_MessageErrorTag);

// AudioSystem_c::NotificationTick(self, doWork): the engine's work done first when doWork; then the queue the
// notification callback filled taken whole under its lock and its notifications handed on one by one (a cue's to
// ProcessCueNotification, a wave bank's to the wave bank manager, any other warned about), each entry given back to the
// pool under the lock. A cue stop followed later in the queue by the same cue's destroy goes on as the destroy alone.
void AudioSystem_c__NotificationTick(AudioSystem_c* self, bool doWork) {
  if (doWork && self->engine != nullptr) {
    self->engine->DoWork();
  }
  linkedlist::linkedlist* current = nullptr;
  linkedlist::linkedlist* next = nullptr;
  LockNotifications(self);
  linkedlist::linkedlistGetNext(&self->notificationQueue, &current);
  if (current != nullptr) {
    current->prevPtr = nullptr;
    linkedlist::linkedlistInitLink(&self->notificationQueue);
  }
  UnlockNotifications(self);
  while (current != nullptr) {
    AudioNotificationEntry_s* entry = EntryOf(current);
    next = nullptr;
    const cue::NotificationType type = entry->notification.type;
    const int32_t number = static_cast<int32_t>(type);
    if (type == cue::NotificationType::kCueStop) {
      bool superseded = false;
      for (linkedlist::linkedlist* later = current;;) {
        linkedlist::linkedlistGetNext(later, &next);
        later = next;
        if (later == nullptr) {
          break;
        }
        const AudioNotificationEntry_s* candidate = EntryOf(later);
        if (candidate->notification.type == cue::NotificationType::kCueDestroyed && candidate->notification.cue.index == entry->notification.cue.index && candidate->notification.cue.generation == entry->notification.cue.generation) {
          ProcessQueued(self, EntryOf(later));
          linkedlist::linkedlistRemoveLink(next);
          ReleaseEntry(self, EntryOf(next));
          superseded = next != nullptr;
          break;
        }
      }
      if (!superseded) {
        ProcessQueued(self, entry);
      }
    } else if (number > 0 && number <= static_cast<int32_t>(cue::NotificationType::kMarker)) {
      ProcessQueued(self, entry);
    } else if (type == cue::NotificationType::kWaveBankPrepared) {
      AudioWavebankManager_c__ProcessNotification(self->wavebanks, &entry->notification);
    } else {
      AudioSystem_c__PrintWarning(System(), kNoHandlerMessage, number);
    }
    linkedlist::linkedlistGetNext(current, &next);
    if (next != nullptr) {
      next->prevPtr = nullptr;
    }
    ReleaseEntry(self, entry);
    current = next;
  }
}
DETIP_NATIVE(sub_82A4E4F8, AudioSystem_c__NotificationTick);

// AudioSystem_c::Tick(self, seconds), vtable slot 0x10: nothing while the sounds are disabled or the system is idle.
// Running: the debug display, the frame's audio events cleared, the notifications handled, then the wave banks, the
// workspaces and the categories ticked and the engine's work done. Shutting down: the notifications handled around a
// wave bank tick, the workspaces ticked with no time, and the engine's work done when there is an engine.
void AudioSystem_c__Tick(AudioSystem_c* self, float seconds) {
  if (AudioDebugSoundsDisabled()) {
    return;
  }
  const uint32_t status = self->status;
  if (status <= kStatusIdle) {
    return;
  }
  if (status == kStatusRunning) {
    self->cuesPreparedThisFrame = 0;
    AudioSystem_c__DisplayDebugInfo(self);
    AudioSystem_c__ClearAllAudioEvents(self);
    AudioSystem_c__NotificationTick(self, false);
    AudioWavebankManager_c__Tick(self->wavebanks, seconds);
    AudioWorkspaceManager_c__Tick(self->workspaces, seconds);
    AudioCategoryManager_c__Tick(self->categories, seconds);
  } else if (status == kStatusShuttingDown) {
    AudioSystem_c__NotificationTick(self, false);
    AudioWavebankManager_c__Tick(System()->wavebanks, seconds);
    AudioSystem_c__NotificationTick(self, false);
    AudioWorkspaceManager_c__Tick(AudioWorkspaceManager_c__Instance(), kWorkspaceShutDownTick);
    if (self->engine == nullptr) {
      return;
    }
  } else {
    AudioSystem_c__PrintWarning(System(), kUnknownStatusMessage);
    return;
  }
  self->engine->DoWork();
}
DETIP_NATIVE(sub_82A4F358, AudioSystem_c__Tick);

// audioSystemNotificationCallback(notification): the engine's notification copied into the next free pool entry and
// queued for NotificationTick, under the queue's lock (an error when all 1024 are in use). A cue destroyed notification
// here means a cue went away under fwaudio's feet (it asks for them only per cue), which is reported.
void audioSystemNotificationCallback(const cue::Notification* notification) {
  LockNotifications(AudioSystem_c__Instance());
  AudioNotificationEntry_s* pool = NotificationPool();
  uint32_t index = NotificationNext();
  uint32_t tried = 0;
  for (; tried < kNotificationPoolEntries; ++tried) {
    AudioNotificationEntry_s* entry = &pool[index];
    if (entry->inUse == 0) {
      entry->inUse = 1;
      entry->notification = *notification;
      linkedlist::linkedlistAddLinkToTail(&AudioSystem_c__Instance()->notificationQueue, &entry->link);
      NotificationNext() = (index + 1) & (kNotificationPoolEntries - 1);
      break;
    }
    index = (index + 1) & (kNotificationPoolEntries - 1);
  }
  if (tried == kNotificationPoolEntries) {
    AudioSystem_c__PrintError(System(), kPoolFullMessage, static_cast<int32_t>(kNotificationPoolEntries));
  }
  if (notification->type == cue::NotificationType::kCueDestroyed) {
    if (const AudioCueInstance_c* instance = AudioSystem_c__GetCueInstanceByXACTCue(System(), notification->cue)) {
      AudioSystem_c__PrintError(System(), kEarlyDestroyMessage, msstd::StringData(&instance->info->name), static_cast<int32_t>(instance->handle));
    } else {
      AudioSystem_c__PrintError(System(), kEarlyDestroyUnknownMessage);
    }
    AudioSystem_c__PrintError(System(), kAuditionMessage);
  }
  UnlockNotifications(AudioSystem_c__Instance());
}
DETIP_NATIVE(sub_82A4E038, audioSystemNotificationCallback);

// audioSystemReadFile(file, buffer, size, read, overlapped): XACT's read handed to the game's read callback, cut to
// what is left of the wave bank past the read's offset, to complete through audioSystemReadComplete. The read is
// pending (ERROR_IO_PENDING, the transferred count -1) until then. Returns TRUE.
int32_t audioSystemReadFile(void* file, void* buffer, uint32_t size, uint32_t* read, void* overlapped) {
  auto* request = static_cast<AudioXactOverlapped_s*>(overlapped);
  if (read != nullptr) {
    *read = 0;
  }
  request->transferred = kNone;
  const uint32_t handle = FileHandle(file);
  if (const AudioWavebank_c* wavebank = AudioWavebankManager_c__GetWavebankByHandle(AudioWavebankManager_c__Instance(), handle)) {
    const uint32_t left = wavebank->size - request->offset;
    size = std::min(left, size);
  }
  platform::SetLastError(kErrorIoPending);
  AudioSystem_c__Instance()->fileRead(handle, request->offset, size, buffer, audioSystemReadComplete, request);
  return 1;
}
DETIP_NATIVE(sub_82A4E180, audioSystemReadFile);

// audioSystemOverlappedResult(file, overlapped, transferred, wait): a finished read's count and TRUE. A pending read
// stores 0 and gives FALSE with ERROR_IO_INCOMPLETE, after pumping the game's I/O when the read's wave bank is unknown
// or unloading, or wanted by a stopped cue instance's cue.
int32_t audioSystemOverlappedResult(void* file, void* overlapped, uint32_t* transferred, int32_t wait) {
  (void)wait;
  const auto* request = static_cast<const AudioXactOverlapped_s*>(overlapped);
  const uint32_t count = request->transferred;
  if (static_cast<int32_t>(count) != -1) {
    *transferred = count;
    platform::SetLastError(0);
    return 1;
  }
  *transferred = 0;
  platform::SetLastError(kErrorIoIncomplete);
  if (!System()->fileTick) {
    return 0;
  }
  const AudioWavebank_c* wavebank = AudioWavebankManager_c__GetWavebankByHandle(AudioWavebankManager_c__Instance(), FileHandle(file));
  bool pump = false;
  if (wavebank == nullptr || wavebank->state == kPumpWavebankState) {
    pump = true;
  } else {
    msstd::msMapIterator_s<audioCueInstanceMap_s> it = {System()->cueInstances, System()->cueInstances->head->left};
    while (it.node != System()->cueInstances->head.get() && !pump) {
      const AudioCueInstance_c* instance = it.node->value;
      if (instance->state == kPumpCueInstanceState && AudioCueInfo_c__IsWavebankRequired(instance->info, wavebank)) {
        pump = true;
      }
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
    }
  }
  if (pump) {
    System()->fileTick();
  }
  return 0;
}
DETIP_NATIVE(sub_82A4B040, audioSystemOverlappedResult);

// AudioSystem_c::InitXAudio(self, submixStages, reverbVoiceFlags, debugLevel): the mixer started with the DSP manager's
// static effect table, the mastering voice's effect chain made on the master bus when the effects byte is set, and the
// master bus taken as the mastering voice, each failure reported; then the reverb voices' flags kept and the debug
// level set (slot 0x4C).
void AudioSystem_c__InitXAudio(AudioSystem_c* self, uint32_t submixStages, uint32_t reverbVoiceFlags, int32_t debugLevel) {
  const AudioEffectTableEntry_s* entries = nullptr;
  uint32_t count = 0;
  AudioDSPManager_c__GetStaticEffectTable(&entries, &count);
  std::vector<platform::audio::EffectTableEntry> table(static_cast<uint8_t>(count));
  for (uint32_t index = 0; index < table.size(); ++index) {
    table[index].id = entries[index].id;
    table[index].type.size = entries[index].size;
    table[index].type.create = entries[index].create;
  }
  const AudioEffectChain_s* masterChain = AudioDSPManager_c__GetMasteringVoiceChain();
  platform::audio::MixerStart start;
  start.threadUsage = kXAudioThreadUsage;
  start.submixStages = static_cast<uint8_t>(submixStages);
  start.maxVoiceChannels = static_cast<uint8_t>(self->xaudioMaxChannels);
  start.effects = table;
  int32_t status = platform::audio::StartMixer(start);
  if (status >= 0 && self->xaudioEffects != 0) {
    status = MakeMasterEffects(masterChain);
  }
  if (status < 0) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kXAudioInitMessage, static_cast<int32_t>(platform::LastError()));
  }
  if (self->masteringVoice == nullptr) {
    self->masteringVoice = New<platform::audio::BusId>();
  }
  *self->masteringVoice = platform::audio::MasterBus();
  if (!*self->masteringVoice) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kMasteringVoiceMessage, static_cast<int32_t>(platform::LastError()));
  }
  self->reverbVoiceFlags = reverbVoiceFlags;
  AudioSystem_c__SetDebugLevel(self, debugLevel);
}
DETIP_NATIVE(sub_82A4DCF0, AudioSystem_c__InitXAudio);

// AudioSystem_c::ShutDownXACT(self): every sound stopped and ticked away until no workspace has a sound and no cue
// instance is left (each cue still known to the engine logged with its state), the cue list destroyed, the banks
// destroyed with a last tick, the notifications given up, the categories destroyed, the engine closed and deleted,
// the global settings freed and the cue maps and global variables cleared. The status is 3 while it runs and 1 after.
void AudioSystem_c__ShutDownXACT(AudioSystem_c* self) {
  self->status = kStatusShuttingDown;
  for (;;) {
    if (!AudioWorkspaceManager_c__AnySoundsExist(self->workspaces) && self->cueInstances->size == 0) {
      break;
    }
    AudioWorkspaceManager_c__StopAllSounds(self->workspaces, kAllWorkspaces, kStopImmediately);
    AudioSystem_c__Tick(self, kShutDownTick);
    msstd::msMapIterator_s<audioCueInstanceMap_s> it = {self->cueInstances, self->cueInstances->head->left};
    while (it.node != self->cueInstances->head.get()) {
      const cue::CueId cue = it.node->key;
      if (self->engine->RefOf(cue).has_value()) {
        AudioSystem_c__PrintInfo(System(), kCueStateMessage, cue.index, static_cast<int32_t>(self->engine->State(cue)));
      }
      AudioCueInstance_c__Stop(it.node->value, true);
      std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
    }
  }
  DestroyCueInfos([](const AudioCueInfo_c*) { return true; });
  AudioSoundbankManager_c__DestroySoundbanks(self->soundbanks, kAllBanks);
  AudioWavebankManager_c__Tick(self->wavebanks, kShutDownTick);
  AudioWavebankManager_c__DestroyWavebanks(self->wavebanks, kAllBanks);
  AudioSystem_c__Tick(self, kShutDownTick);
  AudioSystem_c__UnregisterNotifications(self);
  AudioCategoryManager_c__Destroy(System()->categories);
  if (cue::Engine* engine = self->engine) {
    engine->Close();
    Delete(engine);
  }
  void* settings = self->globalSettings;
  self->engine = nullptr;
  if (settings != nullptr) {
    self->free(settings);
    self->globalSettings = nullptr;
    self->globalSettingsBank = 0;
  }
  if (self->cueInstances != nullptr) {
    std__Tree_int_AudioSubmixVoice_cPtr__clear(self->cueInstances.get());
  }
  if (self->cueWorkspaces != nullptr) {
    std__Tree_int_AudioSubmixVoice_cPtr__clear(self->cueWorkspaces.get());
  }
  if (self->globalVariables != nullptr) {
    std__Tree_string_float__clear(self->globalVariables);
  }
  self->status = kStatusIdle;
}
DETIP_NATIVE(sub_82A4F070, AudioSystem_c__ShutDownXACT);

// AudioSystem_c::Unload(self, bank), vtable slot 0x0C: the project of the global settings shuts the engine down; any
// other project's sound banks are stopped, its cues destroyed and erased from the cue list, and its sound and wave banks
// destroyed, with the notifications handled before and after.
void AudioSystem_c__Unload(AudioSystem_c* self, uint32_t bank) {
  if (self->globalSettingsBank == bank) {
    AudioSystem_c__ShutDownXACT(self);
    return;
  }
  AudioSoundbankManager_c__Stop(self->soundbanks, bank);
  AudioSystem_c__NotificationTick(self, false);
  DestroyCueInfos([bank](const AudioCueInfo_c* info) { return info->owner == bank; });
  AudioSoundbankManager_c__DestroySoundbanks(self->soundbanks, bank);
  AudioWavebankManager_c__DestroyWavebanks(self->wavebanks, bank);
  AudioSystem_c__NotificationTick(self, false);
}
DETIP_NATIVE(sub_82A4F568, AudioSystem_c__Unload);

// AudioSystem_c::Destroy(self), vtable slot 0x04: the engine shut down, the workspaces released, the mixer stopped, the
// audio events cleared, the event vector's storage given back (swapped with an empty copy), the cue maps and global
// variables freed and the managers released. The status goes back to 0.
void AudioSystem_c__Destroy(AudioSystem_c* self) {
  AudioSystem_c__ShutDownXACT(self);
  AudioWorkspaceManager_c__Release();
  self->workspaces = nullptr;
  platform::audio::StopMixer();
  AudioSystem_c__ClearAllAudioEvents(self);
  audioEventVector_s copy{};
  std__vector_AudioSoundbank_cPtr__vector(&copy, &self->events);
  std::swap(self->events.first, copy.first);
  std::swap(self->events.last, copy.last);
  std::swap(self->events.end, copy.end);
  msstd::vector::Tidy(&copy);
  FreeMap(self->cueInstances);
  FreeMap(self->cueWorkspaces);
  FreeMap(self->cueInfos);
  if (audioGlobalVariableMap_s* variables = self->globalVariables) {
    std__Tree_string_float___Tidy(variables);
    Free(variables);
  }
  self->globalVariables = nullptr;
  AudioWavebankManager_c__Release();
  self->wavebanks = nullptr;
  AudioSoundbankManager_c__Release();
  self->soundbanks = nullptr;
  AudioCategoryManager_c__Release();
  self->categories = nullptr;
  self->status = kStatusNeverStarted;
}
DETIP_NATIVE(sub_82A4F6A0, AudioSystem_c__Destroy);

// AudioSystem_c::GlobalVariableSetValue(self, name, value), vtable slot 0x24: the engine's global variable set by its
// index (a warning when it has none or the engine refuses), and the value recorded in the global variable map.
void AudioSystem_c__GlobalVariableSetValue(AudioSystem_c* self, const char* name, float value) {
  cue::Engine* engine = self->engine;
  if (engine == nullptr) {
    return;
  }
  const std::optional<uint16_t> index = engine->FindVariable(name);
  if (!index) {
    AudioSystem_c__PrintWarning(System(), kSetNoIndexMessage, name);
  } else {
    const cue::Result result = self->engine->SetGlobalVariable(*index, value);
    if (result != cue::Result::kOk) {
      AudioSystem_c__PrintWarning(System(), kSetFailedMessage, name, static_cast<int32_t>(result));
    }
  }
  if (self->globalVariables == nullptr) {
    return;
  }
  WithVariableSlot(self, name, [value](float* slot) { *slot = value; });
}
DETIP_NATIVE(sub_82A4F7B8, AudioSystem_c__GlobalVariableSetValue);

// AudioSystem_c::GlobalVariableGetValue(self, name), vtable slot 0x28: the engine's global variable's value, recorded
// in the global variable map. A variable the engine has no index for gives the map's value (with a warning), or 0
// without one. The engine's GetGlobalVariable cannot fail, so the original's warning for a refused read (its text the
// tail of the message before it, 'able "%s"', 0x82095290) has nothing to report natively.
float AudioSystem_c__GlobalVariableGetValue(AudioSystem_c* self, const char* name) {
  float value = 0.0f;
  cue::Engine* engine = self->engine;
  if (engine == nullptr) {
    return value;
  }
  const std::optional<uint16_t> index = engine->FindVariable(name);
  if (index) {
    value = self->engine->GetGlobalVariable(*index);
    if (self->globalVariables != nullptr) {
      WithVariableSlot(self, name, [value](float* slot) { *slot = value; });
    }
    return value;
  }
  AudioSystem_c__PrintWarning(System(), kGetNoIndexMessage, name);
  if (self->globalVariables != nullptr) {
    msstd::msString_s key;
    msstd::std__basic_string_char__basic_string(&key, name);
    audioGlobalVariableIterator_s found;
    std__Tree_string_float__find(&found, self->globalVariables, &key);
    Tidy(&key);
    if (found.node != self->globalVariables->head.get()) {
      value = found.node->value;
    }
  }
  return value;
}
DETIP_NATIVE(sub_82A4F8B8, AudioSystem_c__GlobalVariableGetValue);

// AudioSystem_c::InitXACT(self, settings, size, bank): a copy of the global settings (the XGS) from the game's
// allocator, the cue engine made and opened on the installed audio folder with fwaudio's notification callback, then
// the notifications asked for and the status set running with bank as the project whose unload shuts it down. Each
// failure is reported and the copy freed. Retail quirk: a failure frees the copy without clearing the field, so a later
// shut down frees it again; the engine is kept. XACT's look ahead (250 ms) and the file I/O pair it would read wave
// banks through are not the cue engine's business; the warning for no file callbacks is kept.
void AudioSystem_c__InitXACT(AudioSystem_c* self, const void* settings, uint32_t size, uint32_t bank) {
  if (settings == nullptr || size == 0) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kNoSettingsMessage);
    return;
  }
  void* copy = self->alloc(size);
  self->globalSettings = copy;
  if (copy == nullptr) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kSettingsMemoryMessage, static_cast<int32_t>(size));
    return;
  }
  std::memcpy(copy, settings, size);
  const bool overridePair = self->xactReadFile && self->xactOverlappedResult;
  const bool gamePair = self->fileOpen && self->fileRead;
  if (!overridePair && !gamePair) {
    AudioSystem_c__PrintWarning(System(), kSynchronousIoMessage);
  }
  cue::Engine* engine = New<cue::Engine>();
  self->engine = engine;
  const char* message = kCreateEngineMessage;
  if (engine != nullptr) {
    engine->SetNotificationCallback([](const cue::Notification& notification) { audioSystemNotificationCallback(&notification); });
    cue::EngineOptions options;
    options.audioFolder = platform::ContentRoot() / kAudioFolder;
    options.readFile = ReadInstalledText;
    std::string why;
    message = kInitializeMessage;
    if (engine->Open(options, &why)) {
      AudioSystem_c__RegisterNotifications(self);
      self->globalSettingsBank = bank;
      self->status = kStatusRunning;
      return;
    }
  }
  AudioSystem_c__AudioSystemError(self, kErrorLevel, message, kEngineFailed);
  self->free(self->globalSettings);
}
DETIP_NATIVE(sub_82A4EE40, AudioSystem_c__InitXACT);

// AudioSystem_c::AudioSystem_c(self): every field at its start (managers and maps null, no engine, the callbacks none,
// the sound handles from 1, the channel azimuth tables) and the pointer every part of fwaudio reaches set to it. The
// fields Init fills (the lock, the queue, the DSP settings) are left. Returns self.
AudioSystem_c* AudioSystem_c__AudioSystem_c(AudioSystem_c* self) {
  self->vtable = nullptr;
  self->engine = nullptr;
  self->alloc = nullptr;
  self->free = nullptr;
  self->allocAligned = nullptr;
  self->freeAligned = nullptr;
  self->fileOpen = nullptr;
  self->fileRead = nullptr;
  self->fileClose = nullptr;
  self->fileTick = nullptr;
  self->wavebankMemoryLimit = 0;
  self->listenerCallback = nullptr;
  self->gameObjectCallback = nullptr;
  self->maxCuesToPreparePerFrame = 0;
  self->cuesPreparedThisFrame = 0;
  self->status = kStatusNeverStarted;
  self->wavebanks = nullptr;
  self->soundbanks = nullptr;
  self->categories = nullptr;
  self->workspaces = nullptr;
  self->cueInfos = nullptr;
  self->cueInstances = nullptr;
  self->cueWorkspaces = nullptr;
  self->events.first = nullptr;
  self->events.last = nullptr;
  self->events.end = nullptr;
  self->globalWorkspace = 0;
  self->globalSettings = nullptr;
  self->masteringVoice = nullptr;
  self->max3DSounds = 0;
  self->outOfMemoryCallback = nullptr;
  self->messageCallback = nullptr;
  self->callback16C = 0;
  self->systemErrorCallback = nullptr;
  self->debugTextCallback = nullptr;
  self->showText = nullptr;
  self->debugShapeCallback = nullptr;
  self->gameTimeCallback = nullptr;
  self->occlusionCallback = nullptr;
  self->loudnessCallback = nullptr;
  self->secondaryEffectsCallback = nullptr;
  self->reverbTypeCallback = nullptr;
  self->multiListenerCallback = nullptr;
  self->debugInfoCallback = nullptr;
  self->xactReadFile = nullptr;
  self->xactOverlappedResult = nullptr;
  self->globalVariables = nullptr;
  self->loadWavebanksOnRequest = 0;
  self->useDistanceSlider = 0;
  self->useDoppler = 0;
  self->defaultDspChain = 0;
  self->xaudioEffects = 0;
  self->tagMessages = 0;
  self->cullByDistance = 1;
  self->mixAllListeners = 1;
  self->mute = 1;
  self->useReverb = 1;
  self->simpleReverb = 1;
  self->fallbackCue = -1;
  self->debugLevel = -1;
  self->submixVoice3DConnectionModel = kNone;
  self->globalSettingsBank = kNone;
  self->loudnessThreshold = -1;
  self->wavebankTimeOut = 0.0f;
  self->maxCueDeferTime = 0.0f;
  self->volume = 0.0f;
  for (float& speaker : self->speakerVolumes) {
    speaker = 0.0f;
  }
  self->distanceScalar = 1.0f;
  self->nextSoundHandle = kFirstSoundHandle;
  self->xaudioMaxChannels = kStartMaxChannels;
  self->assertLevel = kStartAssertLevel;
  AudioSystemGlobal() = self;
  for (uint32_t index = 0; index < std::size(kChannelAzimuths); ++index) {
    self->channelAzimuths[index] = kChannelAzimuths[index];
  }
  return self;
}
DETIP_NATIVE(sub_82A4DA50, AudioSystem_c__AudioSystem_c);

// AudioSystem_c::Init(self, data), vtable slot 0x00: the engine started once from the game's audioInitData: the random
// generators and the notification lock and queue made, the game's callbacks and settings copied in, the bank, category
// and workspace managers fetched, the event vector reserved, the cue maps and global variable map made, the mixer
// started, X3DAudio set up for 5.1 at the speed of sound times the distance scale, and the global workspace created.
// A second call or no data is an error; no game time callback a warning.
//
// The init data's untyped callback words are copied as null.
void AudioSystem_c__Init(AudioSystem_c* self, audioInitData_s* data) {
  if (self->status != kStatusNeverStarted) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kReinitMessage);
    return;
  }
  if (data == nullptr) {
    AudioSystem_c__AudioSystemError(self, kErrorLevel, kNoInitDataMessage);
    return;
  }
  maths::mathRandFInit();
  maths::mathRandInit();
  self->notificationLock = New<std::mutex>();
  self->mute = 0;
  self->volume = kStartVolume;
  linkedlist::linkedlistInitLink(&self->notificationQueue);
  self->alloc = data->alloc;
  self->free = data->free;
  self->allocAligned = data->allocAligned;
  self->freeAligned = data->freeAligned;
  self->dvdPacketSizeSectors = data->dvdPacketSizeSectors != 0 ? data->dvdPacketSizeSectors : kDefaultDvdPacketSectors;
  self->fileOpen = data->fileOpen;
  self->fileRead = data->fileRead;
  self->fileClose = data->fileClose;
  self->fileTick = data->fileTick;
  self->xactReadFile = data->xactReadFile;
  self->xactOverlappedResult = data->xactOverlappedResult;
  self->listenerCallback = data->listenerCallback;
  self->gameObjectCallback = data->gameObjectCallback;
  self->outOfMemoryCallback = UntypedCallback<AudioOutOfMemoryFunc>(data->callback60);
  self->debugTextCallback = UntypedCallback<AudioDebugDrawFunc>(data->callback64);
  self->showText = UntypedCallback<AudioSystemTextFunc>(data->callback68);
  self->debugShapeCallback = UntypedCallback<AudioDebugDrawFunc>(data->callback6C);
  self->occlusionCallback = UntypedCallback<AudioOcclusionFunc>(data->callback74);
  self->gameTimeCallback = data->gameTimeCallback;
  self->loudnessCallback = data->loudnessCallback;
  self->reverbTypeCallback = UntypedCallback<AudioReverbTypeFunc>(data->callback80);
  self->secondaryEffectsCallback = UntypedCallback<AudioSecondaryEffectsFunc>(data->callback7C);
  self->multiListenerCallback = UntypedCallback<AudioMultiListenerFunc>(data->callback84);
  self->debugInfoCallback = UntypedCallback<AudioDebugInfoFunc>(data->callback88);
  self->useDistanceSlider = data->useDistanceSlider;
  self->useDoppler = data->useDoppler;
  self->useReverb = data->useReverb;
  self->mixAllListeners = data->flag9C;
  self->simpleReverb = data->flag9F;
  self->cullByDistance = data->cullByDistance;
  self->distanceScalar = data->distanceScale > 0.0f ? data->distanceScale : 1.0f;
  self->delayScale = data->distanceCurveMinimum;
  self->delayDivisor = data->distanceCurveMaximum;
  self->loadWavebanksOnRequest = data->loadWavebanksOnRequest;
  self->wavebankMemoryLimit = data->wavebankMemoryLimit;
  self->wavebankTimeOut = data->wavebankTimeOut;
  self->defaultDspChain = data->flagDC;
  self->tagMessages = data->flagAC;
  self->messageCallback = UntypedCallback<AudioMessageFunc>(data->settingB0);
  self->callback16C = data->settingB4;
  self->systemErrorCallback = UntypedCallback<AudioMessageFunc>(data->settingB8);
  self->fallbackCue = data->fallbackCue != 0 ? static_cast<int32_t>(data->fallbackCue) : -1;
  self->xaudioMaxChannels = data->xaudioMaxChannels;
  for (uint32_t speaker = 0; speaker < std::size(self->speakerVolumes); ++speaker) {
    self->speakerVolumes[speaker] = data->speakerFloats[speaker];
  }
  self->max3DSounds = data->submixVoiceCount;
  self->loudnessThreshold = data->loudnessThreshold;
  for (uint32_t angle = 0; angle < std::size(self->speakerLayoutAngles); ++angle) {
    self->speakerLayoutAngles[angle] = data->dspSettings[angle];
  }
  self->wavebanks = AudioWavebankManager_c__Instance();
  self->soundbanks = AudioSoundbankManager_c__Instance();
  self->categories = AudioCategoryManager_c__Instance();
  self->workspaces = AudioWorkspaceManager_c__Instance();
  self->maxCuesToPreparePerFrame = data->maxCuesToPreparePerFrame;
  self->maxCueDeferTime = data->maxCueDeferTime;
  if (static_cast<int32_t>(self->max3DSounds) > 0) {
    std__vector_AudioSubmixVoice_cPtr__reserve(&self->events, self->max3DSounds);
  }
  MakeMap(self, self->cueInfos);
  MakeMap(self, self->cueInstances);
  MakeMap(self, self->cueWorkspaces);
  audioGlobalVariableMap_s* variables = static_cast<audioGlobalVariableMap_s*>(Allocate(sizeof(audioGlobalVariableMap_s)));
  if (variables != nullptr) {
    std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Init(variables);
  }
  self->globalVariables = variables;
  if (variables == nullptr) {
    AudioSystem_c__OutOfMemory(self, 0);
  }
  self->submixVoice3DConnectionModel = data->submixVoice3DConnectionModel;
  self->xaudioEffects = data->xaudioEffects;
  AudioSystem_c__InitXAudio(self, data->submixStages, data->reverbVoiceFlags, static_cast<int32_t>(data->debugLevel));
  cue::Initialize3D(kSpeakerMask, self->distanceScalar * kSpeedOfSound, &self->x3dAudio);
  audio::audioWorkspaceCreate(0);
  self->globalSettings = nullptr;
  self->status = kStatusIdle;
  if (!self->gameTimeCallback) {
    AudioSystem_c__PrintWarning(System(), kNoGameTimeMessage);
  }
}
DETIP_NATIVE(sub_82A4EA38, AudioSystem_c__Init);

// ---------------------------------------------------------------------------------------------------------------------
// The message printers: the message's format made a std::string (the tag, and for AudioSystemError the severity's
// name, in front when the system tags its messages; a new line after), the arguments formatted into a 1 KB buffer and
// the text handed to the game's message callback as "%s".

// AudioSystem_c::PrintInfo(self, format, ...): an info message, tagged "[AUDIO INFO] ".
void AudioSystem_c__PrintInfo(AudioSystem_c* self, const char* format, ...) {
  va_list args;
  va_start(args, format);
  PrintTagged(self, format, InfoTag, args);
  va_end(args);
}
DETIP_NATIVE(sub_82A4C740, AudioSystem_c__PrintInfo);

// AudioSystem_c::PrintWarning(self, format, ...): a warning, tagged "[AUDIO WARNING] ".
void AudioSystem_c__PrintWarning(AudioSystem_c* self, const char* format, ...) {
  va_list args;
  va_start(args, format);
  PrintTagged(self, format, WarningTag, args);
  va_end(args);
}
DETIP_NATIVE(sub_82A4C8D0, AudioSystem_c__PrintWarning);

// AudioSystem_c::PrintError(self, format, ...): an error, tagged "[AUDIO ERROR] ".
void AudioSystem_c__PrintError(AudioSystem_c* self, const char* format, ...) {
  va_list args;
  va_start(args, format);
  PrintTagged(self, format, ErrorTag, args);
  va_end(args);
}
DETIP_NATIVE(sub_82A4CA60, AudioSystem_c__PrintError);

// AudioSystem_c::AudioSystemError(self, level, format, ...): a message of a level (1 to 3), tagged "[AUDIO WARNING] "
// and the level's severity name, handed to the error callback. Retail quirk: it tests the message callback (+0x168)
// but calls the error callback (+0x170).
void AudioSystem_c__AudioSystemError(AudioSystem_c* self, uint32_t level, const char* format, ...) {
  if (!self->messageCallback) {
    return;
  }
  if (self->tagMessages != 0) {
    MakeTags();
  }
  msstd::msString_s message;
  BuildMessage(self, &message, format, &WarningTag(), kSeverityNames[level]);
  va_list args;
  va_start(args, format);
  SendFormatted(self->systemErrorCallback, &message, args);
  va_end(args);
  Tidy(&message);
}
DETIP_NATIVE(sub_82A4CBF0, AudioSystem_c__AudioSystemError);

// ---------------------------------------------------------------------------------------------------------------------
// The debug displays and the cue info lookup

// AudioSystem_c::DisplayDebugInfo(self): the sound sources', submix voices' and DSP effects' debug lines, then the
// game's own, gathered into one 1 KB text and shown at the audio system's place when there is any.
void AudioSystem_c__DisplayDebugInfo(AudioSystem_c* self) {
  char buffer[kDebugBytes];
  AudioSystemTextLine_s text{};
  buffer[0] = 0;
  text.colour[0] = kDebugTextColour[0];
  text.colour[1] = kDebugTextColour[1];
  text.x = kDebugTextX;
  text.colour[2] = kDebugTextColour[2];
  text.y = kDebugTextY;
  text.colour[3] = kDebugTextColour[3];
  text.scale = kDebugTextScale;
  AudioSoundSourceManager_c__DisplayDebugInfo(AudioSoundSourceManager_c__GetManager(0), buffer, kDebugBytes);
  uint32_t used = static_cast<uint32_t>(std::strlen(buffer));
  AudioSubmixVoiceManager_c__DisplayDebugInfo(AudioSubmixVoiceManager_c__GetManager(0), buffer + used, kDebugBytes - used);
  used = static_cast<uint32_t>(std::strlen(buffer));
  AudioDSPManager_c__DisplayDebugInfo(AudioDSPManager_c__GetManager(0), buffer + used, kDebugBytes - used);
  used = static_cast<uint32_t>(std::strlen(buffer));
  if (AudioDebugInfoFunc own = self->debugInfoCallback) {
    own(buffer + used, kDebugBytes - used);
  }
  if (std::strlen(buffer) == 0) {
    return;
  }
  text.text = buffer;
  ShowText(self, &text);
}
DETIP_NATIVE(sub_82A4A4F0, AudioSystem_c__DisplayDebugInfo);

// AudioSystem_c::ShowGlobalVariables(self): each global variable shown as "name:    value" (the colour bytes 0, 255,
// 255, 255 as the original writes them). Retail quirk: the line's place and scale are never set (natively zero).
void AudioSystem_c__ShowGlobalVariables(AudioSystem_c* self) {
  audioGlobalVariableMap_s* map = self->globalVariables;
  if (map == nullptr) {
    return;
  }
  char line[kVariableLineBytes] = {};
  AudioSystemTextLine_s text{};
  text.colour[0] = 0;
  text.colour[1] = 0xFF;
  text.colour[2] = 0xFF;
  text.colour[3] = 0xFF;
  text.text = line;
  audioGlobalVariableIterator_s it = {map, map->head->left};
  while (it.node != self->globalVariables->head.get()) {
    std::snprintf(line, kVariableLineBytes, kVariableFormat, msstd::StringData(&it.node->key), static_cast<double>(it.node->value));
    line[kVariableLineBytes - 1] = 0;
    ShowText(self, &text);
    std__Tree_string_float__const_iterator___Inc(&it);
  }
}
DETIP_NATIVE(sub_82A4B6B8, AudioSystem_c__ShowGlobalVariables);

// AudioSystem_c::GetCueInfo(self, token): the cue's info. A missing cue is warned about (when the debug switch asks)
// and the fallback cue's info given instead, when the game set one; an error when that is missing too, or when there is
// none. Null then.
AudioCueInfo_c* AudioSystem_c__GetCueInfo(AudioSystem_c* self, uint32_t cue) {
  if (const audioCueInfoMap_s::Node* node = FindNode(self->cueInfos.get(), cue)) {
    return node->value;
  }
  if (self->fallbackCue == -1) {
    AudioSystem_c__AudioSystemError(self, kWarningLevel, kNoCueErrorMessage, cue);
    return nullptr;
  }
  if (AudioDebugShowTransferInfo()) {
    AudioSystem_c__PrintWarning(self, kNoCueMessage, cue);
  }
  if (const audioCueInfoMap_s::Node* node = FindNode(self->cueInfos.get(), static_cast<uint32_t>(self->fallbackCue))) {
    return node->value;
  }
  AudioSystem_c__AudioSystemError(self, kErrorLevel, kNoMissingSoundMessage, self->fallbackCue);
  return nullptr;
}
DETIP_NATIVE(sub_82A4CEE0, AudioSystem_c__GetCueInfo);

// AudioSystem_c::ShowSpeakerConfig(), vtable slot 0x5C: while the audio system runs, the analog and the digital speaker
// configuration the mixer reports shown as two white lines (their place never set, as in ShowGlobalVariables).
void AudioSystem_c__ShowSpeakerConfig() {
  if (System()->status != kStatusRunning) {
    return;
  }
  uint32_t config = 0;
  if (platform::audio::GetSpeakerConfig(&config) != 0) {
    return;
  }
  AudioSystemTextLine_s text = WhiteLine();
  switch (config & 0xFFFF) {
    case kAnalogSurround:
      text.text = const_cast<char*>(kAnalogSurroundText);
      break;
    case kAnalogMono:
      text.text = const_cast<char*>(kAnalogMonoText);
      break;
    case kAnalogStereoBypass:
      text.text = const_cast<char*>(kAnalogStereoBypassText);
      break;
    default:
      text.text = const_cast<char*>(kAnalogUnknownText);
      break;
  }
  ShowText(AudioSystem_c__Instance(), &text);
  const uint32_t digital = config & 0xFFFF0000u;
  if (digital == kDigitalDolby) {
    text.text = const_cast<char*>(kDolbyDigitalText);
  } else if (digital == kDigitalWma) {
    text.text = const_cast<char*>(kDigitalWmaProText);
  } else {
    text.text = const_cast<char*>(kDigitalUnknownText);
  }
  ShowText(AudioSystem_c__Instance(), &text);
}
DETIP_NATIVE(sub_82A4E220, AudioSystem_c__ShowSpeakerConfig);

// AudioSystem_c::ShowResources(self), vtable slot 0x54: while the audio system runs, a white line of its wave banks,
// sound banks, cues and workspaces, then one for each workspace's cue instances, submix voices, clusters, sound sources
// (its own and the stopping ones) and listeners (their place never set).
void AudioSystem_c__ShowResources(AudioSystem_c* self) {
  if (System()->status != kStatusRunning) {
    return;
  }
  char buffer[kDebugBytes] = {};
  AudioSystemTextLine_s text = WhiteLine();
  text.text = buffer;
  const int32_t workspaces = static_cast<int32_t>(self->workspaces->workspaces.size);
  const int32_t cues = static_cast<int32_t>(self->cueInfos->size);
  const int32_t soundbanks = static_cast<int32_t>(msstd::vector::Size(&self->soundbanks->banks));
  const int32_t wavebanks = static_cast<int32_t>(msstd::vector::Size(&self->wavebanks->banks));
  std::snprintf(buffer, kDebugBytes, kResourcesFormat, wavebanks, soundbanks, cues, workspaces);
  ShowText(self, &text);
  ForEachWorkspace([&](const AudioWorkspace_c* workspace) {
    const char* paused = workspace->paused != 0 ? kPausedText : kNoText;
    const AudioSoundSourceManager_c* sources = workspace->sources;
    const uint32_t stopping = msstd::vector::Size(&sources->stopping);
    const AudioSubmixVoiceManager_c* voices = workspace->submixVoices;
    std::snprintf(buffer, kDebugBytes, kWorkspaceFormat, workspace->id, static_cast<int32_t>(sources->soundsPlaying), static_cast<int32_t>(voices->voices.size), static_cast<int32_t>(voices->clusters.size), static_cast<int32_t>(stopping + sources->sources.size), static_cast<int32_t>(workspace->listeners->listeners.size), paused);
    ShowText(self, &text);
  });
}
DETIP_NATIVE(sub_82A4B198, AudioSystem_c__ShowResources);

// AudioSystem_c::PrintPlayingCues(self): while the audio system runs, its volume (and in decibels) and distance scalar
// printed, then each workspace's id, volume (0 when muted), distance scalar and playing cue count.
void AudioSystem_c__PrintPlayingCues(AudioSystem_c* self) {
  AudioSystem_c* system = System();
  if (system->status != kStatusRunning) {
    return;
  }
  AudioSystem_c__PrintInfo(system, kTitleFormat);
  const float decibels = audio::audioVolumeGetDecibels(self->volume);
  AudioSystem_c__PrintInfo(System(), kSystemVolumeFormat, static_cast<double>(self->volume), static_cast<double>(decibels));
  AudioSystem_c__PrintInfo(System(), kSystemDistanceFormat, static_cast<double>(self->distanceScalar));
  ForEachWorkspace([](const AudioWorkspace_c* workspace) {
    AudioSystem_c__PrintInfo(System(), kWorkspaceIdFormat, static_cast<int32_t>(workspace->id));
    const float volume = workspace->muted != 0 ? kMutedVolume : workspace->volume;
    const float workspaceDecibels = audio::audioVolumeGetDecibels(volume);
    AudioSystem_c__PrintInfo(System(), kWorkspaceVolumeFormat, static_cast<double>(volume), static_cast<double>(workspaceDecibels));
    AudioSystem_c__PrintInfo(System(), kWorkspaceDistanceFormat, static_cast<double>(workspace->distanceScalar));
    AudioSystem_c__PrintInfo(System(), kWorkspaceCuesFormat, static_cast<int32_t>(workspace->sources->soundsPlaying));
  });
}
DETIP_NATIVE(sub_82A4D438, AudioSystem_c__PrintPlayingCues);

// AudioSystem_c::PrintCueList(self): while the audio system runs, the cues played so far and a table of every cue (its
// row, name, token, distances when the system uses the distance slider, slider names and flags), the header repeated
// every 50 rows. Retail quirk: each slider's name is printed as the format.
void AudioSystem_c__PrintCueList(AudioSystem_c* self) {
  if (System()->status != kStatusRunning) {
    return;
  }
  AudioSystem_c__PrintInfo(System(), kCuesPlayedFormat, static_cast<int32_t>(self->nextSoundHandle - 1));
  AudioSystem_c__PrintInfo(System(), kTableOpen);
  int32_t row = 0;
  audioCueInfoIterator_s it = {self->cueInfos, self->cueInfos->head->left};
  while (it.node != self->cueInfos->head.get()) {
    const AudioCueInfo_c* info = it.node->value;
    if (row - row / kTableRowsPerHeader * kTableRowsPerHeader == 0) {
      AudioSystem_c__PrintInfo(System(), kRowOpen);
      AudioSystem_c__PrintInfo(System(), kHeaderIndex);
      AudioSystem_c__PrintInfo(System(), kHeaderName);
      AudioSystem_c__PrintInfo(System(), kHeaderId);
      if (self->useDistanceSlider != 0) {
        AudioSystem_c__PrintInfo(System(), kHeaderMinDistance);
        AudioSystem_c__PrintInfo(System(), kHeaderMaxDistance);
      }
      AudioSystem_c__PrintInfo(System(), kHeaderSliders);
      AudioSystem_c__PrintInfo(System(), kHeaderFlags);
      AudioSystem_c__PrintInfo(System(), kRowClose);
    }
    AudioSystem_c__PrintInfo(System(), kRowOpen);
    AudioSystem_c__PrintInfo(System(), kCellIndex, row);
    AudioSystem_c__PrintInfo(System(), kCellName, msstd::StringData(&info->name));
    AudioSystem_c__PrintInfo(System(), kCellId, info->token);
    if (self->useDistanceSlider != 0) {
      AudioSystem_c__PrintInfo(System(), kCellFloat, static_cast<double>(info->minDistance));
      AudioSystem_c__PrintInfo(System(), kCellFloat, static_cast<double>(info->maxDistance));
    }
    AudioSystem_c__PrintInfo(System(), kCellOpen);
    for (uint32_t slider = 0; slider < msstd::vector::Size(&info->sliderNames); ++slider) {
      AudioSystem_c__PrintInfo(System(), msstd::StringData(&info->sliderNames.first[slider]));
    }
    AudioSystem_c__PrintInfo(System(), kCellClose);
    AudioSystem_c__PrintInfo(System(), kCellNumber, info->flags);
    AudioSystem_c__PrintInfo(System(), kRowClose);
    std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(&it);
    ++row;
  }
  AudioSystem_c__PrintInfo(System(), kTableClose);
}
DETIP_NATIVE(sub_82A4D0E8, AudioSystem_c__PrintCueList);

// AudioSystem_c::ShowPerfData(self), vtable slot 0x58: while the audio system runs, the mixer's voice counts and
// driver performance shown as twelve white lines (their place never set), each followed by the most seen so far (the
// fewest, for frames processed). The %d of a 64 bit number prints its low word.
void AudioSystem_c__ShowPerfData(AudioSystem_c* self) {
  if (System()->status != kStatusRunning) {
    return;
  }
  char buffer[kDebugBytes] = {};
  AudioSystemTextLine_s text = WhiteLine();
  text.text = buffer;
  platform::audio::DriverPerformance performance;
  platform::audio::VoiceCounters counters;
  platform::audio::QueryDriverPerformance(&performance);
  platform::audio::QueryVoiceCounters(&counters);

  platform::audio::VoiceCounters& maxima = VoiceMaxima();
  KeepMost(maxima.source, counters.source);
  KeepMost(maxima.xma, counters.xma);
  KeepMost(maxima.pcm, counters.pcm);
  KeepMost(maxima.submix, counters.submix);
  KeepMost(maxima.total, counters.total);
  KeepMost(maxima.xmaSamplesReady, counters.xmaSamplesReady);
  KeepMost(maxima.xmaSamplesUsed, counters.xmaSamplesUsed);
  platform::audio::DriverPerformance& extremes = PerformanceExtremes();
  if (extremes.frames == 0 || !(extremes.frames < performance.frames)) {
    extremes.frames = performance.frames;
  }
  KeepMost(extremes.ticks, performance.ticks);
  KeepMost(extremes.ticksMin, performance.ticksMin);
  KeepMost(extremes.ticksAverage, performance.ticksAverage);
  KeepMost(extremes.ticksMax, performance.ticksMax);

  const auto show = [&](auto... print) {
    std::snprintf(buffer, kDebugBytes, print...);
    ShowText(self, &text);
  };
  show(kSourceVoicesFormat, counters.source, counters.xma, counters.pcm);
  show(kMaxSourceVoicesFormat, maxima.source, maxima.xma, maxima.pcm);
  show(kSubmixVoicesFormat, counters.submix);
  show(kMaxSubmixVoicesFormat, maxima.submix);
  show(kTotalVoicesFormat, counters.total);
  show(kMaxTotalVoicesFormat, maxima.total);
  show(kXmaSamplesFormat, counters.xmaSamplesReady, counters.xmaSamplesUsed);
  show(kMaxXmaSamplesFormat, maxima.xmaSamplesReady, maxima.xmaSamplesUsed);
  show(kFramesFormat, DisplayNumber(performance.frames), DisplayNumber(performance.ticks), DisplayNumber(performance.ticksPerSecond));
  show(kMinFramesFormat, DisplayNumber(extremes.frames), DisplayNumber(extremes.ticks));
  show(kTicksFormat, DisplayNumber(performance.ticksMin), DisplayNumber(performance.ticksAverage), DisplayNumber(performance.ticksMax));
  show(kMaxTicksFormat, DisplayNumber(extremes.ticksMin), DisplayNumber(extremes.ticksAverage), DisplayNumber(extremes.ticksMax));
}
DETIP_NATIVE(sub_82A4A7F8, AudioSystem_c__ShowPerfData);

}  // namespace detip::native::fwaudio
