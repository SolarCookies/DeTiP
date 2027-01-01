#include "assets/authored/gltf_file.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <string_view>
#include <utility>

#include "assets/loaders/json_flat.h"

namespace detip::native::assets::authored {

namespace {

using json_flat::Value;

constexpr uint32_t kMark = 0x46546C67;  // "glTF"
constexpr uint32_t kVersion = 2;
constexpr uint32_t kJsonChunk = 0x4E4F534A;
constexpr uint32_t kBinaryChunk = 0x004E4942;
constexpr size_t kHeaderBytes = 12;
constexpr size_t kChunkBytes = 8;
constexpr uint32_t kTriangles = 4;  // a primitive's mode
constexpr size_t kMostShapes = 256;  // of a mesh

// The extensions a file may say it cannot do without: this one only stores numbers smaller, which is read like any other.
constexpr std::string_view kReadExtensions[] = {"KHR_mesh_quantization"};

// How an accessor's numbers are stored.
enum class Component : uint32_t { kByte = 5120, kUnsignedByte = 5121, kShort = 5122, kUnsignedShort = 5123, kUnsignedInt = 5125, kFloat = 5126 };

size_t SizeOf(Component component) {
  switch (component) {
    case Component::kByte:
    case Component::kUnsignedByte: return 1;
    case Component::kShort:
    case Component::kUnsignedShort: return 2;
    case Component::kUnsignedInt:
    case Component::kFloat: return 4;
  }
  return 0;
}

size_t NumbersOf(std::string_view type) {
  constexpr std::pair<std::string_view, size_t> kTypes[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
  const auto found = std::ranges::find(kTypes, type, &std::pair<std::string_view, size_t>::first);
  return found != std::end(kTypes) ? found->second : 0;
}

template <typename T>
T At(const uint8_t* bytes) {
  T value;
  std::memcpy(&value, bytes, sizeof(value));
  return value;
}

// A stored number as it is meant: whole ones that stand for a share of one are divided.
double NumberAt(const uint8_t* bytes, Component component, bool share) {
  switch (component) {
    case Component::kByte: return share ? std::max(At<int8_t>(bytes) / 127.0, -1.0) : At<int8_t>(bytes);
    case Component::kUnsignedByte: return share ? At<uint8_t>(bytes) / 255.0 : At<uint8_t>(bytes);
    case Component::kShort: return share ? std::max(At<int16_t>(bytes) / 32767.0, -1.0) : At<int16_t>(bytes);
    case Component::kUnsignedShort: return share ? At<uint16_t>(bytes) / 65535.0 : At<uint16_t>(bytes);
    case Component::kUnsignedInt: return At<uint32_t>(bytes);
    case Component::kFloat: return At<float>(bytes);
  }
  return 0.0;
}

// Reads the parts in turn. The first thing wrong is kept and everything after it is given up.
class Reader {
 public:
  Reader(std::span<const uint8_t> bytes, GltfFile& out) : bytes_(bytes), out_(out) {}

  bool Read(std::string* why) {
    if (OpenChunks() && CheckNeeds()) {
      ReadNodes();
      ReadMaterials();
      ReadMeshes();
      ReadSkins();
      ReadClips();
    }
    *why = why_;
    return why_.empty();
  }

 private:
  template <typename... A>
  bool Refuse(std::format_string<A...> format, A&&... args) {
    if (why_.empty()) {
      why_ = std::format(format, std::forward<A>(args)...);
    }
    return false;
  }
  bool Good() const { return why_.empty(); }

  bool OpenChunks() {
    if (bytes_.size() < kHeaderBytes || At<uint32_t>(bytes_.data()) != kMark) {
      return Refuse("it is no binary glTF: export it as \"glTF Binary (.glb)\"");
    }
    if (At<uint32_t>(bytes_.data() + 4) != kVersion) {
      return Refuse("it is glTF {}, and only glTF 2 can be read", At<uint32_t>(bytes_.data() + 4));
    }
    std::span<const uint8_t> json;
    for (size_t at = kHeaderBytes; at + kChunkBytes <= bytes_.size();) {
      const size_t length = At<uint32_t>(bytes_.data() + at);
      const uint32_t type = At<uint32_t>(bytes_.data() + at + 4);
      at += kChunkBytes;
      if (length > bytes_.size() - at) {
        return Refuse("it is cut off: it holds less than it says");
      }
      if (type == kJsonChunk && json.empty()) {
        json = bytes_.subspan(at, length);
      } else if (type == kBinaryChunk && binary_.empty()) {
        binary_ = bytes_.subspan(at, length);
      }
      at += length;
    }
    if (json.empty() || !document_.Parse(json) || !document_.Root().IsObject()) {
      return Refuse("its description can't be read: the file is damaged");
    }
    root_ = document_.Root();
    accessors_ = root_.Find("accessors");
    views_ = root_.Find("bufferViews");
    return true;
  }

  bool CheckNeeds() {
    for (const Value needed : root_.Find("extensionsRequired")) {
      if (std::ranges::find(kReadExtensions, needed.String()) == std::end(kReadExtensions)) {
        return Refuse("it needs {}, which can't be read: export it again without compression or extensions", needed.String());
      }
    }
    return true;
  }

  // The bytes of a buffer view; empty and refused when they are not all there.
  std::span<const uint8_t> ViewBytes(uint64_t index, std::string_view what) {
    if (index >= views_.Size()) {
      Refuse("{} names bytes that are not there", what);
      return {};
    }
    const Value view = views_[static_cast<uint32_t>(index)];
    const uint64_t start = view.U64Or("byteOffset", 0);
    const uint64_t length = view.U64Or("byteLength", 0);
    if (view.U64Or("buffer", 0) != 0 || root_.Find("buffers")[0].Contains("uri")) {
      Refuse("{} is in another file: export it as \"glTF Binary (.glb)\", which holds everything", what);
      return {};
    }
    if (start > binary_.size() || length > binary_.size() - start) {
      Refuse("{} runs past the end of the file", what);
      return {};
    }
    return binary_.subspan(static_cast<size_t>(start), static_cast<size_t>(length));
  }

  // The numbers of an accessor, `width` an element.
  std::vector<double> Numbers(Value accessor, size_t width, std::string_view what) {
    if (!Good()) {
      return {};
    }
    if (!accessor.IsUnsigned() || accessor.U64() >= accessors_.Size()) {
      Refuse("{} names a list that is not there", what);
      return {};
    }
    const Value list = accessors_[accessor.U32()];
    const Component component{list.U32Or("componentType", 0)};
    const size_t size = SizeOf(component);
    if (size == 0 || NumbersOf(list.StringOr("type", "")) != width) {
      Refuse("{} is not a list of {} number{} each", what, width, width == 1 ? "" : "s");
      return {};
    }
    const uint64_t count = list.U64Or("count", 0);
    if (count > (kMostRead - read_) / (width * sizeof(double))) {
      Refuse("it holds more than can be read");
      return {};
    }
    read_ += static_cast<size_t>(count) * width * sizeof(double);
    const bool share = list.BoolOr("normalized", false);
    // A list that is only said where it is not nothing has no bytes of its own.
    std::vector<double> numbers(static_cast<size_t>(count) * width);
    if (list.Contains("bufferView") && !Stored(list, component, width, count, share, what, [&numbers](size_t at, double number) { numbers[at] = number; })) {
      return {};
    }
    if (const Value sparse = list.Find("sparse"); !sparse.IsMissing() && !ReadSparse(sparse, component, width, share, what, numbers)) {
      return {};
    }
    return numbers;
  }

  // Gives `take` each of the numbers a list has stored, by its place among them.
  template <typename Take>
  bool Stored(Value list, Component component, size_t width, uint64_t count, bool share, std::string_view what, const Take& take) {
    const uint64_t view = list.U64Or("bufferView", accessors_.Size() + views_.Size());
    const std::span<const uint8_t> bytes = ViewBytes(view, what);
    if (!Good()) {
      return false;
    }
    const size_t size = SizeOf(component);
    const uint64_t start = list.U64Or("byteOffset", 0);
    const uint64_t element = size * width;
    const uint64_t stride = views_[static_cast<uint32_t>(view)].U64Or("byteStride", element);
    if (stride < element || start > bytes.size() || (count != 0 && (bytes.size() - start < element || (bytes.size() - start - element) / stride < count - 1))) {
      return Refuse("{} runs past the end of its bytes", what);
    }
    for (uint64_t i = 0; i < count; ++i) {
      for (size_t part = 0; part < width; ++part) {
        const double number = NumberAt(bytes.data() + start + i * stride + part * size, component, share);
        if (!std::isfinite(number) || std::fabs(number) > kLargest) {
          return Refuse("{} holds a number that is none, or far too large", what);
        }
        take(static_cast<size_t>(i) * width + part, number);
      }
    }
    return true;
  }

  // The elements of a list that are said one by one, each by its place.
  bool ReadSparse(Value sparse, Component component, size_t width, bool share, std::string_view what, std::vector<double>& numbers) {
    const size_t count = numbers.size() / width;
    const uint64_t said = sparse.U64Or("count", 0);
    const Component index{sparse.Find("indices").U32Or("componentType", 0)};
    if (said > count || (index != Component::kUnsignedByte && index != Component::kUnsignedShort && index != Component::kUnsignedInt)) {
      return Refuse("{} is a sparse list that is damaged", what);
    }
    std::vector<size_t> places(static_cast<size_t>(said));
    if (!Stored(sparse.Find("indices"), index, 1, said, false, what, [&places](size_t at, double place) { places[at] = static_cast<size_t>(place); })) {
      return false;
    }
    if (std::ranges::any_of(places, [count](size_t place) { return place >= count; })) {
      return Refuse("{} is a sparse list that is damaged", what);
    }
    return Stored(sparse.Find("values"), component, width, said, share, what, [&](size_t at, double number) { numbers[places[at / width] * width + at % width] = number; });
  }

  // A list the node, primitive or material may leave out: true with `numbers` empty.
  bool Optional(Value attributes, std::string_view name, size_t width, size_t count, std::string_view where, std::vector<double>& numbers) {
    numbers.clear();
    if (const Value accessor = attributes.Find(name); !accessor.IsMissing()) {
      const std::string what = std::format("{}'s {}", where, name);
      numbers = Numbers(accessor, width, what);
      if (Good() && numbers.size() != count * width) {
        Refuse("{} is not one for each of its {} vertices", what, count);
      }
    }
    return Good();
  }

  // Numbers written out in the description itself.
  template <size_t N>
  bool Written(Value object, std::string_view name, std::array<double, N>& numbers, std::string_view where) {
    const Value list = object.Find(name);
    if (list.IsMissing()) {
      return true;
    }
    if (list.Size() != N) {
      return Refuse("{}'s {} is not {} numbers", where, name, N);
    }
    for (uint32_t i = 0; i < N; ++i) {
      numbers[i] = list[i].Double();
      if (!list[i].IsNumber() || !std::isfinite(numbers[i]) || std::fabs(numbers[i]) > kLargest) {
        return Refuse("{}'s {} holds what is no number, or far too large", where, name);
      }
    }
    return true;
  }

  // An index of a list of `count`, kNone when it is not given.
  uint32_t IndexOf(Value object, std::string_view name, size_t count, std::string_view where) {
    const Value index = object.Find(name);
    if (index.IsMissing()) {
      return kNone;
    }
    if (!index.IsUnsigned() || index.U64() >= count) {
      Refuse("{}'s {} names one that is not there", where, name);
      return kNone;
    }
    return index.U32();
  }

  void ReadNodes() {
    const Value nodes = root_.Find("nodes");
    if (nodes.Size() > kMostNodes) {
      Refuse("it has {} nodes, more than {}", nodes.Size(), kMostNodes);
      return;
    }
    out_.nodes.resize(nodes.Size());
    for (uint32_t i = 0; i < nodes.Size() && Good(); ++i) {
      const Value node = nodes[i];
      GltfNode& read = out_.nodes[i];
      read.name = node.StringOr("name", std::format("node {}", i));
      const std::string where = std::format("node \"{}\"", read.name);
      read.mesh = IndexOf(node, "mesh", root_.Find("meshes").Size(), where);
      read.skin = IndexOf(node, "skin", root_.Find("skins").Size(), where);
      ReadPlace(node, where, read);
      for (const Value child : node.Find("children")) {
        if (!child.IsUnsigned() || child.U64() >= nodes.Size() || out_.nodes[child.U32()].parent != kNone) {
          Refuse("{} has a child that is not there or is another's", where);
          return;
        }
        out_.nodes[child.U32()].parent = i;
      }
    }
    for (uint32_t i = 0; i < out_.nodes.size() && Good(); ++i) {
      size_t depth = 0;
      for (uint32_t up = out_.nodes[i].parent; up != kNone; up = out_.nodes[up].parent) {
        if (++depth > out_.nodes.size()) {
          Refuse("node \"{}\" is inside itself", out_.nodes[i].name);
          return;
        }
      }
    }
  }

  void ReadPlace(Value node, std::string_view where, GltfNode& read) {
    if (node.Contains("matrix")) {
      std::array<double, 16> m{};
      if (Written(node, "matrix", m, where)) {
        const Parts parts = PartsOf(AffineOf(m.data()));
        read.translation = parts.translation;
        read.turn = parts.turn;
        read.scale = parts.scale;
      }
      return;
    }
    std::array<double, 3> translation{};
    std::array<double, 4> turn = {0.0, 0.0, 0.0, 1.0};
    std::array<double, 3> scale = {1.0, 1.0, 1.0};
    if (Written(node, "translation", translation, where) && Written(node, "rotation", turn, where) && Written(node, "scale", scale, where)) {
      read.translation = {translation[0], translation[1], translation[2]};
      read.turn = Normalised(Quat{turn[0], turn[1], turn[2], turn[3]});
      read.scale = {scale[0], scale[1], scale[2]};
    }
  }

  static Transform AffineOf(const double* m) {
    return {.axis = {Vec3{m[0], m[1], m[2]}, Vec3{m[4], m[5], m[6]}, Vec3{m[8], m[9], m[10]}}, .origin = {m[12], m[13], m[14]}};
  }

  void ReadMaterials() {
    for (const Value image : root_.Find("images")) {
      if (!Good()) {
        return;
      }
      GltfImage& read = out_.images.emplace_back();
      read.name = image.StringOr("name", std::format("image {}", out_.images.size() - 1));
      if (const Value view = image.Find("bufferView"); view.IsUnsigned()) {
        read.bytes = ViewBytes(view.U64(), std::format("picture \"{}\"", read.name));
      } else {
        out_.notes.push_back(std::format("picture \"{}\" is in another file and is left out", read.name));
      }
    }
    const Value textures = root_.Find("textures");
    for (const Value material : root_.Find("materials")) {
      GltfMaterial& read = out_.materials.emplace_back();
      read.name = material.StringOr("name", std::format("material {}", out_.materials.size() - 1));
      read.doubleSided = material.BoolOr("doubleSided", false);
      const std::string_view alpha = material.StringOr("alphaMode", "");
      read.sheer = alpha == "BLEND";
      read.cut = alpha == "MASK";
      if (const Value cutoff = material.Find("alphaCutoff"); cutoff.IsNumber() && std::isfinite(cutoff.Double())) {
        read.cutoff = static_cast<float>(cutoff.Double());
      }
      const std::string where = std::format("material \"{}\"", read.name);
      const Value look = material.Find("pbrMetallicRoughness");
      std::array<double, 4> colour = {1.0, 1.0, 1.0, 1.0};
      if (!Written(look, "baseColorFactor", colour, where)) {
        return;
      }
      std::ranges::transform(colour, read.colour.begin(), [](double part) { return static_cast<float>(part); });
      const uint32_t texture = IndexOf(look.Find("baseColorTexture"), "index", textures.Size(), where);
      if (texture != kNone) {
        read.image = IndexOf(textures[texture], "source", out_.images.size(), where);
      }
      for (const std::string_view other : {"normalTexture", "occlusionTexture", "emissiveTexture"}) {
        if (material.Contains(other)) {
          out_.notes.push_back(std::format("{} has a {}, which the game has no place for", where, other));
        }
      }
    }
  }

  void ReadMeshes() {
    for (const Value mesh : root_.Find("meshes")) {
      GltfMesh& read = out_.meshes.emplace_back();
      read.name = mesh.StringOr("name", std::format("mesh {}", out_.meshes.size() - 1));
      if (!ReadShapeNames(mesh, read)) {
        return;
      }
      for (const Value part : mesh.Find("primitives")) {
        if (!Good()) {
          return;
        }
        if (part.U32Or("mode", kTriangles) != kTriangles) {
          out_.notes.push_back(std::format("mesh \"{}\" has a part that is not of triangles, which is left out", read.name));
          continue;
        }
        ReadPart(part, std::format("mesh \"{}\"", read.name), read.parts.emplace_back());
        ReadShapes(part, read);
      }
    }
  }

  // As many as its first part has targets, by the names Blender and most others write beside the mesh.
  bool ReadShapeNames(Value mesh, GltfMesh& read) {
    const uint32_t count = mesh.Find("primitives")[0].Find("targets").Size();
    if (count > kMostShapes) {
      return Refuse("mesh \"{}\" has {} shape keys, more than {}", read.name, count, kMostShapes);
    }
    const Value names = mesh.Find("extras").Find("targetNames");
    for (uint32_t i = 0; i < count; ++i) {
      const std::string_view name = names[i].String();
      read.shapes.push_back(!name.empty() ? std::string(name) : std::format("key {}", i));
    }
    return true;
  }

  void ReadShapes(Value part, GltfMesh& mesh) {
    GltfPart& read = mesh.parts.back();
    const Value targets = part.Find("targets");
    if (!Good() || targets.Size() != mesh.shapes.size()) {
      Refuse("mesh \"{}\" has parts with other shape keys than its first", mesh.name);
      return;
    }
    for (uint32_t i = 0; i < targets.Size(); ++i) {
      std::vector<double> moved;
      if (!Optional(targets[i], "POSITION", 3, read.positions.size(), std::format("mesh \"{}\" shape key \"{}\"", mesh.name, mesh.shapes[i]), moved)) {
        return;
      }
      std::vector<Vec3>& shape = read.shapes.emplace_back(read.positions.size());
      for (size_t v = 0; v * 3 < moved.size(); ++v) {
        shape[v] = {moved[v * 3], moved[v * 3 + 1], moved[v * 3 + 2]};
      }
    }
  }

  void ReadPart(Value part, const std::string& where, GltfPart& read) {
    const Value attributes = part.Find("attributes");
    read.material = IndexOf(part, "material", out_.materials.size(), where);
    const std::vector<double> positions = Numbers(attributes.Find("POSITION"), 3, where + "'s positions");
    const size_t count = positions.size() / 3;
    for (size_t v = 0; v < count; ++v) {
      read.positions.push_back({positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]});
    }
    std::vector<double> list;
    if (!Good() || !Optional(attributes, "NORMAL", 3, count, where, list)) {
      return;
    }
    for (size_t v = 0; v * 3 < list.size(); ++v) {
      read.normals.push_back(Normalised(Vec3{list[v * 3], list[v * 3 + 1], list[v * 3 + 2]}, {0.0, 1.0, 0.0}));
    }
    if (!Optional(attributes, "TEXCOORD_0", 2, count, where, list)) {
      return;
    }
    for (size_t v = 0; v * 2 < list.size(); ++v) {
      read.uvs.push_back({static_cast<float>(list[v * 2]), static_cast<float>(list[v * 2 + 1])});
    }
    if (!ReadWeights(attributes, where, count, read)) {
      return;
    }
    ReadTriangles(part, where, count, read);

    if (attributes.Contains("JOINTS_1")) {
      out_.notes.push_back(std::format("{} has vertices held by more than {} bones, and only the first {} are used", where, kInfluences, kInfluences));
    }
  }

  bool ReadWeights(Value attributes, const std::string& where, size_t count, GltfPart& read) {
    std::vector<double> joints;
    std::vector<double> weights;
    if (!Optional(attributes, "JOINTS_0", kInfluences, count, where, joints) || !Optional(attributes, "WEIGHTS_0", kInfluences, count, where, weights)) {
      return false;
    }
    if (joints.size() != weights.size()) {
      return Refuse("{} has bones without weights, or weights without bones", where);
    }
    for (size_t at = 0; at < joints.size(); at += kInfluences) {
      std::array<uint16_t, kInfluences>& held = read.joints.emplace_back();
      std::array<float, kInfluences>& by = read.weights.emplace_back();
      for (size_t i = 0; i < kInfluences; ++i) {
        if (joints[at + i] < 0.0 || joints[at + i] >= kMostNodes || weights[at + i] < 0.0) {
          return Refuse("{} is held by a bone that is not there, or by less than nothing", where);
        }
        held[i] = static_cast<uint16_t>(joints[at + i]);
        by[i] = static_cast<float>(weights[at + i]);
      }
    }
    return true;
  }

  void ReadTriangles(Value part, const std::string& where, size_t count, GltfPart& read) {
    if (const Value indices = part.Find("indices"); indices.IsMissing()) {
      for (uint32_t v = 0; v < count; ++v) {
        read.triangles.push_back(v);
      }
    } else {
      for (const double index : Numbers(indices, 1, where + "'s triangles")) {
        if (index < 0.0 || index >= static_cast<double>(count)) {
          Refuse("{} has a triangle of a vertex that is not there", where);
          return;
        }
        read.triangles.push_back(static_cast<uint32_t>(index));
      }
    }
    read.triangles.resize(read.triangles.size() / 3 * 3);
  }

  void ReadSkins() {
    for (const Value skin : root_.Find("skins")) {
      if (!Good()) {
        return;
      }
      GltfSkin& read = out_.skins.emplace_back();
      const std::string where = std::format("skin \"{}\"", skin.StringOr("name", "unnamed"));
      for (const Value joint : skin.Find("joints")) {
        if (!joint.IsUnsigned() || joint.U64() >= out_.nodes.size() || std::ranges::find(read.joints, joint.U32()) != read.joints.end()) {
          Refuse("{} has a bone that is not there, or one twice", where);
          return;
        }
        read.joints.push_back(joint.U32());
      }
      read.toJoint.resize(read.joints.size());
      if (!skin.Contains("inverseBindMatrices")) {
        continue;
      }
      const std::vector<double> matrices = Numbers(skin.Find("inverseBindMatrices"), 16, where + "'s bind matrices");
      if (Good() && matrices.size() != read.joints.size() * 16) {
        Refuse("{} has not one bind matrix for each of its bones", where);
        return;
      }
      for (size_t j = 0; j < matrices.size() / 16; ++j) {
        read.toJoint[j] = AffineOf(&matrices[j * 16]);
        if (std::fabs(read.toJoint[j].Determinant()) < kFlat) {
          Refuse("{} binds bone \"{}\" flat, at a scale of nothing", where, out_.nodes[read.joints[j]].name);
          return;
        }
      }
    }
  }

  void ReadClips() {
    for (const Value clip : root_.Find("animations")) {
      GltfClip& read = out_.clips.emplace_back();
      read.name = clip.StringOr("name", std::format("clip {}", out_.clips.size() - 1));
      const Value samplers = clip.Find("samplers");
      for (const Value channel : clip.Find("channels")) {
        const std::string where = std::format("clip \"{}\"", read.name);
        const uint32_t sampler = IndexOf(channel, "sampler", samplers.Size(), where);
        const uint32_t node = IndexOf(channel.Find("target"), "node", out_.nodes.size(), where);
        const std::string_view target = channel.Find("target").StringOr("path", "");
        const std::optional<GltfPath> path = PathOf(target);
        if (!Good()) {
          return;
        }
        if (sampler == kNone || node == kNone) {
          continue;
        }
        if (path ? !ReadTrack(samplers[sampler], where, node, *path, read) : target == "weights" && !ReadShapeTrack(samplers[sampler], where, node, read)) {
          return;
        }
      }
    }
  }

  static std::optional<GltfPath> PathOf(std::string_view path) {
    if (path == "translation") {
      return GltfPath::kTranslation;
    }
    if (path == "rotation") {
      return GltfPath::kTurn;
    }
    return path == "scale" ? std::optional(GltfPath::kScale) : std::nullopt;
  }

  // What a sampler has: its times, and for each of them `width` numbers one after the other.
  struct Keys {
    bool step = false;
    std::vector<float> times;
    std::vector<float> numbers;
  };

  // `stored` is how many of the numbers are one element of the list they are in. The clip is made as long as they need.
  bool ReadKeys(Value sampler, const std::string& where, size_t width, size_t stored, GltfClip& clip, Keys& read) {
    const std::string_view between = sampler.StringOr("interpolation", "LINEAR");
    const bool curved = between == "CUBICSPLINE";
    const std::vector<double> times = Numbers(sampler.Find("input"), 1, where + "'s times");
    const std::vector<double> keys = Numbers(sampler.Find("output"), stored, where + "'s keys");
    const size_t each = curved ? 3 : 1;  // a curve's keys are each between the two that shape it
    if (!Good()) {
      return false;
    }
    if (times.empty() || keys.size() != times.size() * width * each || times.front() < 0.0 || !std::ranges::is_sorted(times)) {
      return Refuse("{} has keys that do not go with its times", where);
    }
    read.step = between == "STEP";
    read.times.assign(times.begin(), times.end());
    for (size_t k = 0; k < times.size(); ++k) {
      for (size_t part = 0; part < width; ++part) {
        read.numbers.push_back(static_cast<float>(keys[(k * each + (curved ? 1 : 0)) * width + part]));
      }
    }
    if (curved && std::ranges::find(out_.notes, kCurvesNote) == out_.notes.end()) {
      out_.notes.emplace_back(kCurvesNote);
    }
    const bool first = clip.tracks.empty() && clip.shapes.empty();
    clip.start = first ? times.front() : std::min(clip.start, times.front());
    clip.end = first ? times.back() : std::max(clip.end, times.back());
    return true;
  }

  bool ReadTrack(Value sampler, const std::string& where, uint32_t node, GltfPath path, GltfClip& clip) {
    const size_t width = path == GltfPath::kTurn ? 4 : 3;
    Keys keys;
    if (!ReadKeys(sampler, where, width, width, clip, keys)) {
      return false;
    }
    GltfTrack track{.node = node, .path = path, .step = keys.step, .times = std::move(keys.times), .keys = {}};
    for (size_t at = 0; at < keys.numbers.size(); at += width) {
      std::copy_n(keys.numbers.begin() + static_cast<ptrdiff_t>(at), width, track.keys.emplace_back().begin());
    }
    clip.tracks.push_back(std::move(track));
    return true;
  }

  bool ReadShapeTrack(Value sampler, const std::string& where, uint32_t node, GltfClip& clip) {
    const uint32_t mesh = out_.nodes[node].mesh;
    if (mesh == kNone || out_.meshes[mesh].shapes.empty()) {
      return true;  // nothing for it to move
    }
    Keys keys;
    if (!ReadKeys(sampler, where, out_.meshes[mesh].shapes.size(), 1, clip, keys)) {
      return false;
    }
    clip.shapes.push_back({.mesh = mesh, .step = keys.step, .times = std::move(keys.times), .shares = std::move(keys.numbers)});
    return true;
  }

  static constexpr double kLargest = 1e9;
  static constexpr double kFlat = 1e-15;
  static constexpr std::string_view kCurvesNote = "it has clips of curves, whose keys are joined by straight lines: export them sampled";

  std::span<const uint8_t> bytes_;
  GltfFile& out_;
  json_flat::Document document_;
  std::span<const uint8_t> binary_;
  Value root_;
  Value accessors_;
  Value views_;
  size_t read_ = 0;
  std::string why_;
};

}  // namespace

bool ReadGltf(std::span<const uint8_t> bytes, GltfFile& out, std::string* why) {
  out = {};
  return Reader(bytes, out).Read(why);
}

}  // namespace detip::native::assets::authored
