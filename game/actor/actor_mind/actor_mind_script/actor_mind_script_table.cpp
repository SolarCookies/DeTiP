// actor_mind_script_table, native: a mind's script table: a script's asset by name, where a name with a '?' picks one of
// the numbered scripts of that name at random.
//
// The table is the script table asset's native record (actorMindScriptTableEntry_s, sorted by name without case), which
// the scripttable loader fills from the installed table.

#include <charconv>

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The name buffer the filtered search builds its names in (a file static of the original, 0x83E9ECB0).
constexpr uint32_t kFilterBufferSize = 2048;

char* FilterBuffer() {
  static char buffer[kFilterBufferSize];
  return buffer;
}

// The end of a string.
char* StringEnd(char* s) {
  char* end = s;
  while (*end != 0) {
    ++end;
  }
  return end;
}

// The number appended at end as its decimal digits, terminated. The original appends it with glStringSupportCatInt,
// which has no native version (it copies bytes from the guest stack); for the positive numbers it is given here it
// writes the same digits. A 0 is written as "0" by hand, as the original does.
void AppendNumber(char* end, int32_t number) {
  if (number == 0) {
    end[0] = '0';
    end[1] = 0;
    return;
  }
  char* const limit = FilterBuffer() + kFilterBufferSize - 1;
  const std::to_chars_result result = std::to_chars(end, limit, number);
  *result.ptr = 0;
}

}  // namespace

// actorMindScriptTableGetScriptAid(mind, name): the script asset id of the mind's table entry for name (with a '?', a
// random one of its numbered entries), or null. (The original also tests the table's address, never null, for 0.)
const char* actorMindScriptTableGetScriptAid(actorMindInst_s* mind, const char* name) {
  const actorMindScript_s* table = &mind->_script;
  const char* filter = libcmt::strchr(const_cast<char*>(name), '?');
  actorMindScriptTableEntry_s* entry = filter != nullptr ? meFindScriptTableEntryWithFilter(table, name, filter) : meFindScriptTableEntry(table, name);
  return entry != nullptr ? entry->scriptAid : nullptr;
}
DETIP_NATIVE(sub_821BC520, actorMindScriptTableGetScriptAid);

// meFindScriptTableEntry(table, name): the table's entry named name (without case, a binary search), or null.
actorMindScriptTableEntry_s* meFindScriptTableEntry(const actorMindScript_s* table, const char* name) {
  int32_t low = 0;
  int32_t high = static_cast<int32_t>(table->numEntries) - 1;
  if (high < 0) {
    return nullptr;
  }
  actorMindScriptTableEntry_s* entries = table->entries;
  do {
    const int32_t middle = (low + high) >> 1;
    actorMindScriptTableEntry_s* entry = entries + middle;
    const int32_t order = gl::glStringCompareI(entry->name, name);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return entry;
    }
  } while (low <= high);
  return nullptr;
}
DETIP_NATIVE(sub_821BC598, meFindScriptTableEntry);

// meFindScriptTableEntryWithFilter(table, name, filter): the name up to its '?' with a number appended: the entries 1,
// 2, ... counted while they exist, then one of them picked at random (its entry, or null when there is none).
actorMindScriptTableEntry_s* meFindScriptTableEntryWithFilter(const actorMindScript_s* table, const char* name, const char* filter) {
  char* const buffer = FilterBuffer();
  const uint32_t stem = static_cast<uint32_t>(filter - name);
  libcmt::strncpy_s(buffer, kFilterBufferSize, name, stem);
  char* const cursor = buffer + stem;
  int32_t count = 0;
  while (true) {
    cursor[0] = 0;
    AppendNumber(StringEnd(cursor), count + 1);
    if (meFindScriptTableEntry(table, buffer) == nullptr) {
      break;
    }
    ++count;
  }
  if (count == 0) {
    return nullptr;
  }
  const float random = RandomUnit();
  const float scripts = static_cast<float>(count);
  cursor[0] = 0;
  const int32_t pick = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(random * scripts)) + 1;
  AppendNumber(StringEnd(cursor), pick);
  return meFindScriptTableEntry(table, buffer);
}
DETIP_NATIVE(sub_821BC638, meFindScriptTableEntryWithFilter);

}  // namespace detip::native::actor
