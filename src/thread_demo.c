#include "kernel.h"
#include "scheduler.h"

#define MS_PER_TICK  (1000 / TIMER_HZ)
#define HITUNG_N     5      /* jumlah langkah penjumlahan */
#define LANGKAH_MS   60     /* CPU yang dipakai tiap langkah */

static volatile uint32_t hasil_siap;
static uint32_t id_main, id_hitung, id_pesan, demo_start_tick;

static uint32_t ms_sejak_mulai(void) {
    return (timer_ticks() - demo_start_tick) * MS_PER_TICK;
}

/* "bekerja" selama sekian ms WAKTU CPU thread ini (bukan waktu dinding) */
static void kerja(uint32_t ms) {
    uint32_t target = thread_current_cpu_ticks() + ms / MS_PER_TICK;
    while (thread_current_cpu_ticks() < target) { }
}

/* satu baris utuh, tidak terpotong pergantian thread */
static void say(uint8_t color, const char *who, const char *teks, uint32_t n, int pakai_n) {
    uint32_t f = irq_save();
    console_set_color(color);
    if (pakai_n) kprintf("  [%4u ms] %-7s %s %u\n", ms_sejak_mulai(), who, teks, n);
    else         kprintf("  [%4u ms] %-7s %s\n",    ms_sejak_mulai(), who, teks);
    console_set_color(COLOR_NORMAL);
    irq_restore(f);
}

/* foto status semua thread demo SAAT INI, dibaca dari tabel thread */
static void papan_status(void) {
    uint32_t f = irq_save();
    console_set_color(COLOR_WARN);
    kprintf("  [%4u ms] STATUS  main=%-10s hitung=%-10s pesan=%-10s\n", ms_sejak_mulai(),
            thread_state_name(thread_state_of(id_main)),
            thread_state_name(thread_state_of(id_hitung)),
            thread_state_name(thread_state_of(id_pesan)));
    console_set_color(COLOR_NORMAL);
    irq_restore(f);
}

/* Tugas 1: menampilkan teks, lalu menunggu hasil */
static void task_pesan(void) {
    say(COLOR_TITLE, "pesan", "mulai berjalan", 0, 0);
    papan_status();
    say(COLOR_TITLE, "pesan", "thread_block() -> WAITING", 0, 0);

    uint32_t f = irq_save();
    while (!hasil_siap)            /* diperiksa ulang: aman walau dibangunkan lebih dulu */
        thread_block();            /* RUNNING -> WAITING */
    irq_restore(f);

    say(COLOR_TITLE, "pesan", "dibangunkan, hasil yang diterima =", hasil_siap, 1);
    say(COLOR_TITLE, "pesan", "selesai", 0, 0);
}

/* Tugas 2: komputasi, lalu membangunkan pesan */
static void task_hitung(void) {
    uint32_t total = 0;
    for (uint32_t i = 1; i <= HITUNG_N; i++) {
        kerja(LANGKAH_MS);
        total += i;

        uint32_t f = irq_save();
        console_set_color(COLOR_OK);
        kprintf("  [%4u ms] hitung  jumlah 1..%u = %u\n", ms_sejak_mulai(), i, total);
        console_set_color(COLOR_NORMAL);
        irq_restore(f);

        if (i == HITUNG_N / 2) papan_status();   /* pesan sedang WAITING */
    }

    say(COLOR_OK, "hitung", "selesai, hasil =", total, 1);
    uint32_t f = irq_save();
    hasil_siap = total;
    thread_unblock(id_pesan);      /* WAITING -> READY */
    papan_status();                /* dalam blok yang sama: pesan pasti baru READY */
    irq_restore(f);
}

/* dipanggil dari perintah "thdemo" */
void thread_demo_run(void) {
    kprintf("Demo siklus status: 2 thread beda tugas, saling menunggu.\n");
    kprintf("  hitung : menjumlahkan 1..%d, lalu membangunkan pesan\n", HITUNG_N);
    kprintf("  pesan  : menampilkan teks, lalu MENUNGGU sampai hitung selesai\n");

    scheduler_reap("hitung");      /* buang catatan demo sebelumnya dari "ps" */
    scheduler_reap("pesan");

    hasil_siap = 0;
    id_main = thread_current_id();
    demo_start_tick = timer_ticks();

    int p = thread_create("pesan", task_pesan);
    int h = thread_create("hitung", task_hitung);
    if (p < 0 || h < 0) {
        kprintf("Gagal membuat thread (tabel thread penuh).\n");
        return;
    }
    id_pesan = (uint32_t)p;
    id_hitung = (uint32_t)h;

    /* tunggu sampai kedua thread benar-benar TERMINATED */
    while (thread_state_of(id_hitung) != THREAD_TERMINATED ||
           thread_state_of(id_pesan)  != THREAD_TERMINATED) {
        thread_yield();
        __asm__ volatile ("sti; hlt");
    }
    papan_status();
    kprintf("Selesai. Ketik 'ps' untuk melihat status akhir.\n");
}