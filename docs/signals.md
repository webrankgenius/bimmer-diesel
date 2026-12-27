# Signal definitions and validation

The native executable uses the [NBT Manager diagnostics bridge](https://github.com/NBTFoundry/manager/blob/v0.40.3/docs/diag-bridge.md). Its signed policy is `12:read,18:read`. The app only constructs service 22 reads and six service 01 fallback queries. It has no direct gateway connection, ECU write path, maintenance functions or service-session commands. Demo and the settings screen schedule no reads. An already submitted reply is discarded after changing source, engine, ECU profile or page. An eight-byte settings file and an optional 144-byte fuel record are kept locally. No VIN, GPS information or raw diagnosis log is stored.

## B47 and B57

The motor selector limits the display and the request plan to four or six physical cylinders. On a first launch with no saved settings, an optional [engine.info](https://github.com/NBTFoundry/manager/blob/v0.40.3/docs/car-data-properties.tsv) value can preselect 4 or 6. This is cylinder-count assistance. It does not establish an engine code, calibration, or diagnostic profile. A conflicting count suppresses engine polling.

On the first active page of an ECU, an identification read requests F150. The app accepts exactly a positive response with a three-byte index following the echoed service and identifier. The [group identification job](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/g_motor/) documents the index. The mappings below are a small allowlist from the [BimmerGuide identification table](https://www.bimmerguide.de/prg-identifikation-tabelle/). Recognition of an index does not establish that every signal works on that software.

| ECU | Recognized index in hex | Definition |
| --- | --- | --- |
| 12 | 0F1FE8, 0F1FF0, 0F1FF4, 0F1FF8, 0F2670, 0F2674, 0F2678, 0F267C | [D83BX7C0](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/D83BX7C0/) |
| 12 | 0F1F70, 0F1F80 | [D75BX7A0](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/d75bx7a0/) |
| 18 | 0F21D0 | [GSZFB1](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/GSZFB1/) |
| 18 | 0F25D0 | [GSZFBCE](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/GSZFBCE/) |

Unknown or missing DDE identifier in Auto leaves only the shared DDE signals enabled. Injector corrections, the historical soot reference and charge percentage require the applicable profile. Manual selection is for an independently confirmed SGBD. A known conflicting selection inhibits engine reads. The EGS index labels the transmission page. With gearbox readings enabled, only the one-byte fields shared between the two ZF definitions are attempted. Disable this option for other gearboxes. Unknown ECUs may interpret shared identifiers differently.

## Decoding

All identifiers are hexadecimal. Scalars are unsigned big-endian integers before conversion. The table gives the factors used in this implementation. The common factors follow D83 precision where D75 displays a rounded factor. The source of truth for widths, missing values and plausibility guards is [decoder.cpp](../src/decoder.cpp). The guards reject malformed/sentinel values and are not component health thresholds.

| DDE identifier | Bytes | Value |
| --- | ---: | --- |
| 44BE, 44BD | 2 | Soot and oil ash, raw × 0.01525902 g |
| 44ED | 2 | Filter differential pressure, raw × 0.04577707 − 1000 hPa |
| 44EF | 2 | Corrected upstream exhaust temperature, raw × 0.03128099 − 50 °C |
| 44BF | 4 | Distance since successful regeneration, raw / 1000 km |
| 44C7 | 2 | Historical average interval, km |
| 44BC | 2 | Fuel used since successful regeneration, raw × 0.01 L |
| 4B52 | 2 | D83 average soot at regeneration start, raw × 0.01 − 327.67 g |
| 5591–5594, plus 5595–5596 only on six | 2 | Integral correction in physical order. D83 uses raw × 0.01 − 327.67 mg/stroke. D75 uses raw × 0.003052 − 100 mg/stroke |
| 427F | 2 | Crankshaft speed, raw × 0.09155413 rpm |
| 4748, 4715 | 2 | Actual and target rail pressure, raw × 0.04577707 bar |
| 428E | 2 | Oil temperature, raw × 0.00541695 − 100 °C |
| 461B | 2 | Coolant, raw × 0.01 − 100 °C |
| 4841, 42C8 | 2 | Absolute intake pressure in hPa, actual raw × 0.15259022, target raw × 0.09155413 |
| 4D67 | 2 | ASMod estimate of turbocharger speed, raw × 3.81475547 rpm |
| 4CF0 | 2 | Ambient pressure, raw × 0.03051804 hPa |
| 4843 | 2 | Temperature downstream of the intercooler, raw × 0.01 − 100 °C |
| 428D, 4286 | 2 | IBS voltage raw × 0.00025 + 6 V and current raw × 0.08 − 200 A |
| 428C | 2 | IBS temperature, raw × 0.00923705 − 50 °C |
| 43C2 | 1 | D83 state of charge, raw − 127 % |
| 5866, 5867 | 2 | D83 basic electrical system battery voltage, raw × 0.001 V, and current, raw × 0.05 − 1638 A |
| 5868 | 1 | D83 basic electrical system battery temperature, raw − 126 °C |
| 43C1, 43C0 | 2 | D83 energy management voltage, raw × 0.001 V, and current, raw × 0.05 − 1638.35 A |
| 4201 | 2 | DDE measured supply, raw × 0.00038910506 V |
| F442 | 2 | SAE control module voltage, raw × 0.001 V, with Mode 01 PID 42 fallback |
| 4456 | 2 | One-second average fuel flow from D83 only, raw × 0.05 L/h |
| F45E | 2 | SAE engine fuel rate, raw × 0.05 L/h, Mode 01 PID 5E fallback |
| 4C14 | 2 | Road speed, raw × 0.00457771 km/h |
| F40D | 1 | SAE speed, km/h, Mode 01 PID 0D fallback |
| F41F | 2 | SAE seconds since engine start, Mode 01 PID 1F fallback |
| 4458 | 2 | Tank volume, raw × 0.00190738 L |
| 4BCC | 4 | Cumulative distance, raw metres retained as a 32-bit integer |
| 46B1 | 4 | Fallback odometer, raw whole km |
| 55A0 | 4 | Cumulative fuel, raw × 0.5 L |
| 44D6 | 2 | Average since DPF replacement, raw × 0.05 L/100 km |

These injector values are the integral part of cylinder balancing. They cannot alone establish an injector fault or the quantity injected. The scale of the bars is dynamic, shared across cylinders, with zero at the centre. The numerical labels retain the sign. The amber highlight identifies the largest persistent deviation from the selected reference at warm idle.

The filter and EGR pages use F48B and F42C with optional Mode 01 fallback for the same two PIDs. See the [NBTFoundry Gauges OBD reference](https://github.com/NBTFoundry/nf-gauges/blob/1ba758b8c9896347625814f6c2c640de4b8a5e4b/src/obd.cpp). For the seven-byte 8B data block, byte A bit 4 advertises the normalized trigger in C (100 × C / 255). A bits 0 and 1 advertise the state and type in B. Without a reported field the app displays a dash. The [PID 8B table](https://www.dashlogic.com/docs/technical/obdii_pids) distinguishes byte B bit 0 (running) and bit 1 (type) from C (trigger). A trigger of 100% can coexist with an inactive status. The DPF page uses soot in grams and the state bit only. The details view shows percentage, transport and bytes A–C of the current valid sample. The app rejects A bit 7 and B bits 4 to 7 if nonzero. An unavailable status is unknown even if the trigger reaches 100%. No raw diagnostic responses are saved. No fixed grams-to-percent conversion is used. PID 2C represents commanded EGR, 100 × A / 255. No active regeneration inference is made from temperature or the request byte 44BB.

| EGS identifier | Bytes | Value |
| --- | ---: | --- |
| 6000 | 1 | ATF temperature, raw − 40 °C |
| 6009, 6008, 600A | 1 | Turbine, output and engine speeds, raw × 32 rpm |
| 600C | 1 | Internal gear 1–8, FF for reverse. Never shown alone |
| 63ED | 1 | Selector display. Table UWB_TAB_63EA defines 5 D, 6 N, 7 R and 8 P |
| 63F0 | 1 | Park lock. 0 open, 1 locked, 2 moving. Other results unavailable |
| 63F3 | 1 | Thermal protection. 0 inactive, 1 or 2 active |

A fresh selector is preferred. Fresh iDrive gear reports are a fallback. The iDrive codes are 1 for N, 2 for R, 3 for P and 5–12 for D1–D8, consistent with [NBTFoundry Gauges](https://github.com/NBTFoundry/nf-gauges/blob/1ba758b8c9896347625814f6c2c640de4b8a5e4b/src/channels.cpp). A locked parking pawl can establish P when no selector is available. A moving or contradictory lock gives a dash. Zero speed alone never implies Park. Converter speed and turbo speed come from separate control units.

The battery page tries 428D, 4286 and 428C first. A valid primary measurement suppresses the corresponding optional request. The D83-only 5866–5868 and 43C1/43C0 channels can be tried independently for missing fields. A supply voltage is explicitly labelled and excluded from battery power. Power uses battery voltage and current samples at most 800 ms apart. State of charge requires 43C2. The app does not infer battery health. The Sources panel displays per-channel availability or a diagnostic negative-response code (NRC). No responses are written to disk.

## Fuel intervals and precision

The [D83](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/D83BX7C0/) and [D75](https://emdzej.github.io/ediabasx-docs-sgbd/sgbd/d75bx7a0/) diagnostic definitions supply the BMW-specific scales. See the [J1979 PID table](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979) for 5E, 0D and 1F. These channels need confirmation on the actual DDE.

- The Fuel page uses fuel rate and road speed sampled within 900 ms. It shows 100 × L/h ÷ km/h at 5 km/h or more. At lower speed or without matching speed, it shows L/h. The graph covers up to 30 seconds in memory. Tank readings are never subtracted to infer consumption.
- The DPF page also checks runtime on startup. A new counter interval near a valid engine time of 1–10 seconds earns **Since start**. A later or missing timer gives **Since first reading**. If the timer restarts, so does the session. A start-stop or ECU reset may also restart this timer. Opening after a drive cannot recover that earlier portion. The session ends on exit.
- A refuel or new trip requires a confirmed action, current 0 km/h reading, cumulative distance and a usable fuel counter. Stored markers contain 4BCC (or 46B1), the available cumulative fuel count and the fine regeneration pair. They include no fuel receipt or guessed refill quantity. A second refuel keeps the previous valid result if at least 1 km was covered.
- When possible, subtract the paired 44BF and 44BC readings at the start of the interval from the latest pair. Compare distance changes to cumulative travel (180 m tolerance, or 1,150 m for whole-km counters) and fuel to the coarse total (0.65 L tolerance). These tolerances account for sequential reads and quantization. After a detected cycle reset, use the independent total deltas where available. Incompatible, missing or decreasing totals can leave a dash. Do not copy records between cars.
- The fine average requires at least 1 km. The coarse 55A0 path (~) requires 10 km and at least 0.5 L. An average is 100 × litres ÷ km. Estimated cost is fuel used times the current unit price, even for an interval started at a different price. This is a DDE estimate and may differ from a receipt.
- Only a confirmed fuel action writes the local fuel record, by temporary file and rename. An invalid file is rejected. Demo uses independent RAM. **Fuel details** shows data sources and offers a confirmed local reset. This does not reset ECUs or change existing dashboard preferences.

## Sampling and indicators

The worker issues one read at a time for the visible dashboard. Engine, Turbo and Gearbox target starts at least 100 ms apart with a minimum 40 ms cooldown. Fuel reads start at least 135 ms apart with a minimum 70 ms cooldown. Other slower pages retain 175 ms between a response and a new request. An ECU that rejects, truncates or reorders a multi-identifier response falls back to single reads. Busy links and unsupported identifiers have separate backoffs. No diagnostic tester must be running concurrently.

The UI accepts optional iDrive RPM and gear data only after the sequence advances. It ignores repeated sequence numbers. Gear readings expire in 1.35 seconds, fast DDE readings in 2 seconds and other fields in 6 seconds. Some indicator checks use shorter freshness windows. The chart plots time-stamped pressure pairs with a maximum skew of 350 ms and breaks the trace across gaps longer than 900 ms. Relative boost subtracts ambient pressure before converting hPa to bar. If atmospheric pressure is unavailable the dial stays blank. Numerical readouts use the current sample. Only the dial arc is damped.

| Page | Default comparison | Scope |
| --- | --- | --- |
| DPF | Reported regeneration state | The independent OBD threshold is shown in DPF details |
| Injectors | ±2 mg/stroke | All cylinders, 600–1,000 rpm and coolant at least 70 °C |
| Engine | ±10% of target | Measured and requested rail pressure, engine speed at least 500 rpm |
| Turbo | ±150 hPa | Actual minus requested absolute intake pressure, engine speed at least 500 rpm |
| Gearbox | EGS thermal mode | Active protection is reported immediately |
| Battery | 11.8–15.5 V | Reference window only. Charging strategy and operating state affect voltage |

The four editable comparisons are app presets. They have no status as BMW service specifications. Threshold crossings require repeated readings spanning at least two seconds. A change in the requested pressure temporarily suspends the comparison. A frozen display never counts as repeated measurements. The DPF and EGS badges reflect reported operating states. Missing prerequisites produce neutral states. See [the comparison code](../src/telemetry.cpp) for the exact rules.

## Physical validation still required

1. Confirm the car is parked and NBT Manager grants diagnostics. Compare the cylinder count, engine profile and EGS index to the vehicle's actual control units. Use the same software version for comparisons.
2. On each B47 and B57, record the displayed labels and readings under stable conditions. Close the app before using a second tester. Match the precise integral correction signal in physical cylinder order, units and pressure reference in ISTA.
3. Check DPF readings and, where supported, observe the status during a naturally occurring event. Check both the missing-trigger and valid-trigger paths. This app cannot trigger regeneration.
4. Check selector and parking lock against the stationary car, verify alternative DDE battery sources, then check iDrive controller input, touch where present, relaunch after sleep, app exit and ordinary iDrive audio/navigation recovery. Do not mark the build vehicle-validated or list a supported ECU based only on the host tests.
5. Check Fuel at rest, including the tank estimate, elapsed time, last regeneration and fuel rate. Mark a refuel and a separate trip, then check both after relaunch when parked again. A new refuel should preserve the custom trip and move the previous interval to Fuel details.
6. For a useful report, include the app version, motor, DDE index, software version and affected page. Keep VINs, credentials, phone pairing data and signing keys out of reports.

The [iDrive 7 DPF example](https://github.com/sas46/idrive7_dpf_app/tree/07312c3f080895bb05f6f358a47ca669e36276a3) provided an independent cross-check for the shared DPF identifiers. The implementation here uses the native NBT Evo application bridge.
