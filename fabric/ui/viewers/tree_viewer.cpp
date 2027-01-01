// A JSON file of the game's as a tree of its values: a name of another file opens it, a number that stands for a thing
// says which, and a long list is in parts so only what is opened is drawn.

#include <algorithm>
#include <format>
#include <string>

#include "fabric/names.h"
#include "fabric/ui/document.h"
#include "fabric/ui/fields.h"
#include "fabric/ui/look.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr size_t kPart = 100;        // the elements of a long list shown together
constexpr size_t kOpenMembers = 40;  // a value inside another starts closed when it has more

struct ReadFile {
  Json json;
  std::string why;
};

class TreeViewer : public Viewer {
 public:
  void Draw(ViewContext& context, const LibraryItem& item) override {
    if (!started_) {
      started_ = true;
      job_.Start([library = context.program.library, file = item.file] {
        ReadFile read;
        const std::optional<std::string> text = library->Text(file, &read.why);
        if (text) read.json = Json::parse(*text, nullptr, false);
        if (text && read.json.is_discarded()) read.why = "The file isn't JSON";
        return read;
      });
    }
    if (std::optional<ReadFile> read = job_.Take()) read_ = *std::move(read);
    if (job_.Running()) return DimText("Reading it...");
    if (!read_.why.empty()) return ColourText(look::kError, read_.why);
    ImGui::SetNextItemWidth(-1.0f);
    InputString("##find", find_, "Find a field or a value");
    if (!BeginFields("tree")) return;
    DrawMembers(context, read_.json, 0);
    EndFields();
  }

 private:
  // Whether a value, its name or anything inside it has what is looked for.
  bool Has(std::string_view name, const Json& value) const {
    if (find_.empty() || Matches(name, find_)) return true;
    if (value.is_string()) return Matches(value.get_ref<const std::string&>(), find_);
    if (!value.is_structured()) return Matches(value.dump(), find_);
    if (value.is_array()) return std::any_of(value.begin(), value.end(), [this](const Json& held) { return Has({}, held); });
    return std::any_of(value.items().begin(), value.items().end(), [this](const auto& member) { return Has(member.key(), member.value()); });
  }

  void DrawMembers(ViewContext& context, const Json& value, int depth) {
    if (value.is_object()) {
      for (const auto& [name, held] : value.items()) DrawValue(context, name, name, held, depth);
      return;
    }
    if (value.size() <= kPart || !find_.empty()) {
      DrawElements(context, value, 0, value.size(), depth);
      return;
    }
    for (size_t first = 0; first < value.size(); first += kPart) {
      const size_t end = std::min(first + kPart, value.size());
      FieldRow("");
      ImGui::TableSetColumnIndex(0);
      if (!ImGui::TreeNodeEx(std::format("{} to {}", first + 1, end).c_str(), ImGuiTreeNodeFlags_SpanAvailWidth)) continue;
      DrawElements(context, value, first, end, depth);
      ImGui::TreePop();
    }
  }

  void DrawElements(ViewContext& context, const Json& list, size_t first, size_t end, int depth) {
    for (size_t i = first; i < end; ++i) DrawValue(context, std::to_string(i + 1), {}, list[i], depth);
  }

  void DrawValue(ViewContext& context, const std::string& label, std::string_view field, const Json& value, int depth) {
    if (!Has(field, value)) return;
    ImGui::PushID(label.c_str());
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    const bool holds = value.is_structured() && !value.empty();
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth;
    if (!holds) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
    if (holds && !find_.empty()) ImGui::SetNextItemOpen(true);
    else if (value.is_object() && (depth == 0 || (depth == 1 && value.size() <= kOpenMembers))) flags |= ImGuiTreeNodeFlags_DefaultOpen;
    const bool open = ImGui::TreeNodeEx("##value", flags, "%s", label.c_str()) && holds;
    ImGui::TableNextColumn();
    if (value.is_string()) DrawText(context, value.get_ref<const std::string&>());
    else if (value.is_number_integer()) DrawNumber(context, field, value.get<int64_t>());
    else if (holds) ImGui::TextDisabled("%s", Summary(value).c_str());
    else ImGui::TextUnformatted(value.dump().c_str());
    if (open) {
      DrawMembers(context, value, depth + 1);
      ImGui::TreePop();
    }
    ImGui::PopID();
  }

  static void DrawText(ViewContext& context, const std::string& text) {
    if (!DrawReference(context, text)) ImGui::TextWrapped("%s", text.c_str());
  }

  static void DrawNumber(ViewContext& context, std::string_view field, int64_t number) {
    ImGui::Text("%lld", static_cast<long long>(number));
    if (!context.files.ThingsReady()) return;
    const Thing* thing = context.files.FindThing(context.program.library->ThingOf(field, number));
    if (!thing) return;
    ImGui::SameLine();
    if (ImGui::TextLink(thing->name.c_str())) context.open_thing(thing->path);
  }

  bool started_ = false;
  ReadFile read_;
  std::string find_;
  Job<ReadFile> job_;
};

}  // namespace

std::unique_ptr<Viewer> MakeTreeViewer() { return std::make_unique<TreeViewer>(); }

}  // namespace detip::native::fabric::ui
