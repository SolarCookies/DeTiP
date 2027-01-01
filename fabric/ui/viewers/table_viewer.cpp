// A CSV file of the game's as a table. A file that holds several items, as a language's texts do, names each row's item in
// its first column: the rows of the one looked at are shown, in any of the languages it has.

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/names.h"
#include "fabric/ui/look.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr std::string_view kItemColumn = "asset";
constexpr std::string_view kIdColumn = "aid";
constexpr int kMostColumns = 64;  // what one table of ImGui's stays quick with

using TextRow = std::vector<std::string>;

struct ReadTable {
  TextRow head;
  std::vector<TextRow> rows;
  std::string why;
};

// The next row of a CSV from `at`, which is moved past it: values between commas, in quotes when one holds a comma, a
// quote (written twice) or a new line.
TextRow NextRow(std::string_view text, size_t& at) {
  TextRow row(1);
  bool quoted = false;
  for (; at < text.size(); ++at) {
    const char letter = text[at];
    if (quoted && letter == '"' && at + 1 < text.size() && text[at + 1] == '"') row.back() += text[at++];
    else if (letter == '"') quoted = !quoted;
    else if (letter == ',' && !quoted) row.emplace_back();
    else if (letter == '\n' && !quoted) break;
    else if (letter != '\r') row.back() += letter;
  }
  ++at;
  return row;
}

ReadTable ReadRows(Library& library, const std::filesystem::path& file, const std::string& item) {
  ReadTable table;
  const std::optional<std::string> held = library.Text(file, &table.why);
  if (!held) return table;
  std::string_view text = *held;
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
  size_t at = 0;
  table.head = NextRow(text, at);
  const bool shared = !table.head.empty() && table.head.front() == kItemColumn;
  while (at < text.size()) {
    TextRow row = NextRow(text, at);
    if (shared && !Same(row.front(), item)) continue;
    row.resize(table.head.size());
    table.rows.push_back(std::move(row));
  }
  // The columns that say the same in every row.
  while (!table.head.empty() && shared && (table.head.front() == kItemColumn || table.head.front() == kIdColumn)) {
    table.head.erase(table.head.begin());
    for (TextRow& row : table.rows) row.erase(row.begin());
  }
  return table;
}

class TableViewer : public Viewer {
 public:
  void Draw(ViewContext& context, const LibraryItem& item) override {
    if (!started_) {
      started_ = true;
      languages_ = context.program.library->Languages(item);
      Start(context, item, item.file);
    }
    if (std::optional<ReadTable> table = job_.Take()) table_ = *std::move(table);
    if (!languages_.empty()) DrawLanguages(context, item);
    if (job_.Running()) return DimText("Reading it...");
    if (!table_.why.empty()) return ColourText(look::kError, table_.why);
    if (table_.rows.empty()) return DimText("It has no rows.");
    DrawTable();
  }

 private:
  void Start(ViewContext& context, const LibraryItem& item, const std::filesystem::path& file) {
    file_ = file;
    job_.Start([library = context.program.library, file, name = item.name] { return ReadRows(*library, file, name); });
  }

  void DrawLanguages(ViewContext& context, const LibraryItem& item) {
    const auto now = std::find_if(languages_.begin(), languages_.end(), [this](const auto& language) { return language.second == file_; });
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
    if (!ImGui::BeginCombo("##language", now != languages_.end() ? now->first.c_str() : "")) return;
    for (const auto& [name, file] : languages_) {
      if (ImGui::Selectable(name.c_str(), file == file_) && !job_.Running()) Start(context, item, file);
    }
    ImGui::EndCombo();
  }

  void DrawTable() const {
    const int columns = std::min(static_cast<int>(table_.head.size()), kMostColumns);
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY;
    if (columns == 0 || !ImGui::BeginTable("rows", columns, kFlags)) return;
    ImGui::TableSetupScrollFreeze(1, 1);
    // The last column of a few is the long one: a text.
    for (int column = 0; column < columns; ++column) ImGui::TableSetupColumn(table_.head[static_cast<size_t>(column)].c_str(), column + 1 == columns && columns <= 4 ? ImGuiTableColumnFlags_WidthFixed : ImGuiTableColumnFlags_None);
    ImGui::TableHeadersRow();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(table_.rows.size()));
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        ImGui::TableNextRow();
        for (int column = 0; column < columns; ++column) {
          const std::string& text = table_.rows[static_cast<size_t>(i)][static_cast<size_t>(column)];
          ImGui::TableNextColumn();
          ImGui::TextUnformatted(text.c_str(), text.c_str() + std::min(text.size(), text.find('\n')));
          if (!text.empty()) ImGui::SetItemTooltip("%s", text.c_str());
        }
      }
    }
    ImGui::EndTable();
  }

  bool started_ = false;
  std::filesystem::path file_;
  std::vector<std::pair<std::string, std::filesystem::path>> languages_;
  ReadTable table_;
  Job<ReadTable> job_;
};

}  // namespace

std::unique_ptr<Viewer> MakeTableViewer() { return std::make_unique<TableViewer>(); }

}  // namespace detip::native::fabric::ui
