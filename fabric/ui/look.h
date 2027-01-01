#pragma once

// The editors' look (docs/native_fabric_ui.md, The look): Unreal's dark editor, as the old mod system's Unreal look had
// it. ImGui's style is shared with the program's other screens, so the look is put on for the mods' windows alone (Scope)
// and taken off again after them.

#include <cstdint>
#include <string_view>

#include <imgui.h>

namespace detip::native::fabric::ui::look {

// What a text or a mark says by its colour.
inline constexpr ImVec4 kError{1.0f, 0.45f, 0.4f, 1.0f};
inline constexpr ImVec4 kWarning{1.0f, 0.75f, 0.35f, 1.0f};
inline constexpr ImVec4 kGood{0.5f, 0.9f, 0.5f, 1.0f};
inline constexpr ImVec4 kSet{0.55f, 0.75f, 1.0f, 1.0f};  // a value the asset sets rather than leaves at its default
// What a button does by its colour; the rest are the look's own grey.
inline constexpr ImVec4 kPrimary{0.0f, 0.44f, 0.88f, 1.0f};
inline constexpr ImVec4 kCreate{0.2f, 0.55f, 0.35f, 1.0f};
inline constexpr ImVec4 kDanger{0.68f, 0.24f, 0.22f, 1.0f};

// The colour a kind of asset has on its tile, by the kind's label ("Data table"): one of its own for the fabric's kinds,
// one made from its label for the rest.
ImVec4 KindColour(std::string_view kind);

// The look for as long as it lives, with the text `text_size` pixels high in `font` (the current one for null).
class Scope {
 public:
  Scope(ImFont* font, float text_size);
  ~Scope();
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;

 private:
  ImGuiStyle before_;
};

}  // namespace detip::native::fabric::ui::look
