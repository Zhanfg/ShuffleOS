# S5L8443 Real-Device Bring-Up Research (iPod shuffle 4G / A1373)

This document records read-only physical hardware evidence, verified official firmware matching, clean-room analysis of `Zhanfg/S5Late-8723`, verified vs. unverified memory/CPU/register facts, and the safety-gated path toward reversible RAM execution on the iPod shuffle (4th generation, A1373, 2 GB).

> **Safety Status:** Read-only device probing and official IPSW archival completed. **No Bootloader modification, DFU flashing, or NAND write has been performed.**

---

## 1. Physical Device Identification & SCSI VPD Evidence

Captured on Windows via read-only [`tools/win_device_report.py`](../tools/win_device_report.py) (`--scsi-vpd`) and saved sanitized in [`docs/evidence/s5l8443_device_report.json`](evidence/s5l8443_device_report.json) (all serial numbers, PnP instance suffixes, FireWireGUIDs, and volume serials redacted).

| Property | Observed Value | Evidence Source |
|---|---|---|
| USB VID / PID | `05ac` / `1303` (`mode: normal`) | Windows PnP (`VID_05AC&PID_1303`) |
| SCSI Standard INQUIRY | Vendor `Apple`, Product `iPod`, Revision `2.70` | SCSI `INQUIRY` (`0x12`, `EVPD=0`) |
| Disk Geometry | `2,018,496,512` bytes, `4096` B logical & physical sectors (`492,797` sectors) | Windows `Get-Disk` |
| Current Storage Layout | Superfloppy FAT16 at `Offset=0`, `32,768` B clusters | Windows `Get-Partition` / `Get-Volume` |
| VPD Page `0x00` | Unsupported (`CHECK CONDITION`, `SK=0x5 / ASC=0x24 / ASCQ=0x00`) | SCSI `INQUIRY` (`EVPD=1, Page=0x00`) |
| Apple VPD Page `0xC0` | Supported XML pages `0xC2`–`0xD0` (15 chunks) | SCSI `INQUIRY` (`EVPD=1, Page=0xC0`) |
| **UpdaterFamilyID** | **`134`** (`FamilyID: 133`, `BuildID: "1.0.1"`, `MinBuildID: "1.0.1"`) | Reassembled `SysInfoExtended` XML |
| Native Format Metadata | `FormatType: "PBR"`, `VolumeFormat: "FAT32"`, `FWPartSize: 4096`, `ReservedMB: 50`, `UpdateMethod: 3` | Reassembled `SysInfoExtended` XML |
| ShadowDB & Speakable | `ShadowDB: true`, `ShadowDBVersion: 2`, `Speakable: PCM @ 22050 Hz` | Reassembled `SysInfoExtended` XML |
| Hardware Audio Profile | MP3 (`<=48kHz`, `<=320kbps`), WAV/AIFF (`<=48kHz`, `16-bit`), AAC-LC, ALAC (`<=48kHz`, `16-bit` untruncated) | `SysInfoExtended` `AudioCodecs` |

**Key lesson for M0/M1 tooling:**
1. The device is **UpdaterFamilyID `134` (`1.0.1`)**, confirming `docs/DEVICE_GATE.md`'s rule never to guess `134` vs `135` vs `136` from USB descriptors.
2. On iPod shuffle 4G, SCSI VPD `0x00` returns `Illegal Request` (`0x24/0x00`), so host tools must query Apple VPD page `0xC0` directly to recover `SysInfoExtended`.
3. Note that `SysInfoExtended` explicitly reports `FormatType: "PBR"` (Partition Boot Record / Superfloppy, no MBR) and `VolumeFormat: "FAT32"` — critical context if a user-formatted Superfloppy FAT16 layout still triggers VoiceOver sync prompts on stock `1.0.1`.

---

## 2. Official Firmware & Recovery Package Verification

Using the hardware-confirmed family `134`, `tools/firmware.py` downloaded and verified two official packages locally (outside Git):

1. **Matched Firmware (`134`)**: `iPod_134.1.0.1.ipsw` (`1,811,475` bytes)
   - SHA-1: `099f85ee4cbddc5a06355a875eeddb3a4cfa7e91`
   - SHA-256: `99e7cb085185f947d8120a5c281cee601383b7a44dd30b22dd7890a5a360da9e`
   - Members: `Bootloader.rb3` (`133,459` B, IMG1 `8443` v`2.0` format `3`), `Firmware.MSE` (`2,916,352` B, 12 `DNAN` records: `disk`, `osos`, `aacl`, `acel`, `alac`, `mp3d`, `bn00`, `en00`, `ev00`, `ev01`, `audi`, `uiss`), `manifest.plist` (`UpdaterFamilyID=134`, `BuildID=16875520`).
   - Full inventory: [`docs/evidence/s5l8443_firmware_134_inventory.json`](evidence/s5l8443_firmware_134_inventory.json).
2. **Recovery Archive (`recovery`)**: `x12330000_Recovery.ipsw` (`145,481` bytes)
   - SHA-1: `5f75b2acd9b8cc2456cb35b703d77be4be4ba28b`
   - SHA-256: `a2ce56756f7040b66e3e7e9255a41b18f2712c22630b535439c5f226133d3620`
   - Contains `Firmware/dfu/WTF.x1233.RELEASE.dfu` (`146,579` B, IMG1 `8443` v`2.0` format `3`) and `Restore.plist` (`ProductBuildVersion: 1.0.3.128.2`).
   - Full inventory: [`docs/evidence/s5l8443_recovery_inventory.json`](evidence/s5l8443_recovery_inventory.json).

**Recovery Gap Assessment (per `docs/DEVICE_GATE.md`):**
Having verified `.ipsw` archives on disk does **not** yet prove live restoration capability on this Windows host. Classic Win32 iTunes (or an independently tested open-source DFU -> WTF -> SCSI restore pipeline) has not yet been exercised against this unit, because triggering DFU requires a destructive Bootloader step (see Section 3).

---

## 3. Analysis of `Zhanfg/S5Late-8723` for Shuffle 4G (`S5L8443`)

Read-only inspection of `Zhanfg/S5Late-8723` (no explicit license; **zero source code copied into ShuffleOS**) establishes:

1. **S5L8443 Target Parameters Recorded in Reference Repo**:
   - USB DFU VID/PID: `0x05ac:0x1233` (`s5l8443` platform entry).
   - Overflow / `BootRomState` forge mechanism: sends `0x24C0` bytes via `DFU_DNLOAD` followed by `s4g_fake_state.bin` (`1,600` bytes), overwriting the BootROM's SRAM DFU state structure and installing an `DFU_UPLOAD` hook plus `S5L8443 pwnDFU` USB string descriptor (`usb_reset_core` -> `usb_start`).
   - Once in `pwnDFU`, `S5Late` exposes non-persistent, reversible primitives:
     - `dump <file> <addr> <len>`: reads `0x40` bytes per `DFU_UPLOAD` call (for dumping BootROM and SRAM).
     - `image1` / `aes`: invokes BootROM's hardware AES engine (`GID` / `UID` key) to decrypt `Bootloader.rb3` / `WTF.x1233.RELEASE.dfu` / `osos` locally for offline static analysis.
     - `call <addr> [args...]`: calls an ARM function pointer in SRAM and returns its 32-bit `r0` result over `DFU_UPLOAD`.
     - `boot <file>`: downloads an unencrypted flat binary to `SRAM_BASE` (`0x22000000`), calls `usb_shutdown()`, and jumps to `0x22000000`.
2. **Primary Safety Blocker — Entering DFU on Shuffle 4G**:
   - Unlike iPod nano 6G/7G, **iPod shuffle 4G has no hardware button combination to enter DFU mode**.
   - As documented in `S5Late-8723/README.md`, entering DFU on Shuffle 4G requires flashing a deliberately corrupted `Bootloader.rb3` inside a modified `.ipsw` via iTunes/Finder (forcing BootROM fallback to `05ac:1233`).
   - **Under ShuffleOS safety gates (`docs/DEVICE_GATE.md` & `docs/ROADMAP.md` M1), this step is BLOCKED until:**
     1. An independent, verified `iPod_134.1.0.1.ipsw` restore path (e.g., classic Win32 iTunes or verified DFU->WTF->SCSI tool) is tested and ready on the host; and
     2. The user gives explicit separate confirmation to modify Bootloader / force DFU.
3. **Windows DFU Host Notes (for future authorized testing)**:
   - On Windows, `pyusb`/`libusb` requires binding `05ac:1233` to `WinUSB` (e.g., via Zadig) while preventing Apple mobile/iTunes helper services from automatically uploading `WTF.x1233.RELEASE.dfu` before the exploit runs.

---

## 4. Memory Map, Boot Addresses, CPU Architecture & Register Provenance

Every address below is categorized strictly by observed evidence. **No unverified register or NAND partition addresses are assumed.**

### 4.1 Observed Addresses & Firmware Layout

| Address / Range | Classification | Provenance / Meaning |
|---|---|---|
| `0x20000000` (BootROM region) | Observed in `S5Late-8723` `s5l8443` config & `s4g_fake_state.bin` | Immutable BootROM (`0x20001BC4`, `0x20001C3C`, `0x200031B8`, `0x200031C8`, `0x200031F4`, `0x20003404`, `0x20008BBC`, `0x2000946C` referenced as BootROM routines; exact BootROM length must be confirmed on real silicon dump). |
| `0x22000000` | Observed in `S5Late-8723` (`SRAM_BASE` / jump target) | SRAM base / 2nd-stage DFU image execution address (`boot` jumps here). Total SRAM size is **unverified**. |
| `0x22028000` – `0x2202FFFF` | Observed in `S5Late-8723` `s5l8443/config.S` & `Makefile` | Upper SRAM window used by BootROM DFU structures (`BASE=0x22028000`, `OLD_STATE=0x2202B63C`, `DFU_BUF=0x2202DB00`, `SHELLCODE_BASE=0x2202E9C0`, `STATE_PTR=0x2202FFF8`). Implies SRAM is at least `192 KiB` (`0x30000`), but **must not** be overwritten indiscriminately while BootROM DFU hook is live. |
| `0xA205A000` (`osos`), `0xA205F000` (`disk`) | Observed in `iPod_134.1.0.1.ipsw` `Firmware.MSE` raw header | MSE `raw_values[3]` fields (`0x2205A000 \| 0x80000000`, `0x2205F000 \| 0x80000000`) indicating SRAM load targets for retail OS & disk mode (`1.0.1`). |

### 4.2 CPU Architecture Discrepancy (`RUST_MIGRATION.md` vs. `S5Late-8723`)

- `docs/HARDWARE.md` and `docs/RUST_MIGRATION.md` provisionally target **`armv7a-none-eabi` / `cortex-a5`**.
- `S5Late-8723/shellcode/Makefile` compiles S5L8443 payloads with **`-march=armv6`** (`arm-none-eabi-gcc`) and uses ARMv6 CP15 cache maintenance (`mcr p15, 0, r0, c7, c5, 0`).
- **Resolution:** Until real silicon `MIDR` (`c0, c0, 0`) is read via RAM probe (e.g., `0x41...B76...` = ARM1176/ARMv6 vs. `0x41...C05...` = Cortex-A5/ARMv7-A), **all S5L8443 bring-up code MUST compile for `-march=armv6` (`arm-none-eabi`)**, because ARMv6 user/system instructions execute safely on both ARMv6 and ARMv7-A cores without Undefined Instruction aborts from ARMv7-only encodings (such as `movw`/`movt`/`wfi`/`dsb`).
- **Resolved 2026-12-05:** The M1 device session read the silicon MIDR via the RAM probe: `0x410fc050` — **Cortex-A5 / ARMv7-A** (CTR `0x80038003`, SCTLR `0x00c51878`). The provisional `armv7a-none-eabi` / `cortex-a5` targeting in `HARDWARE.md` / `RUST_MIGRATION.md` was correct. The probe stays on the ARMv6 instruction subset by design; relaxing the `-march=armv6` bring-up constraint is now a deliberate decision, not a silent default. [Session evidence](evidence/s5l8443_m1_session_2026-12-05.json)

### 4.3 Unverified Hardware Domains (Do Not Guess)

The following remain **completely unverified** until `pwnDFU` dumps the S5L8443 BootROM and decrypts `Bootloader.rb3` / `osos` using the chip's GID key:
- Exact total SRAM and SDRAM/LPDDR capacity (if any external DRAM exists)
- Exact CPU core revision (`MIDR`, `CTR`)
- Clock tree / PLL registers & Watchdog timer control
- GPIO pinmux / LED indicator registers (amber/green LED) & button/switch inputs
- PMU I2C bus address and power rails
- Audio codec / DAC I2S & DMA base addresses
- USB OTG PHY & controller base addresses
- Raw NAND controller registers & Apple FTL / MSE partition geometry

---

## 5. Clean-Room Minimal Bare-Metal RAM Probe

[`bringup/s5l8443_ram_probe/`](../bringup/s5l8443_ram_probe/README.md) implements a minimal, clean-room MIT-licensed ARMv6 probe linked at `0x22000000` (`< 1 KiB`) with **zero peripheral MMIO accesses**:
- Reads CP15 `MIDR`, `CTR`, `SCTLR`, `CPSR`, and `SP`
- Writes a checksummed 48-byte `SHOS` telemetry record at `0x22000400`
- Returns `MIDR` in `r0` (`ram_probe_call.bin`) for immediate USB return via `pwnDFU` `call`, or parks safely in ARMv6 CP15 wait-for-interrupt (`ram_probe_boot.bin`) for `dump` readback
- Built and statically verified strictly via GitHub Actions ([`.github/workflows/s5l8443-bringup.yml`](../.github/workflows/s5l8443-bringup.yml)).
