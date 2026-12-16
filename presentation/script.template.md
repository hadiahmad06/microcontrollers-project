<!-- [AI-GENERATED: Claude Code] -->
<!-- Talk script template. A key in double braces is filled from params.toml by build.py; output: build/script.md.
     The #members ... /members block repeats once per member; inside it use m.name, m.role, m.points.
     "[?]" after a value = tentative. These are talking points: say them in your own words, don't read. -->
# {{team.title}}: talk script ({{team.date}})

Target {{timing.target_s}} s. Rubric: full marks for 5 to 9 minutes. Demo and Q&A come after.

## 1. Title ({{speaker.title}}, ~{{timing.title}} s)
"We're {{team.group}}. We built {{team.title}}: {{team.subtitle}}."

## 2. Purpose ({{speaker.purpose}}, ~{{timing.purpose}} s)
- You wave the wand and it recognises {{model.n_classes}} gestures, then shows an icon on the LED matrix.
- Everything runs on the {{hw.mcu}}: {{hw.mcu_specs}}. No PC and no phone.
- That's the challenge: a neural network on a chip that has no floating point.
- Users can also teach it their own gestures on the device.

## 3. Hardware ({{speaker.hardware}}, ~{{timing.hardware}} s)
- The IMU is the {{hw.imu}}, connected over {{hw.imu_bus}}. It has an accelerometer and a gyro.
- We sample at {{hw.odr_hz}} Hz through the sensor's FIFO, so the PIC doesn't have to catch every sample on time.
- The display is a {{hw.display}}, driven from {{hw.display_pin}}. Open-drain gives a 5 V logic level from a 3.3 V chip.
- {{hw.radio}} is only used to record training data.
- Power: {{hw.power}}.

## 4. Software pipeline ({{speaker.pipeline}}, ~{{timing.pipeline}} s)
- The interrupt only sets a flag, and the main loop drains the FIFO. Nothing in the library blocks.
- A motion threshold opens a window of {{hw.window_samples}} samples ({{hw.window_s}} s), including {{hw.pretrigger}} samples from before the trigger.
- We rotate the window into a gravity-aligned frame ({{model.axes}}), so it doesn't matter which way you face.
- That gives {{model.n_features}} integer features, which go into an int8 network ({{model.arch}}). Then a nearest-neighbour check for learned gestures, then accept or reject by confidence.

## 5. Beyond the labs ({{speaker.algorithm}}, ~{{timing.algorithm}} s)
- Integer-only inference. The C code matches our Python reference bit for bit: {{results.float_int_agree}} % agreement.
- Learning on the device: {{model.learn_slots}}.
- Our own training pipeline: record over Bluetooth, label, train, then export a C header straight into the firmware.

## 6. Library ({{speaker.api}}, ~{{timing.api}} s)
- To reuse it, include `{{api.header}}` and call these:
{{api.functions}}
- The minimum loop is init, set the trigger, then poll and classify.

## 7. Results ({{speaker.results}}, ~{{timing.results}} s)
- Test accuracy on the integer path: {{results.acc_test}} %. The 95 % CI is {{results.acc_ci}} %, from n = {{results.n_test}} of {{results.n_windows}} windows.
- Best classes: {{results.best_classes}}. Weakest: {{results.worst_classes}}.
- Rejected real gestures: {{results.reject_rate}} %. Latency: {{results.latency_ms}} ms. Flash/RAM: {{results.flash_kb}} KB / {{results.ram_b}} B.
- Live demo: {{results.live_demo_acc}}.

{{#members}}
## Member: {{m.name}} (~{{timing.member}} s)
Role: {{m.role}}
{{m.points}}

{{/members}}
## Shortfalls ({{speaker.shortfalls}}, ~{{timing.shortfalls}} s)
{{shortfalls.items}}

## What we wrote vs. AI ({{speaker.ai}}, ~{{timing.ai}} s)
- Team: {{ai.human_parts}}
- AI-assisted ({{ai.tool}}): {{ai.ai_parts}}
- Every AI block is marked in the source and logged in {{ai.log_file}}.

## Questions
<!-- [END AI-GENERATED] -->
