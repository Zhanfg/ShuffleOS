# M1 research closeout — evidence index

Snapshot of the public research state on 2026-12-13. This is not a firmware release or an authorization to perform another device experiment.

## Physical hardware result (2026-12-05)

The recorded reversible RAM execution session identified the fourth-generation iPod shuffle (A1373/S5L8443) as Cortex-A5 / ARMv7-A. The session report records matching probe readback, a return value consistent with the silicon identification, and restoration to stock 1.0.1 followed by normal boot and USB mass-storage enumeration. This is a single-device, recorded experiment, not independent replication.

- [Session evidence (JSON)](evidence/s5l8443_m1_session_2026-12-05.json)
- [Original experiment build](https://github.com/Zhanfg/ShuffleOS/actions/runs/47222922870)
- [Hardware acceptance boundaries](DEVICE_GATE.md)

## Host and CI evidence

The following completed checks all report success at the same source revision [9cb7c26](https://github.com/Zhanfg/ShuffleOS/commit/9cb7c2694c46f3606246dbc3b1283d92f9294e3b).

| Check | Evidence | What it establishes |
| --- | --- | --- |
| Portable core | [M0 CI](https://github.com/Zhanfg/ShuffleOS/actions/runs/47498099521) | Host-side checks for the portable core |
| ARM simulator | [Simulator CI](https://github.com/Zhanfg/ShuffleOS/actions/runs/47498099580) | Simulation only, not S5L8443 hardware emulation |
| Codec/storage | [FLAC storage and ARM codec execution](https://github.com/Zhanfg/ShuffleOS/actions/runs/47498099518) | Tested codec/storage paths in the workflow's environment |
| Bring-up | [RAM probe & bring-up checks](https://github.com/Zhanfg/ShuffleOS/actions/runs/47498099438) | Build/static verification of research probes |

The session build and the later CI revision are deliberately distinguished. A successful CI run is not evidence that its artifact has run on the physical device.

## Remaining acceptance gates

M2 physical peripheral validation, storage and audio output, measured memory/CPU/power limits, and persistent boot qualification remain separate milestones. Native importer release promotion requires owner verification of all supported client builds. See the [roadmap](ROADMAP.md). No flashable artifact, proprietary firmware or raw ROM capture is redistributed by this closeout.

## Reproduction entry points

Start with the repository's documented host and CI workflows and the public session record. Actual hardware activity is outside this closeout and requires the applicable safety and recovery gates. The public record is sufficient to inspect the completed milestone without claiming a working replacement operating system.
