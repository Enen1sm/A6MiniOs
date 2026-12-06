#include "kernel.h"
#include "scheduler.h"

/* ================================================================
 * DEMO SIKLUS STATUS THREAD  ("thdemo")
 *
 * Dua thread dengan tugas BERBEDA dan saling bergantung:
 *   hitung : menjumlahkan 1..HITUNG_N, lalu membangunkan pesan
 *   pesan  : menampilkan teks, lalu MENUNGGU (WAITING) sampai hitung selesai
 *
 * Setiap kejadian = satu baris tabel. Kolom HITUNG dan PESAN berisi
 * status thread yang DIBACA dari tabel thread saat baris itu dicetak
 * (bukan tulisan pura-pura).
 * ================================================================ */

#define MS_PER_TICK  (1000 / TIMER_HZ)
#define HITUNG_N     5      /* jumlah langkah penjumlahan */
#define LANGKAH_MS   60     /* waktu CPU tiap langkah */

/* lebar isi tiap kolom (di luar spasi pembatas) */
#define W_WAKTU   8
#define W_THREAD  6
#define W_KEJ     27
#define W_STATUS  10

/* warna baris per thread (nilai atribut VGA) */
#define C_HITUNG  0x0B      /* cyan */
#define C_PESAN   0x0D      /* magenta */
#define C_MAIN    0x0F      /* putih terang */

static volatile uint32_t hasil_siap;
static uint32_t id_hitung, id_pesan, demo_start_tick;

static uint32_t ms_sejak_mulai(void) {
    uint32_t dt = timer_ticks() - demo_start_tick;
    return (uint32_t)(((uint64_t)dt * 1000u) / TIMER_HZ);
}

/* "bekerja" selama sekian ms WAKTU CPU thread ini (bukan waktu dinding) */
static void kerja(uint32_t ms) {
    uint32_t target = thread_current_cpu_ticks() + ms / MS_PER_TICK;
    while (thread_current_cpu_ticks() < target) { }
}

/* ---- alat bantu menyusun teks (tanpa sprintf) ---- */
static char *put_str(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static char *put_uint(char *d, uint32_t v) {
    char tmp[12]; int n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) *d++ = tmp[--n];
    return d;
}

/* ---- menggambar tabel ---- */
static void dash(int n) { while (n-- > 0) console_putc('-'); }

static void garis(void) {
    console_set_color(COLOR_NORMAL);
    console_putc('+'); dash(W_WAKTU + 2);
    console_putc('+'); dash(W_THREAD + 2);
    console_putc('+'); dash(W_KEJ + 2);
    console_putc('+'); dash(W_STATUS + 2);
    console_putc('+'); dash(W_STATUS + 2);
    console_putc('+'); console_putc('\n');
}

static void bar(void) { console_set_color(COLOR_NORMAL); console_putc('|'); }

/* satu sel teks: " isi   " (dipotong atau diisi spasi sampai lebar w) */
static void sel_teks(const char *s, int w) {
    console_putc(' ');
    int n = 0;
    while (s[n] && n < w) { console_putc(s[n]); n++; }
    while (n < w) { console_putc(' '); n++; }
    console_putc(' ');
}

/* sel status: warna mengikuti status */
static void sel_status(uint32_t id) {
    thread_state_t s = thread_state_of(id);
    uint8_t c;
    switch (s) {
    case THREAD_RUNNING:    c = 0x0A; break;   /* hijau */
    case THREAD_READY:      c = 0x0F; break;   /* putih */
    case THREAD_WAITING:    c = 0x0E; break;   /* kuning */
    case THREAD_TERMINATED: c = 0x08; break;   /* abu-abu */
    default:                c = COLOR_NORMAL; break;
    }
    console_set_color(c);
    sel_teks(thread_state_name(s), W_STATUS);
}

static void kepala(void) {
    garis();
    bar(); sel_teks("WAKTU", W_WAKTU);
    bar(); sel_teks("THREAD", W_THREAD);
    bar(); sel_teks("KEJADIAN", W_KEJ);
    bar(); sel_teks("HITUNG", W_STATUS);
    bar(); sel_teks("PESAN", W_STATUS);
    bar(); console_putc('\n');
    garis();
}

/* satu baris utuh (tidak terpotong pergantian thread) */
static void baris(uint8_t warna, const char *thread, const char *kejadian) {
    uint32_t f = irq_save();
    bar(); console_set_color(warna); kprintf(" %5u ms ", ms_sejak_mulai());
    bar(); console_set_color(warna); sel_teks(thread, W_THREAD);
    bar(); console_set_color(warna); sel_teks(kejadian, W_KEJ);
    bar(); sel_status(id_hitung);
    bar(); sel_status(id_pesan);
    bar(); console_putc('\n');
    console_set_color(COLOR_NORMAL);
    irq_restore(f);
}

/* ---- Tugas 1: menampilkan teks, lalu menunggu hasil ---- */
static void task_pesan(void) {
    char buf[W_KEJ + 1], *p;

    demo_start_tick = timer_ticks();
    baris(C_PESAN, "pesan", "mulai berjalan");
    baris(C_PESAN, "pesan", "memanggil thread_block()");

    uint32_t f = irq_save();
    while (!hasil_siap)            /* diperiksa ulang: aman walau dibangunkan lebih dulu */
        thread_block();            /* RUNNING -> WAITING */
    irq_restore(f);

    p = put_str(buf, "dibangunkan, hasil = ");
    p = put_uint(p, hasil_siap);
    *p = 0;
    baris(C_PESAN, "pesan", buf);
    baris(C_PESAN, "pesan", "selesai");
}

/* ---- Tugas 2: komputasi, lalu membangunkan pesan ---- */
static void task_hitung(void) {
    char buf[W_KEJ + 1], *p;
    uint32_t total = 0;

    for (uint32_t i = 1; i <= HITUNG_N; i++) {
        kerja(LANGKAH_MS);
        total += i;
        p = put_str(buf, "jumlah 1..");
        p = put_uint(p, i);
        p = put_str(p, " = ");
        p = put_uint(p, total);
        *p = 0;
        baris(C_HITUNG, "hitung", buf);
    }

    uint32_t f = irq_save();
    hasil_siap = total;
    thread_unblock(id_pesan);                          /* WAITING -> READY */
    baris(C_HITUNG, "hitung", "thread_unblock(pesan)");  /* di blok yang sama: pesan pasti baru READY */
    irq_restore(f);
}

/* ---- dipanggil dari perintah shell "thdemo" ---- */
void thread_demo_run(void) {
    kprintf("Demo siklus status thread: 2 thread beda tugas, saling menunggu.\n");
    kprintf("  hitung : menjumlahkan 1..%d, lalu membangunkan pesan\n", HITUNG_N);
    kprintf("  pesan  : menampilkan teks, lalu MENUNGGU sampai hitung selesai\n");

    scheduler_reap("hitung");          /* buang catatan demo sebelumnya dari "ps" */
    scheduler_reap("pesan");

    hasil_siap = 0;
    id_hitung = id_pesan = thread_current_id();   /* sementara, sebelum thread dibuat */

    kepala();

    uint32_t f = irq_save();
    int p = thread_create("pesan", task_pesan);
    int h = thread_create("hitung", task_hitung);
    if (p >= 0) id_pesan = (uint32_t)p;
    if (h >= 0) id_hitung = (uint32_t)h;
    irq_restore(f);

    if (p < 0 || h < 0) {
        kprintf("Gagal membuat thread (tabel thread penuh).\n");
        if (p >= 0) { hasil_siap = 1; thread_unblock((uint32_t)p); }   /* jangan biarkan pesan menunggu selamanya */
        return;
    }

    /* tunggu sampai kedua thread benar-benar TERMINATED */
    while (thread_state_of(id_hitung) != THREAD_TERMINATED ||
           thread_state_of(id_pesan)  != THREAD_TERMINATED) {
        thread_yield();
        __asm__ volatile ("sti; hlt");
    }

    baris(C_MAIN, "main", "semua thread selesai");
    garis();

    kprintf("Hasil: hitung menjumlahkan 1..%d = %u, lalu pesan menerimanya.\n", HITUNG_N, hasil_siap);
    kprintf("Warna status: ");
    console_set_color(0x0A); kprintf("RUNNING ");
    console_set_color(0x0F); kprintf("READY ");
    console_set_color(0x0E); kprintf("WAITING ");
    console_set_color(0x08); kprintf("TERMINATED");
    console_set_color(COLOR_NORMAL);
    kprintf("\nSelesai. Ketik 'ps' untuk melihat status akhir.\n");
}