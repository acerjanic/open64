/*
 * elf.h for an IRIX host (Iridium's Open64 step 5), first on the IRIX-host
 * build's include path, ahead of IRIX's own <elf.h>.
 *
 * Open64 is written against glibc's <elf.h>.  IRIX's differs where it
 * matters to the compile: its Elf64_Rel and Elf64_Rela are the MIPS64
 * form (r_sym, r_ssym, r_type3, r_type2, r_type), where glibc's and the
 * generic ABI's have r_info, and its ELF64_R_SYM, ELF64_R_TYPE and
 * ELF64_R_INFO compose that form.  libelf's gelf, libdwarf's relocation
 * writer and dwarfdump use r_info.  Here IRIX's records keep their
 * layout under other names, and Elf64_Rel and Elf64_Rela are the
 * generic ABI's, as on a Linux host.  The back end writes assembly for
 * n32 (32-bit ELF), so no 64-bit relocation of an IRIX object is built
 * or read through these.
 *
 * It also gives the IA-64 relocation names Open64 uses, with the values
 * the IA-64 ELF ABI (and glibc's <elf.h>) give them: the one libunwind's
 * producer writes (dumpelf.c), and the four libdwarf's producer types its
 * relocations with on any Linux-configured host, MIPS targets included
 * (pro_util.h's Get_REL32_isa and the rest).  Left 0 they are R_MIPS_NONE,
 * and cgdwarf drops every relocation of .debug_info.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of version 2 of the GNU General Public License as
 * published by the Free Software Foundation.
 */
#ifndef IRIX_HOST_ELF_H
#define IRIX_HOST_ELF_H

#define Elf64_Rel	irix_Elf64_Rel
#define Elf64_Rela	irix_Elf64_Rela
#include_next <elf.h>
#undef Elf64_Rel
#undef Elf64_Rela

typedef struct {
	Elf64_Addr	r_offset;
	Elf64_Xword	r_info;
} Elf64_Rel;

typedef struct {
	Elf64_Addr	r_offset;
	Elf64_Xword	r_info;
	Elf64_Sxword	r_addend;
} Elf64_Rela;

#undef ELF64_R_SYM
#undef ELF64_R_TYPE
#undef ELF64_R_INFO
#define ELF64_R_SYM(i)		((i) >> 32)
#define ELF64_R_TYPE(i)		((i) & 0xffffffff)
#define ELF64_R_INFO(sym, type)	((((Elf64_Xword) (sym)) << 32) + (type))

#ifndef R_IA64_DIR32LSB
#define R_IA64_DIR32LSB		0x25
#define R_IA64_DIR64LSB		0x27
#define R_IA64_SEGREL32LSB	0x5d
#define R_IA64_SEGREL64LSB	0x5f
#endif
#ifndef R_IA64_SEGREL64MSB
#define R_IA64_SEGREL64MSB	0x5e
#endif

#endif /* IRIX_HOST_ELF_H */
