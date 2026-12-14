# uRADMonitor KIT2

Open-source DIY radiation dosimeter and Geiger counter kit.

KIT2 is the successor to KIT1: a portable, WiFi-connected Geiger counter built
around the ESP8266 (Wemos D1 mini), the **uRADMonitor digital Geiger Module** (a
digitally regulated high-voltage inverter with an integrated pulse counter) and an
SBM-20 Geiger-Müller tube, with an OLED display and Li-ion battery power. It is
intended as an educational, hackable, fully open platform.

> **uRADMonitor®** is a registered European Union trademark
> ([EUIPO](https://www.euipo.europa.eu/en)) owned by **Magnasci SRL**.
> See [`TRADEMARK.md`](TRADEMARK.md). The open-source licences below cover
> copyright only, not the trademark.

## Repository layout

| Folder | Contents |
|---|---|
| `code/` | Arduino firmware for the ESP8266 (pulse counting, HV regulation, OLED, WiFi) |
| `pcb/` | Electrical schematic and Gerber manufacturing files |
| `enclosure/` | 3D enclosure design files |

## Licensing

This repository contains three different kinds of work, each under the licence that
fits it. The repository's primary GitHub licence is **GPL-3.0** (it applies to the
firmware); the hardware and documentation are licensed separately, as declared
below and with per-file `SPDX-License-Identifier` headers.

| Part | Folder | Licence | SPDX identifier |
|---|---|---|---|
| Firmware (source code) | `code/` | GNU GPL v3 or later | `GPL-3.0-or-later` |
| Schematic + Gerbers | `pcb/` | CERN-OHL-S v2 (strongly reciprocal) | `CERN-OHL-S-2.0` |
| Enclosure (3D design) | `enclosure/` | CERN-OHL-S v2 (strongly reciprocal) | `CERN-OHL-S-2.0` |
| Documentation | `README`, guides | Creative Commons BY-SA 4.0 | `CC-BY-SA-4.0` |

Full licence texts:

- [`LICENSE`](LICENSE) — GNU GPL v3 (the repository's primary licence)
- [`LICENSES/CERN-OHL-S-2.0.txt`](LICENSES/CERN-OHL-S-2.0.txt)
- [`LICENSES/CC-BY-SA-4.0.txt`](LICENSES/CC-BY-SA-4.0.txt)

All three licences are **reciprocal (copyleft)**: if you distribute a modified
version, or manufacture and sell a product based on these files, you must release
your corresponding source and design files under the same licence. This keeps the
design open and prevents it from being absorbed into a closed, proprietary product.

### How to mark your files

Add an SPDX header to each file so the licensing is unambiguous and machine-readable:

```c
// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Magnasci SRL <https://www.uradmonitor.com>
// uRADMonitor® is a registered trademark of Magnasci SRL
```

Use `CERN-OHL-S-2.0` in the headers of the files under `pcb/` and `enclosure/`, and
`CC-BY-SA-4.0` in documentation files.

## Hardware overview

- **Microcontroller:** Wemos D1 mini (ESP8266), WiFi
- **Radiation sensor:** SBM-20 Geiger-Müller tube + uRADMonitor digital Geiger Module (UART)
- **Display:** SSD1306 OLED (I²C)
- **Environment:** BME280 (temperature, humidity, pressure, I²C)
- **Power:** Li-ion battery, TP4056 charger (+ DW01 protection), RT9193 3.3 V regulator

## Credits

Designed by Radu Motișan. © 2015–2026 Magnasci SRL / Radu Motișan.
Project home: https://www.uradmonitor.com

Contributions are welcome under the licences above. By submitting a contribution you
agree that it is licensed under the same terms as the part of the repository it
applies to.
