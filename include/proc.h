#ifndef PROC_H
#define PROC_H

#include <stdint.h>
#include <stdbool.h>

/* ================================================================
 *  TASK MANAGER SEDERHANA
 *
 *  Mencatat setiap tugas (perintah shell) yang pernah dijalankan:
 *  nama, status, CPU yang dipakai, selisih memori heap, durasi, dan
 *  keterangan hasil. Entri yang sudah selesai tetap disimpan sebagai
 *  riwayat sampai slotnya dipakai tugas baru.
 *
 *  Catatan: tabel ini TERPISAH dari tabel thread scheduler.
 *  - Tabel ini  = daftar tugas/perintah (shell)
 *  - scheduler  = daftar thread yang benar-benar memakai CPU
 *  Perintah "ps" menampilkan keduanya.
 * ================================================================ */

#define PROC_MAX       32
#define PROC_NAME_LEN  32
#define PROC_NOTE_LEN  40

typedef enum {
    PROC_KIND_TASK = 0,   /* perintah shell */
    PROC_KIND_SYSTEM      /* tugas internal kernel */
} proc_kind_t;

typedef enum {
    PROC_UNUSED = 0,
    PROC_RUNNING,
    PROC_DONE,
    PROC_FAILED
} proc_state_t;

typedef struct {
    bool          used;
    int           pid;
    char          name[PROC_NAME_LEN];
    char          note[PROC_NOTE_LEN];
    proc_kind_t   kind;
    proc_state_t  state;
    int           exit_code;
    uint32_t      start_tick;
    uint32_t      end_tick;
    uint32_t      cpu_before;   /* tick CPU thread saat tugas mulai */
    uint32_t      cpu_used;     /* tick CPU yang dipakai selama tugas */
    uint32_t      heap_before;  /* heap terpakai saat tugas mulai */
    int32_t       heap_delta;   /* selisih heap saat tugas selesai */
} proc_t;

void     proc_init(void);
int      proc_begin(const char *name, proc_kind_t kind);
void     proc_note(const char *note);
void     proc_finish(int exit_code);
void     proc_fail(const char *reason);
void     proc_dump(void);                 /* tabel untuk perintah "ps" */
uint32_t proc_running(void);
uint32_t proc_recorded(void);

#endif
