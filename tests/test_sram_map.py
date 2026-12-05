import unittest

from tools import sram_map


class SramMapTests(unittest.TestCase):
    def test_full_coverage_without_exclusions(self):
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x100a, 4, []),
                         [(0x1000, 4), (0x1004, 4), (0x1008, 2)])

    def test_splits_chunks_at_exclusion_edges(self):
        exclusions = [(0x1003, 2, "reserved")]
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x100c, 4, exclusions),
                         [(0x1000, 3), (0x1005, 4), (0x1009, 3)])

    def test_exclusions_at_start_and_end_are_clipped(self):
        exclusions = [(0x0ffe, 4, "head"), (0x100a, 4, "tail")]
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x100c, 5, exclusions),
                         [(0x1002, 5), (0x1007, 3)])

    def test_unsorted_overlapping_exclusions(self):
        exclusions = [(0x1006, 5, "later"), (0x1002, 6, "earlier"),
                      (0x1003, 2, "nested")]
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x1010, 4, exclusions),
                         [(0x1000, 2), (0x100b, 4), (0x100f, 1)])

    def test_rejects_wrapping_probe_range_and_exclusion(self):
        with self.assertRaisesRegex(ValueError, "probe range"):
            sram_map.plan_chunks(0xffffffff, 0x100000001, 1, [])
        with self.assertRaisesRegex(ValueError, "exclusion"):
            sram_map.plan_chunks(0x1000, 0x1100, 4, [(0xffffffff, 2, "wrap")])

    def test_allows_last_address_of_32_bit_space(self):
        self.assertEqual(sram_map.plan_chunks(0xfffffffd, 0x100000000, 4, []),
                         [(0xfffffffd, 3)])
        exclusions = [(0xffffffff, 1, "last byte")]
        self.assertEqual(sram_map.plan_chunks(0xfffffffd, 0x100000000, 4, exclusions),
                         [(0xfffffffd, 2)])

    def test_empty_when_everything_is_excluded(self):
        exclusions = [(0x1000, 4, "head"), (0x1004, 4, "tail")]
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x1008, 3, exclusions), [])

    def test_empty_range_and_irrelevant_exclusions(self):
        exclusions = [(0x0fff, 1, "before"), (0x1002, 0, "empty"),
                      (0x1004, 1, "after")]
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x1000, 4, exclusions), [])
        self.assertEqual(sram_map.plan_chunks(0x1000, 0x1004, 4, exclusions), [(0x1000, 4)])

    def test_rejects_invalid_bounds_and_chunk_size(self):
        for base, limit in ((-1, 1), (4, 3), (0x100000000, 0x100000000)):
            with self.subTest(base=base, limit=limit), self.assertRaises(ValueError):
                sram_map.plan_chunks(base, limit, 1, [])
        for chunk_size in (0, -1, 1.5):
            with self.subTest(chunk_size=chunk_size), self.assertRaises(ValueError):
                sram_map.plan_chunks(0x1000, 0x1004, chunk_size, [])

    def test_standard_exclusions_preserve_boundaries(self):
        self.assertEqual(
            sram_map.plan_chunks(0x22000000, 0x22030001, 0x30000,
                                 sram_map.STANDARD_EXCLUSIONS),
            [(0x22000430, 0x27bd0), (0x22030000, 1)],
        )


if __name__ == "__main__":
    unittest.main()
