// A plugin for qemu that counts instructions and cache misses per picture, as the emulators' times leave the 3DS's slow memory out.
//
//     gcc -O2 -shared -fPIC -I QEMU/include/qemu $(pkg-config --cflags glib-2.0) cache_model.c -o cache_model.so
//     qemu-armeb -plugin ./cache_model.so WORK/speedtest DATA 2400 0 2
//
// The original 3DS's ARM11: 16 KB for code and 16 KB for data, 4 ways, lines of 32 bytes, and no second cache. It assumes
// that a write brings its line in, and replaces lines in turn.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <glib.h>
#include <qemu-plugin.h>

#define SETS 128
#define WAYS 4
#define CALLS_PER_STEP 4 // host_linux.c asks for the time at the start and the end of the update and of the drawing
#define FIRST_STEP 600
#define CLOCK_GETTIME 263
#define EXIT 1

enum { INSTRUCTIONS, CODE, READS, WRITES, WRITTEN_BACK, KINDS };

typedef struct Cache {
    uint32_t line[SETS][WAYS];
    uint8_t dirty[SETS][WAYS], next[SETS];
} Cache;
typedef struct Block {
    uint32_t at, count;
} Block;

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;
static Cache code, data;
static uint64_t now[KINDS], before[KINDS], sum[KINDS];
static int calls;

static int misses(Cache* cache, uint32_t address, int isWrite) {
    uint32_t line = (address >> 5) + 1, set = (address >> 5) % SETS;
    int i;

    for (i = 0; i < WAYS; i++) {
        if (cache->line[set][i] == line) {
            cache->dirty[set][i] |= isWrite;
            return 0;
        }
    }
    i = cache->next[set];
    cache->next[set] = (i + 1) % WAYS;
    now[WRITTEN_BACK] += cache->dirty[set][i];
    cache->line[set][i] = line;
    cache->dirty[set][i] = isWrite;
    return 1;
}

static void onBlock(unsigned cpu, void* user) {
    Block* block = user;
    uint32_t at;

    now[INSTRUCTIONS] += block->count;
    for (at = block->at & ~31; at < block->at + block->count * 4; at += 32) {
        now[CODE] += misses(&code, at, 0);
    }
}

static void onMemory(unsigned cpu, qemu_plugin_meminfo_t info, uint64_t address, void* user) {
    int isWrite = qemu_plugin_mem_is_store(info);

    now[isWrite ? WRITES : READS] += misses(&data, address, isWrite);
}

static void onTranslate(qemu_plugin_id_t id, struct qemu_plugin_tb* tb) {
    Block* block = malloc(sizeof(Block));
    size_t i;

    block->at = qemu_plugin_tb_vaddr(tb);
    block->count = qemu_plugin_tb_n_insns(tb);
    for (i = 0; i < block->count; i++) {
        qemu_plugin_register_vcpu_mem_cb(qemu_plugin_tb_get_insn(tb, i), onMemory, QEMU_PLUGIN_CB_NO_REGS, QEMU_PLUGIN_MEM_RW, NULL);
    }
    qemu_plugin_register_vcpu_tb_exec_cb(tb, onBlock, QEMU_PLUGIN_CB_NO_REGS, block);
}

static void onSystemCall(qemu_plugin_id_t id, unsigned cpu, int64_t number, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g,
                         uint64_t h) {
    int i;

    if (number == CLOCK_GETTIME) {
        calls++;
        for (i = 0; i < KINDS; i++) {
            if (calls > FIRST_STEP * CALLS_PER_STEP && calls % 2 == 0) { // the end of an update or of the drawing
                sum[i] += now[i] - before[i];
            }
            before[i] = now[i];
        }
    } else if (number == EXIT && calls > FIRST_STEP * CALLS_PER_STEP) {
        double pictures = (calls / CALLS_PER_STEP - FIRST_STEP) / 2.0;

        fprintf(stderr, "For two steps and a picture: %.0f instructions, misses: %.0f code, %.0f reads, %.0f writes, %.0f lines written back\n",
                sum[INSTRUCTIONS] / pictures, sum[CODE] / pictures, sum[READS] / pictures, sum[WRITES] / pictures, sum[WRITTEN_BACK] / pictures);
    }
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t* info, int argc, char** argv) {
    qemu_plugin_register_vcpu_tb_trans_cb(id, onTranslate);
    qemu_plugin_register_vcpu_syscall_cb(id, onSystemCall);
    return 0;
}
