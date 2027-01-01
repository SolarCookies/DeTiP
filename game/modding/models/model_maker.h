#pragma once

// Makes one model of a mod's own (models.h): reads the author's file, fits it to the game's size and way round, gives its
// materials their looks and pictures, and makes the model, its clips and their events as assets.

#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/authored_clip.h"
#include "assets/authored/authored_look.h"
#include "assets/authored/authored_mesh.h"
#include "assets/authored/authored_model.h"
#include "assets/authored/authored_rig.h"
#include "assets/authored/gltf_file.h"
#include "fabric/report.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/models/model_asset.h"
#include "game/modding/models/models.h"
#include "game/modding/models/rig_asset.h"
#include "game/tags/tags.h"

namespace detip::native::modding::models {

class ModelMaker {
 public:
  // `kind` is the middle of the assets' names and `name` the end of them. What is given outlives the maker.
  ModelMaker(const ModelAsset& model, const RigProfile& profile, std::string_view kind, std::string name) : model_(model), profile_(profile), kind_(kind), name_(std::move(name)) {}

  std::optional<MadeModel> Make(std::string* why);

 private:
  // A clip of the file as one of the game's is made from it.
  struct Playing {
    const assets::authored::GltfClip* clip = nullptr;
    assets::authored::ClipSettings settings;
    std::string instead;  // the game's clip it stands in from, empty for its own
  };

  // One look the model has: a material's, or that of a part of one.
  struct Covering {
    assets::authored::GltfMaterial material;
    ModelMaterial given;
    std::string name;
  };

  bool ReadFile(std::string* why);
  // What the file's shape keys and meshes are to the game.
  void PlanBody();
  // The bones and meshes, at the size that makes the model as long as the asset says.
  bool Fit(std::string* why);
  bool TakeBody(double scale, std::vector<std::string>& notes, std::string* why);
  // What the materials look like, their parts taken from them, and one last for what has no material.
  void CoverPieces();
  // Which triangles of a material one of its parts is; none, and said, when that can't be told.
  std::function<bool(const assets::authored::Triangle&)> TrianglesOf(const Covering& whole, const ModelPart& part) const;
  // The joints given with all that are on them.
  std::vector<bool> WithTheirOwn(std::vector<bool> joints) const;
  std::function<bool(const assets::authored::Triangle&)> TrianglesHeldBy(const std::vector<std::string>& bones, std::string_view what) const;
  bool MakeSurfaces(std::string* why);
  bool MakeSurface(size_t index, std::string* why);
  // The surfaces it is to what comes up against it: as its material says, else ground, and nothing for what is seen through.
  uint32_t SolidOf(const Covering& covering, const assets::authored::Look& look) const;
  // The textures of what lets through what is behind it, and of its shadow.
  bool MakeSheer(size_t index, const std::string& name, const std::string& shadow, std::string* why) const;
  // The colours of a material, as its asset or its file has them.
  static std::optional<Picture> ColoursOf(const Covering& covering, std::span<const assets::authored::GltfImage> images, std::string* why);
  // The colours of its materials, for what is made from them.
  void ReadColours();
  // From where on a wild pinata's coat is white, for the surfaces that turn black and white.
  void FitWild();
  bool MakeBody(std::string* why);
  // The picture of a pinata's head, or of all of it when no bone is its head, and the pattern of its egg, as textures.
  void MakePictures();
  // What turns to look at things, for a pinata.
  void MakeGaze();
  void MakeClips();
  // The blend shapes of a clip: as its file moves them, or the face the game's own pinatas have in it.
  void ShapeClip(std::string_view gameClip, const Playing& playing, assets::authored::SampledClip& sampled) const;
  void MakeEvents(std::string_view clip) const;

  const assets::authored::Look* LookNamed(std::string_view name, std::string* why);
  const assets::authored::GltfClip* FileClip(std::string_view name) const;
  // The file's clip for one of the game's, by the rig or by its own name; none when it has none.
  std::optional<Playing> OwnClip(std::string_view gameClip) const;
  // The same with what stands in for one it does not have.
  Playing ClipFor(std::string_view gameClip) const;
  std::set<std::string> ClipsToMake() const;
  // Finds the game's thing it is like, by which name that one's own assets go and how large it is drawn.
  void FindLike();
  // How fast one of that one's clips goes over the ground in the garden; 0 for one that does not or that it does not have.
  double LikeSpeed(std::string_view gameClip) const;
  // What is left of a clip's settings: as fast as the rig's pace asks, and as far down as the game has a pinata land from.
  void Pace(std::string_view gameClip, Playing& playing, std::vector<std::string>& unlike) const;
  std::string AssetOf(std::string_view type, std::string_view end) const;

  template <typename... A>
  void Warn(std::format_string<A...> format, A&&... args) const {
    fabric::Warn(model_.mod, model_.path, format, std::forward<A>(args)...);
  }

  const ModelAsset& model_;
  const RigProfile& profile_;
  const std::string kind_;
  const std::string name_;

  std::vector<uint8_t> bytes_;
  assets::authored::GltfFile file_;
  assets::authored::Rig rig_;
  assets::authored::PieceSettings body_;  // its shape keys and what only its wildcards have
  std::vector<assets::authored::Piece> pieces_;  // those of the plain model first
  assets::authored::Box stands_;
  std::vector<assets::authored::Transform> stance_;  // its pose then
  std::map<std::string, assets::authored::Look, std::less<>> looks_;
  std::vector<Covering> coverings_;  // by the pieces' materials
  std::vector<assets::authored::Surface> surfaces_;
  std::vector<Picture> colours_;  // of the same, white for one that can't be read
  std::shared_ptr<const assets::authored::BodyShape> shape_;  // a pinata's
  std::string icon_;                                          // the texture of its head, none when it has none
  int32_t like_ = tags::kNoTag;       // what the rig names
  int32_t likeAlone_ = tags::kNoTag;  // what it is like when the rig names none
  std::string likeModel_;             // the name the assets of the one of those have
  double likeScale_ = 1.0;            // how large that one's model is drawn
  assets::authored::GltfClip still_;  // for a file without clips: it is as it stands
};

}  // namespace detip::native::modding::models
