#include "fabric/ui/document.h"

#include <algorithm>
#include <fstream>

#include "fabric/hash.h"
#include "fabric/names.h"

namespace detip::native::fabric::ui {
namespace {

// The steps kept to undo.
constexpr size_t kMaxSteps = 200;
constexpr int kIndent = 2;

}  // namespace

std::optional<Json> ReadJsonFile(const std::filesystem::path& file, std::string* why) {
  std::ifstream in(file, std::ios::binary);
  if (!in) {
    if (why) *why = Utf8(file) + " can't be opened";
    return std::nullopt;
  }
  Json json = Json::parse(in, nullptr, false);
  if (json.is_discarded()) {
    if (why) *why = Utf8(file.filename()) + " isn't JSON";
    return std::nullopt;
  }
  return json;
}

bool WriteJsonFile(const std::filesystem::path& file, const Json& json, std::string* why) {
  const auto fail = [why, &file](const std::string& reason) {
    if (why) *why = "Couldn't write " + Utf8(file.filename()) + ": " + reason;
    return false;
  };
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  std::filesystem::path fresh = file;
  fresh += ".saving";
  {
    std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
    out << json.dump(kIndent, ' ', false, Json::error_handler_t::replace) << '\n';
    out.flush();
    if (!out) return fail("the disk didn't take it");
  }
  std::filesystem::rename(fresh, file, error);
  if (!error) return true;
  const std::string reason = error.message();
  std::filesystem::remove(fresh, error);
  return fail(reason);
}

uint64_t StampOf(const std::filesystem::path& file) {
  std::error_code error;
  const auto time = int64_t(std::filesystem::last_write_time(file, error).time_since_epoch().count());
  if (error) return 0;
  const uintmax_t size = std::filesystem::file_size(file, error);
  return Hash64().Part(std::to_string(time)).Part(std::to_string(size)).value();
}

const Json* FindMember(const Json& object, std::string_view key) {
  if (!object.is_object()) return nullptr;
  for (const auto& [name, value] : object.items()) {
    if (Same(name, key)) return &value;
  }
  return nullptr;
}

Json* FindMember(Json& object, std::string_view key) { return const_cast<Json*>(FindMember(std::as_const(object), key)); }

std::string TextMember(const Json& object, std::string_view key) {
  const Json* value = FindMember(object, key);
  return value && value->is_string() ? value->get<std::string>() : std::string();
}

void SetTextMember(Json& object, const std::string& key, const std::string& text) {
  if (text.empty()) object.erase(key);
  else object[key] = text;
}

nlohmann::json Plain(const Json& json) { return nlohmann::json(json); }

Json Ordered(const nlohmann::json& json) { return Json(json); }

bool Document::Commit() {
  if (!touched_) return false;
  touched_ = false;
  if (now_ == steps_[at_]) return false;
  steps_.resize(at_ + 1);
  steps_.push_back(now_);
  if (steps_.size() > kMaxSteps) steps_.erase(steps_.begin());
  at_ = steps_.size() - 1;
  changed_ = now_ != saved_;
  return true;
}

void Document::Take(size_t step) {
  at_ = step;
  now_ = steps_[at_];
  touched_ = false;
  changed_ = now_ != saved_;
}

void Document::Undo() {
  Commit();
  if (CanUndo()) Take(at_ - 1);
}

void Document::Redo() {
  if (!touched_ && CanRedo()) Take(at_ + 1);
}

void Document::MarkSaved() {
  Commit();
  saved_ = now_;
  changed_ = false;
}

}  // namespace detip::native::fabric::ui
