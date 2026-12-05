# esp32CameraServer

ESP-IDF (no Arduino) camera web server. UI on `http://<ip>/`, MJPEG stream on `http://<ip>:81/stream`.

## Layout (reusable for any ESP32 project)

| Dir | What goes there | Changes per |
|---|---|---|
| `main/` | Generic entry: NVS, `app_init()`, WiFi, `app_start()`, mark OTA valid | never |
| `app/` | This device's logic (+ optional `sdkconfig.defaults` for app tuning). Public API is `app/include/app.h` | project |
| `boards/<name>/` | `sdkconfig.defaults` (chip, flash, PSRAM) + `board/include/board.h` (pins) | board |
| `components/` | Shared: `wifi_sta`, `http_util`, `ota_http` | never |
| `scripts/deploy.sh` | Build + OTA flash over WiFi | never |

New project: copy this folder, replace `app/` (keep the `app_init`/`app_start` contract and call
`ota_http_register()` on your web server), add a board under `boards/`, rename `project()` in `CMakeLists.txt`.

## Use

```sh
nix develop                          # ESP-IDF shell
idf.py build                         # default board: ai_thinker_cam
idf.py -B build-s3 -DBOARD=<name> build   # another board, separate build dir
idf.py -p /dev/ttyUSB0 flash monitor # first flash must be over USB
scripts/deploy.sh <ip>               # after that, update over WiFi
```

WiFi credentials: `sdkconfig.defaults.local` (untracked) or `idf.py menuconfig` -> WiFi station.

Config layers, later wins: `sdkconfig.defaults` -> `boards/<BOARD>/sdkconfig.defaults` -> `app/sdkconfig.defaults` -> `sdkconfig.defaults.local`.

## Streaming performance

`/status` includes `stream_fps` and `stream_kbps` while a stream is open (also logged every 2s on serial,
with free internal heap). Biggest levers at runtime: JPEG `quality` (higher number = smaller frames = more fps over WiFi)
and signal strength. The OV2640 sensor itself tops out around 12 fps at UXGA with a 20MHz XCLK.
