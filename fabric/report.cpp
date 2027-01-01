#include "fabric/report.h"

#include <algorithm>
#include <mutex>

#include "fabric/names.h"

namespace detip::native::fabric {
namespace {

// The most problems kept; past it they still reach the sink.
constexpr size_t kMostProblems = 2000;

struct Reports {
  std::mutex mutex;
  std::vector<Problem> problems;
  ReportSink sink;
};

Reports& Get() {
  static auto* reports = new Reports();
  return *reports;
}

}  // namespace

std::string Describe(const Problem& problem) {
  std::string text;
  if (!problem.mod.empty()) text += "[" + problem.mod + "] ";
  if (!problem.asset.empty()) text += problem.asset + ": ";
  return text + problem.text;
}

void SetReportSink(ReportSink sink) {
  std::lock_guard lock(Get().mutex);
  Get().sink = std::move(sink);
}

void Report(Severity severity, std::string_view mod, std::string_view asset, std::string text) {
  Problem problem{.severity = severity, .mod = std::string(mod), .asset = std::string(asset), .text = std::move(text)};
  ReportSink sink;
  {
    Reports& reports = Get();
    std::lock_guard lock(reports.mutex);
    sink = reports.sink;
    if (severity >= Severity::kWarning) {
      const auto said = std::find_if(reports.problems.begin(), reports.problems.end(), [&problem](const Problem& kept) { return kept.severity == problem.severity && kept.mod == problem.mod && kept.asset == problem.asset && kept.text == problem.text; });
      if (said != reports.problems.end()) {
        ++said->times;
        return;
      }
      if (reports.problems.size() < kMostProblems) reports.problems.push_back(problem);
    }
  }
  if (sink) sink(problem);
}

std::vector<Problem> Problems() {
  std::lock_guard lock(Get().mutex);
  return Get().problems;
}

std::vector<Problem> ProblemsOf(std::string_view mod) {
  std::vector<Problem> problems = Problems();
  std::erase_if(problems, [mod](const Problem& problem) { return !Same(problem.mod, mod); });
  return problems;
}

void ClearProblems() {
  std::lock_guard lock(Get().mutex);
  Get().problems.clear();
}

}  // namespace detip::native::fabric
