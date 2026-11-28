/* Open-UV5R-Mini: the core's start-up, at 0x01E00100 (where the bootloader jumps). The same set-up as src/start.S,
 * which the system runs again for itself: the boot record's fields to 0xD920, the stacks, RAM code, .data, .bss. The
 * record's address (r0, kept in r4) goes on to the system. */
	.section .entry,"ax"
	.globl _start
_start:
	r4 = r0
	r1 = 0xD920
	r3_r2 = d[r0+4]
	d[r1+16] = r3_r2
	r2 = [r0+0]
	r3 = [r2+8]
	[r1+24] = r3
	r2 = b[r2+13] (u)
	b[r1+0] = r2
	r2 = h[r0+12] (u)
	h[r1+28] = r2
	r2 = h[r0+14] (u)
	h[r1+30] = r2
	r3_r2 = d[r0+16]
	d[r1+32] = r3_r2
	sp = 0xD910
	ssp = irq_stack_top
	r1 = __ramfunc_load            /* RAM code: copy to RAM (run address - 0x02000000) */
	r2 = __ramfunc_start
	r3 = __ramfunc_end
	r0 = 0x02000000
	r2 = r2 - r0
	r3 = r3 - r0
6:	if (r2 >= r3) goto 7f
	r0 = [r1+0]
	[r2+0] = r0
	r1 = r1 + 4
	r2 = r2 + 4
	goto 6b
7:	r1 = __data_load
	r2 = __data_start
	r3 = __data_end
1:	if (r2 >= r3) goto 2f
	r0 = [r1+0]
	[r2+0] = r0
	r1 = r1 + 4
	r2 = r2 + 4
	goto 1b
2:	r2 = __bss_start
	r3 = __bss_end
	r0 = 0
3:	if (r2 >= r3) goto 4f
	[r2+0] = r0
	r2 = r2 + 4
	goto 3b
4:	r0 = r4
	call CORE_Main
5:	goto 5b

/* the interrupt stack (ssp): the core uses no interrupts */
	.section .bss.irq_stack,"aw",@nobits
	.balign 8
irq_stack:
	.space 512
	.globl irq_stack_top
irq_stack_top:
