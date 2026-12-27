# Version 0.3.0 verification

This is an experimental release by CRVGARAGE for NBT Evo. The following checks were run with the pinned SDK and simulated ECU data. None of these tests establish the signal availability, latency, fitment or accuracy of a particular vehicle.

| Check | Coverage |
| --- | --- |
| `make test` | DDE profiles, injection scales, stale data, read-only plans, preference migration, four and six cylinders, 160 display states and all 256 one-byte selector, lock and thermal-mode values |
| Fuel calculations | 2,001 distance and fuel differences, partial and coarse counters, DPF rollover, time restart, late opening, expired samples, wrong engine and mixed sources |
| Fuel controls and storage | Touch and knob, safe default cancellation, 0 km/h check, independent markers, demo isolation, save failures, previous interval, reload after 150 simulated km and 144 single-byte corruption cases |
| DPF status independence | Four simulated minutes with a 100% trigger and inactive regeneration, 2,048 trigger and flag pairs across UDS and OBD, withheld status, reserved bits, stale replies and detail navigation |
| `make test-ubsan` | Host suite with undefined-behavior and bounds checks enabled |
| `tests/bridge.cpp` | Local SDK peer for the real reader, DDE fuel measurements, grouped pressure and RPM samples, fallback to single reads, rejected IBS channels and alternate D83 channels, P with internal gear 1, cancellation and old packets |
| `tests/launch.py` | SDK lifecycle and heartbeat with an offscreen display, controller events, count assistance, saved settings and termination |
| `make preview check-preview gallery` | 32 native and WebAssembly screen comparisons at 1280 × 480, offline mode, reference adjustment, Park and simulated deviations |
| `make native-check` | QNX ARMv7 ELF, kdMain, SDK import stubs, dynamic libraries and absence of static initializers in application objects |
| Local development package | Manager 0.40.3 package verifier plus independent RSA signature, payload, icon, name and permission checks |

The development package uses a local signing key. An NBTFoundry release requires a separate upstream review, build and signing decision. No key is part of the public source tree.

## Owner reports from a BMW G30 B47 with NBT Evo

- **0.3.0** ran on the head unit. The owner reported plausible readings on the new Fuel page in Vehicle mode.
- **0.2.1** showed plausible readings on DPF, Injectors, Engine, Turbo, Gearbox and Battery in the [earlier test](https://github.com/NBTFoundry/community-apps/pull/21#issuecomment-8124309306).
- The [DPF photographs](https://github.com/NBTFoundry/community-apps/pull/21#issuecomment-7892845378) show version 0.2.0. Screenshots in this repository use Demo.

A complete interval between two refuels, marker persistence across vehicle sleep, a comparison with an independent fuel measurement and a B57 vehicle test remain unconfirmed.

No licensed car sysroot or QNX virtual machine was available. The host checks passed with bounds and undefined-behavior checks. An additional AddressSanitizer run could not start on this Mac, including with a minimal control program. See [the in-car checklist](signals.md#physical-validation-still-required).
