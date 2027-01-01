// player_alerts, native: a player's alerts (stage 1 game/player/player_alerts.cpp): a dsList_s of entries that each own
// a copy of a saved alert, and how many of them are mail (kind 5, at most five kept).

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_raw.h"
#include "game/ui/ui_game.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr int32_t kAlertMail = 5;  // the alert kind that is counted
constexpr uint32_t kMaxMail = 5;
constexpr uint32_t kMaxAlerts = 100;

// playerAlertsSave: the description component each alert kind (1 to 5) is saved into (types 12 to 16, version 3), and
// where in it the alert goes (the first kind's 4 bytes past the data, the others' at the data).
constexpr uint32_t kFirstSavedKind = 1;
constexpr uint32_t kSavedKinds = 5;
constexpr uint32_t kFirstAlertComponent = 12;
constexpr uint32_t kAlertComponentVersion = 3;
constexpr uint32_t kFirstKindSkip = 4;

playerAlertEntry_s* EntryAt(ds::dsList_s* list, uint32_t index) {
  return reinterpret_cast<playerAlertEntry_s*>(list->base + list->blockSize * index);
}

// Native only: the mod tags in an alert's bytes beside them by key (docs/native_tags.md 3.9). An alert about a missing
// mod's species keeps its place and names the null tag.
void SerialiseAlertTags(serialiseStream_s* stream, playerAlertEntry_s* entry) {
  auto* const bytes = reinterpret_cast<uint8_t*>(entry->savedAlert.get());
  tags::RawTags found;
  if (stream->streamType == serialise::kStreamWrite && tags::AnyModTags()) {
    ui::uiGameAlertSavedVisitTags(bytes, 0, [&](uint32_t at) { tags::NoteWord(&found, bytes, at, tags::RawRole::kReference); });
  }
  tags::RWRawTags(stream, &found);
  if (stream->streamType == serialise::kStreamRead) {
    tags::RestoreWords(bytes, entry->size, found);
  }
}

}  // namespace

// playerAlertsClear(alerts): every alert freed and removed from the last on (the original inlines dsListRemoveBlock),
// and the mail count cleared.
void playerAlertsClear(playerAlerts_s* alerts) {
  while (alerts->items->top.get() != alerts->items->base.get()) {
    ds::dsList_s* list = alerts->items;
    playerAlertEntry_s* entry = reinterpret_cast<playerAlertEntry_s*>(list->top - list->blockSize);
    gl::glMemFree(entry->savedAlert);
    ds::dsListRemoveBlock(alerts->items, entry);
  }
  alerts->mailCount = 0;
}
DETIP_NATIVE(sub_8252AA10, playerAlertsClear);

// playerAlertsAddAlert(alerts, alert): a copy of the alert added at the end. A new mail first drops the oldest mail
// when five are there; a full list (100) drops its oldest alert.
void playerAlertsAddAlert(playerAlerts_s* alerts, const ui::uiGameAlertSaved_s* alert) {
  if (ui::uiGameAlertSavedGetKind(alert) == kAlertMail && alerts->mailCount == kMaxMail) {
    ds::dsList_s* list = alerts->items;
    uint8_t* const top = list->top;
    for (uint8_t* block = list->base; block < top; block += sizeof(playerAlertEntry_s)) {
      playerAlertEntry_s* entry = reinterpret_cast<playerAlertEntry_s*>(block);
      if (ui::uiGameAlertSavedGetKind(entry->savedAlert) == kAlertMail) {
        alerts->mailCount = kMaxMail - 1;
        gl::glMemFree(entry->savedAlert);
        ds::dsListRemoveBlock(alerts->items, entry);
        break;
      }
    }
  }
  ds::dsList_s* list = alerts->items;
  if (list->listSize >= kMaxAlerts) {
    playerAlertEntry_s* oldest = EntryAt(list, 0);
    if (ui::uiGameAlertSavedGetKind(oldest->savedAlert) == kAlertMail) {
      --alerts->mailCount;
    }
    gl::glMemFree(oldest->savedAlert);
    ds::dsListRemoveBlock(alerts->items, oldest);
  }
  playerAlertEntry_s* entry = static_cast<playerAlertEntry_s*>(ds::dsListInsert(&alerts->items));
  ui::uiGameAlertSaved_s* copy = ui::uiGameAlertSavedDupe(alert);
  entry->savedAlert = copy;
  entry->size = ui::uiGameAlertSavedGetSize(copy);
  if (ui::uiGameAlertSavedGetKind(copy) == kAlertMail) {
    ++alerts->mailCount;
  }
}
DETIP_NATIVE(sub_8252AAB8, playerAlertsAddAlert);

// playerAlert_Serialise(stream, entry) (name proposed): an alert's size, then its saved bytes (allocated first when
// reading). Returns 1.
int32_t playerAlert_Serialise(serialiseStream_s* stream, playerAlertEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerAlertEntry_s));
  serialise::RWInt(stream, &entry->size, "size");
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    entry->savedAlert = static_cast<ui::uiGameAlertSaved_s*>(gl::glMemAlloc(entry->size));
  }
  serialise::RWBlock(stream, entry->savedAlert, entry->size, "savedAlert");
  SerialiseAlertTags(stream, entry);
  return 1;
}
DETIP_NATIVE(sub_8252ABC0, playerAlert_Serialise);

// playerAlerts_Serialise(stream, alerts): the alerts through the dsList serialise loop, then the mail count. Returns 1.
int32_t playerAlerts_Serialise(serialiseStream_s* stream, playerAlerts_s* alerts) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerAlerts_s));
  for (uint8_t* entry = ds::dsListSerialiseInitX(stream, &alerts->items, sizeof(playerAlertEntry_s), "items", 0); entry != nullptr; entry = ds::dsListSerialiseLoopX(stream, alerts->items, entry)) {
    playerAlert_Serialise(stream, reinterpret_cast<playerAlertEntry_s*>(entry));
  }
  serialise::RWInt(stream, &alerts->mailCount, "mailCount");
  return 1;
}
DETIP_NATIVE(sub_8252ACA0, playerAlerts_Serialise);

// playerAlertsSave(alerts, desc): each alert of a saved kind copied whole (its size from the alert) into a new
// description component of that kind's type.
void playerAlertsSave(playerAlerts_s* alerts, desc::descList_s* desc) {
  const uint32_t count = alerts->items->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    const ui::uiGameAlertSaved_s* alert = EntryAt(alerts->items, index)->savedAlert;
    const uint32_t kind = static_cast<uint32_t>(ui::uiGameAlertSavedGetKind(alert)) - kFirstSavedKind;
    if (kind > kSavedKinds - 1) {
      continue;
    }
    uint8_t* component = desc::descComAdd(desc, kFirstAlertComponent + kind, kAlertComponentVersion);
    if (component == nullptr) {
      continue;
    }
    const uint32_t size = ui::uiGameAlertSavedGetSize(alert);
    uint8_t* data = component + desc::kDescComData + (kind == 0 ? kFirstKindSkip : 0u);
    if (size != 0 && static_cast<const void*>(data) != static_cast<const void*>(alert)) {
      std::memcpy(data, alert, size);
    }
  }
}
DETIP_NATIVE(sub_8252A820, playerAlertsSave);

}  // namespace detip::native::player
