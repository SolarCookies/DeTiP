// The skeleton loader: a skeleton asset (aid_skeleton_<name>), installed as content/skeleton/<name>.json by the
// installer's skeleton converter (install/converters/skeleton.cpp, docs/native_install.md 10.4), given to the game
// as the native record skeleton::dbSkeleton_s (game/skeleton/skeleton_types.h): its entries in order, each its
// dbSkeletonType_e and its extra's members, read by the beta PDB's names. skeletonInstConstruct builds an actor's
// skeleton instance from it.
//
// The json's "entries": each {"type": <JointLimits, JointSet, LookAtRange, JointLimitsOffset, JointKeepRotation or
// JointFreeze>, <its members>}. An entry of another type, or one lacking a member its type has, is refused, naming it.

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/skeleton/skeleton_types.h"

namespace detip::native::assets {

namespace {

using skeleton::dbSkeletonEntry_s;
using skeleton::dbSkeletonType_e;

constexpr std::pair<std::string_view, dbSkeletonType_e> kTypes[] = {
    {"JointLimits", dbSkeletonType_e::dbSkeleton_JointLimits},
    {"JointSet", dbSkeletonType_e::dbSkeleton_JointSet},
    {"LookAtRange", dbSkeletonType_e::dbSkeleton_LookAtRange},
    {"JointLimitsOffset", dbSkeletonType_e::dbSkeleton_JointLimitsOffset},
    {"JointKeepRotation", dbSkeletonType_e::dbSkeleton_JointKeepRotation},
    {"JointFreeze", dbSkeletonType_e::dbSkeleton_JointFreeze},
};

// The members of a limits entry, which both limits types name alike.
template <typename Limits>
void ReadLimits(records::Json& fields, Limits& limits) {
  fields.Read("jointRef", limits.jointRef);
  fields.Read("enableYaw", limits.enableYaw);
  fields.Read("yawLimitMin", limits.yawLimitMin);
  fields.Read("yawLimitMax", limits.yawLimitMax);
  fields.Read("enablePitch", limits.enablePitch);
  fields.Read("pitchLimitMin", limits.pitchLimitMin);
  fields.Read("pitchLimitMax", limits.pitchLimitMax);
  fields.Read("rotAcceleration", limits.rotAcceleration);
  fields.Read("rotMaxSpeed", limits.rotMaxSpeed);
  fields.Read("effectsMask", limits.effectsMask);
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  skeleton::dbSkeleton_s skeleton;
  const nlohmann::json* entries = fields.List(document, "entries");
  for (size_t i = 0; entries != nullptr && i < entries->size(); ++i) {
    fields.Begin((*entries)[i], std::format("entry {}", i));
    const std::string type = fields.Text("type");
    dbSkeletonEntry_s& entry = skeleton.entries.emplace_back();
    entry.type = dbSkeletonType_e::dbSkeleton_Null;
    for (const auto& [name, value] : kTypes) {
      if (type == name) {
        entry.type = value;
      }
    }
    switch (entry.type) {
      case dbSkeletonType_e::dbSkeleton_JointLimits:
        ReadLimits(fields, entry.jointLimits);
        break;
      case dbSkeletonType_e::dbSkeleton_JointLimitsOffset:
        ReadLimits(fields, entry.jointLimitsOffset);
        fields.Read("offsetYaw", entry.jointLimitsOffset.offset.yaw);
        fields.Read("offsetPitch", entry.jointLimitsOffset.offset.pitch);
        fields.Read("offsetRoll", entry.jointLimitsOffset.offset.roll);
        break;
      case dbSkeletonType_e::dbSkeleton_JointSet:
        fields.Read("jointRef", entry.jointSet.jointRef);
        fields.Read("pitchR", entry.jointSet.pitchR);
        fields.Read("yawR", entry.jointSet.yawR);
        fields.Read("rollR", entry.jointSet.rollR);
        fields.Read("effectsMask", entry.jointSet.effectsMask);
        break;
      case dbSkeletonType_e::dbSkeleton_LookAtRange:
        fields.Read("head", entry.lookAtRange.head);
        fields.Read("invertLookAt", entry.lookAtRange.invertLookAt);
        fields.Read("yawLimitMin", entry.lookAtRange.yawLimitMin);
        fields.Read("yawLimitMax", entry.lookAtRange.yawLimitMax);
        fields.Read("maxDistance", entry.lookAtRange.maxDistance);
        if (entry.lookAtRange.head < 0 || entry.lookAtRange.head >= 4) {
          fields.Refuse(std::format("entry {}: head {} is not one of the four look ats (0 to 3)", i, entry.lookAtRange.head));
        }
        break;
      case dbSkeletonType_e::dbSkeleton_JointKeepRotation:
        fields.Read("jointRef", entry.jointKeepRotation.jointRef);
        break;
      case dbSkeletonType_e::dbSkeleton_JointFreeze:
        fields.Read("jointRef", entry.jointFreeze.jointRef);
        break;
      case dbSkeletonType_e::dbSkeleton_Null:
        fields.Refuse(std::format("entry {}: \"{}\" is not a type of dbSkeletonType_e this loader knows", i, type));
        break;
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(skeleton) + skeleton.entries.size() * sizeof(dbSkeletonEntry_s));
  return fields.Give(std::move(skeleton), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderSkeleton;
const Loader kLoaderSkeleton{
    .type = "skeleton",
    .load = Load,
};

}  // namespace detip::native::assets
