# Одна струна — Bowden cable

Отдельная прошивка для ESP-WROOM-32, двух TMC2209, двух AS5600 и MG996R.
Оболочка Bowden закреплена у пресса и на каретке. Мотор тянет внутренний трос для нажатия, пружина отпускает палец.

## Что изменено

- Перемещение каретки не вращает пресс. ropeSteps зависит только от глубины нажатия: старые follower и trim не участвуют даже при ошибочном значении в памяти.
- ropeFollowPct закреплён в 0. Слайдер больше не ограничен скоростью выдачи верёвки. Ограничения пресса действуют на его отдельные нажатия.
- Сохранены FastAccelStepper, smooth-cruise/quintic, Home, ручное движение, wind/unwind, Neutral, сохранение ладов и глубин, щипок, песни и два теста.
- Новые изолированные разделы памяти bw_*. Из основной программы копируются только позиции ладов. Старые глубины, trim и настройки скорости не импортируются. Основная и прежняя тестовая калибровки не изменяются.
- Начальная глубина нажатия 0°. Настрой её вручную после Neutral; до этого программа не знает рабочего хода нового пальца. Старые фото и автоматические оценки глубин не проверены для Bowden.
- Сайт проверяет собственную identity single-string-bowden: старая страница теста несовместима.
- Encoders контролируют валы, а не перемещение пальца внутри Bowden. Люфт, трение, сжатие оболочки и слабые крепления не исправляются автоматически.

## Загрузка и первый запуск

1. При выключенном питании проверь проводку по docs/WIRING.md. Сохраняется 1/8 шага и 1600 STEP/оборот для моторов 1,8°.
2. Открой START_TEST.cmd: Arduino IDE и отдельная страница откроются без автоматического движения/загрузки.
3. В Arduino IDE выбери ESP32 Dev Module, свой COM-порт, Erase All Flash Before Sketch Upload: Disabled. Загрузи firmware/guitar_robot2/guitar_robot2.ino. Установленная проверочная среда: Arduino-ESP32 3.3.12, локальная FastAccelStepper 2.0.1 (модифицированная, см. DEPENDENCIES.json).
4. Закрой Serial Monitor. На этой странице нажми Connect USB. Моторы при загрузке отключены.
5. Палец физически поднят, внутренний трос не натянут до нажатия. Включи моторы, Home, отрегулируй отпускание, Set neutral.
6. На малой скорости проверь ход слайдера 5–10 мм: вал пресса должен оставаться неподвижным. Убедись, что Bowden не нажимает палец по ходу каретки.
7. Маленькими ручными wind/unwind настрой первый press; Save current as press. Проверь остальные лады, особенно 1, 5, 12. Не используй прежние глубины вслепую.
8. Test slider: перемещения с отпущенным пальцем и неподвижным spool. Test loaded pressing: нажатия/отпускания на 1, 5, 12 без микрофона и щипка. Apply доступен после обоих тестов с одинаковыми настройками.
9. После этого проверь отдельный щипок и песню. Adaptive spacing может добавлять промежутки, если механическая подготовка не помещается в партитуру; это не доказательство точного исходного BPM.

## Подключение — кратко

| Узел | Контакт узла | GPIO ESP32 |
|---|---|---:|
| TMC2209 slide | STEP / DIR / ENN | 32 / 33 / 14 |
| TMC2209 press | STEP / DIR / ENN | 18 / 19 / 23 |
| AS5600 slide | SDA / SCL | 16 / 17 |
| AS5600 press | SDA / SCL | 21 / 22 |
| Оба AS5600 | DIR | GND |
| Концевик Home, простой контакт | NO / COM | 13 / GND |
| MG996R | Signal | 26 |

GPIO13 использует INPUT_PULLUP; замыкание на GND означает нажатый Home.
VM драйверов — 24 В, VCC_IO — совместимый с 3,3 В по схеме модуля, общая земля. 24 В не подают на ESP32, AS5600 или MG996R. Сервоприводу нужен подходящий отдельный источник питания, GND общий. Энкодеры: сигнальные подтяжки к 3,3 В; точный вход питания зависит от платы модуля. DIR энкодера и DIR драйвера — разные сигналы. Моторные обмотки подключаются парами к выходам A/B драйвера, не к GPIO. Разъёмы моторов меняй при отключённом питании.

Vref 2,5 В и питание 24 В известны, фактический ток неизвестен: код его не меняет. UART драйверов в этой версии не используется. Схема расположения контактов конкретной платы TMC2209 может отличаться; ориентируйся по надписям, не по положению контакта на фотографии.

## Проверки

В программной модели пройдены Home, две оси, Press/release, щипок, обе песни, остановки при неподвижном валу, отключении датчика и потере связи. Добавлены проверки независимости spool от положения каретки и запрета переноса старых глубин. 15 тестов страницы прошли. Результат сборки ESP32 записывается в work/cli-build/guitar-build.json после успешной сборки. Реальная механика не проверялась, прошивка на плату автоматически не загружалась.

## Обновление: 20-зубый шкив и Read encoders

- Исправлена воспроизводимая ложная half_turn_ambiguous при mmPerRev=40 и неподвижном валу: раньше envelope брал 5000 мм/с из верхней границы поля настроек. Теперь учитываются действующие лимиты, songSpeedPct и Home, с запасом 25% по скорости и 50% по ускорению для наблюдения. Эти запасы не увеличивают командную скорость моторов. Envelope обновляется без сброса угла/нуля при смене лимитов. Опрос слайдера — с целевым периодом 1 мс; фактическая задержка по-прежнему проверяется.
- Полуоборот между отсчётами и недопустимый разрыв измерений всё ещё инвалидируют reference. На высоких скоростях слишком редкие измерения остаются реальной причиной остановки.
- В разделах Slide и Press есть Read slide encoder / Read press encoder. Connect USB достаточно; включать моторы, Home, Neutral не нужно. READENC читает свежий AS5600 напрямую, не двигает моторы, не переустанавливает reference, доступен даже до arm и после fault. Во время движения чтение кнопкой отклоняется.
- Результат: I2C response, magnet status, сырой угол 0–360° и rawCount 0–4095. Это один оборот вала, а не координата каретки в миллиметрах. При отключённом датчике выдаётся null, а не фиктивный ноль. После отключения USB старый результат помечается недействительным.
- После обновления загрузи guitar_robot2.ino заново и переоткрой страницу. Сохранённые bw_* настройки и лады не сбрасываются; mmPerRev=40 оставь как есть для GT2 20T.
- Проверки: воспроизведён исходный сбой (20T idle tracker: half_turn_ambiguous), затем зелёный интеграционный тест на 40 мм/оборот; 16 тестов страницы. Физические датчики и моторы при разработке не включались.

## Manual Pick and Home update

Manual Pick: Connect USB -> Servo on -> angle buttons / Pluck / Save position 1 or 2. No Home, Neutral or stepper encoders are required. The board session no longer depends on encoder availability; stepper commands still check their own references/sensors. Servo-only commands work with a latched stepper fault and never enable or move the stepper axes. Angle jogs send the new servo target directly; displayed angles are commanded values, not sensor measurements. No servo encoder is read. STOP and connection-loss stopping remain. Songs still prepare frets before scheduled plucks.

The large encoder diagnostic panel is collapsed by default. Read slide/press encoder remain in the corresponding stepper sections. A stale or disconnected USB session does not send motion commands.

Home now seeks the switch, backs off to release, repeats the approach and release at up to 2 mm/s, then travels homeBackoffMm beyond the final release edge. Home uses the restored quintic S-curve and an acceleration cap of 1000 mm/s². The requested one-time migration changes homeBackoffMm to 6 mm and shifts saved fret coordinates by oldBackoff - 6 (−3 mm when oldBackoff=3), preserving their physical locations. A persistent staged journal recovers interrupted writes and prevents applying the shift twice. It does not change press depths or pulley geometry. Recheck physical fret alignment after the improved latch, since real switch repeatability may differ. Future manual backoff changes still need a coordinate review.

Slide -> Use gentle slider motion explicitly saves slideSpeed=200 mm/s, slideAccel=800 mm/s2 and songRampMs=120. These limits also apply to songs. It does not change driver current or TMC2209 chopper mode and cannot guarantee silence. Existing settings remain until the operator presses the button.

A 200 mm wind and 200 mm unwind retain Home/Neutral in simulation. The actual reported wind stop was not reproduced without its error message. Board ERR lines are now retained in the bounded diagnostic event history, and the last error stays visible inside the optional diagnostic panel. After another failure, Download received diagnostics before closing the page.

Verification: manual pick exercised with both I2C sensors disconnected, Home/Neutral absent and a latched stepper fault; stepper pulses/enables remain unchanged. Repeated Home checks end at the requested backoff within 0.1 mm in the simulated switch model (not a hardware accuracy claim). Existing song, encoder-disconnection and communication-loss checks pass. 17 website tests pass. Physical hardware has not been actuated or tested by the assistant.

On the first boot of this update, motors remain off while the 6 mm migration completes. If saving fails, movement stays blocked; restart to retry from the stored snapshot. With the supplied coordinates fret 1 becomes 305.0 mm and fret 12 becomes 19.5 mm. Source positions are read from this board’s saved Bowden calibration, not hardcoded from the chat.

## Home / Neutral / sensor-read refinement

Home rail travel uses the previous quintic S-curve, including the previous preparation before seeking the switch. The slow final switch approach/release and 6 mm backoff remain. The constant-speed Home experiment has been removed. Song and ordinary travel profiles are unchanged.

Set neutral reuses a direction already learned during this power session, even if Home cleared the press zero. In that case it reads the current encoder and sets zero without a press movement. On the first setup of a power session, unknown encoder polarity still needs the small direction/return calibration; its two settling waits are now 40 ms each rather than 150 ms. The code does not guess sensor polarity.

A fast I2C transport failure (first attempt <=2 ms) is retried once. Read duration includes both attempts and the existing stale/sample-gap/read-time/magnet/unwrap checks remain. Magnet faults are not retried. Persistent transport errors still stop motion. This handles a reproduced one-read failure during Neutral; the user's physical root cause is not yet established.

A stopped encoder fault now names the axis and reason, transport code, magnet status, number of attempts, read duration and maximum gap. Raw Read encoder responses distinguish missing, weak and strong magnetic fields. No OTP or sensor configuration is written.

Idle press correction now has a 2-degree deadband. Small angle fluctuations do not trigger corrective steps; the separate 10/20/30-degree warnings/stops, I2C/magnet checks and slider position tolerance are unchanged. The supplied 240.73–240.82 degree readings differ by only 0.09 degree (approximately one AS5600 count), not two degrees.

Latest verification: 18 website tests pass, including separate missing/weak/strong magnet messages. The integrated controller reproduces a one-transaction I2C failure during Neutral on the previous adapter and recovers it with the bounded retry; persistent disconnection still stops motion. Restored Home repeatability, no-step known-direction Neutral and a 1.5-degree idle encoder disturbance are covered. These are software/model checks, not proof of the physical cause of the user's fault.

## Requested Home rollback

Home movement has been restored from the version before the linear-Home update: quintic S-curve, Home acceleration capped at 1000 mm/s2, slow final switch approach/release and the previous finger-up/old-zero preparation. The saved 6 mm backoff and already-shifted frets are retained. Neutral improvements, raw encoder buttons and independent manual Pick remain. The earlier 0.30 s constant-speed Home timing note is superseded. Encoder protection has not been widened or disabled; the press implausible_increment fault remains a separate issue.

## Fast & quiet slider, robust Home, simplified page (2026-12-07)

Pulse timing. The feeder previously cut every move into fixed 0.5 ms slices with a whole number of steps each, so the step interval jittered between neighbouring slices (for example 250/167 µs instead of 200 µs). That dithering is an audible buzz/growl, worst at low speed and during Home. Slices now end exactly at planned step times of the moving axis, so the interval follows the S-curve smoothly. Simulated result (tests/step_timing_test.cpp, 35 mm fret move): interval jumps above 25 % fell from 164 to 2; Home-speed seek from 586 to 2. The remaining two are the first/last steps from standstill. Move durations, the motion profiles and Home sequence are unchanged.

Fast & quiet preset (Slide page): slideSpeed 400 mm/s, slideAccel 3000 mm/s², songRampMs 80, songSpeedPct 100. Planned fret changes: 20 mm ≈ 0.26 s, 35 mm ≈ 0.31 s, 70 mm ≈ 0.40 s, 285 mm ≈ 0.93 s (about twice as fast as the former gentle preset, about 25 % slower than the loud 1000/5712 default). Saved only when the button is pressed.

Encoder robustness. One reading that disagrees with the last good one is held back; if the next reading agrees with the old position it is discarded as a read glitch and a rate-limited `WARN <axis> encoder: ignored …` line is printed. Two implausible readings in a row still stop motion (real movement or a persistent sensor fault). The fault text now includes the jump size, time, limit and raw counts, e.g. `shaft reading jumped 45.0 deg in 4.1 ms on two readings in a row (limit 7.4 deg, raw a->b)`. A single jump of exactly a power-of-two count (22.5°, 45°, 90°, 180°) points to a corrupted transfer rather than motion. If no step was commanded since the last good sample, a long sample gap (e.g. a flash save blocking the loop) no longer drops Home/Neutral; the reading must then stay within the 3° jump allowance. Thresholds are unchanged.

One press depth. Bowden carriage travel does not change cable length, so every fret now uses pressDeg. Older per-fret depths stay in storage and are ignored. PLAY refuses fretted songs while pressDeg is 0.

Simplified page. Removed: Press per fret and its estimates, Fret sound test (microphone), Movement tests, song microphone timing, song spacing/profile/encoder-tolerance panels, Touch, Suggest fret positions, Fix mm per turn, Set far limit (maxTravelMm stays in Settings). Encoder diagnostics and raw sensor reads moved into Settings. Settings hides ropeFollowPct, followSpeed, followAccel and touchDeg. The removed page modules and their tests are in work/removed-ui-2026-12-07/; the complete previous firmware/web/tests are in work/backup-2026-12-07-before-quiet-slider/. Firmware commands for the removed tools still exist.

Verification: integrated controller 23 checks (new: idle 40 ms stall, single corrupted press+slide reading during Home, two bad readings still stop), step-timing check, 14 website tests, isolated Edge page smoke test, ESP32 build 459,886 bytes. Simulation only: motor noise, real I²C interference and the cause of the earlier press implausible_increment are not verified on hardware.

## Slide and press fully independent (Bowden, 2026-12-07)

The Bowden sheath is fixed at the motor-side holder and at the carriage, so carriage travel never changes cable length: the press motor never winds/unwinds while sliding, and press speed never limits the slider (rope following was already off; slider speed is limited only by slideSpeed/slideAccel). Remaining rope-era rules removed:
- Home keeps Neutral. With Neutral known the finger lifts first, then Home runs; without it Home only moves the slider. Home finishes without moving or re-zeroing the press.
- STOP during Home, a Home switch failure, an unexpected switch hit, and changing slideRev/slidePPR/mmPerRev/homeBackoffMm now clear only Home, not Neutral. Encoder and stepper faults still clear both.
- Saved per-fret rope trims (fretTrim, still in storage) no longer split a slide into stop-and-go segments or clear Neutral when a fret is saved. Every slide is one uninterrupted move after the finger lifts.
- Changing spoolMm no longer clears Neutral; only pressPPR/pressRev do, because they change the press coordinate.
- mmPerRev label/default now GT2 20T = 40 mm (saved values unchanged).
Set neutral still needs a completed Home, because the bench encoder gate requires a slide reference.

## Press direction and Wind after Neutral (2026-12-07)

- `+` always winds (cable in, finger toward the string), `−` always unwinds. Nothing changes this: not sliding, Home, Neutral or songs. Press driver wiring: STEP 18, DIR 19, ENN 23.
- Before Neutral, WIND only tensions the cable (the press coordinate stays put). After Neutral, WIND moves the finger away from Neutral as an ordinary press move, and Neutral stays where it was set. The status line shows the finger offset; CAP pressDeg (Save press depth) saves it. Previously WIND after Neutral moved Neutral itself, so the finger was reported "up" after winding and Save press depth could not work.
- Encoder auto-correction (`FIX`) is removed. The press motor moves only for commands and songs. The encoder still watches (song guard, encoder faults).
- Wrong-direction stop: after every press move of 3° or more, the press encoder must show that the shaft turned the commanded way by at least 25 % of the command. Turning the other way by more than 1.5°, or moving too little, stops both motors with "press motor turned the wrong way …" / "press motor did not turn …". Neutral and the learned encoder direction are cleared (the next Set neutral re-learns the direction with its ±20° check); Home is kept. Each WIND prints `INFO Wind +x mm: commanded …, shaft …`. Before the first Set neutral of a power session the encoder direction is unknown, so winds are logged but not judged.
- No unwind limit (by request).
- Servo noise during plucks is reported but not addressed: the servo code and its commands are unchanged since the morning backup.
Tests: integrated controller 26 checks (new: Wind after Neutral, no idle correction under a 5° drift, Go lifts then slides with the press still, simulated reversed DIR and blocked press both stop), 14 web tests, ESP32 build 460,258 bytes.

## Sketch renamed to guitar_robot2 (2026-12-07)

The Bowden firmware is now `firmware/guitar_robot2/guitar_robot2.ino`, so it cannot be confused with the two older rope-version `guitar_robot.ino` sketches (`self playing guitar 2/firmware/guitar_robot` and `next/single-string-bench/firmware/guitar_robot`). Those rope versions move the press motor while the slider moves. The board reports `"sketch":"guitar_robot2"` and prints `INFO firmware guitar_robot2 (Bowden one-string) started` after `READY`. `web/guitar_control.html` (title "… · guitar_robot2 (Bowden)") refuses any other firmware, including earlier Bowden builds without the name, with a message saying which sketch to upload. The fret position table (frets 1–12) is listed before connecting; saved values load from the board after Connect USB. Build/test scripts and START_TEST point to the new sketch.

## One-button speed test (2026-12-07)

Slide page: "Increase speed and acceleration" replaces the old Movement tests page. It runs inside the board's temporary motion trial (MOTIONBEGIN/MOTIONSET/MOTIONEND 0; limits stay in RAM and the board restores the saved ones if the page disappears). Order: slide acceleration, slide top speed, then press acceleration and press top speed (press only when pressDeg ≥ 3° and a fret position is saved). Each round raises the limit by 40 % up to caps of 1500 mm/s, 20000 mm/s², 5000 °/s and 100000 °/s². Top speed stops rising once it can no longer be reached within the move (v²/a). A slide round is 7 GOTO moves (10 mm ↔ far limit −10 mm, plus 35 mm hops) followed by Home. A press round is three Press/Release cycles at a saved fret. Pass conditions: settled slide error ≤ 0.5 mm after every move, home-switch return error ≤ 1.5 mm, settled press error ≤ 3.6°, no board ERR or encoder stop. After the first failure it tries once at the geometric midpoint. It then saves 80 % of the best speed and 70 % of the best acceleration, never lower than the value before the test. After a failed slide round it Homes and Sets neutral itself (the finger is not moved). After a failed press round it stops the press part. Cancelling saves nothing. Firmware change: GOTO is now allowed during a motion trial. Not compiled or tested (by request).

## Fastest press stroke, press speed test, new pulley (2026-12-07)

- Press strokes use the fastest profile. Any move where only the press moves (press, release, Wind/Unwind) is a trapezoid: full `pressAccel` at once, `pressSpeed` if the stroke is long enough, then full deceleration. There is no S-curve ramp, and slide settings never apply to it (`motion::trapezoid` in `smooth_cruise.h`, `planFor` in `controller.cpp`). Slide moves keep the smooth S-curve. Song timing uses the same calculation. With the current 864 °/s and 2000 °/s², a full 290.7° stroke drops from 847 ms to 763 ms. The real gain comes from raising the press limits.
- Encoder error is now measured against the press command at the moment each sample was read (`encCmdSteps`), not against the current command. Before, at high press speed the up-to-4 ms sample age looked like 20–40° of error. Coordinate resets (Tension, Stop, Set neutral) shift the stored command with them. Thresholds are unchanged.
- Press part of the speed test: the press encoder reads a steady ~3.6° offset with the finger down, even at settings that play fine. The old absolute 3.6° check therefore failed at the starting values. Each position (finger down / up) is now compared with its own reading from the first round at the starting limits. More than 3.6° away from that fails the round (a lost step is 7.2° or more). A starting reading more than 6° off stops the test and asks to check the encoder. If the press slips, the final message says to check the finger and Set neutral.
- New press pulley: saving a new `spoolMm` scales `pressDeg` and `touchDeg` by old/new diameter, keeping the same cable travel. It also clears Neutral and prints `INFO new pulley: …`. Speed limits are not scaled: rerun the speed test after the swap.
- Syntax-checked only (native g++ and node --check). Not built for the ESP32 and not tested, by request.

## Touch mute between fretted notes (2026-12-07)

Lifting the finger off a ringing string sounds the open string between notes. Songs now use the Touch depth (`touchDeg`), as decided in the November plan (Q18):
- Fretted → fretted (other fret, or the same fret re-picked after a short gate): the finger rises only to Touch, slides at Touch, then presses. The string is damped, and the press stroke is shorter (faster).
- → open string: the finger lifts fully, because the open string must ring. After an open note the finger is already up, so the next press starts from Neutral (the background slide stays lifted).
- Song end on a fretted note: the finger goes to Touch, waits 150 ms, then lifts.
- Touch is used only when `touchDeg` is not 0 and lies between Neutral and `pressDeg` (same sign, smaller). `touchDeg = 0` keeps the old behaviour. Manual Go/Release still lift fully.
- Tempo calculation uses the press→Touch, slide and Touch→press times; the slide-end check expects the finger at Touch.
- Page (Press): new "Touch depth" block with Touch, Release, "Save touch depth" (`CAP touchDeg`, refused if not above the press depth) and the saved value. `touchDeg` is visible in Settings again.
- Syntax-checked only (native g++ and node --check). Not built for the ESP32 and not tested, by request.
