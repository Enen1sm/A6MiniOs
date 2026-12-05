#include "kernel.h"
#include "interrupt.h"
#include "scheduler.h"
#include "proc.h"

void bootscreen_show(uint32_t magic);
void shell_run(void);

void kmain(uint32_t magic, uint32_t mbi) {
    (void)mbi;
    console_init();
    proc_init();
    proc_begin("kernel boot", PROC_KIND_SYSTEM);

    bootscreen_show(magic);

    /* ---- Interrupt + scheduler ---- */
    gdt_init();
    pic_init();
    idt_init();
    idt_set_gate(32, (uint32_t)irq0_stub);   /* IRQ0 = timer */

    scheduler_init();
    timer_init(TIMER_HZ);
    __asm__ volatile ("sti");

    proc_note("8 modul siap, shell aktif");
    proc_finish(0);

    shell_run();   /* shell = thread "main", ikut di-preempt */
}
