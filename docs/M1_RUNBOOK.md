# M1 first reversible RAM execution

Use the returning ARMv6 probe to capture the CPU identification registers and a read-only BootROM sample from the iPod shuffle 4G (A1373, S5L8443). The expected updater family for the documented unit is `134` (stock `1.0.1`). Keep backup files, raw captures, and proprietary firmware outside Git. [Bring-up research](S5L8443_BRINGUP_RESEARCH.md) · [Device acceptance gates](DEVICE_GATE.md)

## Prerequisites and safety gates

1. Confirm the target's updater family using the existing updater report or captured `SysInfoExtended`. USB IDs identify modes. Back up the music and preserve the stock restore files before scheduling the session.
2. Verify the local stock and recovery packages on the session host. Compare the reported SHA-256 values with the recorded inventories. Use the original, unmodified `iPod_134.1.0.1.ipsw` and `x12330000_Recovery.ipsw`. [Stock inventory](evidence/s5l8443_firmware_134_inventory.json) · [Recovery inventory](evidence/s5l8443_recovery_inventory.json)

   ```sh
   python3 tools/firmware.py 134 --file /path/to/iPod_134.1.0.1.ipsw
   python3 tools/firmware.py recovery --file /path/to/x12330000_Recovery.ipsw
   ```

3. Independently test the stock restore path on the session host first. Use a compatible classic Win32 iTunes setup or an independently validated DFU-to-WTF-to-SCSI restore tool. Record the tested host and tool versions, evidence that the path restores the matching stock firmware, and the driver and service settings needed for recovery. Package inventory only verifies the files. Keep the session blocked if end-to-end restore capability on the host is still unproven.
4. Obtain and record explicit, separate user confirmation before any Bootloader modification or forced DFU. Host preparation and the RAM-only scope do not authorize that step. Keep the probe binaries off persistent storage on the player.
5. Prepare the Windows DFU driver and services for the authorized session. Stop Apple Mobile Device Service and other Apple or iTunes helpers that could claim DFU or automatically upload the WTF image. Bind WinUSB only to `05ac:1233` when the authorized DFU device is present. Keep the normal-mode `05ac:1303` binding available. Record how to undo the WinUSB binding and restore the services required by the tested stock restore path.
6. Select `ram_probe_call.bin` from the ARMv6 CI build. Record the commit, artifact SHA-256, image size, and entry address from the CI symbols. The image must fit before telemetry at `0x22000400` when loaded at `0x22000000`. This allows at most `0x400` bytes. Review the disassembly for the CP15 reads and absence of peripheral MMIO. [Probe source and layouts](../bringup/s5l8443_ram_probe/README.md) · [CI workflow](../.github/workflows/s5l8443-bringup.yml)

## Device session after the gates clear

1. Start only when a separately validated device transport and a callable SRAM staging method are available. Confirm the intended unit and stable USB ownership. Treat any transition to DFU and establishment of a post-pwnDFU session as separately authorized prerequisites.
2. With the post-pwnDFU channel confirmed, capture a bounded read-only range starting at the documented BootROM base `0x20000000` before executing the probe. Agree on the range using available mapping evidence. Save the requested base and length, actual byte count, and SHA-256. Label the result as a partial dump until the ROM extent is established.
3. Stage the exact CI call image at `0x22000000` using the validated method that keeps DFU active. Read back the staged bytes and compare to the CI image. The standalone `boot` primitive shuts down USB before transferring control, so it cannot be used to stage the call image or supply telemetry over the same DFU connection.
4. Invoke the staged call entry once, with zero arguments, and capture the raw 32-bit `r0` in hex as the probe's MIDR. Read 48 bytes at `0x22000400` and save the raw record. Parse the capture locally and require a valid XOR checksum, call mode (`mode_flag = 1`), and a `midr` equal to `r0`.

   ```sh
   python3 tools/dfu_host.py telemetry --expect-mode 1 --expect-r0 0x........ /path/to/shos.bin
   ```

   The `--expect-mode` / `--expect-r0` flags make the parser itself enforce the call-mode and MIDR-matches-r0 requirements above; a plain parse without them accepts either probe variant and does not compare against `r0`.

5. Record raw MIDR and decoded core and architecture together with CTR, SCTLR, CPSR, SP, and the raw record hash. Retain the BootROM sample and session log locally. Share sanitized metadata with USB serials and stock firmware bytes omitted. Treat an unrecognized MIDR as unresolved.
6. End the volatile session using the approved recovery plan. Restore the host driver and services as required by the tested stock restore path. Record the unit's final mode and whether stock startup and USB enumeration were confirmed.

## Abort criteria

Stop before continuing if recovery evidence, the family match, backups, or separate confirmation are missing. During the session, stop at a driver or device identity mismatch, unexpected Apple helper activity, a disconnect or timeout, a short or inconsistent dump, failed image readback, loss of the DFU channel, or an invalid or inconsistent SHOS record. Preserve logs and follow the tested recovery plan. Further forced DFU attempts or persistent writes require separate authorization.

## Open items

Resolved by the first device session on 2026-12-05 ([session evidence](evidence/s5l8443_m1_session_2026-12-05.json)): end-to-end stock restoration is proven on a Windows session host via a zero-iTunes DFU-to-WTF-to-SCSI path (dfu-util upload plus a custom SCSI tool); forced DFU was separately authorized for that session; callable SRAM staging that preserves DFU, live protocol behavior, and an actual RAM execution result are established. The silicon MIDR is `0x410fc050` (Cortex-A5 / ARMv7-A). Two operational findings from the session: this unit's WTF is single-stage (the WTF image hands off directly to SCSI mode; there is no second-stage WTF), and a single 64 KiB Bootloader write was silently truncated while 4096-byte chunks succeeded (the exact device chunk limit was not probed beyond these two observations, so chunk Bootloader writes at 4096 bytes until it is).

Still open: the full BootROM extent (a 64 KiB sample from `0x20000000` is captured; the ROM length is not established), and the standalone boot variant's telemetry retrieval, which remains unverified. The PyUSB transport in `tools/dfu_host.py` is still a stub; the session used the host's own validated transport.
