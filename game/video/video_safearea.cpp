// video_safearea, native: the output's present parameters and the safe area: the screen rectangles the HUD keeps
// inside, from the back buffer's size.

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/video/video.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::video {

namespace {

constexpr int32_t kMode720p = 2;
constexpr int32_t kMode480p = 1;

constexpr uint32_t kBackBufferFormat = 0x28280106u;    // D3DFMT_A8R8G8B8 (+8)
constexpr uint32_t kDepthStencilFormat = 0x1A220197u;  // D3DFMT_D24S8 (+40)

constexpr float kWideVerticalShare = std::bit_cast<float>(0x3F6E147Bu);  // 0x821614A0, 0.93
constexpr float kTitleShare = std::bit_cast<float>(0x3F666666u);         // 0x82048198, 0.9
constexpr float kInnerMargin = 25.0f;                                    // 0x8212D030
constexpr float kOuterMargin = 12.5f;                                    // 0x8216149C

// The horizontal share of the safe area (0x82BF7BF8, a setting; 0.85 at start).
float& SafeAreaShare() {
  static float share = std::bit_cast<float>(0x3F59999Au);
  return share;
}

// A back buffer dimension (an unsigned word of the params) as a float, as the original converts it.
float Dimension(uint32_t value) {
  return static_cast<float>(value);
}

}  // namespace

// meCreatePresentParams(settings, params): the present parameters cleared and set for the output: 1280 by 720 in 720p,
// else 640 by 480, A8R8G8B8 with a D24S8 depth buffer, one back buffer, the presentation interval from the settings'
// +31 (immediate when it is set).
void meCreatePresentParams(const videoParams_s* settings, videoPresentParams_s* params) {
  std::memset(params, 0, sizeof(*params));
  const int32_t mode = static_cast<int32_t>(videoMainGetWorkspace()->params.tiling);
  const bool hd = mode != kMode480p && mode == kMode720p;
  uint32_t* const word = params->words;
  word[0] = hd ? 1280 : 640;
  word[1] = hd ? 720 : 480;
  word[11] = settings->wideScreen != 0 ? 0 : 1;
  word[3] = 0;
  word[9] = 0;
  word[6] = 1;
  word[4] = 0;
  word[2] = kBackBufferFormat;
  word[10] = kDepthStencilFormat;
  word[13] = 2;
  word[14] = 1;
  word[15] = 1;
}
DETIP_NATIVE(sub_8229BF20, meCreatePresentParams);

// videoSafeAreaUpdateFromParams(params): the safe area from the back buffer's size into the render globals: the action
// safe size, the title safe size, the smaller of each, the margins around it and the rectangles inside and outside it.
// As on the guest, the horizontal sizes come from the params' +8 (the height) and the vertical ones from +4 (the
// width).
void videoSafeAreaUpdateFromParams(videoParams_s* params) {
  videoMainWorkspace_s* workspace = videoMainGetWorkspace();
  videoSafeArea_s& area = workspace->safeArea;
  const float share = SafeAreaShare();
  const float verticalShare = workspace->params.deviceUnset != 0 ? kWideVerticalShare : share;
  const float actionWidth = Dimension(params->height) * share;
  area.actionWidth = actionWidth;
  const float actionHeight = Dimension(params->width) * verticalShare;
  area.actionHeight = actionHeight;
  const float titleWidth = Dimension(params->height) * kTitleShare;
  area.titleWidth = titleWidth;
  const float titleHeight = Dimension(params->width) * kTitleShare;
  area.titleHeight = titleHeight;
  const float safeWidth = std::min(actionWidth, titleWidth);
  area.safeWidth = safeWidth;
  const float safeHeight = std::min(titleHeight, actionHeight);
  area.safeHeight = safeHeight;
  const float width = Dimension(params->height);
  const float height = Dimension(params->width);
  area.marginX = (width - safeWidth) * 0.5f;
  area.marginY = (height - safeHeight) * 0.5f;
  area.innerWidth = safeWidth - kInnerMargin;
  area.innerHeight = safeHeight - kInnerMargin;
  area.right = safeWidth * 0.5f + area.marginX;
  area.outerLeft = area.marginX + kOuterMargin;
  area.right2 = area.right;
  const float width2 = Dimension(params->height);
  const float height2 = Dimension(params->width);
  area.bottom = safeHeight * 0.5f + area.marginY;
  area.outerTop = area.marginY + kOuterMargin;
  area.bottom2 = area.bottom;
  area.farY = height2 - (height2 - safeHeight) * 0.5f;
  area.farX = width2 - (width2 - safeWidth) * 0.5f;
  area.outerBottom = area.farY - kOuterMargin;
  area.outerRight = area.farX - kOuterMargin;
}
DETIP_NATIVE(sub_8229C020, videoSafeAreaUpdateFromParams);

}  // namespace detip::native::video
