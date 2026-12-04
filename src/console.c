#include "kernel.h"

#define VGA_W        80
#define VGA_H        25
#define TEXT_H       (VGA_H - 1)
#define HISTORY_MAX  300                     /* baris riwayat di luar layar */
#define BUF_LINES    (TEXT_H + HISTORY_MAX)  /* total baris yang disimpan  */
#define COM1         0x3F8

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;

/* Buffer teks logis. Semua output ditulis ke sini, lalu layar VGA
 * menampilkan jendela selebar 24 baris dari buffer tersebut. Dengan
 * begitu output lama tidak hilang dan bisa digulir (PgUp/PgDn). */
static uint16_t cells[BUF_LINES][VGA_W];
static uint32_t total_lines;      /* jumlah baris logis (minimal 1)     */
static uint32_t view_top;         /* baris absolut paling atas di layar */
static bool     following = true; /* true = ikut output terbaru         */
static int      cx;               /* kolom kursor                       */
static uint8_t  color = COLOR_NORMAL;

static uint16_t *line_at(uint32_t abs) { return cells[abs % BUF_LINES]; }

static void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x01);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

static void serial_putc(char c) {
    if (c == '\n') serial_putc('\r');
    while (!(inb(COM1 + 5) & 0x20)) { }
    outb(COM1, (uint8_t)c);
}

/* ---------------- kursor hardware ---------------- */
static void vga_cursor_move(uint16_t pos) {
    outb(0x3D4, 14); outb(0x3D5, pos >> 8);
    outb(0x3D4, 15); outb(0x3D5, pos & 0xFF);
}

static void vga_cursor_enable(bool on) {
    outb(0x3D4, 0x0A);
    outb(0x3D5, on ? 0x0E : 0x20);   /* bit 5 = cursor off */
}

/* ---------------- buffer teks ---------------- */

static void clear_line(uint32_t abs) {
    uint16_t *p = line_at(abs);
    for (int i = 0; i < VGA_W; i++)
        p[i] = (uint16_t)(' ' | (COLOR_NORMAL << 8));
}

static void new_line(void) {
    if (total_lines < 0xFFFFFFFFu) total_lines++;
    clear_line(total_lines - 1);   /* slot mungkin bekas baris lama */
    cx = 0;
}

/* Gambar indikator gulir di kanan atas saat tidak mengikuti output baru. */
static void draw_scroll_tag(void) {
    char text[24];
    int  n = 0;
    uint32_t above = (total_lines > TEXT_H) ? total_lines - TEXT_H - view_top : 0;

    text[n++] = '[';
    text[n++] = '-';
    char num[10]; int m = 0;
    do { num[m++] = (char)('0' + above % 10); above /= 10; } while (above);
    while (m) text[n++] = num[--m];
    text[n++] = ']';
    text[n++] = ' ';

    int start = VGA_W - n;
    if (start < 0) start = 0;
    for (int i = start; i < VGA_W; i++) {
        char c = (i - start < n) ? text[i - start] : ' ';
        vga[i] = (uint16_t)((uint8_t)c | (0x70 << 8));
    }
}

static void render(void) {
    uint32_t max_top = (total_lines > TEXT_H) ? total_lines - TEXT_H : 0;
    uint32_t min_top = (total_lines > BUF_LINES) ? total_lines - BUF_LINES : 0;

    if (following) view_top = max_top;
    if (view_top > max_top) { view_top = max_top; following = true; }
    if (view_top < min_top) view_top = min_top;   /* data lama sudah tertimpa */

    for (int r = 0; r < TEXT_H; r++) {
        uint32_t ln = view_top + (uint32_t)r;
        volatile uint16_t *dst = vga + r * VGA_W;
        if (ln < total_lines) {
            const uint16_t *src = line_at(ln);
            for (int c = 0; c < VGA_W; c++) dst[c] = src[c];
        } else {
            for (int c = 0; c < VGA_W; c++)
                dst[c] = (uint16_t)(' ' | (COLOR_NORMAL << 8));
        }
    }

    if (!following) {
        draw_scroll_tag();
        vga_cursor_enable(false);
        return;
    }

    int row = (int)(total_lines - 1 - view_top);
    if (row < 0) row = 0;
    if (row >= TEXT_H) row = TEXT_H - 1;
    vga_cursor_enable(true);
    vga_cursor_move((uint16_t)(row * VGA_W + (cx < VGA_W ? cx : VGA_W - 1)));
}

static void buf_putc(char c) {
    if (c == '\n') {
        new_line();
    } else if (c == '\r') {
        cx = 0;
    } else if (c == '\t') {
        cx = (cx + 8) & ~7;
        if (cx >= VGA_W) new_line();
    } else if (c == '\b') {
        if (cx > 0) {
            cx--;
            line_at(total_lines - 1)[cx] = (uint16_t)(' ' | (color << 8));
        }
    } else {
        if (cx >= VGA_W) new_line();
        line_at(total_lines - 1)[cx] = (uint16_t)((uint8_t)c | (color << 8));
        cx++;
        if (cx >= VGA_W) new_line();
    }
}

/* ---------------- API console ---------------- */

void console_set_color(uint8_t c) { color = c; }

void console_clear(void) {
    uint32_t flags = irq_save();

    for (uint32_t i = 0; i < BUF_LINES; i++) clear_line(i);
    total_lines = 1;
    view_top    = 0;
    following   = true;
    cx          = 0;

    for (int i = 0; i < TEXT_H * VGA_W; i++)
        vga[i] = (uint16_t)(' ' | (color << 8));

    vga_cursor_enable(true);
    vga_cursor_move(0);

    for (const char *e = "\033[2J\033[H"; *e; e++) serial_putc(*e);
    irq_restore(flags);
}

void console_status_bar(const char *text) {
    for (int i = 0; i < VGA_W; i++) {
        char c = (*text) ? *text++ : ' ';
        vga[TEXT_H * VGA_W + i] = (uint16_t)((uint8_t)c | (0x1F << 8));
    }
}

void console_putc(char c) {
    uint32_t fl = irq_save();
    buf_putc(c);
    if (following) render();     /* saat menggulir, layar dibekukan */
    if (c == '\b') { serial_putc('\b'); serial_putc(' '); serial_putc('\b'); }
    else           { serial_putc(c); }
    irq_restore(fl);
}

void console_puts(const char *s) { while (*s) console_putc(*s++); }

void console_init(void) {
    serial_init();
    for (uint32_t i = 0; i < BUF_LINES; i++) clear_line(i);
    total_lines = 1;
    view_top    = 0;
    following   = true;
    cx          = 0;

    for (int i = 0; i < VGA_W * VGA_H; i++)
        vga[i] = (uint16_t)(' ' | (color << 8));

    vga_cursor_enable(true);
    vga_cursor_move(0);
}

/* ---------------- scrollback ---------------- */

void console_scroll_lines(int lines) {
    uint32_t flags = irq_save();
    uint32_t max_top = (total_lines > TEXT_H) ? total_lines - TEXT_H : 0;
    int32_t  top     = (int32_t)(following ? max_top : view_top);

    top += lines;
    if (top < 0) top = 0;
    if ((uint32_t)top > max_top) top = (int32_t)max_top;

    /* baris paling tua yang masih tersimpan */
    uint32_t min_top = (total_lines > BUF_LINES) ? total_lines - BUF_LINES : 0;
    if ((uint32_t)top < min_top) top = (int32_t)min_top;

    view_top  = (uint32_t)top;
    following = (view_top == max_top);
    render();
    irq_restore(flags);
}

void console_scroll_page(int dir) {
    console_scroll_lines(dir * (TEXT_H - 1));
}

void console_scroll_top(void) {
    console_scroll_lines(-(int)(total_lines > 0x7FFFFFFFu ? 0x7FFFFFFF : total_lines));
}

void console_scroll_bottom(void) {
    uint32_t flags = irq_save();
    following = true;
    render();
    irq_restore(flags);
}

bool console_is_scrolled(void) { return !following; }
