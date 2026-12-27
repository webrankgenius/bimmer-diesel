# Version 0.2.1 verification

This is an experimental release by CRVGARAGE for NBT Evo. The following checks were run with the pinned SDK and simulated ECU data. None of these tests establish the signal availability, latency, fitment or accuracy of a particular vehicle.

| Check | Coverage |
| --- | --- |
| `make test` | DDE profiles, injection scales, stale data, read-only plans, preference migration, four and six cylinders, 140 display states and all 256 one-byte selector, lock and thermal-mode values |
| DPF status independence | Four simulated minutes with a 100% trigger and inactive regeneration, 2,048 trigger and flag pairs across UDS and OBD, withheld status, reserved bits, stale replies and detail navigation |
| `make test-ubsan` | Host suite with undefined-behavior and bounds checks enabled |
| `tests/bridge.cpp` | Local SDK peer for the real reader, grouped pressure and RPM samples, fallback to single reads, rejected IBS channels and alternate D83 channels, P with internal gear 1, cancellation and old packets |
| `tests/launch.py` | SDK lifecycle and heartbeat with an offscreen display, controller events, count assistance, saved settings and termination |
| `make preview check-preview gallery` | 28 native and WebAssembly screen comparisons at 1280 × 480, offline mode, reference adjustment, Park and simulated deviations |
| `make native-check` | QNX ARMv7 ELF, kdMain, SDK import stubs, dynamic libraries and absence of static initializers in application objects |
| Local development package | Manager 0.40.3 package verifier plus independent RSA signature, payload, icon, name and permission checks |

The development package uses a local signing key. An NBTFoundry release requires a separate upstream review, build and signing decision. No key is part of the public source tree.

No licensed car sysroot or QNX virtual machine was available. A new physical vehicle check is still needed for the DDE, ZF selector, battery readings, timing and iDrive controls. See [the in-car checklist](signals.md#physical-validation-still-required).
