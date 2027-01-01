#pragma once

// The editors of a mod itself rather than of an asset of it: its metadata (mod.toml) and the translations of its texts.

#include <map>
#include <string>
#include <vector>

#include "fabric/ui/document.h"
#include "fabric/ui/editor_window.h"
#include "fabric/ui/widgets.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

class MetadataEditor : public EditorWindow {
 public:
  MetadataEditor(Workspace& workspace, const std::string& folder);

  static std::string KeyOf(std::string_view folder) { return std::string(folder) + "/mod.toml"; }

  std::string_view key() const override { return key_; }
  bool Changed() const override { return changed_; }
  bool Save() override;
  bool Draw() override;

 private:
  void DrawDependencies();

  Workspace& workspace_;
  ModInfo mod_;
  std::string key_;
  Status status_;
  bool changed_ = false;
};

// One language's texts at a time: each text of the mod's assets beside its translation, kept with the text it was made
// from, so one whose text has changed since is seen (content/localisation.h).
class TranslationsEditor : public EditorWindow {
 public:
  TranslationsEditor(Workspace& workspace, const std::string& folder);

  static std::string KeyOf(std::string_view folder) { return std::string(folder) + "/localisation"; }

  std::string_view key() const override { return key_; }
  bool Changed() const override { return changed_; }
  bool Save() override;
  bool Draw() override;

 private:
  struct Line {
    std::string key;
    std::string source;
  };

  std::filesystem::path File() const;
  void Collect();
  void Read(const std::string& language);
  void DrawLine(const Line& line, Json& texts);

  Workspace& workspace_;
  std::string folder_;
  std::string key_;
  std::string language_;  // the one shown, empty when the game has but one
  Json table_;            // its file
  std::vector<Line> lines_;
  uint64_t revision_ = 0;  // the workspace lines_ was made from
  std::string search_;
  bool only_open_ = false;  // only those missing or out of date
  Status status_;
  bool changed_ = false;
};

}  // namespace detip::native::fabric::ui
