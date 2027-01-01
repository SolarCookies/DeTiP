// The taggroup loader: a tag group asset (aid_taggroup_<name>), installed as content/taggroup/<name>.json by the
// installer's taggroup converter (install/converters/taggroup.cpp, docs/native_install.md 10.4), given to the
// game as the native record support::supportPinataTagGroupAsset_s (game/support/support_pinata_taggroup_types.h): its
// items in order, each its typeId and its type's members read by the beta PDB's names. meReadAsset
// (support_pinata_tag_group.cpp) reads it into a group's tag and class lists.
//
// The json's "items": each {"typeId": <a type of kTagGroupTypeNames>, <its members>}: tagDb and mask for a TagId and
// the runtime tag items, classDb and mask for a TagClass or RuntimeAllUsableClass, tag or tagClass and mask for the
// TagIdRuntime and TagClassRuntime items, taggroup (an asset of the install, 16 hex digits or empty) and mask for an
// Asset, index for a LinkIndex. "tagNullIndex", the word of the TagNull item that ended the items, is not loaded (no
// reader reads it). An item of another type (TagNull among them), or one lacking a member, is refused, naming it.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/support/support_pinata_taggroup_types.h"

namespace detip::native::assets {

namespace {

using support::supportPinataTagGroupItem_s;
using TypeId = support::supportPinataTagGroupTypeId_e;

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  support::supportPinataTagGroupAsset_s asset;
  const nlohmann::json* items = fields.List(document, "items");
  for (size_t i = 0; items != nullptr && i < items->size(); ++i) {
    fields.Begin((*items)[i], std::format("item {}", i));
    const std::string type = fields.Text("typeId");
    supportPinataTagGroupItem_s& item = asset.items.emplace_back();
    std::memset(&item, 0, sizeof(item));
    uint32_t typeId = support::kTagGroupTypeCount;
    for (uint32_t t = 0; t < support::kTagGroupTypeCount; ++t) {
      if (type == support::kTagGroupTypeNames[t]) {
        typeId = t;
      }
    }
    item.typeId = static_cast<TypeId>(typeId);
    switch (item.typeId) {
      case TypeId::supportPinataTagGroup_TagId:
      case TypeId::supportPinataTagGroup_RuntimeEatTag:
      case TypeId::supportPinataTagGroup_RuntimeTagEat:
      case TypeId::supportPinataTagGroup_RuntimeEatTagProduce:
      case TypeId::supportPinataTagGroup_RuntimeUseHome:
        fields.Read("tagDb", item.tagDb);
        fields.Read("mask", item.mask);
        break;
      case TypeId::supportPinataTagGroup_TagClass:
      case TypeId::supportPinataTagGroup_RuntimeAllUsableClass:
        fields.Read("classDb", item.classDb);
        fields.Read("mask", item.mask);
        break;
      case TypeId::supportPinataTagGroup_TagIdRuntime:
        fields.Read("tag", item.tag);
        fields.Read("mask", item.mask);
        break;
      case TypeId::supportPinataTagGroup_TagClassRuntime:
        fields.Read("tagClass", item.tagClass);
        fields.Read("mask", item.mask);
        break;
      case TypeId::supportPinataTagGroup_Asset:
        fields.Aid("taggroup", request.index, item.taggroup);
        fields.Read("mask", item.mask);
        break;
      case TypeId::supportPinataTagGroup_LinkIndex:
        fields.Read("index", item.index);
        break;
      default:
        if (!type.empty()) {
          fields.Refuse(std::format("item {}: \"{}\" is not a type an item can be (TagNull ends the items and is not one of them)", i, type));
        }
        break;
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset) + asset.items.size() * sizeof(supportPinataTagGroupItem_s));
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderTaggroup;
const Loader kLoaderTaggroup{
    .type = "taggroup",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
