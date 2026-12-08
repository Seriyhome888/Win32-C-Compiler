#include "pe_linker.h"
#include <stdlib.h>
#include <string.h>

#define PE_IMAGE_BASE          0x00400000u
#define PE_SECTION_ALIGNMENT   0x00001000u
#define PE_FILE_ALIGNMENT      0x00000200u

#define REL_I386_DIR32         0x0006
#define REL_I386_REL32         0x0014

#define SYM_CLASS_EXTERNAL     2
#define SYM_CLASS_STATIC       3

typedef struct {
	unsigned char* data;
	int size;
	int cap;
} PeBuf;

typedef struct {
	char name[64];
	int defined;           // 1 = defined in .text or .data, 0 = DLL import
	int section;           // 1 = .text, 2 = .data
	unsigned int offset;   // Offset within merged .text or .data
	int import_index;      // Index in import_syms if defined == 0
} GlobalSym;

typedef struct {
	char dll_name[32];     // "msvcrt.dll" or "kernel32.dll"
	char func_name[64];    // Unmangled DLL export name (e.g., "printf", "ExitProcess")
	int thunk_text_offset; // Offset in merged .text of 6-byte `jmp dword ptr [IAT]`
	int iat_rva;           // Filled when building .idata
} ImportEntry;

static void pe_buf_u8(PeBuf* b, unsigned char v) {
	if (b->size >= b->cap) {
		b->cap = (b->cap == 0) ? 2048 : (b->cap * 2);
		b->data = (unsigned char*)realloc(b->data, (size_t)b->cap);
		if (!b->data) { fprintf(stderr, "PE Linker Error: Out of memory.\n"); exit(1); }
	}
	b->data[b->size++] = v;
}

static void pe_buf_u16(PeBuf* b, unsigned short v) {
	pe_buf_u8(b, (unsigned char)(v & 0xFF));
	pe_buf_u8(b, (unsigned char)((v >> 8) & 0xFF));
}

static void pe_buf_u32(PeBuf* b, unsigned int v) {
	pe_buf_u8(b, (unsigned char)(v & 0xFF));
	pe_buf_u8(b, (unsigned char)((v >> 8) & 0xFF));
	pe_buf_u8(b, (unsigned char)((v >> 16) & 0xFF));
	pe_buf_u8(b, (unsigned char)((v >> 24) & 0xFF));
}

static void pe_buf_bytes(PeBuf* b, const void* src, int len) {
	const unsigned char* p = (const unsigned char*)src;
	for (int i = 0; i < len; i++) pe_buf_u8(b, p[i]);
}

static void pe_buf_pad_to(PeBuf* b, int target_size) {
	while (b->size < target_size) pe_buf_u8(b, 0);
}

static void pe_patch_u32(unsigned char* buf, int offset, unsigned int val) {
	buf[offset + 0] = (unsigned char)(val & 0xFF);
	buf[offset + 1] = (unsigned char)((val >> 8) & 0xFF);
	buf[offset + 2] = (unsigned char)((val >> 16) & 0xFF);
	buf[offset + 3] = (unsigned char)((val >> 24) & 0xFF);
}

static unsigned int pe_read_u32(const unsigned char* buf, int offset) {
	return ((unsigned int)buf[offset + 0]) |
		(((unsigned int)buf[offset + 1]) << 8) |
		(((unsigned int)buf[offset + 2]) << 16) |
		(((unsigned int)buf[offset + 3]) << 24);
}

static unsigned int align_up_u32(unsigned int val, unsigned int align) {
	return (val + align - 1u) & ~(align - 1u);
}

static GlobalSym* g_syms = NULL;
static int g_sym_count = 0, g_sym_cap = 0;

static ImportEntry* g_imports = NULL;
static int g_import_count = 0, g_import_cap = 0;

static int find_global_sym(const char* name) {
	for (int i = 0; i < g_sym_count; i++) {
		if (strcmp(g_syms[i].name, name) == 0) return i;
	}
	return -1;
}

static int add_or_get_global_sym(const char* name) {
	int idx = find_global_sym(name);
	if (idx != -1) return idx;
	if (g_sym_count >= g_sym_cap) {
		g_sym_cap = (g_sym_cap == 0) ? 256 : (g_sym_cap * 2);
		g_syms = (GlobalSym*)realloc(g_syms, sizeof(GlobalSym) * (size_t)g_sym_cap);
	}
	idx = g_sym_count++;
	memset(&g_syms[idx], 0, sizeof(GlobalSym));
	strncpy(g_syms[idx].name, name, sizeof(g_syms[idx].name) - 1);
	g_syms[idx].import_index = -1;
	return idx;
}

static int add_or_get_import(const char* dll_name, const char* func_name) {
	for (int i = 0; i < g_import_count; i++) {
		if (strcmp(g_imports[i].dll_name, dll_name) == 0 &&
			strcmp(g_imports[i].func_name, func_name) == 0) {
			return i;
		}
	}
	if (g_import_count >= g_import_cap) {
		g_import_cap = (g_import_cap == 0) ? 128 : (g_import_cap * 2);
		g_imports = (ImportEntry*)realloc(g_imports, sizeof(ImportEntry) * (size_t)g_import_cap);
	}
	int idx = g_import_count++;
	memset(&g_imports[idx], 0, sizeof(ImportEntry));
	strncpy(g_imports[idx].dll_name, dll_name, sizeof(g_imports[idx].dll_name) - 1);
	strncpy(g_imports[idx].func_name, func_name, sizeof(g_imports[idx].func_name) - 1);
	g_imports[idx].thunk_text_offset = -1;
	return idx;
}

static const char* classify_win32_dll(const char* c_func_name) {
	if (strcmp(c_func_name, "ExitProcess") == 0 ||
		strcmp(c_func_name, "GetCommandLineA") == 0 ||
		strcmp(c_func_name, "GetStdHandle") == 0) {
		return "kernel32.dll";
	}
	return "msvcrt.dll";
}

static const char* map_dll_export_name(const char* c_func_name) {
	if (strcmp(c_func_name, "snprintf") == 0) {
		return "_snprintf";
	}
	if (strcmp(c_func_name, "__acrt_iob_func") == 0) {
		return "__iob_func";
	}
	return c_func_name;
}

int pe_link_modules(PeObjModule* modules, int module_count, const char* output_exe_path) {
	g_sym_count = 0;
	g_import_count = 0;

	PeBuf merged_text = { 0 };
	PeBuf merged_data = { 0 };

	int* mod_text_base = (int*)calloc((size_t)module_count, sizeof(int));
	int* mod_data_base = (int*)calloc((size_t)module_count, sizeof(int));

	// 1. Reserve 80 bytes at start of .text for _mainCRTStartup entry stub
	int crt_entry_offset = 0;
	for (int i = 0; i < 80; i++) pe_buf_u8(&merged_text, 0x90);

	// 2. Merge .text and .data sections across all modules
	for (int m = 0; m < module_count; m++) {
		while ((merged_text.size % 16) != 0) pe_buf_u8(&merged_text, 0x90);
		mod_text_base[m] = merged_text.size;
		if (modules[m].text_size > 0) {
			pe_buf_bytes(&merged_text, modules[m].text_data, modules[m].text_size);
		}

		while ((merged_data.size % 4) != 0) pe_buf_u8(&merged_data, 0x00);
		mod_data_base[m] = merged_data.size;
		if (modules[m].data_size > 0) {
			pe_buf_bytes(&merged_data, modules[m].data_data, modules[m].data_size);
		}
	}

	// 3. Register all defined external (PUBLIC) symbols across modules
	for (int m = 0; m < module_count; m++) {
		for (int s = 0; s < modules[m].sym_count; s++) {
			PeObjSym* sym = &modules[m].syms[s];
			if (sym->section_num > 0 && sym->storage_class == SYM_CLASS_EXTERNAL) {
				int gidx = add_or_get_global_sym(sym->name);
				if (g_syms[gidx].defined) {
					fprintf(stderr, "PE Linker Error: Duplicate public symbol '%s'.\n", sym->name);
					return 0;
				}
				g_syms[gidx].defined = 1;
				g_syms[gidx].section = sym->section_num;
				g_syms[gidx].offset = sym->value +
					(unsigned int)((sym->section_num == 1) ? mod_text_base[m] : mod_data_base[m]);
			}
		}
	}

	// Verify 'main' exists
	int main_sym_idx = find_global_sym("main");
	if (main_sym_idx == -1 || !g_syms[main_sym_idx].defined) {
		fprintf(stderr, "PE Linker Error: Unresolved entry point 'main'.\n");
		return 0;
	}

	// 4. Register mandatory CRT startup imports (__set_app_type, __getmainargs, ExitProcess)
	int imp_setapptype = add_or_get_import("msvcrt.dll", "__set_app_type");
	int imp_getmainargs = add_or_get_import("msvcrt.dll", "__getmainargs");
	int imp_exit = add_or_get_import("kernel32.dll", "ExitProcess");

	// 5. Discover all unresolved external symbols and create DLL import entries
	for (int m = 0; m < module_count; m++) {
		for (int s = 0; s < modules[m].sym_count; s++) {
			PeObjSym* sym = &modules[m].syms[s];
			if (sym->section_num == 0) {
				int gidx = add_or_get_global_sym(sym->name);
				if (!g_syms[gidx].defined && g_syms[gidx].import_index == -1) {
					const char* dll = classify_win32_dll(sym->name);
					g_syms[gidx].import_index = add_or_get_import(dll, sym->name);
				}
			}
		}
	}

	// 6. Emit thunks in .text for every imported function
	while ((merged_text.size % 4) != 0) pe_buf_u8(&merged_text, 0x90);
	for (int i = 0; i < g_import_count; i++) {
		g_imports[i].thunk_text_offset = merged_text.size;
		if (strcmp(g_imports[i].func_name, "__acrt_iob_func") == 0) {
			// Adapter: call dword ptr [IAT] (__iob_func); mov ecx, [esp+4]; shl ecx, 5; add eax, ecx; ret
			pe_buf_u8(&merged_text, 0xFF); pe_buf_u8(&merged_text, 0x15); pe_buf_u32(&merged_text, 0); // +2: IAT VA
			pe_buf_u8(&merged_text, 0x8B); pe_buf_u8(&merged_text, 0x4C); pe_buf_u8(&merged_text, 0x24); pe_buf_u8(&merged_text, 0x04);
			pe_buf_u8(&merged_text, 0xC1); pe_buf_u8(&merged_text, 0xE1); pe_buf_u8(&merged_text, 0x05);
			pe_buf_u8(&merged_text, 0x01); pe_buf_u8(&merged_text, 0xC8);
			pe_buf_u8(&merged_text, 0xC3);
		}
		else {
			pe_buf_u8(&merged_text, 0xFF);
			pe_buf_u8(&merged_text, 0x25);
			pe_buf_u32(&merged_text, 0); // +2: IAT VA
		}
	}

	// 7. Compute Section RVAs
	unsigned int text_rva = 0x1000u;
	unsigned int text_vsize = (unsigned int)merged_text.size;
	unsigned int data_rva = text_rva + align_up_u32(text_vsize > 0 ? text_vsize : 1u, PE_SECTION_ALIGNMENT);
	unsigned int data_vsize = (unsigned int)merged_data.size;
	unsigned int idata_rva = data_rva + align_up_u32(data_vsize > 0 ? data_vsize : 1u, PE_SECTION_ALIGNMENT);

	// 8. Build .idata section (Import Directory Table + ILTs + IATs + Hint/Name entries)
	int msvcrt_indices[512], msvcrt_cnt = 0;
	int ucrt_indices[32], ucrt_cnt = 0;
	int kern_indices[64], kern_cnt = 0;
	for (int i = 0; i < g_import_count; i++) {
		if (strcmp(g_imports[i].dll_name, "kernel32.dll") == 0) {
			if (kern_cnt < 64) kern_indices[kern_cnt++] = i;
		}
		else if (strcmp(g_imports[i].dll_name, "ucrtbase.dll") == 0) {
			if (ucrt_cnt < 32) ucrt_indices[ucrt_cnt++] = i;
		}
		else {
			if (msvcrt_cnt < 512) msvcrt_indices[msvcrt_cnt++] = i;
		}
	}

	int dll_count = (msvcrt_cnt > 0 ? 1 : 0) + (ucrt_cnt > 0 ? 1 : 0) + (kern_cnt > 0 ? 1 : 0);
	PeBuf idata_buf = { 0 };

	int idt_size = (dll_count + 1) * 20;
	int msvcrt_ilt_off = idt_size;
	int ucrt_ilt_off = msvcrt_ilt_off + (msvcrt_cnt > 0 ? (msvcrt_cnt + 1) * 4 : 0);
	int kern_ilt_off = ucrt_ilt_off + (ucrt_cnt > 0 ? (ucrt_cnt + 1) * 4 : 0);
	int msvcrt_iat_off = kern_ilt_off + (kern_cnt > 0 ? (kern_cnt + 1) * 4 : 0);
	int ucrt_iat_off = msvcrt_iat_off + (msvcrt_cnt > 0 ? (msvcrt_cnt + 1) * 4 : 0);
	int kern_iat_off = ucrt_iat_off + (ucrt_cnt > 0 ? (ucrt_cnt + 1) * 4 : 0);
	int names_start_off = kern_iat_off + (kern_cnt > 0 ? (kern_cnt + 1) * 4 : 0);

	pe_buf_pad_to(&idata_buf, names_start_off);

	int msvcrt_dll_name_off = 0, ucrt_dll_name_off = 0, kern_dll_name_off = 0;
	if (msvcrt_cnt > 0) { msvcrt_dll_name_off = idata_buf.size; pe_buf_bytes(&idata_buf, "msvcrt.dll", 11); }
	if (ucrt_cnt > 0) { ucrt_dll_name_off = idata_buf.size; pe_buf_bytes(&idata_buf, "ucrtbase.dll", 13); }
	if (kern_cnt > 0) { kern_dll_name_off = idata_buf.size; pe_buf_bytes(&idata_buf, "kernel32.dll", 13); }

	for (int k = 0; k < msvcrt_cnt; k++) {
		int imp_idx = msvcrt_indices[k];
		if ((idata_buf.size & 1) != 0) pe_buf_u8(&idata_buf, 0);
		unsigned int hn_rva = idata_rva + (unsigned int)idata_buf.size;
		pe_buf_u16(&idata_buf, 0);
		const char* exp_name = map_dll_export_name(g_imports[imp_idx].func_name);
		int flen = (int)strlen(exp_name) + 1;
		pe_buf_bytes(&idata_buf, exp_name, flen);

		pe_patch_u32(idata_buf.data, msvcrt_ilt_off + k * 4, hn_rva);
		pe_patch_u32(idata_buf.data, msvcrt_iat_off + k * 4, hn_rva);
		g_imports[imp_idx].iat_rva = (int)(idata_rva + (unsigned int)(msvcrt_iat_off + k * 4));
	}
	for (int k = 0; k < ucrt_cnt; k++) {
		int imp_idx = ucrt_indices[k];
		if ((idata_buf.size & 1) != 0) pe_buf_u8(&idata_buf, 0);
		unsigned int hn_rva = idata_rva + (unsigned int)idata_buf.size;
		pe_buf_u16(&idata_buf, 0);
		const char* exp_name = map_dll_export_name(g_imports[imp_idx].func_name);
		int flen = (int)strlen(exp_name) + 1;
		pe_buf_bytes(&idata_buf, exp_name, flen);

		pe_patch_u32(idata_buf.data, ucrt_ilt_off + k * 4, hn_rva);
		pe_patch_u32(idata_buf.data, ucrt_iat_off + k * 4, hn_rva);
		g_imports[imp_idx].iat_rva = (int)(idata_rva + (unsigned int)(ucrt_iat_off + k * 4));
	}
	for (int k = 0; k < kern_cnt; k++) {
		int imp_idx = kern_indices[k];
		if ((idata_buf.size & 1) != 0) pe_buf_u8(&idata_buf, 0);
		unsigned int hn_rva = idata_rva + (unsigned int)idata_buf.size;
		pe_buf_u16(&idata_buf, 0);
		const char* exp_name = map_dll_export_name(g_imports[imp_idx].func_name);
		int flen = (int)strlen(exp_name) + 1;
		pe_buf_bytes(&idata_buf, exp_name, flen);

		pe_patch_u32(idata_buf.data, kern_ilt_off + k * 4, hn_rva);
		pe_patch_u32(idata_buf.data, kern_iat_off + k * 4, hn_rva);
		g_imports[imp_idx].iat_rva = (int)(idata_rva + (unsigned int)(kern_iat_off + k * 4));
	}

	int desc_off = 0;
	if (msvcrt_cnt > 0) {
		pe_patch_u32(idata_buf.data, desc_off + 0, idata_rva + (unsigned int)msvcrt_ilt_off);
		pe_patch_u32(idata_buf.data, desc_off + 12, idata_rva + (unsigned int)msvcrt_dll_name_off);
		pe_patch_u32(idata_buf.data, desc_off + 16, idata_rva + (unsigned int)msvcrt_iat_off);
		desc_off += 20;
	}
	if (ucrt_cnt > 0) {
		pe_patch_u32(idata_buf.data, desc_off + 0, idata_rva + (unsigned int)ucrt_ilt_off);
		pe_patch_u32(idata_buf.data, desc_off + 12, idata_rva + (unsigned int)ucrt_dll_name_off);
		pe_patch_u32(idata_buf.data, desc_off + 16, idata_rva + (unsigned int)ucrt_iat_off);
		desc_off += 20;
	}
	if (kern_cnt > 0) {
		pe_patch_u32(idata_buf.data, desc_off + 0, idata_rva + (unsigned int)kern_ilt_off);
		pe_patch_u32(idata_buf.data, desc_off + 12, idata_rva + (unsigned int)kern_dll_name_off);
		pe_patch_u32(idata_buf.data, desc_off + 16, idata_rva + (unsigned int)kern_iat_off);
		desc_off += 20;
	}

	// 9. Patch all IAT VAs into the jmp dword ptr [IAT] thunks in .text
	for (int i = 0; i < g_import_count; i++) {
		unsigned int iat_va = PE_IMAGE_BASE + (unsigned int)g_imports[i].iat_rva;
		pe_patch_u32(merged_text.data, g_imports[i].thunk_text_offset + 2, iat_va);
	}

	// 10. Assemble _mainCRTStartup at .text offset 0 (fits inside 80-byte reservation)
	{
		int p = crt_entry_offset;
		// Align stack to 16 bytes
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xE4; merged_text.data[p++] = 0xF0; // and esp, -16

		// Call __set_app_type(1) (_CONSOLE_APP = 1) to initialize msvcrt.dll stdio
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xEC; merged_text.data[p++] = 0x0C; // sub esp, 12 (16-byte align)
		merged_text.data[p++] = 0x6A; merged_text.data[p++] = 0x01;                               // push 1 (_CONSOLE_APP)
		merged_text.data[p++] = 0xE8;                                                             // call __set_app_type
		int rel_sat = g_imports[imp_setapptype].thunk_text_offset - (p + 4);
		pe_patch_u32(merged_text.data, p, (unsigned int)rel_sat); p += 4;
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xC4; merged_text.data[p++] = 0x10; // add esp, 16

		// Allocate 32 bytes of scratch space:
		// [esp+0] = argc, [esp+4] = argv, [esp+8] = env, [esp+12] = startinfo
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xEC; merged_text.data[p++] = 0x20; // sub esp, 32

		// Push arguments for __getmainargs(&argc, &argv, &env, 0, &startinfo) right-to-left:
		merged_text.data[p++] = 0x8D; merged_text.data[p++] = 0x44; merged_text.data[p++] = 0x24; merged_text.data[p++] = 0x0C; // lea eax, [esp+12] (&startinfo)
		merged_text.data[p++] = 0x50;                                                                                         // push eax
		merged_text.data[p++] = 0x6A; merged_text.data[p++] = 0x00;                                                           // push 0 (doWildCard = 0)
		merged_text.data[p++] = 0x8D; merged_text.data[p++] = 0x44; merged_text.data[p++] = 0x24; merged_text.data[p++] = 0x10; // lea eax, [esp+16] (&env)
		merged_text.data[p++] = 0x50;                                                                                         // push eax
		merged_text.data[p++] = 0x8D; merged_text.data[p++] = 0x44; merged_text.data[p++] = 0x24; merged_text.data[p++] = 0x10; // lea eax, [esp+16] (&argv)
		merged_text.data[p++] = 0x50;                                                                                         // push eax
		merged_text.data[p++] = 0x8D; merged_text.data[p++] = 0x44; merged_text.data[p++] = 0x24; merged_text.data[p++] = 0x10; // lea eax, [esp+16] (&argc)
		merged_text.data[p++] = 0x50;                                                                                         // push eax

		merged_text.data[p++] = 0xE8; // call __getmainargs
		int rel_gma = g_imports[imp_getmainargs].thunk_text_offset - (p + 4);
		pe_patch_u32(merged_text.data, p, (unsigned int)rel_gma); p += 4;
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xC4; merged_text.data[p++] = 0x14; // add esp, 20 (cdecl cleanup)

		// Load populated argc ([esp+0]) and argv ([esp+4]) and call main(argc, argv)
		merged_text.data[p++] = 0x8B; merged_text.data[p++] = 0x74; merged_text.data[p++] = 0x24; merged_text.data[p++] = 0x04; // mov esi, [esp+4] (argv)
		merged_text.data[p++] = 0x8B; merged_text.data[p++] = 0x3C; merged_text.data[p++] = 0x24;                               // mov edi, [esp+0] (argc)
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xEC; merged_text.data[p++] = 0x08;                               // sub esp, 8 (16-byte align)
		merged_text.data[p++] = 0x56;                                                                                           // push esi (argv)
		merged_text.data[p++] = 0x57;                                                                                           // push edi (argc)
		merged_text.data[p++] = 0xE8;                                                                                           // call main
		int rel_main = (int)g_syms[main_sym_idx].offset - (p + 4);
		pe_patch_u32(merged_text.data, p, (unsigned int)rel_main); p += 4;
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xC4; merged_text.data[p++] = 0x10;                               // add esp, 16

		// Push return code (eax) and call ExitProcess
		merged_text.data[p++] = 0x83; merged_text.data[p++] = 0xEC; merged_text.data[p++] = 0x0C;                               // sub esp, 12
		merged_text.data[p++] = 0x50;                                                                                           // push eax
		merged_text.data[p++] = 0xE8;                                                                                           // call ExitProcess
		int rel_exit = g_imports[imp_exit].thunk_text_offset - (p + 4);
		pe_patch_u32(merged_text.data, p, (unsigned int)rel_exit); p += 4;
	}

	// 11. Apply all .text and .data relocations across all modules
	for (int m = 0; m < module_count; m++) {
		for (int r = 0; r < modules[m].text_reloc_count; r++) {
			PeObjReloc* rel = &modules[m].text_relocs[r];
			PeObjSym* sym = &modules[m].syms[rel->sym_index];
			int patch_off = mod_text_base[m] + (int)rel->virtual_addr;
			unsigned int target_rva = 0;
			if (sym->section_num > 0) {
				target_rva = ((sym->section_num == 1) ? text_rva : data_rva) +
					(unsigned int)((sym->section_num == 1) ? mod_text_base[m] : mod_data_base[m]) +
					sym->value;
			}
			else {
				int gidx = find_global_sym(sym->name);
				if (gidx == -1) {
					fprintf(stderr, "PE Linker Error: Unresolved symbol '%s'.\n", sym->name);
					return 0;
				}
				if (g_syms[gidx].defined) {
					target_rva = ((g_syms[gidx].section == 1) ? text_rva : data_rva) + g_syms[gidx].offset;
				}
				else {
					int imp_idx = g_syms[gidx].import_index;
					target_rva = text_rva + (unsigned int)g_imports[imp_idx].thunk_text_offset;
				}
			}
			if (rel->type == REL_I386_DIR32) {
				unsigned int addend = pe_read_u32(merged_text.data, patch_off);
				pe_patch_u32(merged_text.data, patch_off, PE_IMAGE_BASE + target_rva + addend);
			}
			else if (rel->type == REL_I386_REL32) {
				unsigned int patch_rva = text_rva + (unsigned int)patch_off;
				int disp = (int)target_rva - (int)(patch_rva + 4u);
				pe_patch_u32(merged_text.data, patch_off, (unsigned int)disp);
			}
		}
		for (int r = 0; r < modules[m].data_reloc_count; r++) {
			PeObjReloc* rel = &modules[m].data_relocs[r];
			PeObjSym* sym = &modules[m].syms[rel->sym_index];
			int patch_off = mod_data_base[m] + (int)rel->virtual_addr;
			unsigned int target_rva = 0;
			if (sym->section_num > 0) {
				target_rva = ((sym->section_num == 1) ? text_rva : data_rva) +
					(unsigned int)((sym->section_num == 1) ? mod_text_base[m] : mod_data_base[m]) +
					sym->value;
			}
			else {
				int gidx = find_global_sym(sym->name);
				if (gidx == -1) {
					fprintf(stderr, "PE Linker Error: Unresolved data symbol '%s'.\n", sym->name);
					return 0;
				}
				if (g_syms[gidx].defined) {
					target_rva = ((g_syms[gidx].section == 1) ? text_rva : data_rva) + g_syms[gidx].offset;
				}
				else {
					int imp_idx = g_syms[gidx].import_index;
					target_rva = text_rva + (unsigned int)g_imports[imp_idx].thunk_text_offset;
				}
			}
			if (rel->type == REL_I386_DIR32) {
				unsigned int addend = pe_read_u32(merged_data.data, patch_off);
				pe_patch_u32(merged_data.data, patch_off, PE_IMAGE_BASE + target_rva + addend);
			}
		}
	}
	// 12. Serialize PE32 Executable File
	unsigned int idata_vsize = (unsigned int)idata_buf.size;
	unsigned int size_of_image = idata_rva + align_up_u32(idata_vsize > 0 ? idata_vsize : 1u, PE_SECTION_ALIGNMENT);
	unsigned int headers_raw_size = 0x200u;
	unsigned int text_raw_size = align_up_u32(text_vsize > 0 ? text_vsize : 1u, PE_FILE_ALIGNMENT);
	unsigned int data_raw_size = align_up_u32(data_vsize > 0 ? data_vsize : 1u, PE_FILE_ALIGNMENT);
	unsigned int idata_raw_size = align_up_u32(idata_vsize > 0 ? idata_vsize : 1u, PE_FILE_ALIGNMENT);
	unsigned int text_raw_ptr = headers_raw_size;
	unsigned int data_raw_ptr = text_raw_ptr + text_raw_size;
	unsigned int idata_raw_ptr = data_raw_ptr + data_raw_size;
	PeBuf pe = { 0 };
	// DOS Header (128 bytes)
	pe_buf_u16(&pe, 0x5A4D);
	pe_buf_pad_to(&pe, 0x3C);
	pe_buf_u32(&pe, 0x80);
	pe_buf_pad_to(&pe, 0x80);
	// PE Signature + COFF File Header (24 bytes)
	pe_buf_u32(&pe, 0x00004550u);
	pe_buf_u16(&pe, 0x014Cu);
	pe_buf_u16(&pe, 3);
	pe_buf_u32(&pe, 0);
	pe_buf_u32(&pe, 0);
	pe_buf_u32(&pe, 0);
	pe_buf_u16(&pe, 0x00E0u);
	pe_buf_u16(&pe, 0x0103u);
	// PE32 Optional Header (224 bytes)
	pe_buf_u16(&pe, 0x010Bu);
	pe_buf_u8(&pe, 14);
	pe_buf_u8(&pe, 0);
	pe_buf_u32(&pe, text_raw_size);
	pe_buf_u32(&pe, data_raw_size + idata_raw_size);
	pe_buf_u32(&pe, 0);
	pe_buf_u32(&pe, text_rva + (unsigned int)crt_entry_offset);
	pe_buf_u32(&pe, text_rva);
	pe_buf_u32(&pe, data_rva);
	pe_buf_u32(&pe, PE_IMAGE_BASE);
	pe_buf_u32(&pe, PE_SECTION_ALIGNMENT);
	pe_buf_u32(&pe, PE_FILE_ALIGNMENT);
	pe_buf_u16(&pe, 6);
	pe_buf_u16(&pe, 0);
	pe_buf_u16(&pe, 0);
	pe_buf_u16(&pe, 0);
	pe_buf_u16(&pe, 6);
	pe_buf_u16(&pe, 0);
	pe_buf_u32(&pe, 0);
	pe_buf_u32(&pe, size_of_image);
	pe_buf_u32(&pe, headers_raw_size);
	pe_buf_u32(&pe, 0);
	pe_buf_u16(&pe, 3);
	pe_buf_u16(&pe, 0);
	pe_buf_u32(&pe, 0x00800000u); // SizeOfStackReserve (8 MB)
	pe_buf_u32(&pe, 0x00010000u); // SizeOfStackCommit (64 KB)
	pe_buf_u32(&pe, 0x00100000u); // SizeOfHeapReserve (1 MB)
	pe_buf_u32(&pe, 0x00010000u); // SizeOfHeapCommit (64 KB)
	pe_buf_u32(&pe, 0);
	pe_buf_u32(&pe, 16);

	for (int d = 0; d < 16; d++) {
		if (d == 1) {
			pe_buf_u32(&pe, idata_rva);
			pe_buf_u32(&pe, (unsigned int)(dll_count * 20));
		}
		else if (d == 12 && names_start_off > msvcrt_iat_off) {
			pe_buf_u32(&pe, idata_rva + (unsigned int)msvcrt_iat_off);
			pe_buf_u32(&pe, (unsigned int)(names_start_off - msvcrt_iat_off));
		}
		else {
			pe_buf_u32(&pe, 0);
			pe_buf_u32(&pe, 0);
		}
	}

	// Section Header 1: .text
	pe_buf_bytes(&pe, ".text\0\0\0", 8);
	pe_buf_u32(&pe, text_vsize);
	pe_buf_u32(&pe, text_rva);
	pe_buf_u32(&pe, text_raw_size);
	pe_buf_u32(&pe, text_raw_ptr);
	pe_buf_u32(&pe, 0); pe_buf_u32(&pe, 0); pe_buf_u16(&pe, 0); pe_buf_u16(&pe, 0);
	pe_buf_u32(&pe, 0x60000020u);
	// Section Header 2: .data
	pe_buf_bytes(&pe, ".data\0\0\0", 8);
	pe_buf_u32(&pe, data_vsize);
	pe_buf_u32(&pe, data_rva);
	pe_buf_u32(&pe, data_raw_size);
	pe_buf_u32(&pe, data_raw_ptr);
	pe_buf_u32(&pe, 0); pe_buf_u32(&pe, 0); pe_buf_u16(&pe, 0); pe_buf_u16(&pe, 0);
	pe_buf_u32(&pe, 0xC0000040u);
	// Section Header 3: .idata
	pe_buf_bytes(&pe, ".idata\0\0", 8);
	pe_buf_u32(&pe, idata_vsize);
	pe_buf_u32(&pe, idata_rva);
	pe_buf_u32(&pe, idata_raw_size);
	pe_buf_u32(&pe, idata_raw_ptr);
	pe_buf_u32(&pe, 0); pe_buf_u32(&pe, 0); pe_buf_u16(&pe, 0); pe_buf_u16(&pe, 0);
	pe_buf_u32(&pe, 0xC0000040u);
	pe_buf_pad_to(&pe, (int)text_raw_ptr);
	if (merged_text.size > 0) pe_buf_bytes(&pe, merged_text.data, merged_text.size);
	pe_buf_pad_to(&pe, (int)data_raw_ptr);
	if (merged_data.size > 0) pe_buf_bytes(&pe, merged_data.data, merged_data.size);
	pe_buf_pad_to(&pe, (int)idata_raw_ptr);
	if (idata_buf.size > 0) pe_buf_bytes(&pe, idata_buf.data, idata_buf.size);
	pe_buf_pad_to(&pe, (int)(idata_raw_ptr + idata_raw_size));
	FILE* out = fopen(output_exe_path, "wb");
	if (!out) {
		fprintf(stderr, "PE Linker Error: Could not create executable '%s'.\n", output_exe_path);
		return 0;
	}
	fwrite(pe.data, 1, (size_t)pe.size, out);
	fclose(out);
	free(pe.data);
	free(merged_text.data);
	free(merged_data.data);
	free(idata_buf.data);
	free(mod_text_base);
	free(mod_data_base);
	return 1;
}