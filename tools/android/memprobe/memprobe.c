/* Android Phase 1 memory probe.
 *
 * Reserves the host regions of src/kernel/memory/ps2_memory{.h,.cpp}, desktop and Android layout, with
 * MAP_FIXED_NOREPLACE (never plain MAP_FIXED), checks the returned address, touches the first and
 * last page, round-trips each base through a uint32_t cell, dumps every /proc/self/maps line below
 * 4 GB as it was before the probe mapped anything, and lists the free gaps below 2 GB of at least
 * 101 MB once the binary-fixed regions are counted as taken.
 *
 * Built three ways by build.sh:
 *   A  memprobe            shell executable (-DMEMPROBE_MAIN, mode tag "A")
 *   B  libmemprobe.so      loaded by the probe APK; JNI_OnLoad calls memprobe_run("B")
 *   C  libmemprobe_exec.so executable exec'd by the APK from nativeLibraryDir (mode tag "C")
 * Every output line starts with "MP <mode> <pid> ". Exec builds write stdout; the JNI build writes
 * logcat tag aom_memprobe.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

typedef struct {
    const char* name;
    uintptr_t base;
    size_t size;
    int fixed_by_binary; /* 1 = cannot move (low RAM, globals) */
} Region;

/* kRegions of src/kernel/memory/ps2_memory.cpp. "android": the Android layout. "desktop": the bases Windows and Linux
 * use where Android's differ, probed for the record; each region is unmapped before the next, so the two may overlap. */
static const Region kRegions[] = {
    {"globals", 0x40000000u, 0x00400000u, 1},
    {"lowram.android", 0x00010000u, 0x003F0000u, 1},
    {"window.android", 0x60400000u, 0x07C00000u, 0},
    {"hostheap.android", 0x68000000u, 0x04000000u, 0},
    {"modelres.android", 0x6C000000u, 0x02400000u, 0},
    {"scratchpad.android", 0x6E400000u, 0x00004000u, 0},
    {"lowshadow.android", 0x6E800000u, 0x00010000u, 0},
    {"mainram.desktop", 0x00010000u, 0x07FF0000u, 0},
    {"hostheap.desktop", 0x38000000u, 0x04000000u, 0},
    {"modelres.desktop", 0x3C000000u, 0x02400000u, 0},
    {"scratchpad.desktop", 0x70000000u, 0x00004000u, 0},
    {"lowshadow.desktop", 0x30000000u, 0x00010000u, 0},
};
#define NREG ((int)(sizeof kRegions / sizeof kRegions[0]))
#define GAP_MIN ((uint64_t)101u << 20)
#define LIMIT_4G 0x100000000ull
#define LIMIT_2G 0x80000000ull

static const char* g_mode = "?";
static int g_pid;

static void out(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    int n = snprintf(buf, sizeof buf, "MP %s %d ", g_mode, g_pid);
    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof buf - (size_t)n, fmt, ap);
    va_end(ap);
#if defined(__ANDROID__) && defined(MEMPROBE_JNI)
    __android_log_write(ANDROID_LOG_INFO, "aom_memprobe", buf);
#else
    puts(buf);
    fflush(stdout);
#endif
}

typedef struct {
    uint64_t lo, hi;
    char line[512];
} MapLine;

static MapLine g_maps[4096];
static int g_nmaps;

static void snapshot_maps(void) {
    FILE* f = fopen("/proc/self/maps", "r");
    char line[512];
    g_nmaps = 0;
    if (!f) {
        out("MAPS_ERROR errno=%d", errno);
        return;
    }
    while (fgets(line, sizeof line, f) && g_nmaps < (int)(sizeof g_maps / sizeof g_maps[0])) {
        unsigned long long lo, hi;
        if (sscanf(line, "%llx-%llx", &lo, &hi) != 2)
            continue;
        line[strcspn(line, "\n")] = 0;
        g_maps[g_nmaps].lo = lo;
        g_maps[g_nmaps].hi = hi;
        snprintf(g_maps[g_nmaps].line, sizeof g_maps[g_nmaps].line, "%s", line);
        g_nmaps++;
    }
    fclose(f);
}

static void print_overlaps(const Region* r) {
    for (int i = 0; i < g_nmaps; i++)
        if (g_maps[i].lo < r->base + r->size && g_maps[i].hi > r->base)
            out("  OVERLAP %s | %s", r->name, g_maps[i].line);
}

/* Returns 1 when every check passed. */
static int probe_region(const Region* r, long page) {
    void* want = (void*)r->base;
    void* p = mmap(want, r->size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
                   -1, 0);
    int err = errno;
    if (p == MAP_FAILED) {
        out("REGION %s base=0x%08lx size=0x%08lx fixed=%d mmap=FAIL errno=%d(%s)", r->name,
            (unsigned long)r->base, (unsigned long)r->size, r->fixed_by_binary, err, strerror(err));
        print_overlaps(r);
        return 0;
    }
    if (p != want) {
        /* Pre-4.17 kernels treat the flag as a hint: the address check is the real test. */
        out("REGION %s base=0x%08lx size=0x%08lx fixed=%d mmap=MOVED got=%p", r->name, (unsigned long)r->base,
            (unsigned long)r->size, r->fixed_by_binary, p);
        munmap(p, r->size);
        print_overlaps(r);
        return 0;
    }
    volatile uint32_t* first = (volatile uint32_t*)r->base;
    volatile uint32_t* lastpg = (volatile uint32_t*)(r->base + r->size - (size_t)page);
    volatile uint32_t* lastw = (volatile uint32_t*)(r->base + r->size - 4);
    first[0] = 0xA0A0A0A0u ^ (uint32_t)r->base;
    lastpg[0] = 0x5B5B5B5Bu;
    lastw[0] = 0xC3C3C3C3u;
    int touch = first[0] == (0xA0A0A0A0u ^ (uint32_t)r->base) && lastpg[0] == 0x5B5B5B5Bu &&
                lastw[0] == 0xC3C3C3C3u;

    /* The game keeps region addresses in 4-byte cells: store, widen back (unsigned and signed, as
     * ps2low() does), dereference. */
    volatile uint32_t cell = (uint32_t)(uintptr_t)(r->base + 0x10);
    volatile uint32_t* viaU = (volatile uint32_t*)(uintptr_t)cell;
    volatile uint32_t* viaS = (volatile uint32_t*)(intptr_t)(int32_t)cell;
    *viaU = 0x13579BDFu;
    int cellok = (uintptr_t)viaU == r->base + 0x10 && *(volatile uint32_t*)(r->base + 0x10) == 0x13579BDFu;
    int s32ok = (uintptr_t)viaS == r->base + 0x10 && *viaS == 0x13579BDFu;

    int ok = touch && cellok && s32ok;
    munmap(want, r->size);
    out("REGION %s base=0x%08lx size=0x%08lx fixed=%d mmap=OK touch=%s cell=%s s32=%s => %s", r->name,
        (unsigned long)r->base, (unsigned long)r->size, r->fixed_by_binary, touch ? "ok" : "BAD",
        cellok ? "ok" : "BAD", s32ok ? "ok" : "BAD", ok ? "PASS" : "FAIL");
    return ok;
}

static int cmp_u64(const void* a, const void* b) {
    const uint64_t* x = a;
    const uint64_t* y = b;
    return x[0] < y[0] ? -1 : x[0] > y[0];
}

/* Free gaps below 2 GB in the pre-probe maps, with the binary-fixed regions counted as taken. */
static void print_gaps(void) {
    static uint64_t iv[4096 + NREG][2];
    int n = 0;
    for (int i = 0; i < g_nmaps; i++)
        if (g_maps[i].lo < LIMIT_2G) {
            iv[n][0] = g_maps[i].lo;
            iv[n][1] = g_maps[i].hi;
            n++;
        }
    for (int i = 0; i < NREG; i++)
        if (kRegions[i].fixed_by_binary) {
            iv[n][0] = kRegions[i].base;
            iv[n][1] = kRegions[i].base + kRegions[i].size;
            n++;
        }
    qsort(iv, (size_t)n, sizeof iv[0], cmp_u64);
    uint64_t cur = 0x10000; /* nothing maps below mmap_min_addr; mainram starts here anyway */
    int count = 0;
    for (int i = 0; i <= n; i++) {
        uint64_t lo = i < n ? iv[i][0] : LIMIT_2G;
        if (lo > LIMIT_2G)
            lo = LIMIT_2G;
        if (lo > cur && lo - cur >= GAP_MIN) {
            out("GAP 0x%08llx-0x%08llx %llu MB", (unsigned long long)cur, (unsigned long long)lo,
                (unsigned long long)((lo - cur) >> 20));
            count++;
        }
        if (i < n && iv[i][1] > cur)
            cur = iv[i][1];
    }
    out("GAPS count=%d (>= 101 MB below 2 GB, fixed regions taken)", count);
}

static void print_header(void) {
    struct utsname u;
    char mma[32] = "?";
    FILE* f = fopen("/proc/sys/vm/mmap_min_addr", "r");
    if (f) {
        if (fgets(mma, sizeof mma, f))
            mma[strcspn(mma, "\n")] = 0;
        fclose(f);
    }
    uname(&u);
    out("BEGIN uid=%d page=%ld kernel=%s %s machine=%s mmap_min_addr=%s", (int)getuid(), sysconf(_SC_PAGESIZE),
        u.release, u.version, u.machine, mma);
}

int memprobe_run(const char* mode) {
    g_mode = mode;
    g_pid = (int)getpid();
    long page = sysconf(_SC_PAGESIZE);
    print_header();
    snapshot_maps();
    int below = 0;
    for (int i = 0; i < g_nmaps; i++)
        if (g_maps[i].lo < LIMIT_4G) {
            out("MAPS %s", g_maps[i].line);
            below++;
        }
    out("MAPS_TOTAL all=%d below4g=%d", g_nmaps, below);
    print_gaps();

    int pass = 0, fixedpass = 0, nfixed = 0;
    for (int i = 0; i < NREG; i++) {
        int ok = probe_region(&kRegions[i], page);
        pass += ok;
        if (kRegions[i].fixed_by_binary) {
            nfixed++;
            fixedpass += ok;
        }
    }
    out("END regions_pass=%d/%d fixed_pass=%d/%d", pass, NREG, fixedpass, nfixed);
    return pass == NREG ? 0 : 1;
}

#ifdef MEMPROBE_JNI
#include <jni.h>
JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    (void)vm;
    (void)reserved;
    memprobe_run("B");
    return JNI_VERSION_1_6;
}
#endif

#ifdef MEMPROBE_MAIN
int main(int argc, char** argv) {
    return memprobe_run(argc > 1 ? argv[1] : "A");
}
#endif
