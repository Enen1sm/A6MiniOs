#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

/* ================================================================
 *  PENGATURAN QUANTUM  <<<<<<  UBAH DI SINI
 *
 *  TIMER_HZ            : berapa kali timer (PIT) berdetak per detik.
 *  TIME_QUANTUM_TICKS  : jatah satu thread, dihitung dalam "tick".
 *
 *  Lama quantum (ms) = TIME_QUANTUM_TICKS * 1000 / TIMER_HZ
 *  Default: 5 * 1000 / 100 = 50 ms
 *
 *  Nilai ini hanya nilai AWAL. Saat OS jalan, quantum bisa diubah
 *  lewat perintah shell "quantum <n>" (memanggil scheduler_set_quantum).
 * ================================================================ */
#define TIMER_HZ            100
#define TIME_QUANTUM_TICKS  5

#define MAX_THREADS         32
#define THREAD_STACK_SIZE   8192
#define THREAD_NAME_LEN     32

typedef enum {
    THREAD_UNUSED = 0,   /* slot kosong */
    THREAD_NEW,
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_WAITING,
    THREAD_TERMINATED
} thread_state_t;

typedef struct thread {
    uint32_t       esp;               /* ESP tersimpan (dipakai switch_context) */
    uint32_t       id;
    char           name[THREAD_NAME_LEN];
    thread_state_t state;
    void         (*entry)(void);
    uint32_t       cpu_ticks;         /* total tick yang dipakai thread ini */
    uint32_t       times_scheduled;   /* berapa kali thread ini mendapat CPU */
} thread_t;

void     scheduler_init(void);
int      thread_create(const char *name, void (*entry)(void));
int      process_register(const char *name);
void     process_terminate(int pid);
void     thread_exit(void);
void     thread_yield(void);
void     thread_block(void);              /* RUNNING -> WAITING (untuk mutex nanti) */
void     thread_unblock(uint32_t id);     /* WAITING -> READY */
void     scheduler_tick(void);            /* dipanggil tiap interrupt timer */
void     scheduler_set_quantum(uint32_t ticks);
uint32_t scheduler_get_quantum(void);
uint32_t scheduler_total_switches(void);
uint32_t scheduler_active_threads(void);  /* thread NEW/READY/RUNNING/WAITING (dipakai "pet") */
uint32_t thread_current_id(void);   /* id thread yang sedang jalan (dipakai mutex) */
uint32_t thread_current_cpu_ticks(void);  /* tick CPU yang sudah dipakai thread yang sedang jalan */
void     scheduler_dump(void);            /* untuk perintah "ps" */
void     scheduler_reap(const char *name); /* hapus catatan thread TERMINATED bernama itu */
thread_state_t thread_state_of(uint32_t id);
const char    *thread_state_name(thread_state_t s);
void     timer_init(uint32_t hz);
uint32_t timer_ticks(void);
void     timer_irq_handler(void);

void     sched_demo_run(void);            /* untuk perintah "schedtest" */

/* Assembly (switch.asm) */
extern void switch_context(uint32_t *old_esp, uint32_t new_esp);

#endif