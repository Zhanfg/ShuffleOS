#!/usr/bin/env python3
"""Host-side S5L8443 DFU primitives with an offline mock and telemetry parser."""
import argparse
from dataclasses import asdict, dataclass
from functools import reduce
import json
from operator import xor
import pathlib
import struct
from typing import Protocol

SRAM_BASE = 0x22000000
TELEMETRY_ADDR = 0x22000400
# Keep generic downloads below the documented upper SRAM window used by DFU.
MAX_BOOT_SIZE = 0x22028000 - SRAM_BASE
UPLOAD_CHUNK_SIZE = 0x40
SHOS_MAGIC = 0x53484F53
SHOS_BUILD_TAG = 0x38343433
SHOS_LAYOUT = struct.Struct("<12I")
UINT32_MAX = 0xffffffff


class Transport(Protocol):
    """Semantic operations for an already prepared post-pwnDFU session."""

    def upload(self, address: int, length: int) -> bytes:
        """Read up to 0x40 bytes via DFU_UPLOAD."""
        ...

    def call(self, address: int, args: tuple[int, ...]) -> int:
        """Call a function pointer and return its unsigned 32-bit r0."""
        ...

    def boot(self, address: int, image: bytes) -> None:
        """Load a flat binary via DFU_DNLOAD, shut down USB, and jump."""
        ...


class PyUSBTransport(Transport):
    def __init__(self):
        raise NotImplementedError("The PyUSB transport is intentionally not wired up yet")


class MockTransport:
    """Sparse memory and Python call handlers for offline use."""

    def __init__(self, memory=b"", *, base_address=SRAM_BASE, functions=None):
        _validate_span(base_address, len(memory))
        self.memory = dict(enumerate(memory, base_address))
        self.functions = dict(functions or {})
        self.uploads = []
        self.boot_address = None

    def upload(self, address, length):
        if not 0 < length <= UPLOAD_CHUNK_SIZE:
            raise ValueError("upload length must be 1 to 0x40 bytes")
        self.uploads.append((address, length))
        try:
            return bytes(self.memory[offset] for offset in range(address, address + length))
        except KeyError as exc:
            raise ValueError(f"unmapped mock address 0x{exc.args[0]:08x}") from None

    def call(self, address, args):
        try:
            function = self.functions[address]
        except KeyError:
            raise ValueError(f"no mock function at 0x{address:08x}") from None
        return function(*args)

    def boot(self, address, image):
        self.memory.update(enumerate(image, address))
        self.boot_address = address


def _validate_u32(value, label):
    if not isinstance(value, int) or not 0 <= value <= UINT32_MAX:
        raise ValueError(f"{label} must be an unsigned 32-bit integer")


def _validate_span(address, length):
    _validate_u32(address, "address")
    if not isinstance(length, int) or not 0 <= length <= UINT32_MAX + 1 - address:
        raise ValueError("read range must fit in the 32-bit address space")


def dump(transport: Transport, address: int, length: int) -> bytes:
    _validate_span(address, length)
    data = bytearray()
    for offset in range(0, length, UPLOAD_CHUNK_SIZE):
        size = min(UPLOAD_CHUNK_SIZE, length - offset)
        chunk = transport.upload(address + offset, size)
        if len(chunk) != size:
            raise ValueError(f"expected {size} upload bytes at 0x{address + offset:08x}, "
                             f"received {len(chunk)}")
        data.extend(chunk)
    return bytes(data)


def call(transport: Transport, address: int, *args: int) -> int:
    _validate_u32(address, "function pointer")
    for arg in args:
        _validate_u32(arg, "call argument")
    r0 = transport.call(address, args)
    _validate_u32(r0, "r0 result")
    return r0


def boot(transport: Transport, image: bytes) -> None:
    if not 1 <= len(image) <= MAX_BOOT_SIZE:
        raise ValueError(f"boot image must be 1 to {MAX_BOOT_SIZE} bytes")
    transport.boot(SRAM_BASE, image)


@dataclass(frozen=True)
class Midr:
    implementer: int
    variant: int
    architecture_field: int
    part_number: int
    revision: int
    core: str
    architecture: str


def decode_midr(midr: int) -> Midr:
    _validate_u32(midr, "MIDR")
    implementer = midr >> 24
    architecture_field = (midr >> 16) & 0xf
    part_number = (midr >> 4) & 0xfff
    # Both known parts use the CPUID scheme (architecture field 0xf). A part
    # number arriving with any other architecture field is inconsistent, so
    # leave it unclassified instead of trusting the part number alone.
    core, architecture = ("unknown", "unknown")
    if architecture_field == 0xf:
        core, architecture = {
            (0x41, 0xb76): ("ARM1176", "ARMv6"),
            (0x41, 0xc05): ("Cortex-A5", "ARMv7-A"),
        }.get((implementer, part_number), ("unknown", "unknown"))
    return Midr(implementer, (midr >> 20) & 0xf, architecture_field,
                part_number, midr & 0xf, core, architecture)


@dataclass(frozen=True)
class Telemetry:
    magic: int
    version: int
    size_bytes: int
    entry_addr: int
    midr: int
    ctr: int
    sctlr: int
    cpsr: int
    sp: int
    mode_flag: int
    build_tag: int
    xor_checksum: int

    @property
    def midr_info(self) -> Midr:
        return decode_midr(self.midr)


def parse_telemetry(data: bytes) -> Telemetry:
    if len(data) != SHOS_LAYOUT.size:
        raise ValueError("expected a 48-byte SHOS record")
    words = SHOS_LAYOUT.unpack(data)
    record = Telemetry(*words)
    if record.magic != SHOS_MAGIC or record.version != 1 or record.size_bytes != SHOS_LAYOUT.size:
        raise ValueError("invalid SHOS header")
    if record.xor_checksum != reduce(xor, words[:-1]):
        raise ValueError("SHOS checksum mismatch")
    if (record.entry_addr != SRAM_BASE or record.mode_flag not in (1, 2)
            or record.build_tag != SHOS_BUILD_TAG):
        raise ValueError("invalid SHOS probe metadata")
    return record


def _integer(value):
    return int(value, 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)

    dump_parser = commands.add_parser("dump", help="read a memory range to a file")
    dump_parser.add_argument("output", type=pathlib.Path)
    dump_parser.add_argument("address", type=_integer)
    dump_parser.add_argument("length", type=_integer)
    dump_parser.add_argument("--mock-memory", type=pathlib.Path, help="file backing mock memory")
    dump_parser.add_argument("--mock-base", type=_integer, default=SRAM_BASE,
                             help="mock memory base (default 0x22000000)")

    call_parser = commands.add_parser("call", help="invoke a function pointer and print r0")
    call_parser.add_argument("address", type=_integer)
    call_parser.add_argument("args", type=_integer, nargs="*")
    call_parser.add_argument("--mock-r0", type=_integer, help="r0 returned by the mock function")

    boot_parser = commands.add_parser("boot", help="boot a flat binary at 0x22000000")
    boot_parser.add_argument("image", type=pathlib.Path)
    boot_parser.add_argument("--mock", action="store_true", help="load the binary into mock SRAM")

    telemetry_parser = commands.add_parser("telemetry", help="parse a captured SHOS record")
    telemetry_parser.add_argument("record", type=pathlib.Path)
    telemetry_parser.add_argument("--expect-mode", type=_integer,
                                  help="fail unless the record's mode_flag equals this value")
    telemetry_parser.add_argument("--expect-r0", type=_integer,
                                  help="fail unless the record's MIDR equals the captured r0")

    args = parser.parse_args()
    try:
        if args.command == "dump":
            transport = (MockTransport(args.mock_memory.read_bytes(), base_address=args.mock_base)
                         if args.mock_memory else PyUSBTransport())
            args.output.write_bytes(dump(transport, args.address, args.length))
        elif args.command == "call":
            transport = (MockTransport(functions={args.address: lambda *_: args.mock_r0})
                         if args.mock_r0 is not None else PyUSBTransport())
            print(f"0x{call(transport, args.address, *args.args):08x}")
        elif args.command == "boot":
            transport = MockTransport() if args.mock else PyUSBTransport()
            with args.image.open("rb") as image:
                boot(transport, image.read(MAX_BOOT_SIZE + 1))
        else:
            with args.record.open("rb") as capture:
                record = parse_telemetry(capture.read(SHOS_LAYOUT.size + 1))
            if args.expect_mode is not None and record.mode_flag != args.expect_mode:
                raise ValueError(f"expected mode_flag {args.expect_mode}, "
                                 f"record has {record.mode_flag}")
            if args.expect_r0 is not None and record.midr != args.expect_r0:
                raise ValueError(f"expected MIDR 0x{args.expect_r0:08x}, "
                                 f"record has 0x{record.midr:08x}")
            print(json.dumps({**asdict(record), "midr_info": asdict(record.midr_info)}, indent=2))
    except (NotImplementedError, OSError, ValueError) as exc:
        parser.exit(1, f"{parser.prog}: {exc}\n")


if __name__ == "__main__":
    main()
