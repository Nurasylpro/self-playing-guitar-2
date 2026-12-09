#include "position_history.h"
#include <algorithm>

namespace guitar::offline {
EmittedPositionHistory::EmittedPositionHistory(std::size_t capacity, TimeUs gap, TimeUs age)
    : capacity_(capacity), maximum_segment_us_(gap), maximum_query_age_us_(age) {}
void EmittedPositionHistory::reset(Generation generation) {
  generation_ = generation;
  records_.clear();
}
bool EmittedPositionHistory::record_emitted(HistoryRecord p, Generation g, TimeUs now) {
  if (capacity_ < 2 || !g.valid() || g != generation_ || p.time_us > now ||
      !std::isfinite(p.position) || !nonnegative(p.uncertainty) ||
      (!records_.empty() && p.time_us <= records_.back().time_us) ||
      (!std::isnan(p.preceding_linear_error) && !nonnegative(p.preceding_linear_error)))
    return false;
  records_.push_back(p);
  if (records_.size() > capacity_) records_.pop_front();
  return true;
}
HistoryEstimate EmittedPositionHistory::lookup(TimeUs at, TimeUs now, Generation expected) const {
  HistoryEstimate result;
  result.generation = generation_;
  result.time_us = at;
  if (at > now || maximum_segment_us_ == 0 || maximum_query_age_us_ == 0) {
    result.status = HistoryStatus::InvalidQuery; return result;
  }
  if (!expected.valid() || expected != generation_) {
    result.status = HistoryStatus::ReferenceMismatch; return result;
  }
  if (now - at > maximum_query_age_us_) {
    result.status = HistoryStatus::Stale; return result;
  }
  if (records_.empty()) return result;
  auto right = std::lower_bound(records_.begin(), records_.end(), at,
      [](const HistoryRecord& p, TimeUs t) { return p.time_us < t; });
  if (right != records_.end() && right->time_us == at) {
    result.status = HistoryStatus::Ok;
    result.position = right->position; result.uncertainty = right->uncertainty;
    return result;
  }
  if (right == records_.begin() || right == records_.end()) {
    result.status = HistoryStatus::MissingBracket; return result;
  }
  if (right->time_us > now) {
    result.status = HistoryStatus::InvalidQuery; return result;
  }
  const auto& left = *std::prev(right);
  if (right->time_us - left.time_us > maximum_segment_us_) {
    result.status = HistoryStatus::GapTooLarge; return result;
  }
  if (!nonnegative(right->preceding_linear_error)) {
    result.status = HistoryStatus::AmbiguousSegment; return result;
  }
  const double u = double(at - left.time_us) / double(right->time_us - left.time_us);
  result.position = (1 - u) * left.position + u * right->position;
  result.uncertainty = std::max(left.uncertainty, right->uncertainty) +
                       right->preceding_linear_error;
  result.status = std::isfinite(result.position) && nonnegative(result.uncertainty)
                    ? HistoryStatus::Ok : HistoryStatus::AmbiguousSegment;
  return result;
}
}  // namespace guitar::offline
