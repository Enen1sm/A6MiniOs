#include "kernel.h"
#include "proc.h"
#include "heap.h"
#include "scheduler.h"

static proc_t procs[PROC_MAX];
static int    next_pid;
static int    current_slot;      /* tugas yang sedang dijalankan shell */

void proc_init(void) {
    memset(procs, 0, sizeof(procs));
    next_pid     = 1;
    current_slot = -1;
}

static uint32_t heap_used_now(void) {
    heap_stats_t s;
    heap_get_stats(&s);
    return s.used;
}

static const char *kind_name(proc_kind_t k) {
    return k == PROC_KIND_SYSTEM ? "sistem" : "tugas";
}

static const char *state_name(proc_state_t s) {
    switch (s) {
    case PROC_RUNNING: return "JALAN";
    case PROC_DONE:    return "SELESAI";
    case PROC_FAILED:  return "GAGAL";
    default:           return "KOSONG";
    }
}

/* Cari slot kosong. Kalau penuh, pakai entri selesai yang paling lama
 * (riwayat tetap berjalan, tugas yang masih JALAN tidak pernah dibuang). */
static int alloc_slot(void) {
    for (int i = 0; i < PROC_MAX; i++)
        if (!procs[i].used) return i;

    int      slot  = -1;
    uint32_t oldest = 0;
    for (int i = 0; i < PROC_MAX; i++) {
        if (procs[i].state == PROC_RUNNING) continue;
        if (slot < 0 || procs[i].end_tick <= oldest) {
            slot   = i;
            oldest = procs[i].end_tick;
        }
    }
    return slot;
}

int proc_begin(const char *name, proc_kind_t kind) {
    uint32_t flags = irq_save();
    int slot = alloc_slot();
    if (slot < 0) { irq_restore(flags); return -1; }

    proc_t *p = &procs[slot];
    memset(p, 0, sizeof(*p));
    p->used        = true;
    p->pid         = next_pid++;
    p->kind        = kind;
    p->state       = PROC_RUNNING;
    p->start_tick  = timer_ticks();
    p->cpu_before  = thread_current_cpu_ticks();
    p->heap_before = heap_used_now();
    strncpy(p->name, name, PROC_NAME_LEN - 1);
    p->name[PROC_NAME_LEN - 1] = 0;

    current_slot = slot;
    irq_restore(flags);
    return p->pid;
}

void proc_note(const char *note) {
    if (current_slot < 0 || !note) return;
    strncpy(procs[current_slot].note, note, PROC_NOTE_LEN - 1);
    procs[current_slot].note[PROC_NOTE_LEN - 1] = 0;
}

void proc_finish(int exit_code) {
    uint32_t flags = irq_save();
    if (current_slot < 0 || procs[current_slot].state != PROC_RUNNING) {
        irq_restore(flags);
        return;
    }

    proc_t *p = &procs[current_slot];
    p->end_tick   = timer_ticks();
    p->cpu_used   = thread_current_cpu_ticks() - p->cpu_before;
    p->heap_delta = (int32_t)heap_used_now() - (int32_t)p->heap_before;
    p->exit_code  = exit_code;
    p->state      = (exit_code == 0) ? PROC_DONE : PROC_FAILED;

    current_slot = -1;
    irq_restore(flags);
}

void proc_fail(const char *reason) {
    proc_note(reason);
    proc_finish(-1);
}

uint32_t proc_running(void) {
    uint32_t n = 0;
    for (int i = 0; i < PROC_MAX; i++)
        if (procs[i].used && procs[i].state == PROC_RUNNING) n++;
    return n;
}

uint32_t proc_recorded(void) {
    uint32_t n = 0;
    for (int i = 0; i < PROC_MAX; i++)
        if (procs[i].used) n++;
    return n;
}

#define PROC_SHOW_MAX 15   /* baris tugas yang dicetak ps; sisanya diringkas */

void proc_dump(void) {
    uint32_t flags = irq_save();
    uint32_t now   = timer_ticks();
    proc_t  *list[PROC_MAX];
    int      n = 0;

    console_set_color(COLOR_TITLE);
    kprintf("--- Tugas shell (riwayat task manager) ---\n");
    console_set_color(COLOR_NORMAL);
    kprintf(" PID  %-22s %-7s %-8s %4s %10s %8s  %s\n",
            "NAMA", "JENIS", "STATUS", "CPU", "MEM", "DURASI", "KET");

    /* Urutkan berdasarkan pid menaik. Slot bisa dipakai ulang, jadi urutan
     * slot bukan urutan waktu; pid selalu naik. */
    for (int i = 0; i < PROC_MAX; i++)
        if (procs[i].used) list[n++] = &procs[i];
    for (int a = 1; a < n; a++) {
        proc_t *key = list[a];
        int b = a - 1;
        while (b >= 0 && list[b]->pid > key->pid) { list[b + 1] = list[b]; b--; }
        list[b + 1] = key;
    }

    int start = (n > PROC_SHOW_MAX) ? n - PROC_SHOW_MAX : 0;
    if (start > 0)
        kprintf("... %d entri lama tidak ditampilkan\n", start);

    for (int a = start; a < n; a++) {
        proc_t *p = list[a];

        uint32_t end = (p->state == PROC_RUNNING) ? now : p->end_tick;
        uint32_t dur = (end - p->start_tick) * (1000u / TIMER_HZ);

        char mem[16];
        int  m = 0, v = (int)p->heap_delta;
        if (v < 0) { mem[m++] = '-'; v = -v; }
        else       { mem[m++] = '+'; }
        char tmp[12]; int t = 0;
        do { tmp[t++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (t) mem[m++] = tmp[--t];
        mem[m++] = ' '; mem[m++] = 'B'; mem[m] = 0;

        kprintf(" %-4d %-22s %-7s %-8s %4u %10s %6u ms  %s\n",
                p->pid, p->name, kind_name(p->kind), state_name(p->state),
                p->cpu_used, mem, dur,
                p->note[0] ? p->note : (p->state == PROC_RUNNING ? "..." : "-"));
    }

    if (!n) kprintf("  (belum ada tugas tercatat)\n");
    kprintf("CPU = tick thread shell selama tugas; kerja thread demo ada di tabel thread.\n");
    kprintf("Tugas berjalan: %u | entri tercatat: %u/%u\n",
            proc_running(), proc_recorded(), (uint32_t)PROC_MAX);
    irq_restore(flags);
}
