"""Plan SRAM readback chunks without accessing a device."""
from collections.abc import Iterable

UINT32_LIMIT = 0x100000000

# (address, length, reason), matching the protected ranges in docs/M2_RUNBOOK.md.
STANDARD_EXCLUSIONS = (
    (0x22000000, 0x400, "probe image"),
    (0x22000400, 0x30, "telemetry slot"),
    (0x22028000, 0x8000, "live BootROM DFU window"),
)


def plan_chunks(base: int, limit: int, chunk_size: int,
                exclusions: Iterable[tuple[int, int, str]]) -> list[tuple[int, int]]:
    """Cover [base, limit) in chunks of at most chunk_size bytes, skipping exclusions.

    The exclusive limit may be one past the final 32-bit address.
    Empty exclusions have no effect.
    """
    if (not isinstance(base, int) or not isinstance(limit, int)
            or not 0 <= base < UINT32_LIMIT or not base <= limit <= UINT32_LIMIT):
        raise ValueError("probe range must fit in the 32-bit address space")
    if not isinstance(chunk_size, int) or chunk_size <= 0:
        raise ValueError("chunk size must be a positive integer")

    blocked = []
    for address, length, reason in exclusions:
        if (not isinstance(address, int) or not 0 <= address < UINT32_LIMIT
                or not isinstance(length, int) or not 0 <= length <= UINT32_LIMIT - address):
            raise ValueError(f"exclusion {reason!r} must fit in the 32-bit address space")
        start = max(base, address)
        end = min(limit, address + length)
        if start < end:
            blocked.append((start, end))

    chunks = []
    cursor = base
    for start, end in sorted(blocked) + [(limit, limit)]:
        for address in range(cursor, start, chunk_size):
            chunks.append((address, min(chunk_size, start - address)))
        cursor = max(cursor, end)
    return chunks
