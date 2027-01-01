#pragma once

// An asset's file while it is edited (docs/native_fabric_ui.md, Saving): the whole JSON, its keys in the order the file
// has them, whatever this version knows of them. An editor changes the values it shows and leaves the rest, so a field of
// a newer version or another program is never lost, and an asset saved untouched says what it said. Written as the old mod
// system wrote its files, which reads them back.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::fabric::ui {

using Json = nlohmann::ordered_json;

// A file read, or none with why it can't be.
std::optional<Json> ReadJsonFile(const std::filesystem::path& file, std::string* why);
// Written whole beside it first and then put in its place, so a write that fails leaves the old file. False with why.
bool WriteJsonFile(const std::filesystem::path& file, const Json& json, std::string* why);

// A file's time and size as one number, to tell whether it changed; 0 for no file.
uint64_t StampOf(const std::filesystem::path& file);

// An object's value under a key, ignoring case as the fabric does; null for none, and for what isn't an object.
const Json* FindMember(const Json& object, std::string_view key);
Json* FindMember(Json& object, std::string_view key);
// The text under a key, empty for none.
std::string TextMember(const Json& object, std::string_view key);
// The text set under a key, which goes when the text is empty.
void SetTextMember(Json& object, const std::string& key, const std::string& text);

// What the fabric's own functions take, and back.
nlohmann::json Plain(const Json& json);
Json Ordered(const nlohmann::json& json);

// A document with its history: every edit a step to undo and redo.
class Document {
 public:
  explicit Document(Json json) : now_(json), saved_(json), steps_{std::move(json)} {}

  // As it is now, to draw and change. Touch says it changed.
  Json& now() { return now_; }
  const Json& now() const { return now_; }

  void Touch() { touched_ = true; }
  // An edit is over (nothing is being dragged or typed in): what changed becomes a step. True when there was something.
  bool Commit();
  void Undo();
  void Redo();
  bool CanUndo() const { return at_ > 0; }
  bool CanRedo() const { return at_ + 1 < steps_.size(); }

  // Whether it says something the file doesn't.
  bool Changed() const { return touched_ || changed_; }
  void MarkSaved();

 private:
  void Take(size_t step);

  Json now_;
  Json saved_;
  std::vector<Json> steps_;
  size_t at_ = 0;
  bool touched_ = false;  // changed since the last step
  bool changed_ = false;  // the step it's at isn't what was saved
};

}  // namespace detip::native::fabric::ui
