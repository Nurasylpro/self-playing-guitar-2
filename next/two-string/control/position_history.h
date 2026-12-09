#pragma once
#include "types.h"
#include <deque>
#include <limits>

namespace guitar::offline {
struct HistoryRecord {
  TimeUs time_us = 0;
  double position = 0, uncertainty = 0;
  // Bound on deviation from the line from the preceding record. NaN = unknown.
  // This must come from emitted-pulse timing/direction evidence, not queue position.
  double preceding_linear_error = std::numeric_limits<double>::quiet_NaN();
};
enum class HistoryStatus {
  Ok, Empty, ReferenceMismatch, MissingBracket, Stale, GapTooLarge,
  AmbiguousSegment, InvalidQuery
};
struct HistoryEstimate {
  HistoryStatus status = HistoryStatus::Empty;
  Generation generation;
  TimeUs time_us = 0;
  double position = 0, uncertainty = 0;
};
class EmittedPositionHistory {
 public:
  EmittedPositionHistory(std::size_t capacity, TimeUs maximum_segment_us,
                         TimeUs maximum_query_age_us);
  void reset(Generation generation);
  bool record_emitted(HistoryRecord point, Generation generation, TimeUs now_us);
  HistoryEstimate lookup(TimeUs at_us, TimeUs now_us, Generation expected) const;
 private:
  std::size_t capacity_;
  TimeUs maximum_segment_us_, maximum_query_age_us_;
  Generation generation_;
  std::deque<HistoryRecord> records_;
};
}  // namespace guitar::offline
