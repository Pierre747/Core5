# esp_driver_ppa (ESP-IDF 5.5.6, patched for CORE5)

A copy of ESP-IDF 5.5.6's `components/esp_driver_ppa` (Apache-2.0, Espressif
Systems), used instead of ESP-IDF's own because a project component with the
same name takes precedence.

One change, in `src/ppa_srm.c`: the workaround for the SRM hardware bug
DIG-734 measures the last block on the **turned** block for 90° and 270°
rotations, as ESP-IDF's master branch does. ESP-IDF 5.5.6 measured the
unturned block, so some turned transfers never raised their end interrupt:
the "transfer lost: no end after 100 ms (PPA, …)" lines of the Tab5 logs
up to 0.9.25. Every first loss in those logs had the shape this fixes.

Remove this folder once CORE5 builds with an ESP-IDF release that contains
the fix (check `ppa_srm.c` for `PPA_SRM_ROTATION_ANGLE_90` in the DIG-734
block).
