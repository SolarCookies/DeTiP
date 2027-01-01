// The fxemitter loader, and the load it shares with the fxparticle loader (fx_opcodes.h): an fx emitter asset
// (aid_fxemitter_<name>) or fx particle asset (aid_fxparticle_<name>), installed as content/<type>/<name>.json by the
// installer's converter of its type (install/converters/fxemitter.cpp, fxparticle.cpp, docs/native_install.md
// 10.4), given to the game as its records, fx::fxNextGenOpCode_s (game/fx/fx_opcode_types.h) in one block, the
// General_End record last. The data assetManOpen gives is the first record; the emitter parser, the particle program and
// meOnHit step to the next record and read each record's members through its opcode's structure.
//
// The json's "opCodes", in order: each {"opCodeEnum": <the opcode's name without "opCode_">, <its members by the beta
// PDB's names, a nested one as a nested object>}, ending with the one "General_End". Refused, naming the record: an
// opcode with no record structure, a missing member, a value out of its member's range, text too long for its member, an
// aid of no asset of the install, a list without its General_End or with one before its end.

#include <cstring>
#include <format>
#include <string>
#include <string_view>

#include "assets/loaders/fx_opcodes.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"

namespace detip::native::assets {

namespace fxopcodes {

namespace {

// A record's object with its nested objects spread out, each member under its path ("yawRange": {"min": 1} as
// "yawRange.min": 1), so the record's fields read by path.
void Flatten(const nlohmann::json& object, const std::string& prefix, nlohmann::json& out) {
  for (const auto& [key, value] : object.items()) {
    const std::string path = prefix.empty() ? key : prefix + "." + key;
    if (value.is_object()) {
      Flatten(value, path, out);
    } else {
      out[path] = value;
    }
  }
}

// One member read from its field into the record.
template <typename T>
void ReadMember(records::Json& fields, const Field& field, uint8_t* record) {
  T value{};
  fields.Read(field.path, value);
  std::memcpy(record + field.member, &value, sizeof(value));
}

void ReadField(records::Json& fields, const Index& index, const Field& field, uint8_t* record) {
  switch (field.kind) {
    case Kind::kU8: return ReadMember<uint8_t>(fields, field, record);
    case Kind::kU16: return ReadMember<uint16_t>(fields, field, record);
    case Kind::kI32: return ReadMember<int32_t>(fields, field, record);
    case Kind::kU32: return ReadMember<uint32_t>(fields, field, record);
    case Kind::kF32: return ReadMember<float>(fields, field, record);
    case Kind::kAid: return fields.Aid(field.path, index, record + field.member);
    case Kind::kText: {
      std::string text;
      fields.Read(field.path, text);
      if (text.size() >= field.bytes) {
        fields.Refuse(std::format("\"{}\" is longer than its {} characters", field.path, field.bytes - 1));
        return;
      }
      std::memcpy(record + field.member, text.data(), text.size());
      return;
    }
  }
}

}  // namespace

bool LoadOpCodes(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* list = fields.List(document, "opCodes");
  if (list == nullptr || list->empty()) {
    *problem = request.file.string() + " lacks the list \"opCodes\" (with its General_End) an fx stream needs";
    return false;
  }
  const size_t count = list->size();
  fx::fxNextGenOpCode_s* records = NewArray<fx::fxNextGenOpCode_s>(count);
  if (records == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::memset(static_cast<void*>(records), 0, count * sizeof(fx::fxNextGenOpCode_s));
  nlohmann::json flat;
  for (size_t i = 0; i < count; ++i) {
    flat = nlohmann::json::object();
    Flatten((*list)[i], "", flat);
    fields.Begin(flat, std::format("record {}", i));
    const std::string name = fields.Text("opCodeEnum");
    const OpCode* op = FindOpCode(std::string_view(name));
    if (op == nullptr) {
      fields.Refuse(std::format("record {}: \"{}\" is not an fx opcode with a record structure", i, name));
      continue;
    }
    if ((op->opcode == fx::opCode_General_End) != (i + 1 == count)) {
      fields.Refuse(std::format("record {}: General_End must be the last record, and only it", i));
    }
    records[i].common.opCodeEnum = op->opcode;
    for (const Field& field : op->fields) {
      ReadField(fields, request.index, field, reinterpret_cast<uint8_t*>(&records[i]));
    }
  }
  if (!fields.Clean(problem)) {
    DeleteArray(records);
    return false;
  }
  out.kind = kKindRecords;
  out.data = records;
  out.dataSize = static_cast<uint32_t>(count * sizeof(fx::fxNextGenOpCode_s));
  out.release = [](void* data) { DeleteArray(static_cast<fx::fxNextGenOpCode_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace fxopcodes

extern const Loader kLoaderFxemitter;
const Loader kLoaderFxemitter{
    .type = "fxemitter",
    .load = fxopcodes::LoadOpCodes,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
