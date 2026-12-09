#include "as5600_tracker.h"
#include "supervisor.h"
#include <algorithm>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

using namespace guitar::offline;
namespace {
int passed = 0, failed = 0;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while(false)
bool close(double a, double b, double tolerance = 1e-9) { return std::abs(a-b) <= tolerance; }
void test(const char* name, const std::function<void()>& body) {
  try { body(); ++passed; std::cout << "PASS " << name << '\n'; }
  catch (const std::exception& e) { ++failed; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
}
RawSample raw(std::uint16_t angle, TimeUs t) {
  RawSample s;
  s.angle=angle; s.transport_ok=s.magnet_detected=true;
  s.begin_us=s.end_us=s.effective_us=t;
  s.timing_uncertainty_known=true;
  return s;
}
TrackerConfig shaft_config() { return {360, 1000, 10000, 0, 1000000,true}; }
Quintic rest_to_rest(double start, double end) { return {start,start,start,end,end,end}; }
struct Fixture {
  SupervisorConfig config;
  SupervisorInput input;
  CorrectionCandidate candidate;
  Fixture() {
    config.motion_permission_enabled=true;  // Synthetic model only, not hardware approval.
    config.axes[Slide]={-1,330,100,1000,10000, .05,2,20,500, .1,.02};
    config.axes[Press]={-10000,10000,864,2000,20000, .5,20,200,5000, 1,.1};
    config.maximum_sample_age_us=10000; config.maximum_sample_skew_us=100;
    config.maximum_clearance_age_us=10000;
    config.rope_degrees_per_mm=360/(3.14159265358979323846*15.8);
    config.coupled_residual_limit_degrees=.2;
    config.released_path_envelope_degrees=.2;
    config.boundary_position_tolerance=1e-10;
    config.boundary_velocity_tolerance=1e-10;
    config.boundary_acceleration_tolerance=1e-10;
    config.rest_velocity_tolerance=1e-10;
    config.rest_acceleration_tolerance=1e-10;
    input.now_us=1000000; input.references={Generation{7,2},Generation{7,3}};
    input.plan_generation=11; input.fault_latched=false;
    const double position[2]={10,-10*config.rope_degrees_per_mm};
    for (std::size_t i=0;i<AxisCount;++i) {
      input.measured[i]={true,input.references[i],996000,996100,0,position[i],i==Slide?.001:.01,5,true};
      input.emitted_at_sample[i]={HistoryStatus::Ok,input.references[i],996000,position[i],0};
      input.frontier.commanded_state[i]={position[i],0,0};
      candidate.nominal[i]=rest_to_rest(position[i],position[i]);
    }
    input.frontier.references=input.references;
    input.frontier.plan_generation=input.plan_generation;
    input.frontier.immutable_until_us=1020000;
    input.clearance={true,FingerState::Released,input.references,1000000,2000000};
    candidate.references=input.references; candidate.plan_generation=input.plan_generation;
    candidate.start_us=1020000; candidate.end_us=1520000;
    candidate.preparation_deadline_us=1600000; candidate.settle_reserve_us=50000;
    candidate.commanded[Slide]=rest_to_rest(position[Slide],position[Slide]+.01);
    candidate.commanded[Press]=rest_to_rest(position[Press],position[Press]-.01*config.rope_degrees_per_mm);
    input.candidate=&candidate;
  }
  Decision decision() const { return supervise(config,input); }
  void expect(Disposition disposition, Reason reason) const {
    const auto d=decision();
    if (d.disposition!=disposition || d.reason!=reason)
      throw std::runtime_error(std::string("unexpected decision: ")+reason_name(d.reason));
    CHECK(!d.attack_ready);
  }
};
void prepare_attack(Fixture& f, bool samples_current = true) {
  f.input.candidate=nullptr;
  f.input.frontier.immutable_until_us=f.input.now_us;
  auto& a=f.input.attack;
  a.armed=true; a.references=f.input.references;
  a.plan_generation=f.input.plan_generation; a.deadline_us=1100000;
  a.minimum_settle_us=80000; a.required_finger_state=FingerState::Released;
  a.target_position={f.input.measured[Slide].position,f.input.measured[Press].position};
  a.tolerance={.01,.05};
  a.settled={true,f.input.references,f.input.plan_generation,f.input.now_us,900000,
             a.target_position,a.tolerance,FingerState::Released};
  if (samples_current) {
    for (std::size_t i=0;i<AxisCount;++i) {
      f.input.measured[i].effective_us=f.input.measured[i].read_end_us=f.input.now_us;
      f.input.emitted_at_sample[i].time_us=f.input.now_us;
    }
  }
}
}  // namespace

int main() {
  test("default policy and attack are disarmed", [] {
    const auto d=supervise(SupervisorConfig{},SupervisorInput{});
    CHECK(d.disposition==Disposition::Monitor); CHECK(!d.attack_ready);
    Fixture f; f.input.candidate=nullptr;
    CHECK(!f.decision().attack_ready);
  });
  test("reference requires an explicit verified procedure", [] {
    As5600Tracker t(shaft_config(),42);
    CHECK(t.update(raw(100,1000),1000)==TrackerStatus::Unreferenced);
    CHECK(!t.observation().valid); CHECK(!t.establish_reference(0,1000));
    CHECK(t.establish_reference(0,1000,true,0)); CHECK(t.observation().valid);
  });
  test("unknown sensor or timing uncertainty cannot establish a reference", [] {
    auto config=shaft_config(); config.sensor_uncertainty_known=false;
    As5600Tracker a(config,42);
    CHECK(a.update(raw(0,1000),1000)==TrackerStatus::UncertaintyUnknown);
    CHECK(!a.establish_reference(0,1000,true,0));
    As5600Tracker b(shaft_config(),42); auto sample=raw(0,1000);
    sample.timing_uncertainty_known=false;
    CHECK(b.update(sample,1000)==TrackerStatus::UncertaintyUnknown);
    CHECK(!b.establish_reference(0,1000,true,0));
  });
  test("physical reference uncertainty must be explicitly known", [] {
    As5600Tracker t(shaft_config(),42);
    CHECK(t.update(raw(1024,1000),1000)==TrackerStatus::Unreferenced);
    CHECK(!t.establish_reference(0,1000,true));  // Omitted bound is unknown, not exact.
    CHECK(!t.establish_reference(0,1000,true,-1));
    CHECK(!t.establish_reference(0,1000,true,std::numeric_limits<double>::infinity()));
    CHECK(!t.observation().valid);
    CHECK(t.establish_reference(0,1000,true,.25));
    CHECK(t.observation().valid); CHECK(close(t.observation().uncertainty,.25));
  });
  test("reference zero plus current plus physical procedure uncertainty are retained", [] {
    auto config=shaft_config(); config.sensor_uncertainty=1;
    As5600Tracker t(config,42);
    t.update(raw(1024,1000),1000);
    CHECK(t.establish_reference(0,1000,true,0));
    CHECK(close(t.observation().uncertainty,0));
    // Reviewer counterexample: true shaft89deg reads90deg at reference (+1),
    // then true shaft91deg reads90deg (-1). Physical relative motion is2deg,
    // although the measured difference is0. The2deg error must be covered.
    CHECK(t.update(raw(1024,5000),5000)==TrackerStatus::Accepted);
    CHECK(close(t.observation().position,0));
    const double both_sensor_reads=2*(1+.5*360/4096);
    CHECK(close(t.observation().uncertainty,both_sensor_reads));
    CHECK(std::abs(t.observation().position-2)<=t.observation().uncertainty);
    CHECK(t.establish_reference(5,5000,true,.25));
    CHECK(close(t.observation().uncertainty,.25));
    CHECK(t.update(raw(1024,9000),9000)==TrackerStatus::Accepted);
    CHECK(close(t.observation().position,5));
    CHECK(close(t.observation().uncertainty,both_sensor_reads+.25));
  });
  test("zero sample timing uncertainty survives later exact timestamps", [] {
    auto config=shaft_config(); config.sensor_uncertainty=1;
    As5600Tracker t(config,42); auto sample=raw(1024,1000);
    sample.time_uncertainty_us=1000;
    CHECK(t.update(sample,2000)==TrackerStatus::Unreferenced);
    CHECK(t.establish_reference(0,2000,true,.25));
    CHECK(t.update(raw(1024,5000),5000)==TrackerStatus::Accepted);
    CHECK(t.observation().time_uncertainty_us==0);
    CHECK(close(t.observation().uncertainty,2*(1+.5*360/4096)+1+.25));
  });
  test("positive wrap adds a small positive displacement", [] {
    As5600Tracker t(shaft_config(),42);
    t.update(raw(4090,1000),1000); CHECK(t.establish_reference(0,1000,true,0));
    CHECK(t.update(raw(6,5000),5000)==TrackerStatus::Accepted);
    CHECK(close(t.observation().position,12*360.0/4096));
  });
  test("negative wrap adds a small negative displacement", [] {
    As5600Tracker t(shaft_config(),42);
    t.update(raw(6,1000),1000); CHECK(t.establish_reference(0,1000,true,0));
    CHECK(t.update(raw(4090,5000),5000)==TrackerStatus::Accepted);
    CHECK(close(t.observation().position,-12*360.0/4096));
  });
  test("dropped aliasable interval invalidates turn history and generation", [] {
    As5600Tracker t({80,1000,5712.2,0,1000000,true},42);
    t.update(raw(100,1000),1000); CHECK(t.establish_reference(0,1000,true,0));
    const auto old=t.generation();
    CHECK(t.update(raw(100,41000),41000)==TrackerStatus::AliasingRisk);
    CHECK(!t.observation().valid); CHECK(t.generation()!=old);
    CHECK(t.update(raw(101,45000),45000)==TrackerStatus::Unreferenced);
    CHECK(!t.observation().valid);  // A successful read cannot invent the missing turns.
  });
  test("magnet invalid and transport failure revoke references", [] {
    for (bool transport_failure : {false,true}) {
      As5600Tracker t(shaft_config(),42);
      t.update(raw(100,1000),1000); CHECK(t.establish_reference(0,1000,true,0));
      const auto old=t.generation(); auto s=raw(101,5000);
      if (transport_failure) s.transport_ok=false; else s.magnet_too_weak=true;
      CHECK(t.update(s,5000)==(transport_failure?TrackerStatus::TransportFailure:TrackerStatus::MagnetInvalid));
      CHECK(!t.observation().valid); CHECK(t.generation()!=old);
    }
  });
  test("raw angle, timestamp, and physical increments are checked", [] {
    As5600Tracker t(shaft_config(),42);
    CHECK(t.update(raw(4096,1000),1000)==TrackerStatus::InvalidRawAngle);
    CHECK(t.update(raw(0,1000),999)==TrackerStatus::InvalidTimestamp);
    t.update(raw(0,1000),1000); CHECK(t.establish_reference(0,1000,true,0));
    CHECK(t.update(raw(0,1000),1000)==TrackerStatus::InvalidTimestamp);
    t.update(raw(0,2000),2000); CHECK(t.establish_reference(0,2000,true,0));
    CHECK(t.update(raw(1000,3000),3000)==TrackerStatus::ImplausibleMotion);
  });
  test("boot and reference epochs do not alias", [] {
    As5600Tracker a(shaft_config(),42), b(shaft_config(),43);
    a.update(raw(0,1000),1000); b.update(raw(0,1000),1000);
    CHECK(a.establish_reference(0,1000,true,0)); CHECK(b.establish_reference(0,1000,true,0));
    CHECK(a.generation()!=b.generation());
    const auto old=a.generation(); CHECK(a.establish_reference(2,1000,true,0));
    CHECK(a.generation()!=old);
    Fixture f; f.candidate.references[Slide]=old;
    f.expect(Disposition::Fault,Reason::ReferenceMismatch);
  });
  test("constant velocity with quantization noise and sensor lag is time aligned", [] {
    As5600Tracker tracker({80,1000,5712.2,80.0/4096,50000,true},44);
    tracker.update(raw(0,1000),3000); CHECK(tracker.establish_reference(0,3000,true,0));
    EmittedPositionHistory history(256,5000,50000); history.reset(tracker.generation());
    CHECK(history.record_emitted({1000,0,0,0},tracker.generation(),3000));
    double aligned_peak=0, unaligned_min=100;
    for (int n=1;n<=100;++n) {
      const TimeUs at=1000+TimeUs(n)*4000, now=at+2000;
      const double truth=100*seconds(at-1000);
      const int noisy_count=int(std::lround(truth*4096/80))+(n%3)-1;
      CHECK(tracker.update(raw(std::uint16_t(noisy_count%4096),at),now)==TrackerStatus::Accepted);
      CHECK(history.record_emitted({at-1000,truth-.1,0,0},tracker.generation(),now));
      CHECK(history.record_emitted({at+1000,truth+.1,0,0},tracker.generation(),now));
      const auto aligned=history.lookup(at,now,tracker.generation());
      CHECK(aligned.status==HistoryStatus::Ok);
      aligned_peak=std::max(aligned_peak,std::abs(aligned.position-tracker.observation().position));
      unaligned_min=std::min(unaligned_min,std::abs(truth+.2-tracker.observation().position));
    }
    CHECK(aligned_peak<=1.5*80/4096); CHECK(unaligned_min>.17);
    std::cout << "  model residual: aligned <= " << aligned_peak
              << " mm; unaligned >= " << unaligned_min << " mm\n";
  });
  test("history rejects missing bracket, ambiguous interpolation and stale data", [] {
    const Generation g{1,2}; EmittedPositionHistory h(8,5000,10000); h.reset(g);
    CHECK(h.lookup(1,1,g).status==HistoryStatus::Empty);
    CHECK(h.record_emitted({1000,0,0},g,1000));
    CHECK(h.record_emitted({5000,1,0},g,5000));
    CHECK(h.lookup(3000,5000,g).status==HistoryStatus::AmbiguousSegment);
    CHECK(h.lookup(5000,5000,g).status==HistoryStatus::Ok);  // Exact counter observation.
    CHECK(h.lookup(6000,6000,g).status==HistoryStatus::MissingBracket);
    CHECK(h.lookup(1000,12000,g).status==HistoryStatus::Stale);
    CHECK(h.lookup(1000,5000,{1,3}).status==HistoryStatus::ReferenceMismatch);
  });
  test("history retains interpolation error and rejects future/large gaps", [] {
    const Generation g{1,2}; EmittedPositionHistory h(4,5000,10000); h.reset(g);
    CHECK(!h.record_emitted({1000,0,0,0},g,999));
    CHECK(h.record_emitted({1000,0,.01,0},g,1000));
    CHECK(h.record_emitted({5000,1,.02,.05},g,5000));
    const auto e=h.lookup(3000,5000,g);
    CHECK(e.status==HistoryStatus::Ok); CHECK(close(e.position,.5)); CHECK(close(e.uncertainty,.07));
    CHECK(h.lookup(3000,3000,g).status==HistoryStatus::InvalidQuery);
    CHECK(!h.record_emitted({5000,2,0,0},g,5000));
    CHECK(h.record_emitted({11000,2,0,0},g,11000));
    CHECK(h.lookup(8000,11000,g).status==HistoryStatus::GapTooLarge);
    h.reset({2,1}); CHECK(h.lookup(1000,5000,g).status==HistoryStatus::ReferenceMismatch);
  });
  test("gentle future candidate accepted only with fresh released evidence", [] {
    Fixture f; f.expect(Disposition::PermitCandidate,Reason::CandidateAccepted);
  });
  test("unknown uncertainty blocks candidate permission and attack readiness", [] {
    Fixture f; f.input.measured[Slide].uncertainty_bound_known=false;
    f.expect(Disposition::Hold,Reason::UncertaintyUnknown);
    f.input.candidate=nullptr;
    f.input.attack.armed=true; f.input.attack.references=f.input.references;
    f.input.attack.plan_generation=f.input.plan_generation; f.input.attack.deadline_us=1100000;
    f.expect(Disposition::Hold,Reason::UncertaintyUnknown);
  });
  test("latched fault, bad profile and old plan are not permissions", [] {
    Fixture f; f.input.fault_latched=true; f.expect(Disposition::Fault,Reason::LatchedFault);
    f.input.fault_latched=false; f.config.axes[Slide].velocity=0;
    f.expect(Disposition::Fault,Reason::InvalidConfiguration);
    f=Fixture{}; f.input.candidate=&f.candidate; --f.candidate.plan_generation;
    f.expect(Disposition::Fault,Reason::PlanMismatch);
  });
  test("stale sample holds while an expired musical deadline faults", [] {
    Fixture f; f.input.now_us=1010001;
    f.expect(Disposition::Hold,Reason::StaleSensor);
    f.input.attack.armed=true; f.input.attack.references=f.input.references;
    f.input.attack.plan_generation=f.input.plan_generation; f.input.attack.deadline_us=1010000;
    f.expect(Disposition::Fault,Reason::DeadlineExpired);
  });
  test("missing and unaligned command history cannot be used", [] {
    Fixture f; f.input.emitted_at_sample[Slide].status=HistoryStatus::AmbiguousSegment;
    f.expect(Disposition::Hold,Reason::MissingHistory);
    f.input.emitted_at_sample[Slide].status=HistoryStatus::Ok;
    f.input.emitted_at_sample[Slide].time_us=1000000;
    f.expect(Disposition::Fault,Reason::HistoryMismatch);
  });
  test("time-aligned residual passes where current-command comparison fails", [] {
    Fixture f;
    f.input.emitted_at_sample[Slide].position+=.2;
    f.expect(Disposition::Fault,Reason::TrackingError);
    f.input.emitted_at_sample[Slide].position-=.2;
    f.expect(Disposition::PermitCandidate,Reason::CandidateAccepted);
  });
  test("coupled measured mismatch and excessive skew veto correction", [] {
    Fixture f; f.input.measured[Press].position+=.3;
    f.input.emitted_at_sample[Press].position+=.3;
    f.expect(Disposition::Fault,Reason::CoupledResidual);
    f=Fixture{}; f.input.candidate=&f.candidate;
    f.input.measured[Press].effective_us-=101;
    f.input.emitted_at_sample[Press].time_us-=101;
    f.expect(Disposition::Hold,Reason::StaleSensor);
  });
  test("candidate before queue commitment boundary cannot edit the prefix", [] {
    Fixture f; --f.candidate.start_us;
    f.expect(Disposition::Hold,Reason::ImmutableQueue);
    f.candidate.start_us+=2; f.expect(Disposition::Hold,Reason::FrontierGap);
  });
  test("position velocity and acceleration must join the frontier continuously", [] {
    for (int component=0;component<3;++component) {
      Fixture f;
      if (component==0) f.input.frontier.commanded_state[Slide].position+=.01;
      if (component==1) f.input.frontier.commanded_state[Slide].velocity+=.01;
      if (component==2) f.input.frontier.commanded_state[Slide].acceleration+=.01;
      f.expect(Disposition::Hold,Reason::BoundaryDiscontinuity);
    }
  });
  test("interior velocity acceleration and jerk exceedances are rejected", [] {
    for (int derivative=0;derivative<3;++derivative) {
      Fixture f;
      if (derivative==0) f.config.axes[Slide].velocity=.001;
      if (derivative==1) f.config.axes[Slide].acceleration=.001;
      if (derivative==2) f.config.axes[Slide].jerk=.001;
      CHECK(conservative_bounds(f.candidate.commanded[Slide],.5).start.velocity==0);
      CHECK(conservative_bounds(f.candidate.commanded[Slide],.5).end.velocity==0);
      f.expect(Disposition::Hold,Reason::AxisLimit);
    }
  });
  test("trim and travel envelopes cannot be bypassed by gentle endpoints", [] {
    Fixture f; f.config.axes[Slide].trim_position=.005;
    f.expect(Disposition::Hold,Reason::TrimLimit);
    f.config.axes[Slide].trim_position=.05; f.config.axes[Slide].maximum_position=10.005;
    f.expect(Disposition::Hold,Reason::AxisLimit);
  });
  test("pressed finger vetoes horizontal correction", [] {
    Fixture f; f.input.clearance.state=FingerState::Pressed;
    f.expect(Disposition::Hold,Reason::FingerNotReleased);
  });
  test("unknown or expiring clearance evidence vetoes correction", [] {
    Fixture f; f.input.clearance.physically_verified=false;
    f.expect(Disposition::Hold,Reason::ClearanceUnknown);
    f.input.clearance.physically_verified=true;
    f.input.clearance.valid_until_us=f.candidate.end_us-1;
    f.expect(Disposition::Hold,Reason::ClearanceUnknown);
    f.input.clearance.valid_until_us=2000000;
    f.input.clearance.observed_us=f.input.now_us-f.config.maximum_clearance_age_us-1;
    f.expect(Disposition::Hold,Reason::ClearanceUnknown);
  });
  test("uncoupled press path is rejected across the full curve", [] {
    Fixture f;
    f.config.axes[Press].trim_position=10; f.config.axes[Press].trim_velocity=100;
    f.config.axes[Press].trim_acceleration=1000; f.config.axes[Press].trim_jerk=100000;
    for (int n=3;n<6;++n) f.candidate.commanded[Press][std::size_t(n)]+=1;
    f.expect(Disposition::Hold,Reason::ClearancePath);
  });
  test("correction must end at rest before its settle and attack deadline", [] {
    Fixture f; f.candidate.commanded[Slide][4]-=.001;
    f.expect(Disposition::Hold,Reason::CandidateNotAtRest);
    f=Fixture{}; f.input.candidate=&f.candidate; f.candidate.preparation_deadline_us=1550000;
    f.expect(Disposition::Hold,Reason::DeadlineInfeasible);
    f.candidate.preparation_deadline_us=1600000;
    f.input.attack.armed=true; f.input.attack.references=f.input.references;
    f.input.attack.plan_generation=f.input.plan_generation; f.input.attack.deadline_us=1500000;
    f.expect(Disposition::Hold,Reason::DeadlineInfeasible);
  });
  test("nonfinite and overflowing curves never grant permission", [] {
    for (double value : {std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::max()}) {
      Fixture f; f.candidate.commanded[Slide][3]=value;
      const auto d=f.decision(); CHECK(d.disposition!=Disposition::PermitCandidate); CHECK(!d.attack_ready);
    }
  });
  test("attack requires a current armed settled pose with no future prefix", [] {
    Fixture f; prepare_attack(f);
    auto& a=f.input.attack;
    f.input.frontier.immutable_until_us=f.input.now_us+1;
    CHECK(!f.decision().attack_ready);
    f.input.frontier.immutable_until_us=f.input.now_us;
    CHECK(f.decision().attack_ready);
    a.settled.verified=false; CHECK(!f.decision().attack_ready);
    a.settled.verified=true; a.references[Slide].reference++;
    f.expect(Disposition::Fault,Reason::ReferenceMismatch);
  });
  test("old at-target samples cannot authorize an off-target current frontier", [] {
    Fixture f; prepare_attack(f,false);
    f.input.frontier.commanded_state[Slide].position=13;
    f.input.frontier.commanded_state[Press].position=-13*f.config.rope_degrees_per_mm;
    f.expect(Disposition::Hold,Reason::CurrentPoseUncertain);
  });
  test("even fresh at-target samples do not excuse an off-target current command", [] {
    Fixture f; prepare_attack(f);
    CHECK(f.decision().attack_ready);
    f.input.frontier.commanded_state[Slide].position=13;
    f.input.frontier.commanded_state[Press].position=-13*f.config.rope_degrees_per_mm;
    f.expect(Disposition::Hold,Reason::CurrentPoseUncertain);
  });
  test("current-pose uncertainty grows with age independently of historical tracking", [] {
    Fixture f; prepare_attack(f);
    CHECK(f.decision().attack_ready);
    for (std::size_t i=0;i<AxisCount;++i) {
      f.input.measured[i].effective_us-=4000;
      f.input.measured[i].read_end_us-=4000;
      f.input.emitted_at_sample[i].time_us-=4000;
    }
    // Command and measured sample still agree exactly in the past. Position
    // could have moved within the physical V bound before the proposed attack.
    f.expect(Disposition::Hold,Reason::CurrentPoseUncertain);
  });
  test("settling certificate is current and tied to target tolerance references plan and state", [] {
    for (int field=0;field<7;++field) {
      Fixture f; prepare_attack(f); auto& e=f.input.attack.settled;
      if (field==0) --e.evaluated_us;
      if (field==1) e.target_position[Slide]+=1;
      if (field==2) e.tolerance[Slide]*=2;
      if (field==3) ++e.references[Slide].reference;
      if (field==4) ++e.plan_generation;
      if (field==5) e.finger_state=FingerState::Pressed;
      if (field==6) e.verified=false;
      f.expect(Disposition::Hold,Reason::ReadinessEvidenceMissing);
    }
  });
  test("500 deterministic curves respect conservative whole-segment bounds", [] {
    std::mt19937 random(90210);
    std::uniform_real_distribution<double> position(-20,20), duration(.1,2);
    for (int n=0;n<500;++n) {
      Quintic p; for (auto& v:p) v=position(random);
      const double t=duration(random); const auto b=conservative_bounds(p,t);
      CHECK(b.valid);
      const double h=.002;
      for (int i=1;i<50;++i) {
        const double u=i/50.0;
        const double f=evaluate_position(p,u), fm=evaluate_position(p,u-h), fp=evaluate_position(p,u+h);
        const double v=(fp-fm)/(2*h*t);
        const double a=(fp-2*f+fm)/(h*h*t*t);
        const double j=(evaluate_position(p,u+2*h)-2*fp+2*fm-evaluate_position(p,u-2*h))/(2*h*h*h*t*t*t);
        CHECK(f>=b.minimum_position-1e-10 && f<=b.maximum_position+1e-10);
        CHECK(std::abs(v)<=b.maximum_velocity+1e-5);
        CHECK(std::abs(a)<=b.maximum_acceleration+1e-4);
        CHECK(std::abs(j)<=b.maximum_jerk+1e-2);
      }
    }
  });
  std::cout << passed << " passed; " << failed << " failed\n";
  return failed==0 ? 0 : 1;
}
