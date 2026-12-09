#include "../control/as5600_tracker.h"
#include <iostream>
using namespace guitar::offline;
int main() {
  As5600Tracker tracker({360,864,2000,1,10000,true},42);
  RawSample sample;
  sample.angle=1024; sample.transport_ok=sample.magnet_detected=true;
  sample.begin_us=sample.end_us=sample.effective_us=1000;
  sample.timing_uncertainty_known=true;
  tracker.update(sample,1000);
  if (!tracker.establish_reference(0,1000,true,0)) return 2;
  // True angle goes 89 -> 91 degrees while allowed sensor error goes +1 -> -1.
  // Both observed angles are 90 degrees (count 1024), but true relative motion is 2.
  sample.begin_us=sample.end_us=sample.effective_us=5000;
  if (tracker.update(sample,5000)!=TrackerStatus::Accepted) return 3;
  const auto& observation=tracker.observation();
  const double actual_relative_position=2;
  std::cout << "estimated relative position: " << observation.position
            << "; asserted uncertainty: " << observation.uncertainty
            << "; possible true relative position: " << actual_relative_position << '\n';
  return std::abs(observation.position-actual_relative_position)>observation.uncertainty ? 1:0;
}
