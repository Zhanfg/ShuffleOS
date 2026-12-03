# S5L8443 Bare-Metal RAM Telemetry Probe (RAM-Only, Non-Persistent)

> **CRITICAL SAFETY NOTICE:**
> This probe is for **volatile SRAM execution ONLY** (via tethered `pwnDFU` `call` or `boot` once DFU recovery is independently verified and explicitly authorized).
> **DO NOT** wrap, sign, or flash any output artifact from this directory onto iPod NAND flash.

## Purpose
Before writing any clocks, GPIO/LED, USB-OTG, DAC, or NAND drivers for `ShuffleOS`, the project gate (`docs/DEVICE_GATE.md` and `docs/RUST_MIGRATION.md`) requires confirming the real silicon CPU architecture and CP15 identity (`MIDR`), cache geometry (`CTR`), and control register state (`SCTLR`, `CPSR`, `SP`) without guessing unverified MMIO register addresses.

- `docs/RUST_MIGRATION.md` provisionally targets `armv7a-none-eabi` / `cortex-a5`.
- Upstream `S5Late-8723` compiles its S5L8443 DFU payload with `-march=armv6`.
- This probe compiles cleanly with `-march=armv6 -marm -mfloat-abi=soft` (ARMv6 instructions execute safely on both ARMv6/ARM11 and ARMv7-A/Cortex-A5 CPUs) and performs **zero peripheral MMIO accesses**.

## Variants Built in CI
1. **`ram_probe_call.bin`** (callable function entry at `0x22000000`):
   - Preserves callee-saved registers (`r4`–`r11`, `lr`), zeroes `.bss`, runs `probe_main()`, writes a `SHOS` telemetry record at `0x22000400`, executes a CP15 Data Synchronization Barrier (`mcr p15, 0, r0, c7, c10, 4`), and returns `MIDR` in `r0` via `bx lr`.
   - Observable over USB immediately when invoked via a `pwnDFU` `call` primitive (no guessed USB or LED MMIO addresses required), and the full telemetry block can be read back from `0x22000400` (`48` bytes).
2. **`ram_probe_boot.bin`** (standalone jump entry at `0x22000000`):
   - Sets `SP` to `0x22001000` at the top of the 4 KiB SRAM window. The telemetry record at `0x22000400` bounds usable stack depth to about 3 KiB.
   - Zeroes `.bss`, populates the telemetry record, masks IRQ and FIQ, and parks in a low-power `WFI` loop (`mcr p15, 0, r1, c7, c0, 4`) for `dump` inspection. Masking and the `WFI` park apply to the privileged path; on the User-mode gate path (below) the variant spins instead.
   - If the loader left a watchdog running, the park loop cannot service it and the device may reset and re-enumerate. This limitation remains unverified on hardware.

The probe checks CPSR before any CP15 access. If the entry is in User mode, `r0 == 0` signals that the privilege gate tripped, since a real `MIDR` is never zero. The call variant returns to the caller, and the boot variant spins without executing CP15 instructions. Neither variant writes telemetry on this path.

## Telemetry Record Layout (`0x22000400`, 48 bytes, little-endian)
| Offset | Field | Description |
|---|---|---|
| `0x00` | `magic` | `0x53484F53` (`"SHOS"`) |
| `0x04` | `version` | `1` |
| `0x08` | `size_bytes` | `48` |
| `0x0C` | `entry_addr` | `0x22000000` |
| `0x10` | `midr` | CP15 Main ID Register (`c0, c0, 0`) |
| `0x14` | `ctr` | CP15 Cache Type Register (`c0, c0, 1`) |
| `0x18` | `sctlr` | CP15 System Control Register (`c1, c0, 0`) |
| `0x1C` | `cpsr` | Current Program Status Register |
| `0x20` | `sp` | Observed stack pointer inside `probe_main()` |
| `0x24` | `mode_flag` | `1` = `call`, `2` = `boot` |
| `0x28` | `build_tag` | `0x38343433` (`"8443"`) |
| `0x2C` | `xor_checksum` | XOR of words `0x00..0x28` |
