#include "fabric/json_read.h"

namespace detip::native::fabric {
namespace {

// The value under `key` when it's there; a ReadError when it isn't what `expected` says.
const nlohmann::json* Held(const nlohmann::json& object, const char* key, bool (nlohmann::json::*is)() const noexcept, const char* expected) {
  const auto found = object.find(key);
  if (found == object.end()) return nullptr;
  if (!(*found.*is)()) throw ReadError("\"" + std::string(key) + "\" is " + expected + ", not " + found->dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
  return &*found;
}

}  // namespace

std::string Text(const nlohmann::json& object, const char* key, std::string fallback) {
  const nlohmann::json* held = Held(object, key, &nlohmann::json::is_string, "text");
  return held ? held->get<std::string>() : std::move(fallback);
}

nlohmann::json List(const nlohmann::json& object, const char* key) {
  const nlohmann::json* held = Held(object, key, &nlohmann::json::is_array, "a list");
  return held ? *held : nlohmann::json::array();
}

nlohmann::json Fields(const nlohmann::json& object, const char* key) {
  const nlohmann::json* held = Held(object, key, &nlohmann::json::is_object, "an object");
  return held ? *held : nlohmann::json::object();
}

}  // namespace detip::native::fabric
