// standard, native: the maths library's wrappers of the CRT's double functions.

#include <cmath>

#include "core/native.h"
#include "lib/maths/maths.h"

namespace detip::native::maths {

// mathTan(angle): the CRT's tan of the double, rounded to float.
float mathTan(double angle) {
  return static_cast<float>(std::tan(angle));
}
DETIP_NATIVE(sub_8292A210, mathTan);

}  // namespace detip::native::maths
