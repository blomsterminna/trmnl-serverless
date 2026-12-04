# trmnl-serverless

![trmnl-serverless on a TRMNL 7.5" display](docs/dashboard-photo.jpg)
*Photo of the device. AI-edited: personal names and birthday reminders masked.*

A standalone ESP32-S3 firmware for TRMNL-style e-ink displays that shows family calendars (Wilma schedules and private iCal links), the weather and birthdays on one screen, with no server in between. The device wakes up, joins Wi-Fi, fetches the calendars and the weather itself, draws the screen, and goes back to deep sleep. Everything it needs (Wi-Fi, calendar links, location) is stored only in the device's own flash. The on-screen text is Swedish, the weather comes from the Finnish Meteorological Institute (FMI) open data, and name days are Finnish and Swedish, so the defaults suit Finland.

## Hardware and toolchain

- Seeed Studio TRMNL 7.5" (OG) DIY kit: XIAO ESP32-S3 Plus and a 7.5" monochrome e-paper display (800 x 480, UC8179 controller).
- A USB-C data cable and a 2.4 GHz Wi-Fi network (the ESP32-S3 does not support 5 GHz).
- [PlatformIO](https://platformio.org/) with the Arduino framework (`platformio/espressif32` 7.1.3). The display driver library, Seeed_GFX, is fetched at build time at a pinned commit.
- PlatformIO environments: `trmnl_diy` (the device) and `native` (host-side unit tests).

## Quick start

1. Clone and install PlatformIO (a virtual environment keeps it separate):

   ```sh
   git clone https://github.com/blomsterminna/trmnl-serverless.git
   cd trmnl-serverless
   python3 -m venv .venv && . .venv/bin/activate
   pip install platformio==6.2.0          # or the hash-locked set: see tools/pio-requirements.lock.txt
   ```

2. Copy the examples and edit your copies (they are git-ignored; keep real values out of the repository):

   ```sh
   mkdir -p ~/trmnl-private && chmod 700 ~/trmnl-private
   cp examples/people.example ~/trmnl-private/people.txt && chmod 600 ~/trmnl-private/people.txt
   cp examples/provisioning.example ~/trmnl-private/provisioning.txt && chmod 600 ~/trmnl-private/provisioning.txt
   ```

   `provisioning.txt` is your own scratch list of the values; the device is configured over serial in step 4.

3. Build and flash (connect the board with USB; hold BOOT while plugging in if it does not show up):

   ```sh
   pio run -e trmnl_diy -t upload
   pio device monitor -b 115200          # optional: watch the serial output
   ```

4. Provision the device over USB serial. The firmware opens a provisioning window after every boot (5 seconds; 120 seconds on first boot when no Wi-Fi name is stored, or when D1 is held at boot) and prints `prov: window open` once per second. Send the values while it is open.

   **macOS (Keychain helper).** `tools/provision.sh` reads each value from the Keychain (account `trmnl`, service `trmnl-<key>`) so nothing is written to a file or shown on a command line. Add the values once; `security` prompts for each one:

   ```sh
   for k in wifi_ssid wifi_pass lat lon wilma1_url wilma1_name family_url; do
     security add-generic-password -U -a trmnl -s "trmnl-$k" -w
   done
   ```

   Add the other keys from the table below the same way when you use them. Then, with the board connected:

   ```sh
   ls /dev/cu.usbmodem*
   tools/provision.sh /dev/cu.usbmodemXXXX ~/trmnl-private/people.txt
   ```

   The script waits for the window (press RESET on the board if nothing happens), erases the stored configuration, sends every key, and prints `OK`, `SKIP` or `MISSING` per key and `PROVISION_END DONE` at the end. It never prints values. `tools/provision.sh --selftest` checks the helper without touching the Keychain or a port.

   **Linux, Windows and manual use.** Open the serial port at 115200 baud with any terminal program (for example `pio device monitor -b 115200`) and, while the window is open, send these lines one at a time, waiting for the reply after each:

   ```text
   ERASE_ALL                    -> OK     (clears the old configuration; only the first time)
   PROVISION_BEGIN              -> READY
   wifi_ssid=MyHomeWifi         -> OK     (one key=value line per key, see the table)
   lat=60.4515                  -> OK
   ...
   PROVISION_END                -> DONE
   ```

   Replies are `OK`, `READY`, `DONE` or an `ERR_*` code. Send the `people` key last, as one line `people=entry|entry|...` (entries from `examples/people.example` joined with `|`). The USB receive buffer is small: if you paste a long line, send it in pieces of at most 64 characters.

5. First boot: the device syncs the clock (NTP), reads the calendars and the forecast, draws the screen, waits 60 seconds so you can re-flash over USB, and then goes to deep sleep. It wakes on a timer, or when you press a key for a manual refresh. If something fails it retries up to three times and leaves the previous screen in place. The serial line `status:` shows what went wrong (see Troubleshooting).

## Configuration

Values are stored in the device's NVS flash. Text values must be UTF-8 limited to Latin-1 characters.

| Key | Purpose | Example | Required |
|---|---|---|---|
| `wifi_ssid` | Wi-Fi network name (2.4 GHz), max 32 bytes | `MyHomeWifi` | yes |
| `wifi_pass` | Wi-Fi password, max 63 bytes; leave out for an open network | `change-me-wifi-password` | no (yes for a secured network) |
| `lat` | Latitude for the forecast, -90 to 90 | `60.4515` | yes |
| `lon` | Longitude for the forecast, -180 to 180 | `22.2670` | yes |
| `wilma1_url` | Wilma schedule iCal link, first child (**secret**), max 255 bytes | `https://example.invalid/wilma/child-one.ics` | no |
| `wilma1_name` | Display name of the first child, max 32 bytes | `Alex` | no |
| `wilma2_url` | Wilma schedule iCal link, second child (**secret**), max 255 bytes | `https://example.invalid/wilma/child-two.ics` | no |
| `wilma2_name` | Display name of the second child, max 32 bytes | `Sam` | no |
| `family_url` | Private iCal link of the shared family calendar (**secret**), max 255 bytes | `https://example.invalid/family/private-calendar.ics` | no |
| `pet_text` | Free text, max 120 bytes. Accepted and stored, but not shown by the current layout (reserved) | `Bud goes out after school` | no |
| `child3_name` | Display name of a third child fed only by the family calendar, max 32 bytes | `Robin` | no |
| `people` | Birthdays, anniversaries and name days, max 1500 characters (format in `examples/people.example`) | `0614;Alex;1990;0211;0211` | no |

`examples/provisioning.example` lists the same keys with a one-line explanation each. The calendar links are optional. The pet name in the Swedish pet-walk suggestion is compiled in (see `src/app/app_school.cpp`); change it there if you want another name.

## Privacy

Calendar links (Wilma and private iCal), Wi-Fi details and your coordinates are secrets. Anyone holding a calendar link can read that calendar. Never commit them, never paste them into issues or logs, and keep the real files outside the repository (the `.gitignore` excludes `secrets*`, local provisioning and people files). They live only in the device's NVS flash; the firmware does not print them or names over serial. Birthdays and children's names are personal data too. If a link ever leaks, regenerate it at its source.

## Running the tests

The unit tests run on your computer, not on the device:

```sh
pio test -e native
```

They need no hardware and no network once PlatformIO has downloaded the `native` platform and Unity (the first run fetches them).

## Troubleshooting

- **No `prov: window open`, or the script times out.** The window is short. Press RESET on the board while the script is waiting, or hold D1 while resetting for the long 120-second window. Check the port name (`ls /dev/cu.usbmodem*` on macOS) and that the cable carries data.
- **`ERR_CHARSET`, `ERR_LEN` or `ERR_FORMAT` for a key.** Text values may only contain Latin-1 characters; check the length limits in the table; `lat` and `lon` must be plain decimals such as `60.4515`.
- **The screen did not change.** Watch the serial output. `status: 1` means not configured, `2` no Wi-Fi, `3` no clock (NTP), `4` no weather data. A failed retry keeps the old screen; the device tries again at the next wake-up.
- **Wi-Fi never connects.** Use a 2.4 GHz network and re-provision with the correct name and password (they are case-sensitive).
- **The first build is slow or fails offline.** PlatformIO downloads the platform and Seeed_GFX on the first build; later builds work offline.

## Licence and security

Apache License 2.0, see [LICENSE](LICENSE). Third-party components and their licences are listed in [NOTICE](NOTICE). Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).
