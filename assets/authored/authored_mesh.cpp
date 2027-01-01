#include "assets/authored/authored_mesh.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace detip::native::assets::authored {

namespace {

constexpr float kHeldBy = 1e-4f;    // the least weight that is more than a rounding
constexpr double kSmallest = 1e-15;  // a determinant that is none

// The normals of a mesh that has none: those of the triangles about each vertex, the larger counting for more.
std::vector<Vec3> NormalsOf(const GltfPart& part) {
  std::vector<Vec3> normals(part.positions.size());
  for (size_t t = 0; t < part.triangles.size(); t += 3) {
    const Vec3& a = part.positions[part.triangles[t]];
    const Vec3 across = Cross(part.positions[part.triangles[t + 1]] - a, part.positions[part.triangles[t + 2]] - a);
    for (size_t corner = 0; corner < 3; ++corner) {
      Vec3& normal = normals[part.triangles[t + corner]];
      normal = normal + across;
    }
  }
  for (Vec3& normal : normals) {
    normal = Normalised(normal, {0.0, 1.0, 0.0});
  }
  return normals;
}

// What holds a vertex, by the rig's joints, the most first and one in all; the mesh's own joint for one that nothing holds.
void HoldVertex(const GltfPart& part, size_t v, const GltfSkin* skin, const Rig& rig, uint32_t own, Vertex& vertex) {
  std::vector<std::pair<float, uint16_t>> held;
  float sum = 0.0f;
  for (size_t i = 0; skin != nullptr && v < part.joints.size() && i < kInfluences; ++i) {
    if (const float weight = part.weights[v][i]; weight > kHeldBy && part.joints[v][i] < skin->joints.size()) {
      held.emplace_back(weight, static_cast<uint16_t>(rig.JointOf(skin->joints[part.joints[v][i]])));
      sum += weight;
    }
  }
  if (held.empty()) {
    held.emplace_back(1.0f, static_cast<uint16_t>(own));
    sum = 1.0f;
  }
  std::ranges::stable_sort(held, std::greater<>(), &std::pair<float, uint16_t>::first);
  for (size_t i = 0; i < held.size(); ++i) {
    vertex.weights[i] = held[i].first / sum;
    vertex.joints[i] = held[i].second;
  }
}

// The piece a part of a mesh goes to: the last of its material and switches, while there is room in it.
Piece& PieceFor(uint32_t material, const std::vector<ModelSwitch>& shownWhen, size_t vertices, std::vector<Piece>& pieces) {
  for (auto piece = pieces.rbegin(); piece != pieces.rend(); ++piece) {
    if (piece->material == material && piece->shownWhen == shownWhen && piece->vertices.size() + vertices <= kMostVertices) {
      return *piece;
    }
  }
  return pieces.emplace_back(Piece{.material = material, .shownWhen = shownWhen});
}

// How far each of the model's blend shapes moves a vertex. Two keys of one mesh can be one shape, as a left and a right eye's.
std::vector<Vec3> ShapesOf(const GltfPart& part, size_t v, uint32_t mesh, const ShapePlan& plan, const Transform& bind) {
  std::vector<Vec3> shapes;
  for (size_t key = 0; key < part.shapes.size(); ++key) {
    const uint32_t target = plan.TargetOf(mesh, key);
    const Vec3& moved = part.shapes[key][v];
    if (target == kNone || Length(moved) == 0.0) {
      continue;
    }
    shapes.resize(plan.targets.size());
    shapes[target] = shapes[target] + bind.Turn(moved);
  }
  return shapes;
}

// The triangles of a piece that are asked for, by the place of each one's first corner, with the vertices they need.
Piece Taken(const Piece& piece, uint32_t material, const std::function<bool(size_t first)>& wanted) {
  Piece taken{.material = material, .shownWhen = piece.shownWhen};
  std::vector<uint32_t> places(piece.vertices.size(), kNone);
  for (size_t t = 0; t < piece.triangles.size(); t += 3) {
    if (!wanted(t)) {
      continue;
    }
    for (size_t corner = t; corner < t + 3; ++corner) {
      uint32_t& place = places[piece.triangles[corner]];
      if (place == kNone) {
        place = static_cast<uint32_t>(taken.vertices.size());
        taken.vertices.push_back(piece.vertices[piece.triangles[corner]]);
      }
      taken.triangles.push_back(static_cast<uint16_t>(place));
    }
  }
  return taken;
}

}  // namespace

bool Piece::Plain() const {
  return std::ranges::none_of(shownWhen, [](const ModelSwitch& each) { return each.on != 0; });
}

size_t PlainFirst(std::vector<Piece>& pieces) {
  const auto rest = std::ranges::stable_partition(pieces, &Piece::Plain);
  return pieces.size() - rest.size();
}

std::span<const Piece> PlainOf(std::span<const Piece> pieces) {
  return pieces.first(static_cast<size_t>(std::ranges::find_if_not(pieces, &Piece::Plain) - pieces.begin()));
}

bool TakePieces(const GltfFile& file, const Rig& rig, const PieceSettings& settings, std::vector<Piece>& out, std::vector<std::string>& notes, std::string* why) {
  out.clear();
  for (uint32_t n = 0; n < file.nodes.size(); ++n) {
    const GltfNode& node = file.nodes[n];
    if (node.mesh == kNone) {
      continue;
    }
    const GltfSkin* const skin = node.skin != kNone ? &file.skins[node.skin] : nullptr;
    const Transform bind = skin != nullptr ? rig.ToGame() : rig.BindOf(n);
    if (!(std::fabs(bind.Determinant()) > kSmallest)) {
      *why = std::format("mesh \"{}\" stands at a scale of nothing", file.meshes[node.mesh].name);
      return false;
    }
    const Transform back = Inverse(bind);
    const bool inside = bind.Determinant() < 0.0;  // it mirrors: its triangles would face in
    for (const GltfPart& part : file.meshes[node.mesh].parts) {
      if (part.triangles.empty()) {
        continue;
      }
      if (part.positions.size() > kMostVertices) {
        *why = std::format("mesh \"{}\" has {} vertices of one material, and {} is the most", file.meshes[node.mesh].name, part.positions.size(), kMostVertices);
        return false;
      }
      if (part.uvs.empty()) {
        notes.push_back(std::format("mesh \"{}\" has no UV map: its pictures are one colour all over", file.meshes[node.mesh].name));
      }
      const std::vector<Vec3> normals = part.normals.empty() ? NormalsOf(part) : part.normals;
      Piece& piece = PieceFor(part.material, n < settings.shownWhen.size() ? settings.shownWhen[n] : std::vector<ModelSwitch>(), part.positions.size(), out);
      const size_t first = piece.vertices.size();
      for (size_t v = 0; v < part.positions.size(); ++v) {
        Vertex& vertex = piece.vertices.emplace_back();
        vertex.place = bind.Apply(part.positions[v]);
        vertex.normal = Normalised(Vec3{Dot(back.axis[0], normals[v]), Dot(back.axis[1], normals[v]), Dot(back.axis[2], normals[v])}, {0.0, 1.0, 0.0});
        vertex.uv = part.uvs.empty() ? std::array{0.0f, 0.0f} : part.uvs[v];
        HoldVertex(part, v, skin, rig, rig.JointOf(n), vertex);
        vertex.shapes = ShapesOf(part, v, node.mesh, settings.shapes, bind);
      }
      for (size_t t = 0; t < part.triangles.size(); t += 3) {
        const size_t corners[3] = {first + part.triangles[t], first + part.triangles[t + (inside ? 2 : 1)], first + part.triangles[t + (inside ? 1 : 2)]};
        for (const size_t corner : corners) {
          piece.triangles.push_back(static_cast<uint16_t>(corner));
        }
      }
    }
  }
  if (out.empty()) {
    *why = "it has no mesh with triangles";
    return false;
  }
  for (const Piece& piece : out) {
    std::set<uint16_t> joints;
    for (const Vertex& vertex : piece.vertices) {
      joints.insert(vertex.joints.begin(), vertex.joints.end());
    }
    if (joints.size() > kMostJoints) {
      *why = std::format("one of its materials is moved by {} bones, and {} is the most: use two materials", joints.size(), kMostJoints);
      return false;
    }
  }
  return true;
}

void SplitPieces(std::vector<Piece>& pieces, uint32_t from, uint32_t to, const std::function<bool(const Triangle& corners)>& belongs) {
  std::vector<Piece> kept;
  std::vector<Piece> parts;
  for (Piece& piece : pieces) {
    if (piece.material != from) {
      kept.push_back(std::move(piece));
      continue;
    }
    const auto isPart = [&](size_t first) { return belongs({&piece.vertices[piece.triangles[first]], &piece.vertices[piece.triangles[first + 1]], &piece.vertices[piece.triangles[first + 2]]}); };
    Piece rest = Taken(piece, from, [&](size_t first) { return !isPart(first); });
    Piece part = Taken(piece, to, isPart);
    if (!rest.triangles.empty()) {
      kept.push_back(std::move(rest));
    }
    if (!part.triangles.empty()) {
      parts.push_back(std::move(part));
    }
  }
  std::ranges::move(parts, std::back_inserter(kept));
  pieces = std::move(kept);
}

namespace {

// The place each vertex is at, by a number. Vertices at one place are one: a seam of the UV map or a hard edge has several.
std::vector<uint32_t> PlacesOf(const Piece& piece) {
  std::map<std::array<double, 3>, uint32_t> places;
  std::vector<uint32_t> placeOf;
  for (const Vertex& vertex : piece.vertices) {
    placeOf.push_back(places.try_emplace({vertex.place.x, vertex.place.y, vertex.place.z}, static_cast<uint32_t>(places.size())).first->second);
  }
  return placeOf;
}

}  // namespace

std::vector<Piece> PartsOf(const Piece& piece) {
  const std::vector<uint32_t> placeOf = PlacesOf(piece);
  std::vector<uint32_t> above(piece.vertices.size());  // for every place another it is joined to, itself at the top
  std::iota(above.begin(), above.end(), 0u);
  const auto topOf = [&above](uint32_t place) {
    while (above[place] != place) {
      place = above[place] = above[above[place]];
    }
    return place;
  };
  const auto partOf = [&](size_t corner) { return topOf(placeOf[piece.triangles[corner]]); };
  for (size_t t = 0; t < piece.triangles.size(); t += 3) {
    above[partOf(t + 1)] = partOf(t);
    above[partOf(t + 2)] = partOf(t);
  }
  std::vector<uint32_t> tops;
  for (size_t t = 0; t < piece.triangles.size(); t += 3) {
    if (std::ranges::find(tops, partOf(t)) == tops.end()) {
      tops.push_back(partOf(t));
    }
  }
  std::vector<Piece> parts;
  for (const uint32_t top : tops) {
    parts.push_back(Taken(piece, piece.material, [&](size_t first) { return partOf(first) == top; }));
  }
  return parts;
}

bool IsClosed(const Piece& piece) {
  const std::vector<uint32_t> placeOf = PlacesOf(piece);
  std::map<std::pair<uint32_t, uint32_t>, int32_t> open;  // for every edge, how much more often it is gone along one way than back
  for (size_t t = 0; t < piece.triangles.size(); t += 3) {
    for (size_t corner = 0; corner < 3; ++corner) {
      const uint32_t from = placeOf[piece.triangles[t + corner]];
      const uint32_t to = placeOf[piece.triangles[t + (corner + 1) % 3]];
      open[std::minmax(from, to)] += from < to ? 1 : from > to ? -1 : 0;
    }
  }
  return std::ranges::all_of(open, [](const auto& edge) { return edge.second == 0; });
}

void Box::Add(const Vec3& point) {
  for (size_t axis = 0; axis < 3; ++axis) {
    low[axis] = std::min(low[axis], point[axis]);
    high[axis] = std::max(high[axis], point[axis]);
  }
}

Vec3 PosedPlace(const Vertex& vertex, std::span<const Transform> pose) {
  Vec3 place;
  for (size_t i = 0; i < kInfluences; ++i) {
    if (vertex.weights[i] > 0.0f) {
      place = place + pose[vertex.joints[i]].Apply(vertex.place) * vertex.weights[i];
    }
  }
  return place;
}

Box BoxOf(std::span<const Piece> pieces, const std::function<bool(uint32_t joint)>& holds) {
  Box box;
  for (const Piece& piece : pieces) {
    for (const Vertex& vertex : piece.vertices) {
      if (holds(vertex.joints[0])) {
        box.Add(vertex.place);
      }
    }
  }
  return box;
}

}  // namespace detip::native::assets::authored
