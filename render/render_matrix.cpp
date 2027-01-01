#include "render/render_matrix.h"

#include <cmath>
#include <utility>

namespace detip::native::render {

void MultiplyRows(const float a[4][4], const float b[4][4], double out[4][4]) {
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = double(a[r][0]) * b[0][c] + double(a[r][1]) * b[1][c] + double(a[r][2]) * b[2][c] + double(a[r][3]) * b[3][c];
    }
  }
}

bool InvertRows(const double in[4][4], float out[4][4]) {
  double a[4][8];
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      a[r][c] = in[r][c];
      a[r][c + 4] = r == c ? 1.0 : 0.0;
    }
  }
  for (int c = 0; c < 4; ++c) {
    int pivot = c;
    for (int r = c + 1; r < 4; ++r) {
      if (std::abs(a[r][c]) > std::abs(a[pivot][c])) pivot = r;
    }
    if (std::abs(a[pivot][c]) < 1e-30) {
      return false;
    }
    if (pivot != c) {
      for (int k = 0; k < 8; ++k) std::swap(a[c][k], a[pivot][k]);
    }
    const double scale = 1.0 / a[c][c];
    for (int k = 0; k < 8; ++k) a[c][k] *= scale;
    for (int r = 0; r < 4; ++r) {
      if (r == c) continue;
      const double factor = a[r][c];
      for (int k = 0; k < 8; ++k) a[r][k] -= factor * a[c][k];
    }
  }
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) out[r][c] = float(a[r][c + 4]);
  }
  return true;
}

bool InverseViewProjection(const View& view, float out[4][4]) {
  double view_projection[4][4];
  MultiplyRows(view.view.m, view.projection.m, view_projection);
  return InvertRows(view_projection, out);
}

}  // namespace detip::native::render
