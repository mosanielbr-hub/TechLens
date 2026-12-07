# FIRA-Vision firmware binary history

FIRA-Vision is a community project based on HackyLens. Upstream HackyLens is maintained by aztechell and distributed under the MIT License; this repository preserves its upstream copyright and license notices. The GC0328 sensor driver is separately credited to its upstream authors under Apache License 2.0 (see `firmware/third_party/gc0328/LICENSE`). Other bundled components retain their own notices.

## Binary archive

Each tested or release candidate firmware image belongs in this directory with a matching entry below. Never replace a prior binary; add a new dated filename, SHA-256, build profile, source revision, and hardware test result.

| File | SHA-256 | Notes |
| --- | --- | --- |
| `hackylens-camera-ok-2026-12-07.bin` | `e83728b70b4449c13e27c3f8cba10111bbb51c68419f6da3704dd90819453273` | HackyLens 0.9.0. Reported flashed and working on HUSKYLENS SEN0305; I2C2 sensor bus at 0x21, GC0328 orientation register 0x17 = 0x14; CAMERA preview initialized and captured 32 frames. No CORRIDA mode. |
| `fira-vision-corrida-2026-12-07.bin` | `14ce8bda7fbd279c0ee3f709644b5dc2aabad7ba9130779c0ccdb13cd1a8ab51` | FIRA-Vision build, profile `hackylens-full-gc0328`, includes CORRIDA and internal UserFS model-storage changes. Compiled and locally validated; not flashed or hardware-validated. |

The first image is preserved as a known-working reference. The second is a new, untested-on-device build. Do not infer hardware compatibility from compilation alone.
