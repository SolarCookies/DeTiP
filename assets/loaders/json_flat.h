#pragma once

// A read-only json document kept flat: every value one small node in one array, every string and key in one text
// buffer, each container's children a run of node numbers in one more array. Built through nlohmann json's SAX
// interface, so no value of its own is allocated: nlohmann's own document allocates a node, a map entry and a string
// for every value and key, which was two thirds of an animation's load (docs/native_profiling.md 10.4 and 11.1).
//
//   json_flat::Document document;
//   if (!document.Parse(bytes)) ...                     // not json
//   const json_flat::Value root = document.Root();
//   for (const json_flat::Value accessor : root.Find("accessors")) ...
//   const uint32_t count = accessor.Find("count").U32();
//
// A value that is not there (a key an object lacks, an index past an array's end) is a missing value: every test on it
// is false, its size is 0 and its numbers are 0, so a reader can look a path up and test only its end. Numbers read as
// nlohmann's get<T>() reads them: the integer, unsigned or double the parser gave, cast to the type asked for.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::assets::json_flat {

enum class Kind : uint8_t { kMissing, kNull, kBool, kInteger, kUnsigned, kFloat, kString, kArray, kObject };

class Document;

// A value of a document, or a missing one; a small handle, copied freely, good while its document lives.
class Value {
 public:
  Value() = default;
  Value(const Document* document, uint32_t node) : document_(document), node_(node) {}

  Kind kind() const;
  bool IsMissing() const { return kind() == Kind::kMissing; }
  bool IsBool() const { return kind() == Kind::kBool; }
  bool IsNumber() const { const Kind k = kind(); return k == Kind::kInteger || k == Kind::kUnsigned || k == Kind::kFloat; }
  // A whole number, negative or not (nlohmann's is_number_integer).
  bool IsInteger() const { const Kind k = kind(); return k == Kind::kInteger || k == Kind::kUnsigned; }
  // A whole number written without a sign (nlohmann's is_number_unsigned).
  bool IsUnsigned() const { return kind() == Kind::kUnsigned; }
  bool IsString() const { return kind() == Kind::kString; }
  bool IsArray() const { return kind() == Kind::kArray; }
  bool IsObject() const { return kind() == Kind::kObject; }

  bool Bool() const;
  double Double() const;
  float Float() const;
  int64_t I64() const;
  uint64_t U64() const;
  uint32_t U32() const { return static_cast<uint32_t>(U64()); }
  std::string_view String() const;
  // The value as json text for a note: a number or a string as written, a container by its kind.
  std::string Describe() const;

  // An array's elements or an object's members, in the order written; 0 for anything else.
  uint32_t Size() const;
  Value operator[](uint32_t index) const;
  // An object's member's key (empty for a value that is not a member).
  std::string_view Key() const;
  // An object's member of that key (the first, if the text had it twice); missing when there is none.
  Value Find(std::string_view key) const;
  bool Contains(std::string_view key) const { return !Find(key).IsMissing(); }

  // The value of key as a number, or fallback when the object lacks it or it is not a number (nlohmann's value()).
  uint64_t U64Or(std::string_view key, uint64_t fallback) const;
  uint32_t U32Or(std::string_view key, uint32_t fallback) const { return static_cast<uint32_t>(U64Or(key, fallback)); }
  bool BoolOr(std::string_view key, bool fallback) const;
  std::string_view StringOr(std::string_view key, std::string_view fallback) const;

  // A range for over an array's elements or an object's members.
  class Iterator;
  Iterator begin() const;
  Iterator end() const;

 private:
  const Document* document_ = nullptr;
  uint32_t node_ = 0;
};

class Value::Iterator {
 public:
  Iterator(Value container, uint32_t index) : container_(container), index_(index) {}
  Value operator*() const { return container_[index_]; }
  Iterator& operator++() { ++index_; return *this; }
  bool operator!=(const Iterator& other) const { return index_ != other.index_; }

 private:
  Value container_;
  uint32_t index_;
};

class Document {
 public:
  // The text parsed; false (and an empty document) when it is not json.
  bool Parse(std::span<const uint8_t> text);
  Value Root() const { return nodes_.empty() ? Value() : Value(this, 0); }

 private:
  friend class Value;
  friend class Builder;

  struct Node {
    Kind kind = Kind::kNull;
    uint32_t keyOffset = 0;
    uint32_t keyLength = 0;
    // A string's text, or a container's children (their node numbers in children_).
    uint32_t start = 0;
    uint32_t length = 0;
    union {
      bool boolean;
      int64_t integer;
      uint64_t unsignedInteger;
      double floating;
    };
  };

  std::vector<Node> nodes_;
  std::vector<uint32_t> children_;
  std::string text_;
};

}  // namespace detip::native::assets::json_flat
