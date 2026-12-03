import struct
import unittest

from tools import dfu_host


class DfuHostTests(unittest.TestCase):
    def test_dump_chunks_and_tail(self):
        memory = bytes(range(160))
        transport = dfu_host.MockTransport(memory)
        address = 0x22000003
        self.assertEqual(dfu_host.dump(transport, address, 133), memory[3:136])
        self.assertEqual(transport.uploads, [(address, 0x40), (address + 0x40, 0x40),
                                             (address + 0x80, 5)])
        transport.uploads.clear()
        self.assertEqual(dfu_host.dump(transport, address, 0), b"")
        self.assertEqual(transport.uploads, [])

    def test_dump_rejects_wrapping_range(self):
        transport = dfu_host.MockTransport()
        with self.assertRaises(ValueError):
            dfu_host.dump(transport, 0xffffffff, 2)
        self.assertEqual(transport.uploads, [])

    def test_dump_rejects_short_transfer(self):
        class ShortTransport(dfu_host.MockTransport):
            def upload(self, address, length):
                return super().upload(address, length)[:-1]

        with self.assertRaisesRegex(ValueError, "received 3"):
            dfu_host.dump(ShortTransport(b"stub"), 0x22000000, 4)

    def test_call_arguments_and_return(self):
        args = (0xffffffff, 0, 0x12345678, 4)
        address = 0x22000000

        def function(*received):
            self.assertEqual(received, args)
            return 0xfedcba98

        transport = dfu_host.MockTransport(functions={address: function})
        self.assertEqual(dfu_host.call(transport, address, *args), 0xfedcba98)
        with self.assertRaisesRegex(ValueError, "call argument"):
            dfu_host.call(transport, address, -1)

    def test_call_with_no_arguments(self):
        transport = dfu_host.MockTransport(functions={0x22000000: lambda: 0})
        self.assertEqual(dfu_host.call(transport, 0x22000000), 0)

    def test_boot_image_size(self):
        transport = dfu_host.MockTransport()
        for length in (0, 0x28001):
            with self.subTest(length=length), self.assertRaisesRegex(ValueError, "boot image"):
                dfu_host.boot(transport, bytes(length))
        self.assertIsNone(transport.boot_address)
        self.assertEqual(transport.memory, {})

        image = b"test" * (0x28000 // 4)
        dfu_host.boot(transport, image)
        self.assertEqual(transport.boot_address, 0x22000000)
        self.assertEqual(dfu_host.dump(transport, 0x22000000, len(image)), image)

    def test_pyusb_transport_is_stub(self):
        with self.assertRaisesRegex(NotImplementedError, "intentionally not wired up"):
            dfu_host.PyUSBTransport()


class TelemetryTests(unittest.TestCase):
    # Synthetic little-endian probe.c record, including the XOR word at 0x2c.
    WORDS = (0x53484f53, 1, 48, 0x22000000, 0x410fb767, 0x1d112152,
             0x00050078, 0x600000d3, 0x22000ff0, 1, 0x38343433, 0x5767e23e)

    def test_parse_record(self):
        record = dfu_host.parse_telemetry(struct.pack("<12I", *self.WORDS))
        self.assertEqual(
            (record.magic, record.version, record.size_bytes, record.entry_addr,
             record.midr, record.ctr, record.sctlr, record.cpsr, record.sp,
             record.mode_flag, record.build_tag, record.xor_checksum),
            self.WORDS,
        )
        self.assertEqual(record.midr_info.core, "ARM1176")

    def test_all_zero_record_rejected(self):
        # An unwritten slot satisfies a bare XOR check; the magic gate must reject it.
        with self.assertRaises(ValueError):
            dfu_host.parse_telemetry(bytes(48))

    def test_invalid_metadata_rejected(self):
        # Recompute the XOR after each edit so only the metadata gate can reject.
        for index, bad in ((1, 2), (2, 44), (3, 0x22000400), (9, 3), (10, 0x38343434)):
            words = list(self.WORDS)
            words[index] = bad
            checksum = 0
            for word in words[:-1]:
                checksum ^= word
            words[-1] = checksum
            with self.subTest(field=index):
                with self.assertRaises(ValueError):
                    dfu_host.parse_telemetry(struct.pack("<12I", *words))

    def test_checksum_failure(self):
        data = bytearray(struct.pack("<12I", *self.WORDS))
        data[0x10] ^= 1
        with self.assertRaisesRegex(ValueError, "checksum"):
            dfu_host.parse_telemetry(data)

    def test_wrong_record_size(self):
        with self.assertRaisesRegex(ValueError, "48-byte"):
            dfu_host.parse_telemetry(struct.pack("<11I", *self.WORDS[:-1]))

    def test_midr_classification(self):
        for value, part, variant, revision, core, architecture in (
            (0x410fb767, 0xb76, 0, 7, "ARM1176", "ARMv6"),
            (0x412fc053, 0xc05, 2, 3, "Cortex-A5", "ARMv7-A"),
        ):
            with self.subTest(midr=hex(value)):
                midr = dfu_host.decode_midr(value)
                self.assertEqual((midr.implementer, midr.architecture_field), (0x41, 0xf))
                self.assertEqual((midr.part_number, midr.variant, midr.revision),
                                 (part, variant, revision))
                self.assertEqual((midr.core, midr.architecture), (core, architecture))

    def test_midr_inconsistent_architecture_field(self):
        # ARM1176 part number but architecture field 0x7 instead of the CPUID
        # scheme (0xf): must stay unclassified rather than trust the part alone.
        midr = dfu_host.decode_midr(0x4107b767)
        self.assertEqual((midr.core, midr.architecture), ("unknown", "unknown"))
        self.assertEqual(dfu_host.decode_midr(0x420fb767).core, "unknown")


if __name__ == "__main__":
    unittest.main()
