#pragma once

// The little geometry the authored models need (docs/native_fabric_models.md): vectors, quaternions and affine transforms of
// column vectors, as glTF has them, in doubles so that a skeleton's length in centimetres loses nothing on its way to the
// game's floats.

#include <array>
#include <cmath>

namespace detip::native::assets::authored {

struct Vec3 {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;

  double& operator[](size_t axis) { return axis == 0 ? x : axis == 1 ? y : z; }
  double operator[](size_t axis) const { return axis == 0 ? x : axis == 1 ? y : z; }
  Vec3 operator+(const Vec3& other) const { return {x + other.x, y + other.y, z + other.z}; }
  Vec3 operator-(const Vec3& other) const { return {x - other.x, y - other.y, z - other.z}; }
  Vec3 operator*(double by) const { return {x * by, y * by, z * by}; }
};

inline double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }
// The vector one long, or `fallback` for one of no length.
inline Vec3 Normalised(const Vec3& v, const Vec3& fallback) {
  const double length = Length(v);
  return length > 1e-12 ? v * (1.0 / length) : fallback;
}

struct Quat {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
  double w = 1.0;
};

inline double Dot(const Quat& a, const Quat& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline Quat Normalised(const Quat& q) {
  const double length = std::sqrt(Dot(q, q));
  return length > 1e-12 ? Quat{q.x / length, q.y / length, q.z / length, q.w / length} : Quat{};
}
// From a to b the short way.
inline Quat Slerp(const Quat& a, Quat b, double t) {
  double cosine = Dot(a, b);
  if (cosine < 0.0) {
    b = {-b.x, -b.y, -b.z, -b.w};
    cosine = -cosine;
  }
  double from = 1.0 - t;
  double to = t;
  if (cosine < 0.9995) {
    const double angle = std::acos(cosine);
    from = std::sin(from * angle) / std::sin(angle);
    to = std::sin(to * angle) / std::sin(angle);
  }
  return Normalised(Quat{a.x * from + b.x * to, a.y * from + b.y * to, a.z * from + b.z * to, a.w * from + b.w * to});
}

// An affine transform: the three columns its axes go to, then where its origin goes.
struct Transform {
  std::array<Vec3, 3> axis = {Vec3{1.0, 0.0, 0.0}, Vec3{0.0, 1.0, 0.0}, Vec3{0.0, 0.0, 1.0}};
  Vec3 origin;

  // Without the origin: a direction, or a difference of two points.
  Vec3 Turn(const Vec3& v) const { return axis[0] * v.x + axis[1] * v.y + axis[2] * v.z; }
  Vec3 Apply(const Vec3& point) const { return Turn(point) + origin; }
  // `other` first, then this.
  Transform operator*(const Transform& other) const { return {.axis = {Turn(other.axis[0]), Turn(other.axis[1]), Turn(other.axis[2])}, .origin = Apply(other.origin)}; }
  double Determinant() const { return Dot(axis[0], Cross(axis[1], axis[2])); }
};

inline Transform Moved(const Vec3& by) {
  Transform moved;
  moved.origin = by;
  return moved;
}

inline Transform FromParts(const Vec3& translation, const Quat& turn, const Vec3& scale) {
  const Quat q = Normalised(turn);
  Transform made;
  made.axis[0] = Vec3{1.0 - 2.0 * (q.y * q.y + q.z * q.z), 2.0 * (q.x * q.y + q.w * q.z), 2.0 * (q.x * q.z - q.w * q.y)} * scale.x;
  made.axis[1] = Vec3{2.0 * (q.x * q.y - q.w * q.z), 1.0 - 2.0 * (q.x * q.x + q.z * q.z), 2.0 * (q.y * q.z + q.w * q.x)} * scale.y;
  made.axis[2] = Vec3{2.0 * (q.x * q.z + q.w * q.y), 2.0 * (q.y * q.z - q.w * q.x), 1.0 - 2.0 * (q.x * q.x + q.y * q.y)} * scale.z;
  made.origin = translation;
  return made;
}

// The way back. Only of a transform whose determinant is not zero.
inline Transform Inverse(const Transform& of) {
  const double by = 1.0 / of.Determinant();
  const Vec3 rows[3] = {Cross(of.axis[1], of.axis[2]) * by, Cross(of.axis[2], of.axis[0]) * by, Cross(of.axis[0], of.axis[1]) * by};
  Transform back;
  back.axis = {Vec3{rows[0].x, rows[1].x, rows[2].x}, Vec3{rows[0].y, rows[1].y, rows[2].y}, Vec3{rows[0].z, rows[1].z, rows[2].z}};
  back.origin = back.Turn(of.origin) * -1.0;
  return back;
}

// The turn of three axes at right angles and one long.
inline Quat TurnOf(const std::array<Vec3, 3>& axis) {
  const double trace = axis[0].x + axis[1].y + axis[2].z;
  Quat q;
  if (trace > 0.0) {
    const double s = std::sqrt(trace + 1.0) * 2.0;
    q = {(axis[1].z - axis[2].y) / s, (axis[2].x - axis[0].z) / s, (axis[0].y - axis[1].x) / s, 0.25 * s};
  } else if (axis[0].x > axis[1].y && axis[0].x > axis[2].z) {
    const double s = std::sqrt(1.0 + axis[0].x - axis[1].y - axis[2].z) * 2.0;
    q = {0.25 * s, (axis[1].x + axis[0].y) / s, (axis[2].x + axis[0].z) / s, (axis[1].z - axis[2].y) / s};
  } else if (axis[1].y > axis[2].z) {
    const double s = std::sqrt(1.0 + axis[1].y - axis[0].x - axis[2].z) * 2.0;
    q = {(axis[1].x + axis[0].y) / s, 0.25 * s, (axis[2].y + axis[1].z) / s, (axis[2].x - axis[0].z) / s};
  } else {
    const double s = std::sqrt(1.0 + axis[2].z - axis[0].x - axis[1].y) * 2.0;
    q = {(axis[2].x + axis[0].z) / s, (axis[2].y + axis[1].z) / s, 0.25 * s, (axis[0].y - axis[1].x) / s};
  }
  return Normalised(q);
}

// A transform as a translation, a turn and a scale along its own axes. `skew` is how far from right angles the axes are,
// which those three cannot say: the cosine of the worst pair.
struct Parts {
  Vec3 translation;
  Quat turn;
  Vec3 scale;
  double skew = 0.0;
};

inline Parts PartsOf(const Transform& of) {
  Parts parts{.translation = of.origin, .turn = {}, .scale = {Length(of.axis[0]), Length(of.axis[1]), Length(of.axis[2])}};
  const Vec3 x = Normalised(of.axis[0], {1.0, 0.0, 0.0});
  const Vec3 along = Normalised(of.axis[1], {0.0, 1.0, 0.0});
  const Vec3 up = Normalised(of.axis[2], {0.0, 0.0, 1.0});
  parts.skew = std::fmax(std::fabs(Dot(x, along)), std::fmax(std::fabs(Dot(along, up)), std::fabs(Dot(up, x))));
  const Vec3 y = Normalised(along - x * Dot(x, along), {0.0, 1.0, 0.0});
  parts.turn = TurnOf({x, y, Cross(x, y)});
  return parts;
}

}  // namespace detip::native::assets::authored
