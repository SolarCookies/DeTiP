// ml_colour, native: a colour as text.

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rest.h"

namespace detip::native::ml {

namespace {

constexpr uint32_t kTextSize = 16;
constexpr uint32_t kRgbDigits = 6;

}  // namespace

// mlColourToHexString(colour, text): the colour's red, green and blue as six lower case hex digits (its eight digits
// written, then cut before the alpha). Returns text. (The guest returns what glStringSupportIntToChar left in r3.)
char* mlColourToHexString(uint32_t colour, char* text) {
  text[0] = 0;
  gl::glStringSupportIntToChar(text, kTextSize, colour);
  text[kRgbDigits] = 0;
  return text;
}
DETIP_NATIVE(sub_822422A0, mlColourToHexString);

}  // namespace detip::native::ml
