#pragma once

// Reading a mod's JSON by hand: a key that isn't there is its default, and one that holds another type than the format
// says is a ReadError naming the key, which the reader of the file (content/assets.h) turns into the reason the file is
// refused. nlohmann's own value() throws an error that names no key, and would end the program uncaught.

#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

namespace detip::native::fabric {

class ReadError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// The text under `key`, `fallback` when it isn't there.
std::string Text(const nlohmann::json& object, const char* key, std::string fallback = {});
// The list and the object under `key`, empty when it isn't there.
nlohmann::json List(const nlohmann::json& object, const char* key);
nlohmann::json Fields(const nlohmann::json& object, const char* key);

}  // namespace detip::native::fabric
