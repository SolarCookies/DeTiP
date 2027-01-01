#pragma once

// loc detip, native only: the program's own texts, for what the game has no loc text of (the garden budget's lines,
// types and notices, docs/native_budget.md 10.4, and the info card's visit requirements). They are kept like the game's:
// one table a language, data/loc/detip_<language prefix>.json beside the program (data/loc in the repository),
// looked up by key. A language without a table, or a key its table lacks, takes the English (englishus) text, so a
// translation is a data change only.

#include <initializer_list>
#include <string>
#include <string_view>

namespace detip::native::loc {

// The text of a key in the language in use (locMainWorkspace's prefix), UTF-8. A key no table has answers with the key
// itself, logged once.
std::string_view locDetipText(std::string_view key);

// The text of a key with its places {0} to {9} filled from `values`, in order.
std::string locDetipFormat(std::string_view key, std::initializer_list<std::string_view> values);

// A UTF-8 text as the game's own texts are, UTF-16, for what shows it (uiSetText).
std::u16string locDetipUtf16(std::string_view text);

}  // namespace detip::native::loc
