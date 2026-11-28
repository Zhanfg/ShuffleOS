# Shuffle 4G hardware evidence

Public documentation identifies N12, S5L8443, ARMv7/Cortex-A5, 2 GB flash, USB VID 05ac and PIDs 1303 (normal) / 1233 (DFU). Clock, RAM size, physical addresses, audio peripheral registers and exact hardware revision remain unverified. Do not infer firmware family from USB bcdDevice.

Firmware update families: 134, 135, 136. The public catalog in tools/firmware.py tracks one late original firmware for each family and the recovery archive. These are reference packages, not proof of device compatibility or successful restoration. The published SHA-1 is an integrity comparison, not independent authentication; SHA-256 is calculated for reproducibility.

Sources:
- https://theapplewiki.com/wiki/IPod_shuffle_(4th_generation)
- https://theapplewiki.com/wiki/S5L8443
- https://theapplewiki.com/wiki/Firmware/iPod#iPod_shuffle_(4th_generation)
- https://theapplewiki.com/wiki/Recovery_Firmware
- https://github.com/NyanSatan/S5Late-8723/tree/45e4d120a85ff26c19fdedbfce136b06bdca5fad (research reference only; no explicit license)

## Read-only inventory
On the computer physically connected to the device, Linux: python3 tools/usb_inventory.py. No serial number collection, no endpoint writes, no DFU transition. On Windows use Device Manager hardware IDs; on macOS use System Information USB and redact serial numbers before sharing. To determine actual firmware family, obtain a trusted device update-family report; the current tool intentionally does not guess.

Inspect an existing original archive: python3 tools/firmware.py 134 --file /path/to/archive. Or obtain original package via --download-to /tmp/shuffle-reference. Do not redistribute firmware; cloud artifacts are JSON inventory only.

## M1 gate
A compatible original archive, independent recovery procedure, device music backup, hardware revision, and explicit physical test evidence are required before any device modifications. No proven restoration path yet. No custom image or flashing command is released by this project.
