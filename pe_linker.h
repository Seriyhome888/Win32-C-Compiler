#ifndef PE_LINKER_H
#define PE_LINKER_H

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>

// Relocation entry matching emit.c COFF representation
typedef struct {
	unsigned int virtual_addr;
	int sym_index;
	unsigned short type; // 0x0006 = DIR32, 0x0014 = REL32
} PeObjReloc;

// Symbol entry matching emit.c COFF representation
typedef struct {
	char name[64];
	unsigned int value;
	short section_num;     // 0 = UNDEF/EXTERN, 1 = .text, 2 = .data
	unsigned short type;   // 0x20 = function, 0x00 = data/label
	unsigned char storage_class;
	int is_c_symbol;       // 1 = C symbol (leading '_' in COFF), 0 = internal label
} PeObjSym;

// In-memory compiled translation unit snapshot
typedef struct {
	unsigned char* text_data;
	int text_size;

	unsigned char* data_data;
	int data_size;

	PeObjReloc* text_relocs;
	int text_reloc_count;

	PeObjReloc* data_relocs;
	int data_reloc_count;

	PeObjSym* syms;
	int sym_count;
} PeObjModule;

// Links an array of compiled PeObjModule objects directly into a standalone Win32 PE32 .exe
int pe_link_modules(PeObjModule* modules, int module_count, const char* output_exe_path);

#endif
