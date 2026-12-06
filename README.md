# A6MiniOS

Mini OS 32-bit untuk tugas besar Sistem Operasi, ditulis dengan **C + Assembly
(NASM)**, di-boot lewat **Multiboot** dan dijalankan di **QEMU (i386)**.

OS ini berjalan di **ring 0**, memakai VGA text 80x25 dan serial COM1 sebagai
konsol, dengan shell interaktif dan 8 modul utama:

1. Bootstrapping & CLI kernel
2. Manajemen proses/thread
3. Penjadwalan CPU preemptive (Round Robin)
4. Sinkronisasi (mutex)
5. Deadlock (demo, deteksi wait-for graph, pencegahan lock ordering)
6. Alokator memori dinamis (first-fit + coalescing)
7. Virtual file system (RAM disk)
8. Proteksi & hak akses (role admin/user)

Tambahan: task manager (`ps`), scrollback layar, dan maskot `pet` yang bisa
dinonaktifkan.

## Build & jalankan

Butuh `gcc` (multilib 32-bit), `nasm`, `ld`, dan `qemu-system-i386`.

```sh
make          # hasil: build/kernel.elf
make run      # boot di QEMU (-m 64M, serial stdio)
make clean
```

Jika QEMU dijalankan tanpa jendela (headless), gunakan:

```sh
qemu-system-i386 -kernel build/kernel.elf -m 64M -serial stdio -display none
```

## Perintah shell

| Perintah                                    | Keterangan                                                                              |
| ------------------------------------------- | --------------------------------------------------------------------------------------- |
| `help`                                      | daftar perintah + tombol navigasi                                                       |
| `clear`                                     | bersihkan layar                                                                         |
| `echo <teks>`                               | cetak teks                                                                              |
| `version`                                   | versi OS                                                                                |
| `role [admin\|user]`                        | lihat/ganti role (demo hak akses)                                                       |
| `ps`                                        | **task manager**: tugas shell + thread CPU                                              |
| `quantum [tick]`                            | lihat/ubah quantum scheduler (1 tick = 10 ms)                                           |
| `schedtest`                                 | demo Round Robin 2 thread                                                               |
| `thdemo`                                    | demo siklus status thread: 2 thread beda tugas (`hitung`, `pesan`) yang saling menunggu |
| `ticktest [detik]`                          | uji 1 tick = 10 ms dengan stopwatch                                                     |
| `scroll ...`                                | gulir riwayat layar (lihat bagian scrollback)                                           |
| `mem`                                       | statistik heap                                                                          |
| `mem alloc <n>` / `mem free <slot>`         | alokasi/bebas manual                                                                    |
| `mem map` / `mem test`                      | peta blok / demo alokator                                                               |
| `pet [feed\|status\|stop\|on\|off]`         | maskot di status bar                                                                    |
| `deadlock demo` / `deadlock fix`            | demo deadlock / pencegahannya                                                           |
| `race nolock` / `race lock` / `race status` | demo race condition                                                                     |
| `ls`                                        | daftar berkas RAM disk                                                                  |
| `create <nama>`                             | buat berkas                                                                             |
| `write <nama> <teks>`                       | tulis isi berkas                                                                        |
| `update <nama>`                             | editor inline (panah kiri/kanan, ESC batal)                                             |
| `cat <nama>`                                | baca berkas                                                                             |
| `rm <nama>`                                 | hapus berkas                                                                            |

## Task manager (`ps`)

`ps` menampilkan dua bagian:

- **Tugas shell** — semua perintah yang pernah dijalankan (termasuk yang gagal),
  lengkap dengan PID, status, CPU yang dipakai, selisih memori heap, durasi,
  dan keterangan hasil. Riwayat disimpan sampai slot dipakai tugas baru.
  Kolom CPU menghitung tick thread shell; kerja thread demo/tambahan terlihat
  di bagian thread.
- **Thread CPU** — thread yang benar-benar dijadwalkan (main, pet, demo
  scheduler, demo thdemo, demo deadlock/race), lengkap dengan state, tick CPU,
  dan jumlah giliran.

## Scrollback layar

Output lama tidak hilang; layar VGA menyimpan riwayat dan bisa digulir:

| Tombol              | Fungsi                                            |
| ------------------- | ------------------------------------------------- |
| `PgUp` / `PgDn`     | gulir satu halaman                                |
| `Up` / `Down`       | gulir satu baris                                  |
| `Home` / `End`      | ke awal / akhir riwayat                           |
| `Ctrl+U` / `Ctrl+D` | alternatif PgUp/PgDn (berguna di terminal serial) |

Kalau keyboard/terminal tidak mengirim tombol di atas, gunakan perintah:

```sh
scroll up [n]      # gulir ke atas n baris
scroll down [n]    # gulir ke bawah n baris
scroll pageup      # satu halaman ke atas
scroll pagedown    # satu halaman ke bawah
scroll top         # awal riwayat
scroll bottom      # kembali ke output terbaru
```

Saat sedang menggulir, pojok kanan atas menampilkan indikator `[-N]`, dan
tampilan dibekukan agar output baru tidak menggeser posisi baca. Mengetik
otomatis kembali ke output terbaru. Tombol yang sama juga dikenali dari
terminal serial (escape sequence ANSI).

## Pet

`pet` memunculkan Mochi di status bar. Fitur ini bisa dimatikan total:

```sh
pet off      # hentikan thread pet + bersihkan status bar
pet on       # aktifkan lagi (panggil dengan: pet)
```

## Struktur singkat

```
src/boot.asm      entry Multiboot, stack, lompat ke kmain
src/isr.asm       stub IRQ0 (timer)
src/switch.asm    context switch
src/console.c     VGA text + serial + scrollback
src/scheduler.c   Round Robin preemptive
src/proc.c        tabel tugas untuk task manager
src/shell.c       shell, perintah, editor, navigasi
src/heap.c        alokator memori
src/ramfs.c       RAM disk
src/deadlock.c    mutex ber-rank + deteksi deadlock
src/sync.c        mutex
src/pet.c         maskot status bar
```

## Batasan

- Belum ada paging/memori virtual, user mode (ring 3), atau syscall.
- "Proses" di sini adalah thread kernel; file system hanya ada di RAM.
- Proteksi berkas berbasis role hanya untuk demonstrasi (role dapat diganti
  dari shell).
