#pragma once

// The contract between main/ and an app. Swap app/ to build a different device.

// Bring up the app's hardware. Called before WiFi.
void app_init(void);

// Start the app's network services. Called once WiFi has an IP.
// Expected to register ota_http on its web server so the device stays updatable,
// passing a prepare hook that stops anything using PSRAM/flash from interrupts.
void app_start(void);
