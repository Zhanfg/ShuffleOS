# MSE and PCM evidence

The directory observer uses the published MSE description (https://github.com/giek2000/ipod-classic-firmware-research/blob/main/architecture/IPSW_FORMAT.md) and the documented fields in https://pkg.go.dev/github.com/freemyipod/wInd3x/pkg/mse as format references. No source code copied. The format differs across models. Offsets are stored values, not verified physical memory addresses. Unknown headers are reported without guesses. CI downloads original packages and emits metadata only.

The WAV reader implements little-endian RIFF/WAVE PCM16 mono/stereo with bounded random-access I/O, chunk padding, unknown chunk skipping and signed samples. It does not resample, output sound, or support WAVE extensible, PCM24 or compressed WAV. No heap allocation. Compile for provisional Cortex-A5 as well as sanitizer tests on host. The file-size API currently supports 32-bit offsets. Hardware I/O remains unimplemented.

Do not flash the compiled objects. M1 remains blocked on real-device recovery and revision evidence.
