#pragma once

// ui_xui_ingame_slotmachine, native: what the slot machine's scenes call that has no native version yet. Declared only,
// with the guest symbol each stands for.

#include <cstdint>

namespace detip::native::libcmt {

// The guest CRT's operator new(size) (sub_82ADE0B0) and operator delete(block) (sub_82ADF290). (As in
// ui_xui_ingame_journal_pages_pending.h.)
void* operator_new(uint32_t size);
void operator_delete(void* block);

}  // namespace detip::native::libcmt
