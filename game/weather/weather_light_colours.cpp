// weather_light_colours, native: the weather's hourly colour tables read out of textures (0x822A5AE8 and 0x822A62E8,
// converted from the IDB): a texel an hour from the left, as colours of 0 to 1. The console locked the open texture's
// texels; natively they come from the installed file, so the texture asset is not opened.

#include "core/native.h"
#include "game/render/render_device.h"
#include "game/weather/weather_pending.h"

namespace detip::native::weather {

namespace {

constexpr uint32_t kHours = 24;
constexpr float kInverseByteScale = 0.0039215689f;

// The rows read: the light textures' two, and the sky ramp's lowest and the one half way up.
constexpr uint32_t kRowA = 0;
constexpr uint32_t kRowB = 1;
constexpr uint32_t kRowSkyLow = 0;
constexpr uint32_t kRowSkyHigh = 64;

void ReadRow(render::TextureId texture, uint32_t row, HourlyTable* table) {
  uint32_t texels[kHours];
  if (table == nullptr || !render::renderReadInstalledTexels(texture, row, kHours, texels)) {
    return;
  }
  for (uint32_t hour = 0; hour < kHours; ++hour) {
    const auto channel = [&](uint32_t shift) { return static_cast<float>((texels[hour] >> shift) & 0xFFu) * kInverseByteScale; };
    (*table)[hour] = {channel(16), channel(8), channel(0), channel(24)};
  }
}

}  // namespace

// weatherExtractLightColours(aid, tableA, tableB): the texture's first row into tableA and its second into tableB, each
// when asked for; both left as they are without the texture.
void weatherExtractLightColours(const char* aid, HourlyTable* tableA, HourlyTable* tableB) {
  const render::TextureId texture = render::renderFindInstalledTexture(0, aid);
  ReadRow(texture, kRowA, tableA);
  ReadRow(texture, kRowB, tableB);
}
DETIP_NATIVE(sub_822A5AE8, weatherExtractLightColours);

// weatherExtractHighLowSkyColours(aid, high, low): the sky ramp's first row into low and its row half way up into high.
void weatherExtractHighLowSkyColours(const char* aid, HourlyTable* high, HourlyTable* low) {
  const render::TextureId texture = render::renderFindInstalledTexture(0, aid);
  ReadRow(texture, kRowSkyLow, low);
  ReadRow(texture, kRowSkyHigh, high);
}
DETIP_NATIVE(sub_822A62E8, weatherExtractHighLowSkyColours);

}  // namespace detip::native::weather
