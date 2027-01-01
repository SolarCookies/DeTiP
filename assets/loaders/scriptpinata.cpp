// The pinata script loader: a pinata script asset (aid_scriptpinata_<name>), installed as
// content/scriptpinata/<name>.json by the installer's pinata script converter
// (install/converters/scriptpinata.cpp, docs/native_install.md 10.4), given to the game as the native record
// pinatascript::pinatascriptAsset_s (game/pinatascript/pinatascript_callback_types.h): its commands in order, each
// the record its opcode names with its members read by name, then an end command. The script system steps through the
// commands and each handler reads its own record.
//
// The json's "commands": each {"op": <the opcode's name, kPinataScriptOpcodeNames>, <the record's members>}. A command
// of no known opcode, one lacking a member, or text too long for its member is refused, naming it.

#include <cstring>
#include <format>
#include <iterator>
#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/pinatascript/pinatascript_callback_types.h"
#include "game/pinatascript/pinatascript_opcode_names.h"

namespace detip::native::assets {

namespace {

namespace ps = pinatascript;

// A 32 byte name (pinatascriptLabel_s) as the text member it holds.
void ReadName(records::Json& fields, std::string_view member, ps::pinatascriptLabel_s& label) {
  fields.Read(member, reinterpret_cast<char(&)[sizeof(label.bytes)]>(label.bytes));
}

void ReadPosition(records::Json& fields, ml::mlVec& position) {
  fields.Read("x", position.x);
  fields.Read("y", position.y);
  fields.Read("z", position.z);
}

void ReadFilter(records::Json& fields, ps::pinatascriptSearchFilter_s& filter) {
  fields.Read("maturity", filter.maturity);
  fields.Read("mating", filter.mating);
  fields.Read("mode", filter.mode);
}

void ReadChecks(records::Json& fields, ps::pinatascriptCmdAvatarChecks_s& checks) {
  fields.Read("testResidency", checks.testResidency);
  fields.Read("residency", checks.residency);
  fields.Read("maturity", checks.maturity);
  fields.Read("canMate", checks.canMate);
  fields.Read("memories", checks.memories);
}

void ReadCounts(records::Json& fields, uint32_t (&locations)[3], uint32_t (&values)[3], ps::pinatascriptCmdCountCompare_s& compare) {
  fields.Read("location0", locations[0]);
  fields.Read("location1", locations[1]);
  fields.Read("location2", locations[2]);
  fields.Read("value0", values[0]);
  fields.Read("value1", values[1]);
  fields.Read("value2", values[2]);
  fields.Read("compare", compare.compare);
  fields.Read("wanted", compare.wanted);
}

// The members of a command of its opcode into its record (the union member the opcode names).
void ReadCommand(records::Json& fields, const Index& index, ps::pinatascriptCommand_s& command) {
  switch (command.op.code) {
    case 1: case 2: case 3: case 4: case 14: case 25: case 30: case 63: case 64: case 94: case 104: case 112:
      ReadName(fields, "name", command.name.name);
      break;
    case 5: case 8: case 10: case 11: case 12: case 13: case 16: case 28: case 44:
      ReadName(fields, "name", command.nameWords.name);
      fields.Read("first", command.nameWords.first);
      fields.Read("second", command.nameWords.second);
      break;
    case 6: {
      ps::pinatascriptCmdTriggerCharacter_s& cmd = command.triggerCharacter;
      ReadName(fields, "name", cmd.name);
      fields.Read("character", cmd.character);
      fields.Aid("line", index, cmd.line.bytes);
      fields.Read("automatic", cmd.automatic);
      fields.Read("keepOpen", cmd.keepOpen);
      fields.Read("timed", cmd.timed);
      fields.Read("dismissable", cmd.dismissable);
      fields.Read("viewedCancelled", cmd.viewedCancelled);
      fields.Read("answer", cmd.answer);
      fields.Read("returnMode", cmd.returnMode);
      fields.Read("unknown_54", cmd.unknown_54);
      ReadName(fields, "speaker", cmd.speaker);
      ReadName(fields, "subject", cmd.subject);
      break;
    }
    case 9: {
      ps::pinatascriptCmdAddPhrase_s& cmd = command.addPhrase;
      ReadName(fields, "name", cmd.name);
      fields.Read("phrase", cmd.phrase);
      fields.Read("repetitions", cmd.repetitions);
      fields.Read("priority", cmd.priority);
      fields.Read("strategy", cmd.strategy);
      fields.Read("type", cmd.type);
      break;
    }
    case 15: case 17:
      ReadName(fields, "name", command.strategy.name);
      fields.Read("strategy", command.strategy.strategy);
      break;
    case 19: {
      ps::pinatascriptCmdTalkToPlayer_s& cmd = command.talkToPlayer;
      ReadName(fields, "name", cmd.name);
      fields.Read("keepStrategy", cmd.keepStrategy);
      fields.Read("speech", cmd.speech);
      fields.Read("strategy", cmd.strategy);
      fields.Read("first", cmd.first);
      fields.Read("second", cmd.second);
      break;
    }
    case 20: case 21:
      fields.Read("tag", command.targetInGroup.tag);
      fields.Aid("group", index, command.targetInGroup.group.bytes);
      if (command.op.code == 21) {
        fields.Read("flagged", command.targetInGroup.flagged);
      }
      break;
    case 23:
      fields.Read("cue", command.playOneShot.cue);
      fields.Read("volume", command.playOneShot.volume);
      break;
    case 26: {
      ps::pinatascriptCmdAvatarPlace_s& cmd = command.avatarPlace;
      ReadName(fields, "name", cmd.name);
      fields.Read("tag", cmd.tag);
      ReadPosition(fields, cmd.position);
      fields.Read("yaw", cmd.yaw);
      fields.Read("age", cmd.age);
      fields.Read("owner", cmd.owner);
      fields.Read("value", cmd.value);
      break;
    }
    case 27:
      ReadName(fields, "name", command.avatarSetPosition.name);
      ReadPosition(fields, command.avatarSetPosition.position);
      fields.Read("yaw", command.avatarSetPosition.yaw);
      break;
    case 33: case 36: case 40:
      fields.Read("tag", command.cursorCheck.tag);
      fields.Read("tagClass", command.cursorCheck.tagClass);
      fields.Read("byClass", command.cursorCheck.byClass);
      if (command.op.code != 33) {
        ReadChecks(fields, command.cursorCheck.checks);
      }
      break;
    case 37:
      fields.Read("tag", command.cursorCheckTarget.tag);
      fields.Read("tagClass", command.cursorCheckTarget.tagClass);
      fields.Read("byClass", command.cursorCheckTarget.byClass);
      fields.Read("testTool", command.cursorCheckTarget.testTool);
      fields.Read("tool", command.cursorCheckTarget.tool);
      ReadChecks(fields, command.cursorCheckTarget.checks);
      break;
    case 48: {
      ps::pinatascriptCmdCameraParams_s& cmd = command.cameraParams;
      fields.Read("setPitch", cmd.setPitch);
      fields.Read("pitch", cmd.pitch);
      fields.Read("setHeight", cmd.setHeight);
      fields.Read("height", cmd.height);
      fields.Read("setDistance", cmd.setDistance);
      fields.Read("distance", cmd.distance);
      fields.Read("setYaw", cmd.setYaw);
      fields.Read("yaw", cmd.yaw);
      break;
    }
    case 50:
      ReadPosition(fields, command.cursorSetPosition.position);
      fields.Read("yaw", command.cursorSetPosition.yaw);
      break;
    case 54:
      fields.Aid("cutscene", index, command.cutscenePlay.cutscene.bytes);
      fields.Read("cue", command.cutscenePlay.cue);
      fields.Read("volume", command.cutscenePlay.volume);
      fields.Read("setupCamera", command.cutscenePlay.setupCamera);
      break;
    case 58: {
      ps::pinatascriptCmdSetAvatarFlagged_s& cmd = command.setAvatarFlagged;
      fields.Read("flagged", cmd.flagged);
      fields.Read("tag", cmd.tag);
      fields.Read("tagClass", cmd.tagClass);
      fields.Read("byClass", cmd.byClass);
      fields.Read("attributeA", cmd.attributeA);
      fields.Read("attributeB", cmd.attributeB);
      ReadFilter(fields, cmd.filter);
      break;
    }
    case 60: case 65: case 77:
      fields.Aid("aid", index, command.aidOnly.aid.bytes);
      break;
    case 61:
      fields.Read("action", command.ifEnd.action);
      fields.Aid("subroutine", index, command.ifEnd.subroutine.bytes);
      ReadName(fields, "label", command.ifEnd.label);
      break;
    case 66: case 101: case 102:
      fields.Read("value", command.floatValue.value);
      break;
    case 69:
      fields.Read("timed", command.waitStart.timed);
      fields.Read("time", command.waitStart.time);
      break;
    case 72:
      for (uint32_t i = 0; i < std::size(command.words72.words); ++i) {
        fields.Read(std::format("word{}", i), command.words72.words[i]);
      }
      break;
    case 73:
      ReadCounts(fields, command.tagClassCount.locations, command.tagClassCount.values, command.tagClassCount.compare);
      fields.Read("tagClass", command.tagClassCount.tagClass);
      break;
    case 74:
      ReadCounts(fields, command.tagCount.locations, command.tagCount.values, command.tagCount.compare);
      fields.Read("tag", command.tagCount.tag);
      fields.Read("attributeA", command.tagCount.attributeA);
      fields.Read("kindB", command.tagCount.kindB);
      fields.Read("kindC", command.tagCount.kindC);
      break;
    case 75:
      ReadCounts(fields, command.tagGroupCount.locations, command.tagGroupCount.values, command.tagGroupCount.compare);
      fields.Aid("group", index, command.tagGroupCount.group.bytes);
      break;
    case 84:
      fields.Read("stat", command.checkStatValue.stat);
      fields.Read("compare", command.checkStatValue.compare);
      fields.Read("value", command.checkStatValue.value);
      fields.Read("useLocal", command.checkStatValue.useLocal);
      break;
    case 87:
      fields.Read("stat", command.randomStat.stat);
      fields.Read("low", command.randomStat.low);
      fields.Read("high", command.randomStat.high);
      break;
    case 88:
      fields.Read("stat", command.maskStat.stat);
      fields.Read("value", command.maskStat.value);
      fields.Read("operation", command.maskStat.operation);
      break;
    case 90:
      fields.Read("stat", command.modifyStat.stat);
      fields.Read("operation", command.modifyStat.operation);
      fields.Read("useLocal", command.modifyStat.useLocal);
      break;
    case 98: case 100:
      fields.Read("hours", command.time.hours);
      fields.Read("minutes", command.time.minutes);
      fields.Read("seconds", command.time.seconds);
      if (command.op.code == 98) {
        fields.Read("useDay", command.time.useDay);
        fields.Read("day", command.time.day);
      }
      break;
    case 110:
      fields.Read("aid", command.playLocVideo.aid);
      fields.Read("skippable", command.playLocVideo.skippable);
      break;
    case 111:
      fields.Read("name", command.playVideo.name);
      break;
    case 113:
      fields.Read("showMenu125", command.setInterface.showMenu125);
      fields.Read("showMenu136", command.setInterface.showMenu136);
      fields.Read("showMarker", command.setInterface.showMarker);
      fields.Read("showMenu126", command.setInterface.showMenu126);
      break;
    case 115: {
      ps::pinatascriptCmdShowClosestPinataInfo_s& cmd = command.showClosestPinataInfo;
      fields.Read("tag", cmd.tag);
      fields.Read("tagClass", cmd.tagClass);
      fields.Read("byClass", cmd.byClass);
      fields.Read("attributeA", cmd.attributeA);
      fields.Read("attributeB", cmd.attributeB);
      ReadFilter(fields, cmd.filter);
      break;
    }
    case 116:
      fields.Aid("cutscene", index, command.cutsceneCamera.cutscene.bytes);
      fields.Read("cue", command.cutsceneCamera.cue);
      fields.Read("volume", command.cutsceneCamera.volume);
      fields.Read("caption", command.cutsceneCamera.caption);
      break;
    case 117:
      fields.Read("speaker", command.showPip.speaker);
      fields.Read("keepOpen", command.showPip.keepOpen);
      fields.Read("cancelOpen", command.showPip.cancelOpen);
      fields.Aid("pip", index, command.showPip.pip.bytes);
      break;
    case 18: case 24: case 32: case 38: case 39: case 42: case 43: case 49: case 52: case 55: case 57: case 70: case 76:
    case 81: case 83: case 85: case 86: case 89: case 91: case 95: case 97: case 99: case 108: case 109: case 114:
    case 118:
      fields.Read("value", command.word.value);
      fields.Read("second", command.word.second);
      break;
    default:
      break;  // a command of its header alone
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  ps::pinatascriptAsset_s asset;
  const nlohmann::json* commands = fields.List(document, "commands");
  for (size_t i = 0; commands != nullptr && i < commands->size(); ++i) {
    fields.Begin((*commands)[i], std::format("command {}", i));
    const std::string name = fields.Text("op");
    ps::pinatascriptCommand_s& command = asset.commands.emplace_back();
    std::memset(&command, 0, sizeof(command));
    for (uint32_t code = 1; code < std::size(ps::kPinataScriptOpcodeNames); ++code) {
      if (name == ps::kPinataScriptOpcodeNames[code]) {
        command.op.code = code;
      }
    }
    if (command.op.code == 0) {
      if (!name.empty()) {
        fields.Refuse(std::format("command {}: \"{}\" is not a pinata script opcode", i, name));
      }
      continue;
    }
    ReadCommand(fields, request.index, command);
  }
  std::memset(&asset.commands.emplace_back(), 0, sizeof(ps::pinatascriptCommand_s));  // the end command
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset)) + records::BytesOf(asset.commands);
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderScriptpinata;
const Loader kLoaderScriptpinata{
    .type = "scriptpinata",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
