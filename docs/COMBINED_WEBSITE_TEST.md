# Main website combined-motion test (FastAccelStepper 2.0.1)

Upload firmware/guitar_robot/guitar_robot.ino through Arduino IDE (ESP32 Dev Module, same partition settings). Use web/guitar_control.html after refreshing the browser. Do not use the standalone motor_diagnostic sketch for this test.

The main firmware now streams a shared trajectory into FastAccelStepper FasTimed. Each 0.5 ms waypoint gives both axes the same duration and individual step deltas. Hardware pulse counters report emitted STEP pulses, independent of the library queue's projected position. These counters do not measure mechanical rotor motion. The AS5600 and home switch remain the physical references. Queue underrun, rejected timing or external stop abort the trajectory and invalidate home/neutral. There is no independent pair of moveTo ramps for rope following.

Saved geometry, fret positions, press depths, trims and pick endpoints remain in Preferences. Existing saved motion settings remain until the user clicks Settings -> Apply 70% matched movement settings. That writes slideSpeed=700, slideAccel=3998.54, pressSpeed=604.8, pressAccel=1400, followSpeed=604.8, followAccel=1400, songSpeedPct=100. It does not move motors. The first four values are 70% of the earlier separate-test profile; requested speed is not evidence of reached peak speed. The following caps are now bounded by the measured shaft limits. At spool diameter 15.8 mm and 100% following, the 70% profile permits a nominal slider maximum of about 83.39 mm/s and 193.03 mm/s2. See MATCHED_MOTION.md. Loaded press behaviour must still be checked. Changing to these settings can materially increase movement speed.

1. Connect USB. Home, restore mechanical tension, Set neutral.
2. Open Settings and apply the combined-test settings while idle. Read the displayed settings back.
3. First check released-finger movement between nearby saved frets. Then test 1 -> 5 -> 9 -> 1. Confirm rope follows and encoder error settles after each move. Stop if it does not; preserve the fault report. Do not manually push the carriage.
4. At one fret, use the existing press/release controls and saved depth. Verify pressing under load before song playback. Depths are not recalculated.
5. Play at a moderate requested tempo, then use the existing microphone timing report to inspect performance. The scheduler can still lower strict tempo or extend adaptive spacing when modelled preparation cannot fit.

Use the existing Stop control at any point. For reversal or mechanical adjustments, stop first. The normal website does not require the PowerShell diagnostic console.

Validation: actual ESP32 build with installed FastAccelStepper; actual FasTimed header exercised with the library's SimPort model for short/long moves in both directions and unequal axis deltas. The actual adapter/controller tests stream into finite 32-entry queues with simulated passage of time, direction-pause handling, pipeline completion, starvation checks and repeated fret replies. See MOTION_REPAIR.md for details and limits. Browser startup, pitch/microphone, song-monitor and press-estimate checks run separately. Native retired-ISR controller scenarios do not cover the new pulse backend and are no longer presented as FastAccelStepper validation. Real coupled performance and maximum operating speed remain for the user-run test.

Source backups: work/before-main-fas. Installed library 2.0.1 includes FasTimed; upstream versions without that header cannot build this integration. The pulse-counter GPIO matrix attachment is specific to the installed ESP-IDF layout and must be rechecked after toolchain upgrades.


