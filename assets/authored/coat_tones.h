#pragma once

// How light a pinata's coat is, by how much of its surface is as light, and from where on a wild one's is white
// (docs/native_fabric_models.md, 4, Wild). The game draws the coat of a wild pinata in black and white: what is lighter than
// its model's cutoff is white and the rest is black.

#include <array>
#include <cstddef>

namespace detip::native::assets::authored {

class CoatTones {
 public:
  // `light` is the middle of a colour's red, green and blue, 0 to 1.
  void Add(double light, double area);

  // From where on it is white: between two of its own colours, so that its pattern is seen, with a share of white as the
  // game's own pinatas have. All of a coat of one colour is black.
  double WildCut() const;
  // The same for a share of white that is given, as near to it as its colours allow.
  double WildCutFor(double white) const;

 private:
  static constexpr size_t kTones = 256;

  double Whole() const;

  std::array<double, kTones> areas_{};
};

}  // namespace detip::native::assets::authored
