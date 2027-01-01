#pragma once

// pinatascript_opcodes, native: the script commands' opcodes, each with its size and handler (the guest's constant
// tables at 0x82BBBA08 and 0x82BBBC18, dumped from the IDB). Native only.

#include <cstdint>

#include "game/pinatascript/pinatascript_callback_types.h"
#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::pinatascript {

// The opcodes (119; the tables end with 118), and those the script system itself looks for: a subroutine call, the
// end of an if (a subroutine call when its +8 is 0), a label, the end of a wait, the conditions' or, and and not, and
// a checkpoint.
inline constexpr uint32_t kPinataScriptOpcodes = 119;
inline constexpr uint32_t kOpCallSubroutine = 60;
inline constexpr uint32_t kOpIfEnd = 61;
inline constexpr uint32_t kOpLabel = 64;
inline constexpr uint32_t kOpWaitEnd = 67;
inline constexpr uint32_t kOpOr = 78;
inline constexpr uint32_t kOpAnd = 79;
inline constexpr uint32_t kOpNot = 80;
inline constexpr uint32_t kOpCheckpoint = 94;

// An opcode's size in bytes on the console, its header included (the installer's converter and the check step the pack
// by the same table), and its handler.
uint32_t pinatascriptOpcodeGetSize(uint32_t code);
pinatascriptOpFunc pinatascriptOpcodeGetHandler(uint32_t code);

// The command after a command: the next of its script's commands (the original stepped its opcode's size on), or null
// after the end (opcode 0). Inlined by the original.
inline pinatascriptOp_s* pinatascriptOpNext(pinatascriptOp_s* op) {
  return op->code == 0 ? nullptr : &(reinterpret_cast<pinatascriptCommand_s*>(op) + 1)->op;
}

}  // namespace detip::native::pinatascript
