#include "game/modding/accessories/species_accessories.h"

#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "assets/asset_made.h"
#include "fabric/report.h"
#include "game/modding/models/models.h"
#include "game/modding/pinatas/pinata_register.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"
#include "game/ml/ml_mtx.h"
#include "game/tags/tags.h"

namespace detip::native::modding::accessories {

namespace {

using assets::authored::BodyShape;
using assets::authored::Transform;
using assets::authored::Vec3;
using assets::authored::WornBy;
using assets::authored::WornJoint;
using assets::authored::WornPart;

constexpr std::string_view kPinataKind = "pinata_actor_animal";

// Where an accessory is worn, as its stats say it: these three are placed by the eyes, glasses and masks, noses and beards,
// and teeth and lips. Hats are 0, earrings 2, necklaces 5, bracelets 6, what is on the back 9 and shoes 11.
constexpr int32_t kOnEyes = 1;
constexpr int32_t kOnNose = 3;
constexpr int32_t kOnMouth = 4;

std::string_view NameOf(WornPart part) {
  switch (part) {
    case WornPart::kHead: return "head";
    case WornPart::kBody: return "body";
    case WornPart::kLimb: return "limbs";
  }
  return {};
}

// The model of the mod's own that a species has, none for one with a model of the game's.
std::optional<models::MadeModel> OwnModelOf(const pinatas::Pinata& pinata) {
  if (pinata.ownModel.empty()) {
    return std::nullopt;
  }
  for (models::MadeModel& made : models::ModelsMadeOf(pinata.ownModel)) {
    if (made.shape != nullptr && made.asset.find(kPinataKind) != std::string::npos) {
      return std::move(made);
    }
  }
  return std::nullopt;
}

// The shape of one of the game's species, by the model its record names.
std::optional<BodyShape> ShapeOfSpecies(int32_t species, std::string* why) {
  things::StatsRecord record;
  if (!record.Read(assets::ReadAsset(things::StatsAssetOf(species), why).Text(), why)) {
    return std::nullopt;
  }
  const assets::ContentBytes file = assets::ReadAsset(record.CommonText(things::kDefaultModel), why);
  return file ? assets::authored::ReadShape(file.Bytes(), why) : std::nullopt;
}

std::unique_ptr<const Fitting> MakeFitting(int32_t species) {
  const pinatas::Pinata* const pinata = pinatas::PinataOf(species);
  const std::optional<models::MadeModel> made = pinata != nullptr ? OwnModelOf(*pinata) : std::nullopt;
  if (!made) {
    return nullptr;
  }
  std::string why;
  const std::optional<BodyShape> game = ShapeOfSpecies(WornBySpecies(species), &why);
  if (!game) {
    fabric::Warn(pinata->mod, pinata->path, "its accessories are all worn at its root: {}", why);
    return std::make_unique<const Fitting>();
  }
  const auto fitted = [&](WornBy by) {
    std::vector<WornJoint> joints = FitWorn(*game, *made->shape, by);
    for (WornJoint& joint : joints) {
      if (const auto wearing = made->wearing.find(NameOf(joint.part)); wearing != made->wearing.end()) {
        joint.Adjust(wearing->second.size, {wearing->second.move[0], wearing->second.move[1], wearing->second.move[2]});
      }
    }
    return joints;
  };
  return std::make_unique<const Fitting>(fitted(WornBy::kHead), fitted(WornBy::kEyes));
}

WornJoint OfJoint(const Fitting::Joints& joints, size_t joint) {
  return joint < joints.size() ? joints[joint] : WornJoint{};
}

// What was on a joint of the body it was made for, as `joint` has it on the wearer: sized and moved first, then as the wearer's joint is.
ml::mlMtx44 Placed(const WornJoint& joint, const ml::mlMtx44& wearer) {
  const Transform put = joint.held * Transform{.axis = {Vec3{joint.size, 0.0, 0.0}, Vec3{0.0, joint.size, 0.0}, Vec3{0.0, 0.0, joint.size}}, .origin = joint.move};
  const std::array<Vec3, 4> rows = {put.axis[0], put.axis[1], put.axis[2], put.origin};
  ml::mlMtx44 placed = wearer;
  for (size_t row = 0; row < rows.size(); ++row) {
    for (size_t column = 0; column < 4; ++column) {
      const double origin = row == 3 ? wearer.m[3][column] : 0.0;
      placed.m[row][column] = static_cast<float>(rows[row].x * wearer.m[0][column] + rows[row].y * wearer.m[1][column] + rows[row].z * wearer.m[2][column] + origin);
    }
  }
  return placed;
}

}  // namespace

int32_t WornBySpecies(int32_t species) {
  if (species < tags::kFirstModTag) {
    return species;
  }
  const int32_t body = pinatas::BodyOf(species);
  return body != tags::kNoTag ? body : tags::BehaviourTag(species);
}

float Fitting::Size() const {
  return static_cast<float>(OfJoint(joints_, 0).size);
}

void Fitting::Pose(int32_t position, const anim::animPose_s& wearer, anim::animPose_s& accessory) const {
  accessory.valid = wearer.valid;
  if (wearer.noMtxBuffer != 0 || accessory.noMtxBuffer != 0 || wearer.numJoints == 0) {
    return;
  }
  const Joints& joints = position == kOnEyes || position == kOnNose || position == kOnMouth ? byEyes_ : joints_;
  // The matrices come after the header, one a joint.
  const auto* const from = reinterpret_cast<const ml::mlMtx44*>(&wearer + 1);
  auto* const to = reinterpret_cast<ml::mlMtx44*>(&accessory + 1);
  for (size_t i = 0; i < accessory.numExtendedJoints; ++i) {
    const WornJoint joint = OfJoint(joints, i);
    to[i] = Placed(joint, from[joint.joint < wearer.numJoints ? joint.joint : 0]);
  }
  // A cocoon has joints of its own past the body's, which stay where they are around it.
  ml::mlMtx44 still;
  ml::mlMtxIdentity(&still);
  for (size_t i = accessory.numExtendedJoints; i < accessory.numJoints; ++i) {
    to[i] = Placed(OfJoint(joints, 0), still);
  }
}

const Fitting* FittingOf(int32_t species) {
  if (species < tags::kFirstModTag) {
    return nullptr;
  }
  static std::mutex mutex;
  static std::map<int32_t, std::unique_ptr<const Fitting>> fittings;
  const std::lock_guard lock(mutex);
  const auto [found, first] = fittings.try_emplace(species);
  if (first) {
    found->second = MakeFitting(species);
  }
  return found->second.get();
}

}  // namespace detip::native::modding::accessories
