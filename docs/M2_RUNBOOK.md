# M2 S5L8443 hardware validation

Measure SRAM first, then analyze the captured BootROM sample before touching peripheral registers. M1 identified the iPod shuffle 4G (A1373, updater family `134`) as Cortex-A5 / ARMv7-A (`MIDR = 0x410fc050`), demonstrated reversible RAM execution, and restored stock `1.0.1` end to end. [Roadmap](ROADMAP.md) · [M1 session evidence](evidence/s5l8443_m1_session_2026-12-05.json)

## Prerequisites and safety gates

1. Confirm the target and updater family using a trusted updater report or captured `SysInfoExtended`. Keep the music backup and matching, unmodified stock and recovery packages available. Verify the package hashes and confirm that the end-to-end stock restore path is still proven and available on the session host. M1 used a Windows host with the DFU-to-WTF-to-SCSI path. Keep the tested tool versions, driver and service settings, and return-to-stock procedure at hand. [M1 runbook](M1_RUNBOOK.md#prerequisites-and-safety-gates) · [Device acceptance gates](DEVICE_GATE.md)
2. Use an already established post-pwnDFU session with stable USB ownership. Confirm the intended unit and keep Apple helpers from claiming DFU. Any forced DFU or Bootloader modification requires separate, explicit authorization outside M2. M1 authorization covered that session only. Stop if entry would require a persistent write as part of M2.
3. Keep M2 RAM-only. No NAND access, persistent writes, firmware flashing, or restore commands as measurement steps. A stock restore is a separate recovery action under the tested recovery plan. Keep raw captures, proprietary bytes, and device identifiers out of Git.

## A. Map SRAM through DFU

Use address-based upload and in-place download/readback on the validated session transport. This step requires no probe code execution or MMIO. Confirm that downloads leave the DFU channel active. The `boot` primitive shuts down USB and transfers control, so it is unsuitable. The repository PyUSB transport is still a stub. [M1 runbook](M1_RUNBOOK.md#device-session-after-the-gates-clear)

Never target writes at any byte in these inclusive address ranges, including during restoration of saved bytes.

| Protected region | Inclusive address range | Length |
| --- | --- | --- |
| Probe image | `0x22000000`–`0x220003FF` | `0x400` |
| Telemetry slot | `0x22000400`–`0x2200042F` | `0x30` |
| Live BootROM DFU window | `0x22028000`–`0x2202FFFF` | `0x8000` |

The live DFU window contains the structures that keep the session working. The M1 probe and telemetry layout reserve the first two ranges. [Bring-up research §4.1](S5L8443_BRINGUP_RESEARCH.md#41-observed-addresses--firmware-layout) · [M1 probe layout](../bringup/s5l8443_ram_probe/README.md)

1. Record the evidence for the candidate bounds and planned chunk size. Start from the documented SRAM base `0x22000000`. Static analysis of the BootROM sample found no access at or above `0x22030000` and a DFU download cap of `0x25000` bytes from the base, so `0x22030000` is the evidence-backed candidate limit ([BootROM analysis §6.1](S5L8443_BOOTROM_ANALYSIS.md)). Skip the protected ranges and add exclusions for any other live allocations identified on the session transport. Extend the candidate range only where evidence supports it as SRAM safe to probe. A firmware load target alone gives no write clearance. Use a chunk size supported by both upload and in-place download. The documented upload primitive returns up to `0x40` bytes per transfer. Confirm that alignment or padding cannot widen any write into a protected region.
2. Use the offline planner from the repository root with the recorded bounds and transfer size. It returns ordered `(address, length)` pairs for the half-open interval `[base, limit)` after exclusions. Review the full plan before transferring bytes. [Planner](../tools/sram_map.py)

   ```python
   from tools.sram_map import STANDARD_EXCLUSIONS, plan_chunks

   chunks = plan_chunks(base, limit, chunk_size, (*STANDARD_EXCLUSIONS, *additional_exclusions))
   ```

   Each additional exclusion is an `(address, length, reason)` tuple. Use `()` when there are none.

3. Take one chunk at a time in address order. Upload and save all original bytes before any write. Write a same-length pattern that changes every byte (for example, XOR each original byte with `0xff`), then upload and compare every byte. Download the saved original bytes and upload again to verify restoration before going to the next chunk.
4. At the first readback mismatch, short transfer, or error, stop probing immediately. Record the first failing address when identifiable, or the first failing chunk and the observed error. If a pattern write may have occurred, attempt to restore and verify the saved bytes for that chunk only while the same DFU session remains reliable. If restoration cannot be verified, preserve the saved bytes and follow the abort procedure.
5. Record the ranges that passed both pattern and restoration readback, the excluded gaps, and the first failure or planned limit reached. Report the verified coverage as a lower bound until the physical extent and any aliasing are established. A transfer failure alone cannot establish the SRAM boundary. Keep the full extent open if the safe window ends first.

## B. Derive register provenance from the BootROM sample

Analyze the already captured 64 KiB sample offline at base `0x20000000`. Verify the file is exactly 65,536 bytes and its SHA-256 is `9ea19181dbe7ec95b73febf4a96caad5fea7e76c2aa243b0d1bb4a1d1ea1e923`. The capture is partial and the full ROM extent is open. [M1 session evidence](evidence/s5l8443_m1_session_2026-12-05.json)

Status: **done (static analysis, 2026-12-05)** — the provenance table, clock write sequence, and watchdog findings are in [S5L8443_BOOTROM_ANALYSIS.md](S5L8443_BOOTROM_ANALYSIS.md). Headline results: the DFU main loop never pets the watchdog candidate register `0x3C800000` (only two writes exist in the whole ROM: `0xA5` at reset, `0x00100000` in the post-dispatch dead loop), so long DFU dwell is consistent with the analysis — but its semantics stay formally unresolved, and the session still starts with read-only probes and short dwell cycles. The GPIO controller at `0x3CF00000` has provenance, but the LED/button pin assignment does not; it must be found empirically by the sampling method in step C.3. Everything in the analysis is static and unverified on silicon until the session runs.

1. Load the sample into a disassembler at the recorded base. Trace the BootROM's DFU initialization, clock setup, and watchdog setup paths. Follow the executed load/store instructions and resolve the full effective addresses from literals, base registers, and offsets. Record instruction offsets relative to the sample base, access direction and width, and any value or mask the code establishes.
2. Use those BootROM accesses as the primary source for MMIO addresses. Record any corroborating target-specific document and exact section. Distinguish values seen in static initialization from values read back on silicon. Leave unresolved branches, computed addresses, and semantics open. An address appearing only as a literal or on a related chip cannot clear the gate.
3. Before live access, review the provenance row and confirm that the proposed access width and direction fit the evidence and that read or write side effects are understood. LED, button, and clock registers currently have no provenance. Those probes stay blocked on this step's output. The watchdog also requires an evidenced register address before live identification. Never guess an MMIO address.

## C. Probe peripherals after provenance review

1. **Clock tree readback.** Read only the established, safe-to-read clock registers at their proven access widths. Record raw values and decode only fields with evidence for source, gating, and divider meanings. Keep the DFU clocks and PLL settings untouched.
2. **Watchdog identification.** Correlate the BootROM's watchdog access sequence with safe status or configuration readbacks. Record any evidence for enable state and timing. Leave watchdog control untouched. If identification or behavior cannot be verified safely, record the gap and stop there.
3. **LED and buttons.** Sample documented GPIO input bits across baseline, button press, and release, recording the physical control and observed bit transitions. For the LED, require evidence for pin mapping, polarity, and a reversible volatile GPIO write before changing the output. Save and restore the original state, verify restoration, and record the physical LED response. Leave either probe blocked if its pin mapping or access semantics are unresolved.

## Abort criteria

Stop before continuing if recovery evidence, the family match, backups, or any required separate confirmation are missing. During the session, stop at a driver or device identity mismatch, unexpected Apple helper activity, a disconnect or timeout, a short transfer, the first readback mismatch or error, failed restoration, loss of the DFU channel, an unexpected reset, or any access whose provenance or side effects cannot be established. Preserve logs and follow the tested recovery plan. Further forced DFU attempts or persistent writes require separate authorization. Record the final device mode and whether stock startup and USB enumeration were confirmed.

## Session deliverables

- SRAM map with verified address ranges, the transfer and save/write/read/restore method, exclusions, evidence for the candidate bounds, and the stopping point. Label the measured coverage as a lower bound until the extent is established.
- A provenance table with a row for every register address used. Record the raw value observed on the device and cite the BootROM instruction offset or target-specific document section. If an access failed, record the error in the value column.

  | Register address | Access and width | Value observed | Source (BootROM sample offset or document section) |
  | --- | --- | --- | --- |
  | *One row per register used* | | | |

- Updated unknowns, including any gaps in the SRAM or BootROM extent, suspected aliases, unverified register fields or access semantics, and any clock, watchdog, LED, or button checks that remained blocked.
