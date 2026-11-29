# MSE and PCM evidence

The directory observer uses the published MSE description (https://github.com/giek2000/ipod-classic-firmware-research/blob/main/architecture/IPSW_FORMAT.md) and the documented fields in https://pkg.go.dev/github.com/freemyipod/wInd3x/pkg/mse as format references. No source code copied. The format differs across models. Offsets are stored values, not verified physical memory addresses. Unknown headers are reported without guesses. CI downloads original packages and emits metadata only.

The WAV reader implements little-endian RIFF/WAVE PCM16 mono/stereo with bounded random-access I/O, chunk padding, unknown chunk skipping and signed samples. It does not resample, output sound, or support WAVE extensible, PCM24 or compressed WAV. No heap allocation. Compile for provisional Cortex-A5 as well as sanitizer tests on host. The file-size API currently supports 32-bit offsets. Hardware I/O remains unimplemented.

Do not flash the compiled objects. M1 remains blocked on real-device recovery and revision evidence.

Initial cloud evidence (run 46205930997): all three Shuffle MSE containers return unknown_header at the conventional header location. The format is not yet parsed on target. Added marker-offset and manifest schema observations to narrow the discrepancy without publishing raw firmware. Marker hits alone are not validated headers.

Second cloud observation (46205995018): all three samples contain DNAN records at 40-byte intervals beginning at zero; IMG1-like markers appear at 8192 and 163840. FirmwarePayload wraps manifest fields. The observer now handles this alternative directory shape. Raw record values are not certified payload boundaries, addresses, or permission to flash.
