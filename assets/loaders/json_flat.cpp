// json_flat: a read-only json document kept flat (json_flat.h).

#include "assets/loaders/json_flat.h"
#include "core/byte_text.h"

#include <format>

#include <nlohmann/json.hpp>

namespace detip::native::assets::json_flat {

// nlohmann json's SAX events written into a document. A container's node is made when it starts and its number noted as
// one of its parent's children; the children's numbers wait on one stack (pending_) until the container ends, when they
// move to the document's children as one run.
class Builder {
 public:
  using json = nlohmann::json;

  explicit Builder(Document& document) : document_(document) {}

  bool null() { Add(Kind::kNull); return true; }
  bool boolean(bool value) { Add(Kind::kBool).boolean = value; return true; }
  bool number_integer(json::number_integer_t value) { Add(Kind::kInteger).integer = value; return true; }
  bool number_unsigned(json::number_unsigned_t value) { Add(Kind::kUnsigned).unsignedInteger = value; return true; }
  bool number_float(json::number_float_t value, const json::string_t&) { Add(Kind::kFloat).floating = value; return true; }
  bool string(json::string_t& value) {
    Document::Node& node = Add(Kind::kString);
    node.start = Text(value, &node.length);
    return true;
  }
  bool binary(json::binary_t&) { return false; }  // json text has none
  bool key(json::string_t& value) {
    keyOffset_ = Text(value, &keyLength_);
    return true;
  }
  bool start_object(std::size_t) { return Open(Kind::kObject); }
  bool end_object() { return Close(); }
  bool start_array(std::size_t) { return Open(Kind::kArray); }
  bool end_array() { return Close(); }
  bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception&) { return false; }

 private:
  // A new node, a member of the object being built (with the key just read) or an element of the array, or the root.
  Document::Node& Add(Kind kind) {
    const uint32_t number = static_cast<uint32_t>(document_.nodes_.size());
    Document::Node& node = document_.nodes_.emplace_back();
    node.kind = kind;
    node.unsignedInteger = 0;
    if (!open_.empty()) {
      if (document_.nodes_[open_.back().node].kind == Kind::kObject) {
        node.keyOffset = keyOffset_;
        node.keyLength = keyLength_;
      }
      pending_.push_back(number);
    }
    return node;
  }

  bool Open(Kind kind) {
    Add(kind);
    open_.push_back({static_cast<uint32_t>(document_.nodes_.size() - 1), static_cast<uint32_t>(pending_.size())});
    return true;
  }

  bool Close() {
    const OpenContainer container = open_.back();
    open_.pop_back();
    Document::Node& node = document_.nodes_[container.node];
    node.start = static_cast<uint32_t>(document_.children_.size());
    node.length = static_cast<uint32_t>(pending_.size() - container.firstPending);
    document_.children_.insert(document_.children_.end(), pending_.begin() + container.firstPending, pending_.end());
    pending_.resize(container.firstPending);
    return true;
  }

  uint32_t Text(const std::string& value, uint32_t* length) {
    const uint32_t offset = static_cast<uint32_t>(document_.text_.size());
    document_.text_.append(value);
    *length = static_cast<uint32_t>(value.size());
    return offset;
  }

  struct OpenContainer {
    uint32_t node;
    uint32_t firstPending;
  };

  Document& document_;
  std::vector<OpenContainer> open_;
  std::vector<uint32_t> pending_;
  uint32_t keyOffset_ = 0;
  uint32_t keyLength_ = 0;
};

bool Document::Parse(std::span<const uint8_t> text) {
  nodes_.clear();
  children_.clear();
  text_.clear();
  // About one node for every eight bytes of an installed glb's json, and a third of its bytes in strings and keys.
  nodes_.reserve(text.size() / 8 + 16);
  children_.reserve(text.size() / 8 + 16);
  text_.reserve(text.size() / 3 + 16);
  Builder builder(*this);
  if (!nlohmann::json::sax_parse(TextOf(text), &builder) || nodes_.empty()) {
    nodes_.clear();
    children_.clear();
    text_.clear();
    return false;
  }
  return true;
}

Kind Value::kind() const {
  return document_ != nullptr ? document_->nodes_[node_].kind : Kind::kMissing;
}

bool Value::Bool() const {
  return IsBool() && document_->nodes_[node_].boolean;
}

double Value::Double() const {
  switch (kind()) {
    case Kind::kInteger: return static_cast<double>(document_->nodes_[node_].integer);
    case Kind::kUnsigned: return static_cast<double>(document_->nodes_[node_].unsignedInteger);
    case Kind::kFloat: return document_->nodes_[node_].floating;
    default: return 0.0;
  }
}

float Value::Float() const {
  switch (kind()) {
    case Kind::kInteger: return static_cast<float>(document_->nodes_[node_].integer);
    case Kind::kUnsigned: return static_cast<float>(document_->nodes_[node_].unsignedInteger);
    case Kind::kFloat: return static_cast<float>(document_->nodes_[node_].floating);
    default: return 0.0f;
  }
}

int64_t Value::I64() const {
  switch (kind()) {
    case Kind::kInteger: return document_->nodes_[node_].integer;
    case Kind::kUnsigned: return static_cast<int64_t>(document_->nodes_[node_].unsignedInteger);
    case Kind::kFloat: return static_cast<int64_t>(document_->nodes_[node_].floating);
    default: return 0;
  }
}

uint64_t Value::U64() const {
  switch (kind()) {
    case Kind::kInteger: return static_cast<uint64_t>(document_->nodes_[node_].integer);
    case Kind::kUnsigned: return document_->nodes_[node_].unsignedInteger;
    case Kind::kFloat: return static_cast<uint64_t>(document_->nodes_[node_].floating);
    default: return 0;
  }
}

std::string_view Value::String() const {
  if (!IsString()) return {};
  const Document::Node& node = document_->nodes_[node_];
  return std::string_view(document_->text_).substr(node.start, node.length);
}

std::string Value::Describe() const {
  switch (kind()) {
    case Kind::kMissing: return "nothing";
    case Kind::kNull: return "null";
    case Kind::kBool: return Bool() ? "true" : "false";
    case Kind::kInteger: return std::to_string(I64());
    case Kind::kUnsigned: return std::to_string(U64());
    case Kind::kFloat: return std::format("{}", Double());
    case Kind::kString: return std::format("\"{}\"", String());
    case Kind::kArray: return "a list";
    case Kind::kObject: return "an object";
  }
  return {};
}

uint32_t Value::Size() const {
  return IsArray() || IsObject() ? document_->nodes_[node_].length : 0;
}

Value Value::operator[](uint32_t index) const {
  if (index >= Size()) return {};
  return Value(document_, document_->children_[document_->nodes_[node_].start + index]);
}

Value::Iterator Value::begin() const {
  return Iterator(*this, 0);
}

Value::Iterator Value::end() const {
  return Iterator(*this, Size());
}

std::string_view Value::Key() const {
  if (document_ == nullptr) return {};
  const Document::Node& node = document_->nodes_[node_];
  return std::string_view(document_->text_).substr(node.keyOffset, node.keyLength);
}

Value Value::Find(std::string_view key) const {
  if (!IsObject()) return {};
  for (const Value member : *this) {
    if (member.Key() == key) return member;
  }
  return {};
}

uint64_t Value::U64Or(std::string_view key, uint64_t fallback) const {
  const Value value = Find(key);
  return value.IsNumber() ? value.U64() : fallback;
}

bool Value::BoolOr(std::string_view key, bool fallback) const {
  const Value value = Find(key);
  return value.IsBool() ? value.Bool() : fallback;
}

std::string_view Value::StringOr(std::string_view key, std::string_view fallback) const {
  const Value value = Find(key);
  return value.IsString() ? value.String() : fallback;
}

}  // namespace detip::native::assets::json_flat
