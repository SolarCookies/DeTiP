#pragma once

// budget dump, native only: the garden budget's test options (app/main.cpp), each acting at a second of the run on the
// game clock (platform_time.h, GameNow), as --cursor-to's do. Not part of the original game.
//
// * --budget-dump <second>,...: the budget's view (budget.h, BudgetView: its lines, sections and limits) written to the
//   log, so a hidden run can check what the Budgets tab and the journal show. Reads only.
// * --budget-journal <second>: the journal opened at its garden space page, as a link to the page opens it
//   (uiSystemPinataOpenJournalSpace), to look at the page without walking the journal's menus.
// * --budget-fill <second>:<tag>,...: as many of a tag as the budget lets in added to the garden budget's counts, each
//   asked of the rules first (gardenBudgetGetIsTagAvailable's way), then the refusal logged: how far a type lets a
//   garden grow and which message stops it. It changes the counts as objects being made would, without the objects.
// * --budget-type <second>:<type>,...: the garden's type set as the Budgets page sets it (budget::SetCurrentType),
//   the refusal logged when it is lowered below what the garden holds.

#include <string_view>

namespace detip::native::budget {

// Each option's list; false when it does not read, and then nothing of it is done.
bool budgetDumpConfigure(std::string_view list);
bool budgetJournalConfigure(std::string_view second);
bool budgetFillConfigure(std::string_view list);
bool budgetTypeConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugCursorTick): what is due is done.
void budgetDumpTick();

}  // namespace detip::native::budget
