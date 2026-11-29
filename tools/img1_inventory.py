"""Read-only observations of IMG1 headers at known candidate file offsets."""
import struct

def inspect_img1(data, offset=0):
    if offset < 0 or offset > len(data) or len(data)-offset < 84:
        return None
    magic, version, form, entry, body, extra, certoff, certlen = struct.unpack_from("<4s3sB5I",data,offset)
    if magic != b"8443" or version not in (b"1.0",b"2.0"):
        return None
    return {"magic":magic.decode("ascii"), "version":version.decode("ascii"), "format":form,
            "candidate_offset":offset,"entry_field":entry,"body_length_field":body,
            "data_length_field":extra,"certificate_offset_field":certoff,
            "certificate_length_field":certlen,
            "body_length_within_remaining_file":body<=len(data)-offset,
            "verified_signature":False}
