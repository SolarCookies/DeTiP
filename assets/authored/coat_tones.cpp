#include "assets/authored/coat_tones.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace detip::native::assets::authored {

namespace {

// The least and the most of the game's own furs that is white on a wild one, but for one in ten either way.
constexpr double kLeastWhite = 0.1;
constexpr double kMostWhite = 0.7;
// How far apart the light and the dark of a coat are at least to be two colours and not one with a grain.
constexpr double kTwoColours = 0.04;

}  // namespace

void CoatTones::Add(double light, double area) {
  areas_[static_cast<size_t>(std::lround(std::clamp(light, 0.0, 1.0) * (kTones - 1)))] += area;
}

double CoatTones::Whole() const {
  return std::accumulate(areas_.begin(), areas_.end(), 0.0);
}

double CoatTones::WildCut() const {
  const double whole = Whole();
  double sum = 0.0;
  for (size_t tone = 0; tone < kTones; ++tone) {
    sum += areas_[tone] * static_cast<double>(tone);
  }

  // Of all cuts the one whose two sides are the furthest apart for what there is of each (Otsu's). Where nothing lies between
  // two colours every cut is as good, and the middle one is taken.
  double best = 0.0;
  size_t first = kTones - 1;
  size_t last = kTones - 1;
  double dark = 0.0;
  double darkSum = 0.0;
  for (size_t tone = 0; tone + 1 < kTones; ++tone) {
    dark += areas_[tone];
    darkSum += areas_[tone] * static_cast<double>(tone);
    const double light = whole - dark;
    if (light < whole * kLeastWhite || light > whole * kMostWhite || !(dark > 0.0) || !(light > 0.0)) {
      continue;
    }
    const double apart = (sum - darkSum) / light - darkSum / dark;
    const double worth = apart * apart * dark * light;
    if (apart < kTwoColours * (kTones - 1) || worth < best) {
      continue;
    }
    if (worth > best) {
      first = tone;
    }
    best = worth;
    last = tone;
  }
  return (static_cast<double>(first + last) / 2.0 + 0.5) / (kTones - 1);
}

double CoatTones::WildCutFor(double white) const {
  // The share of white is the same all the way between two colours, and the middle is taken there too.
  const double whole = std::max(Whole(), 1e-9);
  double light = whole;
  double nearest = std::fabs(1.0 - white);
  double first = -1.0;  // the lightest tone that is black
  double last = -1.0;
  for (size_t tone = 0; tone < kTones; ++tone) {
    light -= areas_[tone];
    const double off = std::fabs(light / whole - white);
    if (off > nearest) {
      continue;
    }
    if (off < nearest) {
      first = static_cast<double>(tone);
    }
    nearest = off;
    last = static_cast<double>(tone);
  }
  return ((first + last) / 2.0 + 0.5) / (kTones - 1);
}

}  // namespace detip::native::assets::authored
