// game_digitalobjects_settings, native: the crates and the queued offers written into one buffer for the profile
// (stage 1 game/game_digitalobjects/game_digitalobjects_settings.cpp; gameDigitalObjectsLoadSettings reads it back).
// The buffer's layout is in game_digitalobjects.h.

#include <cstring>

#include "core/native.h"
#include "game/game/game_digitalobjects.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::game {

// gameDigitalObjectsSettingsOutputToBuffer(size): every crate and every queued offer written into a buffer it
// allocates, its size into *size. Returns the buffer.
uint8_t* gameDigitalObjectsSettingsOutputToBuffer(uint32_t* size) {
  const gameDigitalObjectsWorkspace_s* workspace = gameDigitalObjectsGetWorkspace();
  const auto* const firstCrate = reinterpret_cast<const support::supportPinataCrate_s*>(workspace->crates.base.get());
  const auto* const cratesEnd = reinterpret_cast<const support::supportPinataCrate_s*>(workspace->crates.top.get());

  *size = kSettingsHeadBytes;
  uint32_t crates = 0;
  if (firstCrate < cratesEnd) {
    crates = static_cast<uint32_t>(cratesEnd - firstCrate);
    uint32_t total = kSettingsHeadBytes;
    for (const support::supportPinataCrate_s* crate = firstCrate; crate < cratesEnd; ++crate) {
      total = crate->dataSize + total + kSettingsCrateRecordBytes;
    }
    *size = total;
  }
  uint32_t offers = 0;
  const auto* const firstOffer = reinterpret_cast<const gameDigitalObjectsOffer_s*>(workspace->offers.base.get());
  const auto* const offersEnd = reinterpret_cast<const gameDigitalObjectsOffer_s*>(workspace->offers.top.get());
  for (const gameDigitalObjectsOffer_s* offer = firstOffer; offer < offersEnd; ++offer) {
    if (offer->state < kOfferShown) {
      ++offers;
      *size = offer->dataSize + *size + kSettingsOfferRecordBytes;
    }
  }

  auto* const buffer = static_cast<uint8_t*>(gl::glMemAlloc(*size));
  const uint32_t total = *size;
  std::memcpy(buffer + 4, &offers, sizeof(offers));
  std::memcpy(buffer + 0, &crates, sizeof(crates));
  std::memcpy(buffer + 8, &total, sizeof(total));
  uint8_t* cursor = buffer + kSettingsHeadBytes;
  for (const support::supportPinataCrate_s* crate = firstCrate; crate < cratesEnd; ++crate) {
    gameDigitalObjectsCrateRecord_s record{};
    record.dataSize = crate->dataSize;
    record.header = crate->header;
    std::memcpy(record.name, crate->name, sizeof(record.name));
    std::memcpy(cursor, &record, sizeof(record));
    cursor += kSettingsCrateRecordBytes;
    if (crate->dataSize != 0) {
      std::memcpy(cursor, crate->data.get(), crate->dataSize);
    }
    cursor += crate->dataSize;
  }
  for (const gameDigitalObjectsOffer_s* offer = firstOffer; offer < offersEnd; ++offer) {
    if (offer->state >= kOfferShown) {
      continue;
    }
    gameDigitalObjectsOfferRecord_s record{};
    record.state = offer->state;
    record.dataSize = offer->dataSize;
    record.kind = offer->kind;
    record.id = offer->id;
    std::memcpy(record.name, offer->name, sizeof(record.name));
    record.flags = offer->flags;
    std::memcpy(cursor, &record, sizeof(record));
    uint8_t* const data = cursor + kSettingsOfferRecordBytes;
    if (offer->dataSize != 0) {
      std::memcpy(data, offer->data.get(), offer->dataSize);
    }
    cursor = data + offer->dataSize;
  }
  return buffer;
}
DETIP_NATIVE(sub_824C8350, gameDigitalObjectsSettingsOutputToBuffer);

}  // namespace detip::native::game
