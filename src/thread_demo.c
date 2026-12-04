#include "kernel.h"
#include "scheduler.h"

static volatile int sinyal_siap = 0;
static volatile int hasil_hitung = 0;
static int id_tunggu = -1;
static int id_hitung = -1;

/* Penundaan ringan supaya perpindahan status dan output di layar terlihat jelas. */
static void jeda_singkat(uint32_t ticks) {
    uint32_t awal = timer_ticks();
    while (timer_ticks() - awal < ticks) {
        thread_yield();
    }
}

static void worker_tunggu(void) {
    kprintf("[t_tunggu] Mulai RUNNING, menunggu sinyal dari t_hitung -> masuk WAITING\n");
    jeda_singkat(3);

    while (!sinyal_siap) {
        thread_block();
    }

    kprintf("[t_tunggu] Kembali READY -> RUNNING! Menerima hasil hitung = %d\n", hasil_hitung);
    jeda_singkat(2);
    kprintf("[t_tunggu] Tugas selesai -> masuk TERMINATED\n");
}

static void worker_hitung(void) {
    kprintf("[t_hitung] Mulai RUNNING, menghitung jumlah 1..15\n");
    int total = 0;
    for (int i = 1; i <= 15; i++) {
        total += i;
        jeda_singkat(1);
    }
    hasil_hitung = total;
    kprintf("[t_hitung] Selesai hitung (hasil = %d). Bangunkan t_tunggu (WAITING -> READY)\n", hasil_hitung);

    sinyal_siap = 1;
    if (id_tunggu > 0) {
        thread_unblock((uint32_t)id_tunggu);
    }

    jeda_singkat(2);
    kprintf("[t_hitung] Tugas selesai -> masuk TERMINATED\n");
}

void thread_demo_run(void) {
    /* Bersihkan sisa thread demo sebelumnya bila perintah dijalankan ulang */
    scheduler_reap("t_tunggu");
    scheduler_reap("t_hitung");

    sinyal_siap = 0;
    hasil_hitung = 0;
    id_tunggu = -1;
    id_hitung = -1;

    kprintf("=== DEMO SIKLUS STATUS THREAD (2 THREAD) ===\n");

    id_tunggu = thread_create("t_tunggu", worker_tunggu);
    if (id_tunggu < 0) {
        kprintf("Gagal membuat t_tunggu (tabel thread penuh)\n");
        return;
    }
    kprintf("[init] t_tunggu dibuat (ID=%d): alur status NEW -> READY\n", id_tunggu);

    id_hitung = thread_create("t_hitung", worker_hitung);
    if (id_hitung < 0) {
        kprintf("Gagal membuat t_tunggu/t_hitung (tabel thread penuh)\n");
        return;
    }
    kprintf("[init] t_hitung dibuat (ID=%d): alur status NEW -> READY\n", id_hitung);

    kprintf("Ketik 'ps' kapan saja untuk melihat status thread & context switch.\n");
}