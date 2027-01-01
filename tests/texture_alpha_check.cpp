// DeTiP native: a self test of the lowest alpha read from a texture's data (render/textures/texture_alpha.h): one block of
// each format, clear, see through and solid.
//
// It takes no arguments, prints every failed check and exits 1 when any failed.

#include <cstdint>
#include <cstdio>
#include <vector>

#include "render/textures/texture_alpha.h"

namespace {

using detip::native::render::LowestAlpha;
using detip::native::render::rhi::Format;

int failures = 0;

void Check(const char* what, Format format, const std::vector<uint8_t>& data, int wanted) {
  const int lowest = LowestAlpha(data, format);
  if (lowest != wanted) {
    std::printf("FAILED: %s is %d, not %d\n", what, lowest, wanted);
    ++failures;
  }
}

}  // namespace

int main() {
  // Two 565 colours, then two bits a texel.
  Check("BC1 with four colours", Format::kBC1, {2, 0, 1, 0, 0xFF, 0xFF, 0xFF, 0xFF}, 255);
  Check("BC1 with three colours", Format::kBC1, {1, 0, 2, 0, 0xAA, 0xAA, 0xAA, 0xAA}, 255);
  Check("BC1 with a clear texel", Format::kBC1, {1, 0, 2, 0, 0, 0, 0, 0xC0}, 0);
  // Four bits a texel, then the colours.
  Check("BC2 solid", Format::kBC2, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0}, 255);
  Check("BC2 see through", Format::kBC2, {0xFF, 0xFF, 0x8F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0}, 136);
  // Two ends, three bits a texel, then the colours.
  Check("BC3 between two ends", Format::kBC3, {200, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 100);
  Check("BC3 with 0 and 255 unused", Format::kBC3, {90, 200, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 90);
  Check("BC3 with 0 used by the first texel", Format::kBC3, {90, 200, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0);
  Check("BC3 with 0 used by the last texel", Format::kBC3, {90, 200, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0, 0}, 0);
  Check("BC3 solid", Format::kBC3, {255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 255);
  // Every texel counts.
  Check("RGBA8", Format::kRGBA8, {1, 2, 3, 255, 4, 5, 6, 77}, 77);
  Check("a format without alpha", Format::kBC5, std::vector<uint8_t>(16), 255);
  Check("a format not read", Format::kBGRA4, std::vector<uint8_t>(2, 0xFF), 0);
  std::printf("%d failures\n", failures);
  return failures == 0 ? 0 : 1;
}
