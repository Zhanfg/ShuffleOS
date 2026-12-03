/*
 * Clean-room MIT bare-metal RAM telemetry probe for S5L8443 silicon verification.
 * Reads standard ARM CP15 identification/control registers without touching any
 * peripheral MMIO addresses and writes a checksummed struct to the linker-defined
 * telemetry slot.
 */
#include <stdint.h>

#define PROBE_MAGIC      0x53484F53u /* "SHOS" */
#define PROBE_VERSION    1u
#define PROBE_ENTRY_ADDR 0x22000000u
#define PROBE_BUILD_TAG  0x38343433u /* "8443" */

#ifdef PROBE_MODE_BOOT
#define PROBE_MODE_FLAG 2u
#else
#define PROBE_MODE_FLAG 1u
#endif

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t size_bytes;
    uint32_t entry_addr;
    uint32_t midr;
    uint32_t ctr;
    uint32_t sctlr;
    uint32_t cpsr;
    uint32_t sp;
    uint32_t mode_flag;
    uint32_t build_tag;
    uint32_t xor_checksum;
} probe_telemetry_t;

_Static_assert(sizeof(probe_telemetry_t) == 48, "telemetry record must be 48 bytes");

extern volatile probe_telemetry_t __telemetry_addr;

static inline uint32_t read_midr(void) {
    uint32_t val;
    __asm__ volatile("mrc p15, 0, %0, c0, c0, 0" : "=r"(val));
    return val;
}

static inline uint32_t read_ctr(void) {
    uint32_t val;
    __asm__ volatile("mrc p15, 0, %0, c0, c0, 1" : "=r"(val));
    return val;
}

static inline uint32_t read_sctlr(void) {
    uint32_t val;
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(val));
    return val;
}

static inline uint32_t read_cpsr(void) {
    uint32_t val;
    __asm__ volatile("mrs %0, cpsr" : "=r"(val));
    return val;
}

static inline uint32_t read_sp(void) {
    uint32_t val;
    __asm__ volatile("mov %0, sp" : "=r"(val));
    return val;
}

static inline void armv6_dsb(void) {
    uint32_t zero = 0u;
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(zero) : "memory");
}

uint32_t probe_main(void) {
    uint32_t cpsr = read_cpsr();
    /* User mode cannot access CP15. A zero result in r0 means the gate
     * tripped, since a real MIDR is never zero. */
    if ((cpsr & 0x1fu) == 0x10u) {
        return 0u;
    }

    volatile probe_telemetry_t *out = &__telemetry_addr;
    uint32_t midr = read_midr();
    uint32_t ctr = read_ctr();
    uint32_t sctlr = read_sctlr();
    uint32_t sp = read_sp();

    out->magic = PROBE_MAGIC;
    out->version = PROBE_VERSION;
    out->size_bytes = (uint32_t)sizeof(probe_telemetry_t);
    out->entry_addr = PROBE_ENTRY_ADDR;
    out->midr = midr;
    out->ctr = ctr;
    out->sctlr = sctlr;
    out->cpsr = cpsr;
    out->sp = sp;
    out->mode_flag = PROBE_MODE_FLAG;
    out->build_tag = PROBE_BUILD_TAG;

    out->xor_checksum =
        out->magic ^ out->version ^ out->size_bytes ^ out->entry_addr ^
        out->midr ^ out->ctr ^ out->sctlr ^ out->cpsr ^
        out->sp ^ out->mode_flag ^ out->build_tag;

    armv6_dsb();
    return midr;
}
