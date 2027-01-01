#include "fabric/ui/library.h"

#include <algorithm>
#include <cctype>
#include <set>

#include "fabric/names.h"

namespace detip::native::fabric::ui {
namespace {

// Every folder of a list of paths, sorted.
template <typename Listed>
std::vector<std::string> FoldersOf(const std::vector<Listed>& listed) {
  std::set<std::string, std::less<>> folders;
  for (const Listed& one : listed) {
    std::string_view folder = one.path;
    for (size_t slash = folder.rfind('/'); slash != std::string_view::npos; slash = folder.rfind('/')) {
      folder = folder.substr(0, slash);
      if (!folders.emplace(folder).second) break;
    }
  }
  return {folders.begin(), folders.end()};
}

bool NameLetter(char letter) { return std::isalnum(static_cast<unsigned char>(letter)) || letter == '_' || letter == '#'; }

}  // namespace

LibraryFiles::~LibraryFiles() { stopping_ = true; }

void LibraryFiles::Start() {
  if (started_ || !library_) return;
  started_ = true;
  items_job_.Start([library = library_] { return library->Items(); });
  things_job_.Start([this] { return library_->Things(stopping_); });
}

bool LibraryFiles::Ready() {
  Start();
  std::optional<std::vector<LibraryItem>> read = ready_ ? std::nullopt : items_job_.Take();
  if (!read) return ready_;
  items_ = *std::move(read);
  item_folders_ = FoldersOf(items_);
  by_name_.reserve(items_.size());
  for (uint32_t i = 0; i < items_.size(); ++i) by_name_.emplace(Lower(items_[i].name), i);
  ready_ = true;
  return true;
}

bool LibraryFiles::ThingsReady() {
  Start();
  std::optional<std::vector<Thing>> read = things_ready_ ? std::nullopt : things_job_.Take();
  if (!read) return things_ready_;
  things_ = *std::move(read);
  thing_folders_ = FoldersOf(things_);
  for (uint32_t i = 0; i < things_.size(); ++i) {
    thing_by_path_.emplace(Lower(things_[i].path), i);
    for (const Thing::Part& part : things_[i].parts) things_with_[Lower(part.item)].push_back(i);
  }
  things_ready_ = true;
  return true;
}

const LibraryItem* LibraryFiles::Find(std::string_view name) const {
  const auto found = by_name_.find(Lower(name));
  return found != by_name_.end() ? &items_[found->second] : nullptr;
}

const Thing* LibraryFiles::FindThing(std::string_view path) const {
  const auto found = thing_by_path_.find(Lower(path));
  return found != thing_by_path_.end() ? &things_[found->second] : nullptr;
}

std::vector<const Thing*> LibraryFiles::ThingsWith(std::string_view item) const {
  std::vector<const Thing*> things;
  if (const auto found = things_with_.find(Lower(item)); found != things_with_.end()) {
    for (const uint32_t i : found->second) things.push_back(&things_[i]);
  }
  return things;
}

void LibraryFiles::FindUses() {
  if (!ready_ || uses_) return;
  if (!uses_job_.Running()) uses_job_.Start([this] { return LookThrough(); });
  if (std::optional<std::unique_ptr<Uses>> uses = uses_job_.Take()) uses_ = *std::move(uses);
}

float LibraryFiles::UsesProgress() const { return items_.empty() ? 1.0f : static_cast<float>(looked_at_) / static_cast<float>(items_.size()); }

const std::vector<uint32_t>* LibraryFiles::UsesOf(std::string_view name) const {
  if (!uses_) return nullptr;
  const auto found = uses_->find(Lower(name));
  return found != uses_->end() ? &found->second : nullptr;
}

// Every name of an item that stands in the text of another. Several items may share a file (the texts of a language), whose
// names in it are then only its own, so a file is read for its first item alone.
std::unique_ptr<LibraryFiles::Uses> LibraryFiles::LookThrough() {
  auto uses = std::make_unique<Uses>();
  std::set<std::filesystem::path> seen;
  for (uint32_t i = 0; i < items_.size() && !stopping_; ++i, ++looked_at_) {
    const LibraryItem& item = items_[i];
    if (!Same(Utf8(item.file.extension()), ".json") || !seen.insert(item.file).second) continue;
    const std::optional<std::string> text = library_->Text(item.file, nullptr);
    if (!text) continue;
    std::set<std::string> named;
    for (size_t at = text->find("\"aid_"); at != std::string::npos; at = text->find("\"aid_", at + 1)) {
      size_t end = at + 1;
      while (end < text->size() && NameLetter((*text)[end])) ++end;
      std::string name = Lower(std::string_view(*text).substr(at + 1, end - at - 1));
      if (!Same(name, item.name) && by_name_.contains(name)) named.insert(std::move(name));
    }
    for (const std::string& name : named) (*uses)[name].push_back(i);
  }
  return uses;
}

}  // namespace detip::native::fabric::ui
