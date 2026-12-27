# Bimmer Diesel by CRVGARAGE

**Experimental read-only dashboard for NBT Evo and iDrive 6** · B47 and B57 · English and Romanian · v0.3.0

![Fuel use and four trip intervals on a simulated B57](docs/screens/fuel.png)

Use this independent NBT Manager app while parked. The pictures show simulated measurements. Availability depends on the DDE, gearbox and software in the car. **On a BMW G30 B47 with NBT Evo, the owner reported plausible readings on the new Fuel page in 0.3.0 and on all six original pages in 0.2.1. B57 and full refuel intervals still need in-car verification.** Read the [head-unit risk notice](DISCLAIMER.md) before installation.

## What you can see

| Page | Readings | What the badge checks |
| --- | --- | --- |
| DPF | Soot, ash, differential pressure, exhaust temperature and regeneration history | Reported regeneration state only |
| Injectors | Integral correction for four or six cylinders in physical order | Largest absolute correction at warm idle |
| Engine | RPM, oil, coolant, EGR command, intake and fuel rail pressure | Rail pressure compared with its target |
| Turbo | Relative boost, eight seconds of actual and requested absolute pressure, charge temperature, ambient pressure and modelled turbo speed | Pressure error in hPa |
| Gearbox | ZF 8HP selector, gear, ATF temperature and shaft speeds | Thermal protection reported by the EGS |
| Battery | 12 V voltage, current, temperature, state of charge and available signal sources | Voltage against the selected reference window |
| Fuel | Current use, tank, engine time, flow chart and four intervals with estimated cost | Availability and counter continuity |

## Fuel

Select **Fuel**, then tilt down, turn and press to choose an action, or tap a button. Confirmations default to Cancel. Use BACK to close a panel.

| Interval | How it starts |
| --- | --- |
| Since start | The first counter readings coincide with the first ten seconds of reported engine runtime. Otherwise the label reads **Since first reading**. This row is held in memory. |
| Since refuel | Choose **Refuelled** while parked after adding fuel. The previous valid interval moves to **Fuel details**. |
| Custom trip | Choose **New trip** to start a separate interval at the current counters. |
| Since DPF regen | The DDE reports fuel and distance since the last successful regeneration. |

Fuel flow is shown in L/h, with L/100 km calculated at 5 km/h and above when the measured speed is fresh. Averages require 1 km. A ~ marks the coarser total fuel counter, which requires at least 10 km and 0.5 L for an average. The app can count driving while closed when the stored markers and the current DDE counters agree. A reset or missing signal can make an interval unavailable.

**Price** estimates each interval at the current price per litre. Turn for 0.01 increments, tilt left or right for 0.10, and tilt up or down for RON, EUR, GBP or USD. Press to save. Setting the price to zero hides costs. Each currency is a label without automatic conversion.

![Turbo view in Demo mode](docs/screens/turbo.png)

![Six-cylinder correction display](docs/screens/injectors.png)

![Soot and the current regeneration state](docs/screens/dpf.png)

Open **DPF details** with a tap or tilt down to view the independent OBD trigger and the signal bytes. A trigger can stay at 100% while the status is off or unknown. Neither trigger percentage nor exhaust temperature proves that a cycle is running. The app cannot start a cycle.

![100% trigger and inactive state in a simulation](docs/screens/dpf-details.png)

Turbo speed is a model estimate. A green indicator covers only the named comparison. Adjustable references are app presets, without BMW calibration or diagnostic authority. Verify unexpected readings with ISTA. See [signals and limitations](docs/signals.md).

## Controls

Rotate to change pages. Press the controller or use OPTION to open Settings. Choose the language, engine, DDE profile, gearbox access and Vehicle or Demo. Keep Auto unless you have independently confirmed a matching controller definition. Demo values stay separate from the live session. Each launch in the car starts in Vehicle mode.

Tap the badge before B47/B57 or tilt up to see the criterion. Turn to change an adjustable reference. BACK closes the panel. On Battery, select Sources or tilt down to check individual channels. In Settings, rotate to select a row and press to change its value. BACK on a dashboard exits.

![Gearbox display with Park selected](docs/screens/park.png)

## Pe scurt, în română

![Consum pe un B47 în simulare](docs/screens/consum.png)

În **Consum**, înclină rotița în jos, rotește și confirmă sau atinge direct butonul. Alege **Am alimentat** după fiecare alimentare. **Traseu nou** pornește un interval separat. Ambele cer o citire de 0 km/h. Dacă ai deschis aplicația mai târziu, primul rând arată **De la prima citire**. Vezi media după 1 km sau, pentru contoarele cu pas de 0,5 L marcate cu ~, după minimum 10 km și 0,5 L.

În **Detalii consum** vezi intervalul anterior, sursele datelor și media de la schimbarea filtrului, dacă DDE o oferă. Alege **Preț** ca să estimezi costurile la prețul actual pe litru. Costul este orientativ. Nu se aplică un curs de schimb.

![Intervalul precedent și sursele de consum](docs/screens/fuel-details.png)

În Setări alegi limba, motorul B47 sau B57 și sursa de date. Lasă profilul DDE pe Automat dacă nu ai confirmat varianta exactă în ISTA. Înclină rotița în sus pentru explicația indicatorului din antet. Poți regla reperele pentru injectoare, presiunea în rampă, turbo și tensiunea bateriei. Reperele sunt orientative.

![Explicația reperului pentru corecțiile injectoarelor](docs/screens/repere.png)

În P, R sau N vezi poziția selectorului. În D vezi treapta dacă este confirmată. O liniuță înseamnă că lipsește o citire validă. La Baterie, apasă Surse sau înclină rotița în jos pentru a vedea răspunsurile disponibile. Folosește aplicația cu mașina parcată.

![Sursele bateriei în modul demonstrativ](docs/screens/surse.png)

## Install and review

The official distribution path is [NBTFoundry community apps](https://github.com/NBTFoundry/community-apps#submit-an-application). Only releases approved and signed by the maintainers appear in the phone catalog. This source repository contains no signing keys or pre-signed packages. A development installation and a community installation use different signing identities. Manager refuses a change of signer during an in-place update.

The [package description](release/package.args) declares bridge 1.12 with display and controller input. Touch and lifecycle status are optional. The only diagnostic rights are read access to engine 12 and gearbox 18, both hexadecimal. Optional iDrive properties are `engine.info` for cylinder count, `engine.RPMSpeed` for fresher speed readings and `driving.gear` for a selector fallback. The app does not open a network connection, request a VIN, clear faults, start regeneration or write to a control unit.

**Local data.** Alongside the existing eight-byte preferences file, confirmed fuel actions store a 144-byte record containing up to two counter snapshots, cylinder count, one previous interval, price and currency. No route, coordinates, timestamp or stream of readings is saved. The fuel graph is kept in RAM. To clear saved fuel data, open **Fuel details**, tilt down and confirm **Clear data**. This leaves vehicle counters intact. Demo changes are temporary.

## Build from source

Use GNU Make 4.3 or later, Git, Python 3 and the SDK toolchain. Start in the root of this checkout. For the native package the SDK is the only sibling repository required.

```sh
git clone https://github.com/NBTFoundry/sdk.git ../sdk
git -C ../sdk checkout --detach "$(cat release/sdk.ref)"
git -C ../sdk -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --recursive
make -C ../sdk toolchain
make -j4 native native-check
```

The QNX ARMv7 payload is `build/nbt-bimmer-diesel-native`. Set `NBT_SDK_DIR` if the SDK is elsewhere. The app ships with precomputed Barlow glyphs and an [editable icon](release/ICON-LICENSE.md).

For host tests, install a C++11 compiler. For the offline preview and gallery, use Zig 0.13, Node.js and Python with Pillow. The generated simulator at `preview/Bimmer-Diesel.html` uses the native renderer compiled to WebAssembly. Open it locally. It cannot connect to a car.

```sh
make test
make test-ubsan
make preview check-preview gallery
```

To sign your own development build, follow the [template key guide](https://github.com/NBTFoundry/template#your-own-key). Keep the private key outside this repository. OpenSSL and zstd are needed for package checks.

```sh
git clone https://github.com/NBTFoundry/manager.git ../manager
git -C ../manager checkout --detach "$(cat release/manager.ref)"
make notice-check
make package APP_KEY=/path/to/private.pem PUBLIC_KEY=/path/to/public.pem
```

For subsequent builds signed with the same key, increase `APP_VERSION` and `APP_SEQ`. See [verification](docs/verification.md) and [release notes](release/notes/0.3.0.md).

## Credits

Original code and artwork by **CRVGARAGE**, available under [MPL-2.0](LICENSE). Built on [NBTFoundry/template](https://github.com/NBTFoundry/template/tree/e9cb3a7701e6887f7905c04db12d732916026c4f) and the [NBT SDK](https://github.com/NBTFoundry/sdk). Barlow glyphs use [OFL-1.1](LICENSES/Barlow-OFL.txt). See [full notices](legal/NOTICE.txt). This independent application is unaffiliated with BMW, ZF and NBTFoundry.
