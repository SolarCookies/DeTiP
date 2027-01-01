#pragma once

// settings budget page, native only: the PC settings' Budgets page (docs/native_budget.md 9): the garden's budget type,
// one bar row per line of the garden budget's view (game/budget, BudgetView), each split into sections naming what takes
// the room, and the count limits near their most. Made again every frame (Page::rebuilds), as the view changes with
// the garden.
//
// On a bar row left and right move the highlight from section to section and the help strip names the highlighted
// one; the pointer over a section highlights it and a note beside the pointer names it.

#include <memory>
#include <vector>

namespace detip::native::settings {

class Canvas;
class Row;

void settingsBudgetPageRows(std::vector<std::unique_ptr<Row>>& rows);

// After the rows: the note naming the section under the pointer, drawn over everything else.
void settingsBudgetPageDrawBeside(Canvas& canvas);

}  // namespace detip::native::settings
