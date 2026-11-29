# Portable playback and simulation

The PCM sink receives all-or-nothing blocks. Return 0 for accepted, 1 for retry (the identical block remains pending), or negative for fatal error. EOF is stable. The implementation currently opens WAV PCM16 only; other decoders require a decoder abstraction in a subsequent change. This is not a DAC driver.

The simulator runs the same WAV/playback code as a freestanding ARM executable, with a synthetic fixture and checked samples, backpressure and fatal error. QEMU virt with Cortex-A15 is a compatible ARM instruction environment, not a Shuffle emulator. RAM address and semihosting are simulation-only. No ELF or binary is distributed, only the test log.

IMG1 observations use public header field documentation at https://pkg.go.dev/github.com/freemyipod/wInd3x/pkg/image and known candidate offsets in verified archives. Header recognition is not signature verification, decryption, address validation or boot capability. No Apple code redistributed.
