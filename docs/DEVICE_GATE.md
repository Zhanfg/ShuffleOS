# Physical hardware acceptance

No actual S5L8443 device is attached to the build runner or VPS. The QEMU virt board and Linux user-mode QEMU are not Shuffle emulators.

1. On the physically connected Linux machine run python3 tools/device_report.py. Share only its JSON, not USB serial numbers, music names, or raw device contents. It reads sysfs geometry only.
2. Record the original updater family through a trusted existing updater/device report. USB product ID is not sufficient. Back up all music and preserve a verified compatible recovery package. A verified package is not proof of restore capability.
3. Establish a reversible, nonpersistent boot test with the research fork; no persistent writes until independently verified restore. The upstream source has no explicit license; do not vendor it.
4. Measure actual memory capacity and establish target register provenance before enabling clocks, DMA, audio DSP or DAC. Keep output driver disabled until actual silicon tests establish its behavior.
5. Validate USB ownership (no simultaneous filesystem access), audio quality, real-time decoding, battery and recovery on physical hardware before release.

Classic SM1 evidence is useful for hypotheses but not target register addresses: https://chikuma.ringum.net/architecture/sm1/. No flashable build or device write is authorized by the present test.
