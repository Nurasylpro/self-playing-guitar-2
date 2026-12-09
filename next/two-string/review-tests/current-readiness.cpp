#define main foundation_tests_main
#include "../control/tests.cpp"
#undef main

int main() {
  Fixture f;
  f.input.candidate = nullptr;
  auto& a = f.input.attack;
  a.armed = true; a.references = f.input.references;
  a.plan_generation = f.input.plan_generation; a.deadline_us = 1100000;
  a.minimum_settle_us = 80000;
  a.required_finger_state = FingerState::Released;
  a.target_position = {f.input.measured[Slide].position, f.input.measured[Press].position};
  a.tolerance = {.01, .05};
  a.settled = {true, f.input.references, f.input.plan_generation, f.input.now_us,
               900000, a.target_position, a.tolerance, FingerState::Released};
  f.input.frontier.immutable_until_us = f.input.now_us;
  // Control: valid current samples and a valid target/time-associated certificate.
  for (std::size_t i=0; i<AxisCount; ++i) {
    f.input.measured[i].effective_us = f.input.measured[i].read_end_us = f.input.now_us;
    f.input.emitted_at_sample[i].time_us = f.input.now_us;
  }
  const bool positive_ready = f.decision().attack_ready;
  std::cout << "valid current certificate and pose attack_ready: " << positive_ready << '\n';
  if (!positive_ready) return 2;
  // A coherent released command-stream pose has moved since the aligned sample.
  f.input.frontier.commanded_state[Slide].position += .1;
  f.input.frontier.commanded_state[Press].position -= .1*f.config.rope_degrees_per_mm;
  const bool fresh_off_target_ready = f.decision().attack_ready;
  std::cout << "fresh samples but off-target current frontier attack_ready: " << fresh_off_target_ready << '\n';
  if (fresh_off_target_ready) return 3;
  for (std::size_t i=0; i<AxisCount; ++i) {
    f.input.measured[i].effective_us = f.input.now_us-4000;
    f.input.measured[i].read_end_us = f.input.now_us-3900;
    f.input.emitted_at_sample[i].time_us = f.input.now_us-4000;
  }
  const auto result = f.decision();
  std::cout << "old sample age us: " << f.input.now_us-f.input.measured[Slide].effective_us
            << "; target slide: " << a.target_position[Slide]
            << "; current command slide: " << f.input.frontier.commanded_state[Slide].position
            << "; attack_ready: " << result.attack_ready << '\n';
  if (result.attack_ready) return 1;
  for (std::size_t i=0; i<AxisCount; ++i)
    f.input.frontier.commanded_state[i].position = a.target_position[i];
  const bool old_at_target_ready = f.decision().attack_ready;
  std::cout << "old samples and at-target current frontier attack_ready: " << old_at_target_ready << '\n';
  return old_at_target_ready ? 4 : 0;
}
