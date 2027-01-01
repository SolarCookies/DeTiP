#pragma once

// The mods' new things put into the game before it starts (docs/native_fabric_pinatas.md 5.3 and 5.9): a tag for each, then
// the assets the game would have for a thing of its own. A kind of asset has a maker over ThingMaker, which calls the steps
// it needs in the order it needs them.

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fabric/report.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_asset.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

// The tag a thing that passed its checks asks for. None, with the reason said, for one whose mod has no namespace or whose
// name another of its mod has.
std::optional<tags::ModTag> TagFor(const Thing& thing);

std::vector<uint8_t> BytesOf(std::string_view text);

// One thing's assets as they are made. A step that fails is said, and the thing is as its base in that, or without one as its
// class (thing_defaults.h).
class ThingMaker {
 public:
  ThingMaker(const Thing& thing, int32_t tag) : thing_(thing), tag_(tag), token_(tags::Token(tag)), class_(ClassOf(thing.tagClass)) {}

 protected:
  bool HasBase() const { return thing_.base != tags::kNoTag; }

  // The record everything after is put over: the base's or the class's, with the body of the thing whose model it has.
  bool StartRecord();
  // Says which of the tag groups it asks for are none. The registry has it in the rest (tags.h, GroupChoice).
  void CheckGroupNames() const;
  // The tag group that stands for the thing alone (OwnGroupOf).
  void MakeOwnGroup() const { MakeGroup(OwnGroupOf(tag_), "TagId"); }
  // A tag group of one item about the thing: itself ("TagId"), or who lives in it ("RuntimeUseHome").
  void MakeGroup(std::string_view group, std::string_view kind) const;
  // The mod's own model, when the file names one. With pictures of its own it has a model of its own too, the game's with
  // those on it. The game names the rest of a model's assets after it, so the animations, skeleton and the like of the
  // game's get a second name each.
  void MakeModel();
  // What the game says of it: the base's lines when it has one, with the asset's own over them in the language each is loaded in.
  void MakeTexts() const;
  // Its record as an asset: the one it started from with its tag, price, size, icon and the asset's own stats in it.
  bool MakeStats();

  // The game's thing whose body it has, after MakeModel: its base, the one its model is of, or the one its own model's rig is
  // like.
  int32_t Body() const { return body_; }

  // What it was made from, for the log: "made from Fruit_apple (tag 331)".
  std::string Origin() const;

  bool MakeAsset(const std::string& name, std::vector<uint8_t> file) const;

  template <typename... A>
  void Warn(std::format_string<A...> format, A&&... args) const {
    fabric::Warn(thing_.mod, thing_.path, format, std::forward<A>(args)...);
  }
  template <typename... A>
  void Error(std::format_string<A...> format, A&&... args) const {
    fabric::Error(thing_.mod, thing_.path, format, std::forward<A>(args)...);
  }

  const Thing& thing_;
  const int32_t tag_;
  const std::string& token_;
  const ThingClass& class_;
  StatsRecord stats_;

 private:
  int32_t body_ = tags::kNoTag;

  // The Model asset its file names. One that can't be made leaves the base's body. Without a base there is none, and the game
  // can't do without, so the thing has that of the first of its class.
  void TakeOwnModel();
  // The rest of a body, which a model can't say (how a thing comes into a garden, turns, sleeps and fights): that of the
  // game's thing its rig names. When it names none a base's stays, and without a base it is that of one that suits the model.
  void TakeBodyLike(const models::MadeModel& made);
  bool TakeBodyOf(int32_t tag);
  // The first of the game's things of its class with a record, kNoTag for none.
  int32_t FirstOfClass() const;
  bool ReadRecord(int32_t tag, StatsRecord& record) const;
  // An asset's name with the thing's token where it has the game's model's name after the class's, empty when it has not:
  // "aid_anim_pinata_avatar_fruit_apple_idle" is the fruit's, "aid_anim_pinata_avatar_biftree_apple_all" the tree's.
  std::string WithModelName(std::string_view asset, std::string_view model) const;
  void NameModelAssets(std::string_view model, std::string_view modelAsset) const;
};

}  // namespace detip::native::modding::things
