#include "assets/authored/body_shape.h"
#include "core/byte_text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

#include <nlohmann/json.hpp>

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

// Of the file: a header of three words, then two chunks, each its size, its kind and its bytes.
constexpr size_t kFirstChunk = 12;
constexpr size_t kChunkHead = 8;
constexpr const char* kSceneGraph = "DETIP_scenegraph";
constexpr uint32_t kFloats = 5126;  // what the accessors of a model are of: its vertices, and the triangles' corners
constexpr uint32_t kShorts = 5123;

// Of a model's scene graph: the units with its spheres and its joints by what they are, and the kinds of sphere.
constexpr uint32_t kUnitVolumes = 4;
constexpr uint32_t kUnitJoints = 8;
constexpr uint32_t kVolumeHead = 0;
constexpr uint32_t kVolumeBody = 1;
constexpr uint32_t kTouched = 4;  // a bit of what may touch a sphere
constexpr size_t kPlaceBack = 1;
constexpr size_t kPlaceHead = 4;
constexpr size_t kPlaceJaw = 5;
constexpr size_t kPlaceRightEye = 6;
constexpr size_t kPlaceLeftEye = 7;
constexpr uint32_t kNoPlace = 255;

constexpr uint32_t kFourBytes = 6;  // the format the joints of a vertex are stored in

constexpr double kGround = 0.15;     // a part this near the ground, of the body's height, is a foot
constexpr double kLeastFoot = 0.4;   // how much smaller or larger than the body's difference says a foot can be
constexpr double kMostFoot = 2.5;
constexpr double kMiddle = 0.05;     // of the body's size: what is this near the middle is on neither side
constexpr size_t kMiddleSide = 1;    // of the three sides, right, middle and left

int SideOf(const BodyShape& shape, uint32_t joint) {
  const double x = shape.joints[joint].Middle().x;
  const double middle = shape.body.radius * kMiddle;
  return x > middle ? 1 : x < -middle ? -1 : 0;
}

bool IsFace(const BodyShape& shape, uint32_t joint) {
  return joint == shape.headJoint || joint == shape.jawJoint || joint == shape.rightEyeJoint || joint == shape.leftEyeJoint;
}

bool IsAbove(const BodyShape& shape, uint32_t above, uint32_t joint) {
  while (joint < shape.parents.size() && joint != above) {
    joint = shape.parents[joint];
  }
  return joint == above;
}

// The joints of a side that stand on the ground, from the hindmost to the foremost. Of a leg whose joints are known to be one
// it is the uppermost that is near the ground as a whole, not a shin that reaches it or a toe.
std::vector<uint32_t> FeetOf(const BodyShape& shape, int side) {
  const Box whole = shape.Whole();
  const double ground = whole.low.y + whole.Size().y * kGround;
  std::vector<uint32_t> feet;
  for (uint32_t i = 0; i < shape.joints.size(); ++i) {
    if (!shape.joints[i].Empty() && !IsFace(shape, i) && i != shape.bodyJoint && SideOf(shape, i) == side && shape.joints[i].low.y < ground) {
      feet.push_back(i);
    }
  }
  const auto isNear = [&](uint32_t joint) { return shape.joints[joint].Middle().y < ground; };
  const std::vector<uint32_t> reaching = feet;
  std::erase_if(feet, [&](uint32_t joint) {
    return std::ranges::any_of(reaching, [&](uint32_t other) { return other != joint && (isNear(joint) ? isNear(other) && IsAbove(shape, other, joint) : IsAbove(shape, joint, other)); });
  });
  std::ranges::sort(feet, {}, [&shape](uint32_t joint) { return shape.joints[joint].Middle().z; });
  return feet;
}

// The joint of the second body that is where the first's is, measured in bodies from the middle of each.
uint32_t NearestJoint(const BodyShape& from, uint32_t joint, const BodyShape& to) {
  const auto at = [](const BodyShape& shape, uint32_t i) { return (shape.joints[i].Middle() - shape.body.centre) * (1.0 / shape.body.radius); };
  const Vec3 wanted = at(from, joint);
  const int side = SideOf(from, joint);
  uint32_t nearest = to.bodyJoint;
  double least = 1e30;
  for (uint32_t i = 0; i < to.joints.size(); ++i) {
    if (to.joints[i].Empty() || IsFace(to, i) || SideOf(to, i) != side) {
      continue;
    }
    if (const double far = Length(at(to, i) - wanted); far < least) {
      least = far;
      nearest = i;
    }
  }
  return nearest;
}

WornJoint BetweenBalls(WornPart part, uint32_t joint, const Ball& from, const Ball& to) {
  const double size = to.radius / from.radius;
  return {.part = part, .joint = joint, .size = size, .move = to.centre - from.centre * size, .centre = to.centre};
}

// Whether a part begins where the body is, as the root of a tail does, and is not only on the way behind it.
bool ReachesBody(const BodyShape& shape, uint32_t joint) {
  const Box& box = shape.joints[joint];
  const Vec3& centre = shape.body.centre;
  const Vec3 nearest = {std::clamp(centre.x, box.low.x, box.high.x), std::clamp(centre.y, box.low.y, box.high.y), std::clamp(centre.z, box.low.z, box.high.z)};
  return Length(nearest - centre) < shape.body.radius;
}

// The two eyes as one ball: between them, and as large as they are across.
std::optional<Ball> EyesOf(const BodyShape& shape) {
  Box eyes;
  for (const uint32_t eye : {shape.rightEyeJoint, shape.leftEyeJoint}) {
    if (eye >= shape.joints.size() || shape.joints[eye].Empty()) {
      return std::nullopt;
    }
    eyes.Add(shape.joints[eye].low);
    eyes.Add(shape.joints[eye].high);
  }
  return Ball{.centre = eyes.Middle(), .radius = eyes.Size().x / 2.0};
}

// From one foot, or one part of a leg or a tail, to another: over the same spot of the ground below it.
WornJoint BetweenParts(uint32_t joint, const Box& from, const Box& to, double bodies) {
  const auto width = [](const Box& box) { return (box.Size().x + box.Size().z) / 2.0; };
  const double size = width(from) > 0.0 ? std::clamp(width(to) / width(from), bodies * kLeastFoot, bodies * kMostFoot) : bodies;
  const auto below = [](const Box& box) { return Vec3{box.Middle().x, box.low.y, box.Middle().z}; };
  return {.part = WornPart::kLimb, .joint = joint, .size = size, .move = below(to) - below(from) * size, .centre = below(to)};
}

// One of the game's model files, as far as its vertices.
class ShapeReader {
 public:
  explicit ShapeReader(std::span<const uint8_t> file) : file_(file) {}

  std::optional<BodyShape> Read(std::string* why) {
    *why = "it is not one of the game's model files";
    if (!Open()) {
      return std::nullopt;
    }
    const json& graph = file_json_["extensions"][kSceneGraph];
    shape_.joints.resize(graph.value("num_joints", 0u));
    ReadUnits(graph["units"]);
    if (!graph["nodes"].empty()) {
      Walk(graph["nodes"], 0, {});
    }
    if (shape_.Whole().Empty()) {
      *why = "its model has no joint that holds anything";
      return std::nullopt;
    }
    FillIn();
    why->clear();
    return std::move(shape_);
  }

 private:
  // What some triangles are drawn with: their vertices, and the joints those have the numbers of.
  struct Above {
    std::vector<uint32_t> joints;
    const json* shader = nullptr;
    const json* vertices = nullptr;
  };

  uint32_t WordAt(size_t at) const {
    uint32_t word = 0;
    std::memcpy(&word, file_.data() + at, sizeof(word));
    return word;
  }

  bool Open() {
    if (file_.size() < kFirstChunk + kChunkHead) {
      return false;
    }
    const size_t start = kFirstChunk + kChunkHead;
    const size_t size = WordAt(kFirstChunk);
    if (size > file_.size() - start || file_.size() - start - size < kChunkHead) {
      return false;
    }
    const auto text = file_.subspan(start, size);
    file_json_ = json::parse(TextOf(text), nullptr, false);
    numbers_ = file_.subspan(start + size + kChunkHead);
    return file_json_.is_object() && file_json_.contains("extensions") && file_json_["extensions"].contains(kSceneGraph);
  }

  void ReadUnits(const json& units) {
    for (const json& unit : units) {
      if (unit["id"] == kUnitJoints && unit.contains("joint_map")) {
        const auto joint = [&map = unit["joint_map"]](size_t place) { return map.size() > place && map[place] != kNoPlace ? map[place].get<uint32_t>() : kNone; };
        shape_.headJoint = joint(kPlaceHead);
        shape_.bodyJoint = joint(kPlaceBack) != kNone ? joint(kPlaceBack) : 0;
        shape_.jawJoint = joint(kPlaceJaw);
        shape_.rightEyeJoint = joint(kPlaceRightEye);
        shape_.leftEyeJoint = joint(kPlaceLeftEye);
      }
      if (unit["id"] == kUnitVolumes && unit.contains("volumes")) {
        for (const json& volume : unit["volumes"]["volumes"]) {
          const uint32_t what = volume.value("switch", kNoPlace);
          if ((volume.value("surface_mask", 0u) & kTouched) == 0 || (what != kVolumeHead && what != kVolumeBody)) {
            continue;
          }
          // A long body has several: the largest is where things are worn.
          Ball& ball = what == kVolumeHead ? shape_.head : shape_.body;
          if (const double radius = volume["radius"]; radius > ball.radius) {
            ball = {.centre = {volume["centre"][0], volume["centre"][1], volume["centre"][2]}, .radius = radius};
          }
        }
      }
    }
  }

  void Walk(const json& nodes, uint32_t index, Above above) {
    const json& node = nodes[index];
    const std::string type = node["type"];
    if (type == "rigid_index") {
      above.joints = node["joints"].get<std::vector<uint32_t>>();
    } else if (type == "vertex_shader") {
      above.shader = &node;
    } else if (type == "vertex_buffer") {
      above.vertices = &node;
    } else if (node.contains("indices")) {
      TakeVertices(node["indices"], above);
    } else if (node.contains("lods") && !node["lods"].empty()) {
      TakeVertices(node["lods"][0]["accessor"], above);
    }
    for (const json& child : node["children"]) {
      Walk(nodes, child.get<uint32_t>(), above);
    }
  }

  // An accessor's numbers, `width` for each of its count; none when it is not of that kind or not all there.
  template <typename T>
  std::vector<T> NumbersOf(const json& accessorIndex, uint32_t kind, size_t width) const {
    const json& accessor = file_json_["accessors"][accessorIndex.get<size_t>()];
    const json& view = file_json_["bufferViews"][accessor["bufferView"].get<size_t>()];
    const size_t start = view.value("byteOffset", size_t{0}) + accessor.value("byteOffset", size_t{0});
    std::vector<T> numbers(accessor["count"].get<size_t>() * width);
    const size_t size = numbers.size() * sizeof(T);
    if (accessor["componentType"] != kind || view.contains("byteStride") || start > numbers_.size() || size > numbers_.size() - start) {
      return {};
    }
    std::memcpy(numbers.data(), numbers_.data() + start, size);
    return numbers;
  }

  std::vector<float> FloatsOf(const json& element, size_t width) const { return NumbersOf<float>(element["accessor"], kFloats, width); }

  // Each vertex of the triangles to the box of the joint that holds it most.
  void TakeVertices(const json& triangles, const Above& above) {
    if (above.shader == nullptr || above.vertices == nullptr || above.joints.empty()) {
      return;
    }
    const json& elements = (*above.vertices)["elements"];
    const auto place = std::ranges::find_if(elements, [](const json& element) { return element["attribute"] == "POSITION"; });
    const auto bones = std::ranges::find_if(elements, [](const json& element) { return element["format"] == kFourBytes && element["integer"] == true; });
    if (place == elements.end()) {
      return;
    }
    const std::vector<float> places = FloatsOf(*place, 3);
    // A shader that holds a vertex by one joint only has no weights after them.
    const auto weights = bones != elements.end() ? std::next(bones) : elements.end();
    const bool blended = above.shader->value("skinning_influences", 0u) > 1 && weights != elements.end();
    const std::vector<float> holders = bones != elements.end() ? FloatsOf(*bones, 4) : std::vector<float>();
    const size_t width = blended ? (*weights)["components"].get<size_t>() : 0;
    const std::vector<float> shares = blended ? FloatsOf(*weights, width) : std::vector<float>();
    const std::array<size_t, 4> order = width > 0 ? WeightOrder((*above.shader)["techniques"], (*weights)["offset_dwords"]) : std::array<size_t, 4>{};
    for (const uint16_t i : NumbersOf<uint16_t>(triangles, kShorts, 1)) {
      if (size_t{i} * 3 + 2 >= places.size()) {
        continue;
      }
      size_t most = 0;
      for (size_t k = 1; k < width && !shares.empty(); ++k) {
        most = shares[i * width + order[k]] > shares[i * width + order[most]] ? k : most;
      }
      const size_t held = i * size_t{4} + most < holders.size() ? static_cast<size_t>(holders[i * size_t{4} + most]) : 0;
      if (held < above.joints.size() && above.joints[held] < shape_.joints.size()) {
        shape_.joints[above.joints[held]].Add({places[i * size_t{3}], places[i * size_t{3} + 1], places[i * size_t{3} + 2]});
      }
    }
  }

  // Some of the game's pinatas have no sphere for their head or body, or no word which joint their head is: the one is then
  // had from the other, and what has neither has its whole for both.
  void FillIn() {
    const auto holds = [this](uint32_t joint) { return joint < shape_.joints.size() && !shape_.joints[joint].Empty(); };
    if (shape_.body.radius <= 0.0) {
      shape_.body = BallIn(holds(shape_.bodyJoint) ? shape_.joints[shape_.bodyJoint] : shape_.Whole());
    }
    if (shape_.headJoint >= shape_.joints.size()) {
      shape_.headJoint = shape_.head.radius > 0.0 ? JointAt(shape_.head.centre) : shape_.bodyJoint;
    }
    if (shape_.head.radius <= 0.0) {
      shape_.head = holds(shape_.headJoint) ? BallIn(shape_.joints[shape_.headJoint]) : shape_.body;
    }
  }

  uint32_t JointAt(const Vec3& place) const {
    uint32_t nearest = 0;
    double least = 1e30;
    for (uint32_t i = 0; i < shape_.joints.size(); ++i) {
      if (const double far = shape_.joints[i].Empty() ? least : Length(shape_.joints[i].Middle() - place); far < least) {
        least = far;
        nearest = i;
      }
    }
    return nearest;
  }

  // Which of the stored numbers is the first joint's weight, the second's and so on: the shader's swizzle, written from w to x.
  static std::array<size_t, 4> WeightOrder(const json& techniques, const json& offset) {
    std::array<size_t, 4> order = {0, 1, 2, 3};
    for (const json& technique : techniques) {
      if (!technique.is_object()) {
        continue;
      }
      for (const json& input : technique["inputs"]) {
        if (input["offset_dwords"] == offset) {
          const std::string swizzle = input["swizzle"];
          for (size_t k = 0; k < order.size() && swizzle.size() == order.size(); ++k) {
            const size_t from = static_cast<size_t>(swizzle[swizzle.size() - 1 - k] - '0');
            order[k] = from < order.size() ? from : 0;
          }
          return order;
        }
      }
    }
    return order;
  }

  std::span<const uint8_t> file_;
  std::span<const uint8_t> numbers_;
  json file_json_;
  BodyShape shape_;
};

uint32_t RoleIn(const std::map<std::string, uint32_t>& roles, const std::string& name, uint32_t otherwise) {
  const auto found = roles.find(name);
  return found != roles.end() ? found->second : otherwise;
}

bool IsUnder(const Rig& rig, uint32_t joint, uint32_t above) {
  while (joint != kNone && joint != above) {
    joint = rig.Joints()[joint].parent;
  }
  return joint != kNone;
}

}  // namespace

Box BodyShape::Whole() const {
  Box whole;
  for (const Box& box : joints) {
    if (!box.Empty()) {
      whole.Add(box.low);
      whole.Add(box.high);
    }
  }
  return whole;
}

Box HeadBoxOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles) {
  const uint32_t head = RoleIn(roles, "head", 0);
  const Box own = BoxOf(pieces, [&](uint32_t joint) { return joint == head; });
  const Box all = own.Empty() ? BoxOf(pieces, [&](uint32_t joint) { return IsUnder(rig, joint, head); }) : own;
  return all.Empty() ? BoxOf(pieces, [](uint32_t) { return true; }) : all;
}

Box BodyBoxOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles) {
  const uint32_t head = RoleIn(roles, "head", kNone);
  const Box middle = BoxOf(pieces, [&](uint32_t joint) { return MirrorName(rig.Joints()[joint].name).empty() && (head == kNone || !IsUnder(rig, joint, head)); });
  return middle.Empty() ? BoxOf(pieces, [](uint32_t) { return true; }) : middle;
}

Ball BallIn(const Box& box) {
  return {.centre = box.Middle(), .radius = (box.Size().x + box.Size().y) / 4.0};
}

BodyShape BodyShape::Stood() const {
  BodyShape stood = *this;
  if (!stance.empty()) {
    stood.joints = standing;
    stood.body.centre = stance[bodyJoint].Apply(body.centre);
  }
  return stood;
}

BodyShape ShapeOf(std::span<const Piece> pieces, const Rig& rig, const std::map<std::string, uint32_t>& roles, std::vector<Transform> stance) {
  BodyShape shape;
  shape.joints.resize(rig.Joints().size());
  shape.standing.resize(rig.Joints().size());
  for (const Piece& piece : pieces) {
    for (const Vertex& vertex : piece.vertices) {
      shape.joints[vertex.joints[0]].Add(vertex.place);
      shape.standing[vertex.joints[0]].Add(PosedPlace(vertex, stance));
    }
  }
  shape.stance = std::move(stance);
  std::ranges::transform(rig.Joints(), std::back_inserter(shape.parents), &RigJoint::parent);
  shape.headJoint = RoleIn(roles, "head", 0);
  shape.bodyJoint = RoleIn(roles, "back", RoleIn(roles, "base", 0));
  shape.jawJoint = RoleIn(roles, "jaw", kNone);
  shape.rightEyeJoint = RoleIn(roles, "right_eye", kNone);
  shape.leftEyeJoint = RoleIn(roles, "left_eye", kNone);
  shape.head = BallIn(HeadBoxOf(pieces, rig, roles));
  shape.body = BallIn(BodyBoxOf(pieces, rig, roles));
  return shape;
}

void WornJoint::Adjust(double bySize, const Vec3& by) {
  size *= bySize;
  move = (move - centre) * bySize + centre + by;
}

std::vector<WornJoint> FitWorn(const BodyShape& from, const BodyShape& to, WornBy by) {
  const std::optional<Ball> fromEyes = by == WornBy::kEyes ? EyesOf(from) : std::nullopt;
  const std::optional<Ball> toEyes = by == WornBy::kEyes ? EyesOf(to) : std::nullopt;
  const bool byEyes = fromEyes && toEyes;
  const WornJoint onHead = BetweenBalls(WornPart::kHead, to.headJoint, byEyes ? *fromEyes : from.head, byEyes ? *toEyes : to.head);
  const WornJoint onBody = BetweenBalls(WornPart::kBody, to.bodyJoint, from.body, to.body);
  const BodyShape stood = to.Stood();
  // By side: the right, the middle and the left. What is in the middle and low is a tail or a belly, not a foot.
  const std::array<std::vector<uint32_t>, 3> fromFeet = {FeetOf(from, -1), {}, FeetOf(from, 1)};
  const std::array<std::vector<uint32_t>, 3> toFeet = {FeetOf(stood, -1), {}, FeetOf(stood, 1)};
  std::vector<WornJoint> worn(from.joints.size(), onBody);
  for (uint32_t i = 0; i < worn.size(); ++i) {
    if (IsFace(from, i)) {
      worn[i] = onHead;
      const uint32_t own = i == from.jawJoint ? to.jawJoint : i == from.rightEyeJoint ? to.rightEyeJoint : i == from.leftEyeJoint ? to.leftEyeJoint : kNone;
      worn[i].joint = own != kNone ? own : to.headJoint;
      continue;
    }
    if (i == from.bodyJoint || i == 0 || from.joints[i].Empty()) {
      continue;
    }
    // What there is one of on each side is worn as it stands. A foot goes to the foot as far along its side, the last to the
    // last and the first to the first.
    const size_t side = static_cast<size_t>(SideOf(from, i) + 1);
    const BodyShape& wearer = side == kMiddleSide ? to : stood;
    const auto foot = std::ranges::find(fromFeet[side], i);
    uint32_t own = kNone;
    if (foot != fromFeet[side].end() && !toFeet[side].empty()) {
      const double along = fromFeet[side].size() > 1 ? static_cast<double>(foot - fromFeet[side].begin()) / static_cast<double>(fromFeet[side].size() - 1) : 0.5;
      own = toFeet[side][static_cast<size_t>(std::lround(along * static_cast<double>(toFeet[side].size() - 1)))];
    } else {
      own = NearestJoint(from, i, wearer);
    }
    if (wearer.joints[own].Empty()) {
      continue;
    }
    if (side == kMiddleSide && ReachesBody(from, i)) {
      worn[i].joint = own;  // a saddle: as the body is, on whatever moves that end of it
      continue;
    }
    worn[i] = BetweenParts(own, from.joints[i], wearer.joints[own], onBody.size);
    if (side != kMiddleSide && !to.stance.empty()) {
      worn[i].held = Inverse(to.stance[own]);
    }
  }
  return worn;
}

std::optional<BodyShape> ReadShape(std::span<const uint8_t> file, std::string* why) {
  return ShapeReader(file).Read(why);
}

}  // namespace detip::native::assets::authored
