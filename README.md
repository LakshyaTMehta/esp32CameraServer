# esp32CameraServer

ESP-IDF (no Arduino) camera, fixed at VGA (640x480) for realtime pose and gesture detection. Its only endpoint is the MJPEG stream on
`http://<ip>:81/stream`; port 80 has OTA (`/version`, `/update`) for `scripts/deploy.sh` and `/diag`. Every request needs the API key
(`X-Api-Key` header or `?key=`) when `CONFIG_HTTP_API_KEY` is set (in `sdkconfig.defaults.local`); the
home setup gives it only to the camera hub on tc.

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

`stream_fps` and `stream_kbps` are logged every 2s on serial while a stream is open, and `GET /diag`
(port 80, API key) gives them without a serial cable, with the last reset reason, the frame size
camera init ended up at, and free memory. The WiFi link carries ~300-450KB/s, so frame size decides
both rate and delay: SVGA at quality 10 (36KB frames) filled it at ~10 fps with ~170ms of queue;
QVGA (~7KB, the OV2640's fast CIF mode) gives ~45 fps; VGA at quality 20 (~18KB) gives ~22 fps
(19-25; the sensor tops out at ~25 in its SVGA mode), VGA at quality 12 (~26KB) only ~12. The TCP
send buffer is kept small (`app/sdkconfig.defaults`) so a slow link drops frames instead of queueing
old ones. A client that takes nothing for 3s is dropped: the stream server has one task, and a stuck
client once blocked every other one for 13 hours. Resolution is fixed in `app/camera.c` (if it fails
to start, it falls back to QVGA and `/diag` says why).
