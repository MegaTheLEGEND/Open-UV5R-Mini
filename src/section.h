/* SECTION(".name"): the linker script's section for a variable or a function. A section name like ".ram2.rf" is an
 * ELF one, and macOS's compiler takes only "segment,section" names (Mach-O), so a host build on macOS (make check and
 * the tests' host programs) leaves the placement to its compiler. Every other build places it, as before. */
#ifndef SECTION_H
#define SECTION_H

#if defined(__APPLE__) && !defined(__PI32V2__)
#define SECTION(name)   /* a host build on macOS */
#else
#define SECTION(name) __attribute__((section(name)))
#endif

#endif
