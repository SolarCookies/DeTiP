#include "fabric/game_api.h"

#include <algorithm>
#include <memory>
#include <mutex>

#include "fabric/report.h"

namespace detip::native::fabric {
namespace {

struct Registry {
  std::mutex mutex;
  std::vector<std::unique_ptr<NamespaceDef>> namespaces;
};

Registry& GetRegistry() {
  static Registry registry;
  return registry;
}

NamespaceDef& FindOrAdd(std::string_view name) {
  Registry& registry = GetRegistry();
  std::lock_guard lock(registry.mutex);
  for (auto& ns : registry.namespaces) {
    if (ns->name == name) return *ns;
  }
  auto ns = std::make_unique<NamespaceDef>();
  ns->name = std::string(name);
  return *registry.namespaces.emplace_back(std::move(ns));
}

}  // namespace

const char* ValueTypeName(ValueType type) {
  switch (type) {
    case ValueType::kNone: return "nothing";
    case ValueType::kBool: return "boolean";
    case ValueType::kInt: return "integer";
    case ValueType::kFloat: return "number";
    case ValueType::kString: return "string";
    case ValueType::kObject: return "object";
  }
  return "?";
}

// TypeDef -----------------------------------------------------------------------------------------------

void TypeDef::AddField(FieldDef field) {
  const bool reads = field.get.params.size() == 1 && field.get.params.front() == ValueType::kObject && field.get.result != ValueType::kNone;
  const bool sets = !field.set.invoke || (field.set.params.size() == 2 && field.set.params.front() == ValueType::kObject);
  if (!reads || !sets) {
    GameError("field {} is read by a function of the object and set by one of the object and the value", field.get.name);
    return;
  }
  field.get.pure = true;
  std::erase_if(fields_, [&field](const FieldDef& existing) { return existing.name == field.name; });
  fields_.push_back(std::move(field));
}

TypeDef& TypeDef::Alive(std::function<bool(uint64_t handle)> alive) {
  alive_ = std::move(alive);
  return *this;
}

void TypeDef::AddMethod(FunctionDef function, std::string short_name) {
  if (function.params.empty() || function.params.front() != ValueType::kObject) {
    GameError("method {} must take the object as its first argument", function.name);
    return;
  }
  methods_.emplace_back(std::move(short_name), std::move(function));
}

const FieldDef* TypeDef::FindField(std::string_view name) const {
  for (const FieldDef& field : fields_) {
    if (field.name == name) return &field;
  }
  return nullptr;
}

const FunctionDef* TypeDef::FindMethod(std::string_view name) const {
  for (const auto& [short_name, function] : methods_) {
    if (short_name == name) return &function;
  }
  return nullptr;
}

FunctionDef* TypeDef::MethodToChange(std::string_view name) {
  for (auto& [short_name, function] : methods_) {
    if (short_name == name) return &function;
  }
  GameError("{} has no method {} to describe: declare it first", name_, name);
  return nullptr;
}

TypeDef& TypeDef::Pure(std::string_view method) {
  if (FunctionDef* function = MethodToChange(method)) function->pure = true;
  return *this;
}

TypeDef& TypeDef::Describe(std::string_view method, std::string description) {
  if (FunctionDef* function = MethodToChange(method)) function->description = std::move(description);
  return *this;
}

// Namespace ---------------------------------------------------------------------------------------------

Namespace::Namespace(std::string name) : name_(std::move(name)) { FindOrAdd(name_); }

void Namespace::AddFunction(FunctionDef function) {
  NamespaceDef& ns = FindOrAdd(name_);
  std::erase_if(ns.functions, [&](const FunctionDef& existing) { return existing.name == function.name; });
  ns.functions.push_back(std::move(function));
}

Namespace& Namespace::Constant(std::string name, Value value) {
  FindOrAdd(name_).constants.push_back({Qualify(name), std::move(value)});
  return *this;
}

Namespace& Namespace::Enum(std::string name, std::vector<std::pair<std::string, int64_t>> values) {
  FindOrAdd(name_).enums.push_back({Qualify(name), std::move(values)});
  return *this;
}

TypeDef& Namespace::Type(std::string name) {
  NamespaceDef& ns = FindOrAdd(name_);
  const std::string full = Qualify(name);
  for (auto& type : ns.types) {
    if (type->name() == full) return *type;
  }
  return *ns.types.emplace_back(std::make_unique<TypeDef>(full));
}

fabric::Event Namespace::Event(std::string name) {
  const std::string full = Qualify(name);
  NamespaceDef& ns = FindOrAdd(name_);
  if (std::find(ns.events.begin(), ns.events.end(), full) == ns.events.end()) ns.events.push_back(full);
  return fabric::Event(full);
}

Namespace& Namespace::Lua(std::string source) {
  FindOrAdd(name_).lua.push_back(std::move(source));
  return *this;
}

Namespace& Namespace::Category(std::string prefix, std::string title) {
  FindOrAdd(name_).categories.emplace_back(std::move(prefix), std::move(title));
  return *this;
}

Namespace& Namespace::Args(std::string name, std::vector<std::string> names) {
  FindOrAdd(name_).args.emplace_back(Qualify(name), std::move(names));
  return *this;
}

Namespace& Namespace::Choices(std::string name, std::vector<std::pair<std::string, std::string>> choices) {
  FindOrAdd(name_).choices.emplace_back(Qualify(name), std::move(choices));
  return *this;
}

Namespace& Namespace::Choices(std::string name, std::function<std::vector<std::pair<std::string, std::string>>()> list) {
  FindOrAdd(name_).live_choices.emplace_back(Qualify(name), std::move(list));
  return *this;
}

FunctionDef* Namespace::FunctionToChange(std::string_view name) {
  const std::string full = Qualify(name);
  for (FunctionDef& function : FindOrAdd(name_).functions) {
    if (function.name == full) return &function;
  }
  GameError("no function {} to describe: declare it first", full);
  return nullptr;
}

Namespace& Namespace::Pure(std::string_view name) {
  if (FunctionDef* function = FunctionToChange(name)) function->pure = true;
  return *this;
}

Namespace& Namespace::Describe(std::string_view name, std::string description) {
  if (FunctionDef* function = FunctionToChange(name)) function->description = std::move(description);
  return *this;
}

// Lookups -----------------------------------------------------------------------------------------------

const std::vector<std::unique_ptr<NamespaceDef>>& Namespaces() { return GetRegistry().namespaces; }

const FunctionDef* FindFunction(std::string_view name) {
  for (const auto& ns : Namespaces()) {
    for (const FunctionDef& function : ns->functions) {
      if (function.name == name) return &function;
    }
  }
  return nullptr;
}

const TypeDef* FindType(std::string_view name) {
  for (const auto& ns : Namespaces()) {
    for (const auto& type : ns->types) {
      if (type->name() == name) return type.get();
    }
  }
  return nullptr;
}

}  // namespace detip::native::fabric
