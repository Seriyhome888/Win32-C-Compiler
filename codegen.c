#include "cc.h"
#include <stdarg.h>

#define MAX_SPILLS 8192 
static int spill_base_offset = 0;

#define MAX_LITERAL_BUFFER 512
typedef struct {
	int id;
	int is_float; // 0 = string, 1 = float, 2 = double
	double float_val;
	char str_val[512]; // Sized character array buffer bounds protection
	int str_len;
} LiteralEntry;

static LiteralEntry literal_pool[MAX_LITERAL_BUFFER];
static int literal_pool_count = 0;

static void emit_real8_literal(double val) {
	char buf[64];
	snprintf(buf, sizeof(buf), "%.17g", val);
	if (!strchr(buf, '.') && !strchr(buf, 'e') && !strchr(buf, 'E')) {
		strcat(buf, ".0");
	}
	printf("%s", buf);
}

void add_buffered_double(int id, double val) {
	if (literal_pool_count >= MAX_LITERAL_BUFFER) return;
	literal_pool[literal_pool_count].id = id;
	literal_pool[literal_pool_count].is_float = 2;
	literal_pool[literal_pool_count].float_val = val;
	literal_pool_count++;
}

void add_buffered_float(int id, double val) {
	if (literal_pool_count >= MAX_LITERAL_BUFFER) return;
	literal_pool[literal_pool_count].id = id;
	literal_pool[literal_pool_count].is_float = 1;
	literal_pool[literal_pool_count].float_val = val;
	literal_pool_count++;
}

void add_buffered_string(int id, const char* str, int len) {
	if (literal_pool_count >= MAX_LITERAL_BUFFER) return;
	if (len > 511) len = 511;
	literal_pool[literal_pool_count].id = id;
	literal_pool[literal_pool_count].is_float = 0;
	memcpy(literal_pool[literal_pool_count].str_val, str, len);
	literal_pool[literal_pool_count].str_val[len] = '\0';
	literal_pool[literal_pool_count].str_len = len;
	literal_pool_count++;
}

void emit_external_declarations(void) {
	Symbol* sym = sym_table;
	printf("\n; --- DYNAMIC EXTERNAL SYMBOL REGISTRY --- \n");
	while (sym) {
		if (sym->is_extern) {
			if (!sym->is_global_var) {
				printf("extern %s:proc\n", sym->name);
			}
			else if (sym->type.is_array || sym->type.kind == TYPE_STRUCT || sym->type.kind == TYPE_UNION) {
				printf("extern %s:byte\n", sym->asm_label);
			}
			else if (sym->type.kind == TYPE_CHAR && sym->type.base_type == NULL) {
				printf("extern %s:byte\n", sym->asm_label);
			}
			else if (sym->type.kind == TYPE_FLOAT && sym->type.base_type == NULL) {
				printf("extern %s:real4\n", sym->asm_label);
			}
			else if (sym->type.kind == TYPE_SHORT && sym->type.base_type == NULL) {
				printf("extern %s:word\n", sym->asm_label);
			}
			else if (sym->type.kind == TYPE_DOUBLE && sym->type.base_type == NULL) {
				printf("extern %s:real8\n", sym->asm_label);
			}
			else {
				printf("extern %s:dword\n", sym->asm_label);
			}
		}
		sym = sym->next;
	}
}

// Global invocation pipeline to flush out data cleanly at program teardown
void flush_global_data_segment(void) {
	if (literal_pool_count == 0) return;
	printf("\n.data\n");
	for (int i = 0; i < literal_pool_count; i++) {
		if (literal_pool[i].is_float == 2) {
			printf("dbl_lbl_%d REAL8 ", literal_pool[i].id);
			emit_real8_literal(literal_pool[i].float_val);
			printf("\n");
		}
		else if (literal_pool[i].is_float == 1) {
			printf("flt_lbl_%d REAL4 %f\n", literal_pool[i].id, literal_pool[i].float_val);
		}
		else {
			printf("str_lbl_%d DB ", literal_pool[i].id);
			int in_quotes = 0;
			int first_item = 1;

			for (int j = 0; j < literal_pool[i].str_len; j++) {
				unsigned char c = (unsigned char)literal_pool[i].str_val[j];

				// Emit printable ASCII (excluding double-quote '"' and backslash '\') inside quotes
				if (c >= 32 && c <= 126 && c != '"' && c != '\\') {
					if (!in_quotes) {
						if (!first_item) printf(", ");
						putchar('"');
						in_quotes = 1;
						first_item = 0;
					}
					putchar(c);
				}
				else {
					if (in_quotes) {
						putchar('"');
						in_quotes = 0;
					}
					if (!first_item) printf(", ");
					printf("%u", (unsigned int)c);
					first_item = 0;
				}
			}

			if (in_quotes) {
				putchar('"');
			}
			if (!first_item) {
				printf(", 0\n");
			}
			else {
				printf("0\n"); // Empty string "" -> DB 0
			}
		}
	}
}

void emit_global_variables(void) {
	Symbol* sym = sym_table;
	int has_globals = 0;
	while (sym) {
		if (sym->is_global_var && !sym->is_extern) { has_globals = 1; break; }
		sym = sym->next;
	}
	if (!has_globals) return;

	printf("\n.data\n");
	sym = sym_table;
	while (sym) {
		if (sym->is_global_var && !sym->is_extern) {
			if (!sym->is_static) {
				printf("PUBLIC %s\n", sym->asm_label);
			}

			if (sym->type.is_array || sym->type.kind == TYPE_STRUCT || sym->type.kind == TYPE_UNION) {
				int total_bytes = get_type_size(sym->type);
				if (sym->init_elem_count > 0) {
					int has_relocs = 0;
					for (int i = 0; i < sym->init_elem_count; i++) {
						if (sym->init_elems[i].str_label[0] != '\0') {
							has_relocs = 1;
							break;
						}
					}

					if (has_relocs) {
						int cursor = 0;
						int first_line = 1;
						for (int i = 0; i < sym->init_elem_count; i++) {
							InitElem e = sym->init_elems[i];
							if (e.offset > cursor) {
								printf("%s DB %d DUP(0)\n", first_line ? sym->asm_label : "   ", e.offset - cursor);
								first_line = 0;
								cursor = e.offset;
							}
							const char* prefix = first_line ? sym->asm_label : "   ";
							first_line = 0;
							if (e.str_label[0] != '\0') {
								printf("%s DD %s\n", prefix, e.str_label);
							}
							else if (e.size == 1) {
								printf("%s DB %d\n", prefix, e.int_val & 0xFF);
							}
							else if (e.size == 2) {
								printf("%s DW %d\n", prefix, e.int_val & 0xFFFF);
							}
							else if (e.size == 8) {
								printf("%s REAL8 ", prefix);
								emit_real8_literal(e.float_val);
								printf("\n");
							}
							else if (e.is_float) {
								printf("%s REAL4 %f\n", prefix, e.float_val);
							}
							else {
								printf("%s DD %d\n", prefix, e.int_val);
							}
							cursor = e.offset + e.size;
						}
						if (cursor < total_bytes) {
							printf("%s DB %d DUP(0)\n", first_line ? sym->asm_label : "   ", total_bytes - cursor);
						}
					}
					else {
						unsigned char* raw = (unsigned char*)calloc(1, total_bytes);
						for (int i = 0; i < sym->init_elem_count; i++) {
							InitElem e = sym->init_elems[i];
							if (e.offset + e.size <= total_bytes) {
								if (e.size == 1) {
									raw[e.offset] = (unsigned char)(e.int_val & 0xFF);
								}
								else if (e.size == 2) {
									unsigned short s = (unsigned short)(e.int_val & 0xFFFF);
									memcpy(raw + e.offset, &s, 2);
								}
								else if (e.size == 8) {
									double d = e.float_val;
									memcpy(raw + e.offset, &d, 8);
								}
								else if (e.is_float) {
									float f = (float)e.float_val;
									memcpy(raw + e.offset, &f, 4);
								}
								else {
									memcpy(raw + e.offset, &e.int_val, 4);
								}
							}
						}
						// Wrap DB rows every 16 bytes so MASM never hits "statement too complex"
						for (int b = 0; b < total_bytes; b++) {
							if (b == 0) {
								printf("%s DB %u", sym->asm_label, (unsigned int)raw[b]);
							}
							else if ((b % 16) == 0) {
								printf("\n    DB %u", (unsigned int)raw[b]);
							}
							else {
								printf(", %u", (unsigned int)raw[b]);
							}
						}
						printf("\n");
						free(raw);
					}
				}
				else {
					printf("%s DB %d DUP(0)\n", sym->asm_label, total_bytes);
				}
			}
			else if (sym->type.kind == TYPE_CHAR && sym->type.base_type == NULL) {
				printf("%s DB %d\n", sym->asm_label, sym->has_init ? (sym->init_int & 0xFF) : 0);
			}
			else if (sym->type.kind == TYPE_FLOAT) {
				printf("%s REAL4 %f\n", sym->asm_label, sym->has_init ? sym->init_float : 0.0);
			}
			else if (sym->type.kind == TYPE_SHORT && sym->type.base_type == NULL) {
				printf("%s DW %d\n", sym->asm_label, sym->has_init ? (sym->init_int & 0xFFFF) : 0);
			}
			else if (sym->type.kind == TYPE_DOUBLE && sym->type.base_type == NULL) {
				printf("%s REAL8 ", sym->asm_label);
				emit_real8_literal(sym->has_init ? sym->init_float : 0.0);
				printf("\n");
			}
			else if (sym->init_str_label[0] != '\0') {
				printf("%s DD %s\n", sym->asm_label, sym->init_str_label);
			}
			else {
				printf("%s DD %d\n", sym->asm_label, sym->has_init ? sym->init_int : 0);
			}
		}
		sym = sym->next;
	}
}

static const char* reg_names_8[] = { "al", "cl", "dl" };
static const char* reg_names[] = { "eax", "ecx", "edx" };
static const char* reg_names_16[] = { "ax", "cx", "dx" };

// Virtual Register Allocator (prevents physical register collisions across nested spills)
#define MAX_VREGS 256

typedef struct {
	int active;       // 1 if live
	int hw_reg;       // 0..2 if resident in eax/ecx/edx, -1 if spilled to stack
	int spill_offset; // >0 [ebp - offset] when spilled
} VReg;

static VReg vregs[MAX_VREGS];
static int hw_owner[3] = { -1, -1, -1 }; // vreg ID owning eax/ecx/edx, or -1 if free
static int reg_map[3] = { 0, 0, 0 };     // 0 = free, 1 = occupied, 2 = pinned
static int spill_stack_offset = 0;

static int allocate_double_temp(void) {
	spill_stack_offset = (spill_stack_offset + 7) & ~7; // 8-byte align
	spill_stack_offset += 8;
	if (spill_stack_offset - spill_base_offset > MAX_SPILLS) {
		fprintf(stderr, "Backend Error: Register/double spill area exhausted.\n");
		exit(1);
	}
	return spill_stack_offset; // Positive [ebp - offset] displacement
}

static int is_double_scalar(DataType t) {
	return (t.kind == TYPE_DOUBLE && t.base_type == NULL && !t.is_array);
}

static int is_short_scalar(DataType t) {
	return (t.kind == TYPE_SHORT && t.base_type == NULL && !t.is_array);
}

static int is_char_scalar(DataType t) {
	return (t.kind == TYPE_CHAR && t.base_type == NULL && !t.is_array);
}

static int is_struct_or_union_val(DataType t) {
	return ((t.kind == TYPE_STRUCT || t.kind == TYPE_UNION) && t.base_type == NULL && !t.is_array);
}

static int allocate_struct_temp(int byte_size) {
	int aligned = (byte_size + 7) & ~7;
	spill_stack_offset = (spill_stack_offset + 7) & ~7;
	spill_stack_offset += aligned;
	if (spill_stack_offset - spill_base_offset > MAX_SPILLS) {
		fprintf(stderr, "Backend Error: Struct/spill area exhausted.\n");
		exit(1);
	}
	return spill_stack_offset; // Positive [ebp - offset] displacement
}

static void emit_memcpy_regs(int hw_dst, int hw_src, int byte_count) {
	if (byte_count <= 0) return;
	printf("    push esi\n");
	printf("    push edi\n");
	printf("    push ecx\n");
	if (hw_src == 1) {
		// Read ecx before overwriting it
		printf("    mov esi, ecx\n");
		printf("    mov edi, %s\n", reg_names[hw_dst]);
	}
	else {
		printf("    mov edi, %s\n", reg_names[hw_dst]);
		printf("    mov esi, %s\n", reg_names[hw_src]);
	}
	printf("    mov ecx, %d\n", byte_count);
	printf("    rep movsb\n");
	printf("    pop ecx\n");
	printf("    pop edi\n");
	printf("    pop esi\n");
}

static void emit_scalar_load_mem(int hw_reg, DataType t, const char* mem_addr) {
	if (is_char_scalar(t)) {
		printf("    %s %s, byte ptr [%s]\n", t.is_unsigned ? "movzx" : "movsx", reg_names[hw_reg], mem_addr);
	}
	else if (is_short_scalar(t)) {
		printf("    %s %s, word ptr [%s]\n", t.is_unsigned ? "movzx" : "movsx", reg_names[hw_reg], mem_addr);
	}
	else {
		printf("    mov %s, dword ptr [%s]\n", reg_names[hw_reg], mem_addr);
	}
}
static void emit_scalar_store_mem(int hw_reg, DataType t, const char* mem_addr) {
	if (is_char_scalar(t)) {
		printf("    mov byte ptr [%s], %s\n", mem_addr, reg_names_8[hw_reg]);
	}
	else if (is_short_scalar(t)) {
		printf("    mov word ptr [%s], %s\n", mem_addr, reg_names_16[hw_reg]);
	}
	else {
		printf("    mov dword ptr [%s], %s\n", mem_addr, reg_names[hw_reg]);
	}
}
static void emit_double_load_xmm0(int tmp_offset) {
	printf("    movsd xmm0, qword ptr [ebp - %d]\n", tmp_offset);
}
static void emit_double_store_xmm0(int tmp_offset) {
	printf("    movsd qword ptr [ebp - %d], xmm0\n", tmp_offset);
}
static void reset_register_pool(void) {
	for (int i = 0; i < MAX_VREGS; i++) {
		vregs[i].active = 0;
		vregs[i].hw_reg = -1;
		vregs[i].spill_offset = 0;
	}
	for (int i = 0; i < 3; i++) {
		hw_owner[i] = -1;
		reg_map[i] = 0;
	}
}
static int spill_hw_reg(int hw) {
	int owner = hw_owner[hw];
	if (owner >= 0 && vregs[owner].active && vregs[owner].hw_reg == hw) {
		spill_stack_offset += 4;
		if (spill_stack_offset - spill_base_offset > MAX_SPILLS) {
			fprintf(stderr, "Backend Error: Register spill area exhausted.\n");
			exit(1);
		}
		vregs[owner].hw_reg = -1;
		vregs[owner].spill_offset = spill_stack_offset;
		printf("    ; --- REGISTER SPILL OUT TRIGGERED --- \n");
		printf("    mov dword ptr [ebp - %d], %s\n", spill_stack_offset, reg_names[hw]);
	}
	hw_owner[hw] = -1;
	reg_map[hw] = 0;
	return hw;
}
static int alloc_hw_reg(void) {
	for (int i = 0; i < 3; i++) {
		if (hw_owner[i] == -1 && reg_map[i] == 0) {
			return i;
		}
	}
	for (int i = 2; i >= 0; i--) {
		if (reg_map[i] != 2) {
			return spill_hw_reg(i);
		}
	}
	return spill_hw_reg(2);
}
// Allocates a fresh virtual register ID and binds it to an available hardware register
int allocate_register(void) {
	int v = -1;
	for (int i = 0; i < MAX_VREGS; i++) {
		if (!vregs[i].active) { v = i; break; }
	}
	if (v == -1) {
		fprintf(stderr, "Backend Error: Virtual register pool exhausted.\n");
		exit(1);
	}
	int hw = alloc_hw_reg();
	vregs[v].active = 1;
	vregs[v].hw_reg = hw;
	vregs[v].spill_offset = 0;
	hw_owner[hw] = v;
	reg_map[hw] = 1;
	return v;
}
void free_register(int v) {
	if (v < 0 || v >= MAX_VREGS || !vregs[v].active) return;
	int hw = vregs[v].hw_reg;
	if (hw >= 0 && hw < 3 && hw_owner[hw] == v) {
		hw_owner[hw] = -1;
		reg_map[hw] = 0;
	}
	vregs[v].active = 0;
	vregs[v].hw_reg = -1;
	vregs[v].spill_offset = 0;
}
static void free_expr_result(ASTNode* expr) {
	if (!expr) return;
	if (is_double_scalar(expr->type)) return; // Double nodes store [ebp - offset], not a GPR
	if (expr->int_val >= 0 && expr->int_val < MAX_VREGS) {
		free_register(expr->int_val);
		expr->int_val = -1;
	}
}
// Ensures virtual register 'v' is resident in a hardware register and returns its hardware index (0..2)
int ensure_register_loaded(int v) {
	if (v < 0 || v >= MAX_VREGS || !vregs[v].active) return 0;
	if (vregs[v].hw_reg >= 0 && vregs[v].hw_reg < 3) {
		return vregs[v].hw_reg;
	}
	int hw = alloc_hw_reg();
	printf("    ; --- REGISTER UN-SPILL RECOVERY --- \n");
	printf("    mov %s, dword ptr [ebp - %d]\n", reg_names[hw], vregs[v].spill_offset);
	vregs[v].hw_reg = hw;
	vregs[v].spill_offset = 0;
	hw_owner[hw] = v;
	reg_map[hw] = 1;
	return hw;
}
static int label_id = 0;
int gen_label(void) { return label_id++; }
typedef struct { int cond_lbl; int end_lbl; } LoopFrame;
static LoopFrame loop_stack[32];
static int loop_stack_top = 0;
// Leaf element size of an array (used after compile_array_offset flattens all dimensions)
static int get_array_element_size(DataType type) {
	if (type.kind == TYPE_POINTER || type.base_type != NULL) {
		return 4;
	}
	DataType elem_type = type;
	elem_type.is_array = 0;
	elem_type.dim_count = 0;
	return get_type_size(elem_type);
}
// Outer slice size of an array (used when indexing a non-IDENT 2D array like node->param_names[i])
static int get_array_outer_stride(DataType type) {
	if (type.is_array && type.dim_count > 1) {
		DataType sub = type;
		for (int d = 0; d < sub.dim_count - 1; d++) {
			sub.dimensions[d] = sub.dimensions[d + 1];
		}
		sub.dim_count--;
		return get_type_size(sub);
	}
	return get_array_element_size(type);
}
void compile_array_offset(ASTNode* node, int* dim, Symbol* sym, int* v_out) {
	if (node->left->kind == AST_ARRAY_ACCESS) {
		compile_array_offset(node->left, dim, sym, v_out);
		(*dim)++;
		int v_mul = allocate_register();
		int hw_mul = ensure_register_loaded(v_mul);
		printf("    mov %s, %d\n", reg_names[hw_mul], sym->type.dimensions[*dim]);
		reg_map[hw_mul] = 2;
		int hw_out = ensure_register_loaded(*v_out);
		reg_map[hw_mul] = 1;
		printf("    imul %s, %s\n", reg_names[hw_out], reg_names[hw_mul]);
		free_register(v_mul);
		emit_code(node->right);
		hw_out = ensure_register_loaded(*v_out);
		reg_map[hw_out] = 2;
		int hw_next = ensure_register_loaded(node->right->int_val);
		reg_map[hw_out] = 1;
		printf("    add %s, %s\n", reg_names[hw_out], reg_names[hw_next]);
		free_register(node->right->int_val);
	}
	else {
		*dim = 0;
		emit_code(node->right);
		*v_out = node->right->int_val;
	}
}
static int get_pointer_stride(DataType type);
// Returns a virtual register ID holding the computed element address
static int emit_subscript_address(ASTNode* node, DataType* out_elem_type) {
	// Case A: True array variable (e.g., int arr[5], int matrix[3][5], char* argv[4])
	ASTNode* base = node;
	while (base->left && base->left->kind == AST_ARRAY_ACCESS) {
		base = base->left;
	}
	if (base->left && base->left->kind == AST_IDENT) {
		Symbol* sym = lookup_symbol(base->left->name);
		if (sym && sym->type.is_array) {
			int dim = 0, v_off = -1;
			compile_array_offset(node, &dim, sym, &v_off);
			int hw_off = ensure_register_loaded(v_off);
			// Multiply by any remaining trailing dimensions (for partial indexing like matrix[1])
			for (int rem_d = dim + 1; rem_d < sym->type.dim_count; rem_d++) {
				printf("    imul %s, %d\n", reg_names[hw_off], sym->type.dimensions[rem_d]);
			}
			int elem_size = get_array_element_size(sym->type);
			if (elem_size == 4) {
				printf("    shl %s, 2\n", reg_names[hw_off]);
			}
			else if (elem_size != 1) {
				printf("    imul %s, %d\n", reg_names[hw_off], elem_size);
			}
			int v_ad = allocate_register();
			int hw_ad = ensure_register_loaded(v_ad);
			reg_map[hw_ad] = 2;
			hw_off = ensure_register_loaded(v_off);
			reg_map[hw_ad] = 1;
			if (sym->is_global_var) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[hw_ad], sym->asm_label);
			}
			else if (sym->offset < 0) {
				printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_ad], -sym->offset);
			}
			else {
				printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_ad], sym->offset);
			}
			printf("    add %s, %s\n", reg_names[hw_ad], reg_names[hw_off]);
			free_register(v_off);
			if (out_elem_type) {
				*out_elem_type = sym->type;
				if (sym->type.dim_count > dim + 1) {
					int rem = sym->type.dim_count - (dim + 1);
					for (int d = 0; d < rem; d++) {
						out_elem_type->dimensions[d] = sym->type.dimensions[dim + 1 + d];
					}
					out_elem_type->dim_count = rem;
					out_elem_type->is_array = 1;
				}
				else {
					out_elem_type->is_array = 0;
					out_elem_type->dim_count = 0;
				}
			}
			return v_ad;
		}
	}
	// Case B: Pointer variable or general pointer expression (e.g., char* s; s[i], pp[i][j], node->param_names[i])
	emit_code(node->left);
	int v_base = node->left->int_val;
	emit_code(node->right);
	int v_idx = node->right->int_val;
	int hw_base = ensure_register_loaded(v_base);
	reg_map[hw_base] = 2;
	int hw_idx = ensure_register_loaded(v_idx);
	reg_map[hw_base] = 1;
	int stride = get_pointer_stride(node->left->type);
	if (stride == 4) {
		printf("    shl %s, 2\n", reg_names[hw_idx]);
	}
	else if (stride > 1) {
		printf("    imul %s, %d\n", reg_names[hw_idx], stride);
	}
	printf("    add %s, %s\n", reg_names[hw_base], reg_names[hw_idx]);
	free_register(v_idx);
	if (out_elem_type) {
		if (node->left->type.kind == TYPE_POINTER && node->left->type.base_type != NULL) {
			*out_elem_type = *(node->left->type.base_type);
		}
		else if (node->left->type.is_array) {
			*out_elem_type = node->left->type;
			if (out_elem_type->dim_count > 1) {
				for (int d = 0; d < out_elem_type->dim_count - 1; d++) {
					out_elem_type->dimensions[d] = out_elem_type->dimensions[d + 1];
				}
				out_elem_type->dim_count--;
			}
			else {
				out_elem_type->is_array = 0;
				out_elem_type->dim_count = 0;
			}
		}
		else {
			*out_elem_type = node->type;
		}
	}
	return v_base;
}
static int get_pointer_stride(DataType type) {
	if (type.kind == TYPE_POINTER && type.base_type != NULL) {
		return get_type_size(*(type.base_type));
	}
	if (type.is_array) {
		return get_array_outer_stride(type);
	}
	return 1;
}
static int emit_dot_base_address(ASTNode* member_node, int* out_total_offset, DataType* out_type);
static void emit_inc_dec(ASTNode* node, int is_inc, int is_postfix) {
	ASTNode* target = node->left;
	int v_addr = -1;
	DataType val_type = target->type;
	// 1. Resolve target l-value memory address into v_addr
	if (target->kind == AST_IDENT) {
		Symbol* sym = lookup_symbol(target->name);
		if (!sym) { fprintf(stderr, "Semantic Error: '%s' undefined.\n", target->name); exit(1); }
		if (sym->is_register) { fprintf(stderr, "Semantic Error: Address of register '%s'.\n", sym->name); exit(1); }
		val_type = sym->type;
		v_addr = allocate_register();
		int hw_addr = ensure_register_loaded(v_addr);
		if (sym->is_global_var) printf("    lea %s, dword ptr [%s]\n", reg_names[hw_addr], sym->asm_label);
		else if (sym->offset < 0) printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_addr], -sym->offset);
		else printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_addr], sym->offset);
	}
	else if (target->kind == AST_ARRAY_ACCESS) {
		v_addr = emit_subscript_address(target, &val_type);
	}
	else if (target->kind == AST_MEMBER_ACCESS) {
		int calc_off = 0;
		if (target->op == TOKEN_ARROW) {
			resolve_member_offset(target, &calc_off, &val_type);
			emit_code(target->left);
			v_addr = target->left->int_val;
			int hw_ptr = ensure_register_loaded(v_addr);
			printf("    lea %s, dword ptr [%s + %d]\n", reg_names[hw_ptr], reg_names[hw_ptr], calc_off);
		}
		else {
			int v_arr_base = emit_dot_base_address(target, &calc_off, &val_type);
			if (v_arr_base != -1) {
				v_addr = v_arr_base;
				int hw_addr = ensure_register_loaded(v_addr);
				if (calc_off != 0) {
					printf("    add %s, %d\n", reg_names[hw_addr], calc_off);
				}
			}
			else {
				resolve_member_offset(target, &calc_off, &val_type);
				ASTNode* root_id = target;
				while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
				Symbol* s_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
				v_addr = allocate_register();
				int hw_addr = ensure_register_loaded(v_addr);
				if (s_sym && s_sym->is_global_var)
					printf("    lea %s, dword ptr [%s + %d]\n", reg_names[hw_addr], s_sym->asm_label, calc_off - s_sym->offset);
				else if (calc_off < 0)
					printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_addr], -calc_off);
				else
					printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_addr], calc_off);
			}
		}
	}
	else if (target->kind == AST_UNOP && target->op == TOKEN_STAR) {
		emit_code(target->left);
		v_addr = target->left->int_val;
		if (target->left->type.kind == TYPE_POINTER && target->left->type.base_type != NULL) {
			val_type = *(target->left->type.base_type);
		}
	}
	else {
		fprintf(stderr, "Semantic Error: Lvalue required for ++/--.\n");
		exit(1);
	}
	// 2. Handle 64-bit double ++/-- via SSE2 addsd/subsd
	if (is_double_scalar(val_type)) {
		int hw_addr = ensure_register_loaded(v_addr);
		int old_tmp = allocate_double_temp();
		int new_tmp = allocate_double_temp();
		int lbl = gen_label();
		printf("    .data\ninc_dbl_one_%d REAL8 1.0\n    .code\n", lbl);
		printf("    movsd xmm0, qword ptr [%s]\n", reg_names[hw_addr]);
		if (is_postfix) {
			emit_double_store_xmm0(old_tmp);
		}
		printf("    %s xmm0, qword ptr [inc_dbl_one_%d]\n", is_inc ? "addsd" : "subsd", lbl);
		printf("    movsd qword ptr [%s], xmm0\n", reg_names[hw_addr]);
		if (!is_postfix) {
			emit_double_store_xmm0(new_tmp);
		}
		free_register(v_addr);
		node->int_val = is_postfix ? old_tmp : new_tmp;
		node->type = val_type;
		return;
	}
	// 3. Load current value, preserve old value if postfix, compute new value, and store back
	int v_val = allocate_register();
	int hw_val = ensure_register_loaded(v_val);
	reg_map[hw_val] = 2;
	int hw_addr = ensure_register_loaded(v_addr);
	reg_map[hw_val] = 1;
	emit_scalar_load_mem(hw_val, val_type, reg_names[hw_addr]);
	int v_ret = is_postfix ? allocate_register() : v_val;
	if (is_postfix) {
		int hw_ret = ensure_register_loaded(v_ret);
		reg_map[hw_ret] = 2;
		hw_val = ensure_register_loaded(v_val);
		reg_map[hw_ret] = 1;
		printf("    mov %s, %s\n", reg_names[hw_ret], reg_names[hw_val]);
	}
	// 4. Apply typed pointer stride scaling (sizeof(*ptr)) or scalar +1 / -1
	int stride = 1;
	if (val_type.kind == TYPE_POINTER || val_type.base_type != NULL) {
		stride = get_pointer_stride(val_type);
	}
	hw_val = ensure_register_loaded(v_val);
	if (val_type.kind == TYPE_FLOAT && val_type.base_type == NULL) {
		int lbl = gen_label();
		printf("    .data\ninc_one_%d REAL4 1.0\n    .code\n", lbl);
		printf("    movd xmm0, %s\n", reg_names[hw_val]);
		printf("    %s xmm0, dword ptr [inc_one_%d]\n", is_inc ? "addss" : "subss", lbl);
		printf("    movd %s, xmm0\n", reg_names[hw_val]);
	}
	else {
		printf("    %s %s, %d\n", is_inc ? "add" : "sub", reg_names[hw_val], stride);
	}
	reg_map[hw_val] = 2;
	hw_addr = ensure_register_loaded(v_addr);
	reg_map[hw_val] = 1;
	emit_scalar_store_mem(hw_val, val_type, reg_names[hw_addr]);
	free_register(v_addr);
	if (is_postfix) free_register(v_val);
	node->int_val = v_ret;
	node->type = val_type;
}

static int emit_dot_base_address(ASTNode* member_node, int* out_total_offset, DataType* out_type) {
	ASTNode* root = member_node;
	while (root && root->kind == AST_MEMBER_ACCESS && root->op == TOKEN_PERIOD) {
		root = root->left;
	}
	if (root && root->kind != AST_IDENT) {
		int v_base = -1;
		if (root->kind == AST_ARRAY_ACCESS ||
			(root->kind == AST_MEMBER_ACCESS && root->op == TOKEN_ARROW)) {
			ASTNode* addr_node = create_node(AST_UNOP);
			addr_node->op = TOKEN_AMP;
			addr_node->left = root;
			emit_code(addr_node);
			v_base = addr_node->int_val;
			free(addr_node);
		}
		else {
			emit_code(root);
			v_base = root->int_val;
		}
		int inner_offset = 0;
		DataType cur_type = root->type;
		ASTNode* chain[32];
		int depth = 0;
		for (ASTNode* cur = member_node; cur != root && depth < 32; cur = cur->left) {
			chain[depth++] = cur;
		}
		for (int i = depth - 1; i >= 0; i--) {
			struct StructEnv* env = lookup_struct(cur_type.struct_name);
			if (!env) {
				fprintf(stderr, "Semantic Error: Structure '%s' undefined.\n", cur_type.struct_name);
				exit(1);
			}
			Member* m = env->members;
			while (m && strcmp(m->name, chain[i]->name) != 0) m = m->next;
			if (!m) {
				fprintf(stderr, "Semantic Error: Member '%s' not found.\n", chain[i]->name);
				exit(1);
			}
			inner_offset += m->offset;
			cur_type = m->type;
		}
		*out_total_offset = inner_offset;
		*out_type = cur_type;
		return v_base;
	}
	return -1;
}

static void reclaim_unused_double_temps(void) {
	if (hw_owner[0] == -1 && hw_owner[1] == -1 && hw_owner[2] == -1) {
		spill_stack_offset = spill_base_offset;
	}
}
void emit_code(ASTNode* node) {
	if (!node) return;
	switch (node->kind) {
	case AST_TERNARY: {
		int l_false = gen_label();
		int l_end = gen_label();
		// 1. Evaluate condition and branch
		emit_code(node->cond);
		int hw_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n", reg_names[hw_cond]);
		printf("    je $$L%d\n", l_false);
		free_register(node->cond->int_val);
		if (is_double_scalar(node->type)) {
			int out_tmp = allocate_double_temp();
			// True branch
			emit_code(node->left);
			emit_double_load_xmm0(node->left->int_val);
			emit_double_store_xmm0(out_tmp);
			printf("    jmp $$L%d\n", l_end);
			// False branch
			printf("$$L%d:\n", l_false);
			emit_code(node->right);
			emit_double_load_xmm0(node->right->int_val);
			emit_double_store_xmm0(out_tmp);
			printf("$$L%d:\n", l_end);
			node->int_val = out_tmp;
		}
		else {
			int v_out = allocate_register();
			// True branch
			emit_code(node->left);
			int hw_out = ensure_register_loaded(v_out);
			reg_map[hw_out] = 2;
			int hw_true = ensure_register_loaded(node->left->int_val);
			reg_map[hw_out] = 1;
			if (hw_true != hw_out) {
				printf("    mov %s, %s\n", reg_names[hw_out], reg_names[hw_true]);
			}
			free_register(node->left->int_val);
			printf("    jmp $$L%d\n", l_end);
			// False branch
			printf("$$L%d:\n", l_false);
			emit_code(node->right);
			hw_out = ensure_register_loaded(v_out);
			reg_map[hw_out] = 2;
			int hw_false = ensure_register_loaded(node->right->int_val);
			reg_map[hw_out] = 1;
			if (hw_false != hw_out) {
				printf("    mov %s, %s\n", reg_names[hw_out], reg_names[hw_false]);
			}
			free_register(node->right->int_val);
			printf("$$L%d:\n", l_end);
			node->int_val = v_out;
		}
		break;
	}
	case AST_POST_INC:
	case AST_POST_DEC: {
		emit_inc_dec(node, node->kind == AST_POST_INC, 1);
		break;
	}
	case AST_STRUCT_DECL:
	case AST_UNION_DECL:
	case AST_VAR_DECL:
		break;

	case AST_FUNC_DECL: {
		reset_register_pool();
		spill_base_offset = node->int_val;
		spill_stack_offset = node->int_val;
		int func_exit_lbl = gen_label();
		node->op = func_exit_lbl;
		Symbol* fn = lookup_symbol(node->name);
		if (!fn || !fn->is_static) {
			printf("PUBLIC %s\n", node->name);
		}
		printf("%s proc\n", node->name);
		printf("    push ebp\n    mov ebp, esp\n");
		int total_frame = node->int_val + MAX_SPILLS;
		if (total_frame >= 4096) {
			int probe_lbl = gen_label();
			int done_lbl = gen_label();
			printf("    mov eax, %d\n", total_frame);
			printf("$$L%d:\n", probe_lbl);
			printf("    cmp eax, 4096\n");
			printf("    jb $$L%d\n", done_lbl);
			printf("    sub esp, 4096\n");
			printf("    test dword ptr [esp], eax\n");
			printf("    sub eax, 4096\n");
			printf("    jmp $$L%d\n", probe_lbl);
			printf("$$L%d:\n", done_lbl);
			printf("    sub esp, eax\n");
		}
		else {
			printf("    sub esp, %d\n", total_frame);
		}
		emit_code(node->body);
		printf("    mov esp, ebp\n    pop ebp\n    ret\n%s endp\n\n", node->name);
		break;
	}

	case AST_IDENT: {
		Symbol* sym = lookup_symbol(node->name);
		if (!sym) { fprintf(stderr, "Semantic Error: '%s' unresolved.\n", node->name); exit(1); }
		node->type = sym->type;
		if (sym->type.kind == TYPE_FUNC) {
			int v = allocate_register();
			int hw = ensure_register_loaded(v);
			printf("    mov %s, offset %s\n", reg_names[hw], sym->name);
			node->type = make_pointer_to(sym->type);
			node->int_val = v;
			break;
		}
		if (sym->type.is_array) {
			int v = allocate_register();
			int hw = ensure_register_loaded(v);
			if (sym->is_global_var) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[hw], sym->asm_label);
			}
			else if (sym->offset < 0) {
				printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw], -sym->offset);
			}
			else {
				printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw], sym->offset);
			}
			DataType elem = sym->type;
			elem.is_array = 0;
			elem.dim_count = 0;
			node->type = make_pointer_to(elem);
			node->int_val = v;
			break;
		}
		if (is_struct_or_union_val(sym->type)) {
			int v = allocate_register();
			int hw = ensure_register_loaded(v);
			if (sym->is_global_var) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[hw], sym->asm_label);
			}
			else if (sym->offset < 0) {
				printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw], -sym->offset);
			}
			else {
				printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw], sym->offset);
			}
			node->type = sym->type;
			node->int_val = v;
			break;
		}

		char mem_buf[128];
		if (sym->is_global_var) {
			snprintf(mem_buf, sizeof(mem_buf), "%s", sym->asm_label);
		}
		else if (sym->offset < 0) {
			snprintf(mem_buf, sizeof(mem_buf), "ebp - %d", -sym->offset);
		}
		else {
			snprintf(mem_buf, sizeof(mem_buf), "ebp + %d", sym->offset);
		}
		if (is_double_scalar(sym->type)) {
			int tmp = allocate_double_temp();
			printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
			emit_double_store_xmm0(tmp);
			node->int_val = tmp;
		}
		else {
			int v = allocate_register();
			int hw = ensure_register_loaded(v);
			emit_scalar_load_mem(hw, sym->type, mem_buf);
			node->int_val = v;
		}
		break;
	}
	case AST_LITERAL: {
		if (node->type.kind == TYPE_DOUBLE) {
			int lbl = gen_label();
			add_buffered_double(lbl, node->float_val);
			int tmp = allocate_double_temp();
			printf("    movsd xmm0, qword ptr [dbl_lbl_%d]\n", lbl);
			emit_double_store_xmm0(tmp);
			node->int_val = tmp;
		}
		else {
			int v = allocate_register();
			int hw = ensure_register_loaded(v);
			if (node->type.kind == TYPE_INT) {
				printf("    mov %s, %d\n", reg_names[hw], node->int_val);
			}
			else if (node->type.kind == TYPE_FLOAT) {
				int lbl = gen_label();
				add_buffered_float(lbl, node->float_val);
				printf("    mov %s, dword ptr [flt_lbl_%d]\n", reg_names[hw], lbl);
			}
			else if (node->type.kind == TYPE_POINTER) {
				int lbl = gen_label();
				add_buffered_string(lbl, node->name, node->int_val);
				printf("    lea %s, str_lbl_%d\n", reg_names[hw], lbl);
			}
			node->int_val = v;
		}
		break;
	}
	case AST_BINOP: {
		// 1. Short-circuit boolean operators (&&, ||)
		if (node->op == TOKEN_LOGAND || node->op == TOKEN_LOGOR) {
			int shortcut_label = gen_label();
			int end_label = gen_label();
			emit_code(node->left);
			if (is_double_scalar(node->left->type)) {
				int v_tmp = allocate_register();
				int hw_tmp = ensure_register_loaded(v_tmp);
				emit_double_load_xmm0(node->left->int_val);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    setne %s\n", reg_names_8[hw_tmp]);
				printf("    movzx %s, %s\n", reg_names[hw_tmp], reg_names_8[hw_tmp]);
				printf("    cmp %s, 0\n", reg_names[hw_tmp]);
				free_register(v_tmp);
			}
			else {
				int hw_l = ensure_register_loaded(node->left->int_val);
				printf("    cmp %s, 0\n", reg_names[hw_l]);
				free_register(node->left->int_val);
			}
			if (node->op == TOKEN_LOGAND) printf("    je $$L%d\n", shortcut_label);
			else                          printf("    jne $$L%d\n", shortcut_label);
			int v_out = allocate_register();
			emit_code(node->right);
			if (is_double_scalar(node->right->type)) {
				int hw_out = ensure_register_loaded(v_out);
				emit_double_load_xmm0(node->right->int_val);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    setne %s\n", reg_names_8[hw_out]);
				printf("    movzx %s, %s\n", reg_names[hw_out], reg_names_8[hw_out]);
			}
			else {
				int hw_out = ensure_register_loaded(v_out);
				reg_map[hw_out] = 2;
				int hw_r = ensure_register_loaded(node->right->int_val);
				reg_map[hw_out] = 1;
				printf("    cmp %s, 0\n", reg_names[hw_r]);
				printf("    setne %s\n", reg_names_8[hw_out]);
				printf("    movzx %s, %s\n", reg_names[hw_out], reg_names_8[hw_out]);
				free_register(node->right->int_val);
			}
			int hw_out_end = ensure_register_loaded(v_out);
			printf("    jmp $$L%d\n", end_label);
			printf("$$L%d:\n", shortcut_label);
			printf("    mov %s, %d\n", reg_names[hw_out_end], (node->op == TOKEN_LOGAND) ? 0 : 1);
			printf("$$L%d:\n", end_label);
			node->int_val = v_out;
			node->type.kind = TYPE_INT;
			break;
		}
		// 2. 64-bit Double SSE2 Pipeline
		int is_double = (is_double_scalar(node->left->type) || is_double_scalar(node->right->type) || is_double_scalar(node->type));
		if (is_double) {
			emit_code(node->left);
			int off_l = node->left->int_val;
			emit_code(node->right);
			int off_r = node->right->int_val;
			emit_double_load_xmm0(off_l);
			printf("    movsd xmm1, qword ptr [ebp - %d]\n", off_r);
			if (node->op == TOKEN_LESS || node->op == TOKEN_GREATER ||
				node->op == TOKEN_LESS_EQUAL || node->op == TOKEN_GREATER_EQUAL ||
				node->op == TOKEN_EQUAL || node->op == TOKEN_NOT_EQUAL) {
				int v = allocate_register();
				int hw = ensure_register_loaded(v);
				printf("    comisd xmm0, xmm1\n");
				if (node->op == TOKEN_EQUAL)              printf("    sete %s\n", reg_names_8[hw]);
				else if (node->op == TOKEN_NOT_EQUAL)     printf("    setne %s\n", reg_names_8[hw]);
				else if (node->op == TOKEN_LESS)          printf("    setb %s\n", reg_names_8[hw]);
				else if (node->op == TOKEN_LESS_EQUAL)    printf("    setbe %s\n", reg_names_8[hw]);
				else if (node->op == TOKEN_GREATER)       printf("    seta %s\n", reg_names_8[hw]);
				else if (node->op == TOKEN_GREATER_EQUAL) printf("    setae %s\n", reg_names_8[hw]);
				printf("    movzx %s, %s\n", reg_names[hw], reg_names_8[hw]);
				node->int_val = v;
				node->type.kind = TYPE_INT;
			}
			else {
				if (node->op == TOKEN_PLUS)       printf("    addsd xmm0, xmm1\n");
				else if (node->op == TOKEN_MINUS) printf("    subsd xmm0, xmm1\n");
				else if (node->op == TOKEN_STAR)  printf("    mulsd xmm0, xmm1\n");
				else if (node->op == TOKEN_SLASH) printf("    divsd xmm0, xmm1\n");
				int out_tmp = allocate_double_temp();
				emit_double_store_xmm0(out_tmp);
				node->int_val = out_tmp;
				node->type.kind = TYPE_DOUBLE;
			}
			break;
		}
		// 3. 32-bit Float SSE2 & Integer GPR Pipelines
		int is_float = (node->left->type.kind == TYPE_FLOAT || node->right->type.kind == TYPE_FLOAT || node->type.kind == TYPE_FLOAT);
		emit_code(node->left);
		int vl = node->left->int_val;
		emit_code(node->right);
		int vr = node->right->int_val;
		// Load both operands into distinct physical registers using pinning
		int rl = ensure_register_loaded(vl);
		reg_map[rl] = 2;
		int rr = ensure_register_loaded(vr);
		reg_map[rl] = 1;
		if (!is_float) {
			int left_is_ptr = (node->left->type.kind == TYPE_POINTER || node->left->type.base_type != NULL || node->left->type.is_array);
			int right_is_ptr = (node->right->type.kind == TYPE_POINTER || node->right->type.base_type != NULL || node->right->type.is_array);
			int is_unsigned = (node->type.is_unsigned || node->left->type.is_unsigned || node->right->type.is_unsigned ||
				left_is_ptr || right_is_ptr);
			if (node->op == TOKEN_PLUS) {
				if (left_is_ptr && !right_is_ptr) {
					int stride = get_pointer_stride(node->left->type);
					if (stride == 4) printf("    shl %s, 2\n", reg_names[rr]);
					else if (stride > 1) printf("    imul %s, %d\n", reg_names[rr], stride);
					printf("    add %s, %s\n", reg_names[rl], reg_names[rr]);
				}
				else if (!left_is_ptr && right_is_ptr) {
					int stride = get_pointer_stride(node->right->type);
					if (stride == 4) printf("    shl %s, 2\n", reg_names[rl]);
					else if (stride > 1) printf("    imul %s, %d\n", reg_names[rl], stride);
					printf("    add %s, %s\n", reg_names[rl], reg_names[rr]);
				}
				else {
					printf("    add %s, %s\n", reg_names[rl], reg_names[rr]);
				}
			}
			else if (node->op == TOKEN_MINUS) {
				if (left_is_ptr && !right_is_ptr) {
					int stride = get_pointer_stride(node->left->type);
					if (stride == 4) printf("    shl %s, 2\n", reg_names[rr]);
					else if (stride > 1) printf("    imul %s, %d\n", reg_names[rr], stride);
					printf("    sub %s, %s\n", reg_names[rl], reg_names[rr]);
				}
				else if (left_is_ptr && right_is_ptr) {
					printf("    sub %s, %s\n", reg_names[rl], reg_names[rr]);
					int stride = get_pointer_stride(node->left->type);
					if (stride == 4) {
						printf("    sar %s, 2\n", reg_names[rl]);
					}
					else if (stride > 1) {
						int ext_eax = (hw_owner[0] != -1 && rl != 0 && rr != 0);
						int ext_edx = (hw_owner[2] != -1 && rl != 2 && rr != 2);
						if (ext_eax) printf("    push eax\n");
						if (ext_edx) printf("    push edx\n");
						if (rl != 0) printf("    mov eax, %s\n", reg_names[rl]);
						printf("    cdq\n");
						printf("    mov ecx, %d\n", stride);
						printf("    idiv ecx\n");
						if (rl != 0) printf("    mov %s, eax\n", reg_names[rl]);
						if (ext_edx) printf("    pop edx\n");
						if (ext_eax) printf("    pop eax\n");
					}
				}
				else {
					printf("    sub %s, %s\n", reg_names[rl], reg_names[rr]);
				}
			}
			else if (node->op == TOKEN_STAR) {
				printf("    imul %s, %s\n", reg_names[rl], reg_names[rr]);
			}
			else if (node->op == TOKEN_AMP) {
				printf("    and %s, %s\n", reg_names[rl], reg_names[rr]);
			}
			else if (node->op == TOKEN_BITOR) {
				printf("    or %s, %s\n", reg_names[rl], reg_names[rr]);
			}
			else if (node->op == TOKEN_BITXOR) {
				printf("    xor %s, %s\n", reg_names[rl], reg_names[rr]);
			}
			else if (node->op == TOKEN_LSHIFT || node->op == TOKEN_RSHIFT) {
				const char* shift_op = (node->op == TOKEN_LSHIFT) ? "shl" :
					(node->left->type.is_unsigned ? "shr" : "sar");
				int save_ecx = (hw_owner[1] != -1 && rl != 1 && rr != 1);
				if (save_ecx) printf("    push ecx\n");
				if (rl == 1) {
					int tmp_reg = (rr == 0) ? 2 : 0;
					printf("    push %s\n", reg_names[tmp_reg]);
					printf("    mov %s, ecx\n", reg_names[tmp_reg]);
					printf("    mov ecx, %s\n", reg_names[rr]);
					printf("    %s %s, cl\n", shift_op, reg_names[tmp_reg]);
					printf("    mov ecx, %s\n", reg_names[tmp_reg]);
					printf("    pop %s\n", reg_names[tmp_reg]);
				}
				else {
					if (rr != 1) printf("    mov ecx, %s\n", reg_names[rr]);
					printf("    %s %s, cl\n", shift_op, reg_names[rl]);
				}
				if (save_ecx) printf("    pop ecx\n");
			}
			else if (node->op == TOKEN_SLASH || node->op == TOKEN_PERCENT) {
				int ext_eax_active = (hw_owner[0] != -1 && rl != 0 && rr != 0);
				int ext_edx_active = (hw_owner[2] != -1 && rl != 2 && rr != 2);
				if (ext_eax_active) printf("    push eax\n");
				if (ext_edx_active) printf("    push edx\n");
				if (rl != 0) printf("    mov eax, %s\n", reg_names[rl]);
				if (is_unsigned) printf("    xor edx, edx\n");
				else             printf("    cdq\n");
				const char* div_op = is_unsigned ? "div" : "idiv";
				if (rr == 0)      printf("    %s dword ptr [esp + %d]\n", div_op, (ext_edx_active ? 4 : 0));
				else if (rr == 2) printf("    %s dword ptr [esp]\n", div_op);
				else              printf("    %s %s\n", div_op, reg_names[rr]);
				if (node->op == TOKEN_SLASH) {
					if (rl != 0) printf("    mov %s, eax\n", reg_names[rl]);
				}
				else {
					if (rl != 2) printf("    mov %s, edx\n", reg_names[rl]);
				}
				if (ext_edx_active) printf("    pop edx\n");
				if (ext_eax_active) printf("    pop eax\n");
				free_register(vr);
				node->int_val = vl;
			}
			else if (node->op == TOKEN_LESS || node->op == TOKEN_GREATER ||
				node->op == TOKEN_LESS_EQUAL || node->op == TOKEN_GREATER_EQUAL ||
				node->op == TOKEN_EQUAL || node->op == TOKEN_NOT_EQUAL) {
				printf("    cmp %s, %s\n", reg_names[rl], reg_names[rr]);
				if (node->op == TOKEN_EQUAL)              printf("    sete %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_NOT_EQUAL)     printf("    setne %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_LESS)          printf("    %s %s\n", is_unsigned ? "setb" : "setl", reg_names_8[rl]);
				else if (node->op == TOKEN_LESS_EQUAL)    printf("    %s %s\n", is_unsigned ? "setbe" : "setle", reg_names_8[rl]);
				else if (node->op == TOKEN_GREATER)       printf("    %s %s\n", is_unsigned ? "seta" : "setg", reg_names_8[rl]);
				else if (node->op == TOKEN_GREATER_EQUAL) printf("    %s %s\n", is_unsigned ? "setae" : "setge", reg_names_8[rl]);
				printf("    movzx %s, %s\n", reg_names[rl], reg_names_8[rl]);
			}
			if (node->op != TOKEN_SLASH && node->op != TOKEN_PERCENT) {
				free_register(vr);
				node->int_val = vl;
			}
		}
		else {
			// 32-bit Float SSE2 Pipeline
			if (node->left->type.kind == TYPE_INT || node->left->type.kind == TYPE_SHORT || node->left->type.kind == TYPE_CHAR) {
				printf("    cvtsi2ss xmm0, %s\n", reg_names[rl]);
			}
			else {
				printf("    movd xmm0, %s\n", reg_names[rl]);
			}
			if (node->right->type.kind == TYPE_INT || node->right->type.kind == TYPE_SHORT || node->right->type.kind == TYPE_CHAR) {
				printf("    cvtsi2ss xmm1, %s\n", reg_names[rr]);
			}
			else {
				printf("    movd xmm1, %s\n", reg_names[rr]);
			}
			free_register(vr);
			if (node->op == TOKEN_LESS || node->op == TOKEN_GREATER ||
				node->op == TOKEN_LESS_EQUAL || node->op == TOKEN_GREATER_EQUAL ||
				node->op == TOKEN_EQUAL || node->op == TOKEN_NOT_EQUAL) {
				printf("    comiss xmm0, xmm1\n");
				if (node->op == TOKEN_EQUAL)              printf("    sete %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_NOT_EQUAL)     printf("    setne %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_LESS)          printf("    setb %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_LESS_EQUAL)    printf("    setbe %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_GREATER)       printf("    seta %s\n", reg_names_8[rl]);
				else if (node->op == TOKEN_GREATER_EQUAL) printf("    setae %s\n", reg_names_8[rl]);
				printf("    movzx %s, %s\n", reg_names[rl], reg_names_8[rl]);
				node->int_val = vl;
				node->type.kind = TYPE_INT;
			}
			else {
				if (node->op == TOKEN_PLUS)       printf("    addss xmm0, xmm1\n");
				else if (node->op == TOKEN_MINUS) printf("    subss xmm0, xmm1\n");
				else if (node->op == TOKEN_STAR)  printf("    mulss xmm0, xmm1\n");
				else if (node->op == TOKEN_SLASH) printf("    divss xmm0, xmm1\n");
				printf("    movd %s, xmm0\n", reg_names[rl]);
				node->int_val = vl;
				node->type.kind = TYPE_FLOAT;
			}
		}
		break;
	}
	case AST_ARRAY_ACCESS: {
		DataType elem_type;
		int v_ad = emit_subscript_address(node, &elem_type);
		int hw_ad = ensure_register_loaded(v_ad);
		if (elem_type.is_array) {
			DataType decayed = elem_type;
			if (decayed.dim_count > 1) {
				for (int d = 0; d < decayed.dim_count - 1; d++) {
					decayed.dimensions[d] = decayed.dimensions[d + 1];
				}
				decayed.dim_count--;
			}
			else {
				decayed.is_array = 0;
				decayed.dim_count = 0;
			}
			node->type = make_pointer_to(decayed);
			node->int_val = v_ad;
		}
		else if (is_struct_or_union_val(elem_type)) {
			node->type = elem_type;
			node->int_val = v_ad;
		}
		else if (is_double_scalar(elem_type)) {
			node->type = elem_type;
			int tmp = allocate_double_temp();
			printf("    movsd xmm0, qword ptr [%s]\n", reg_names[hw_ad]);
			emit_double_store_xmm0(tmp);
			free_register(v_ad);
			node->int_val = tmp;
		}
		else {
			node->type = elem_type;
			emit_scalar_load_mem(hw_ad, elem_type, reg_names[hw_ad]);
			node->int_val = v_ad;
		}
		break;
	}

	case AST_ASSIGN: {
		node->int_val = -1;
		// Struct / Union by-value assignment (memcpy)
		if (is_struct_or_union_val(node->left->type)) {
			int copy_size = get_type_size(node->left->type);
			emit_code(node->right);
			int v_src = node->right->int_val;
			int v_dst = -1;

			if (node->left->kind == AST_IDENT) {
				Symbol* sym = lookup_symbol(node->left->name);
				if (!sym) {
					fprintf(stderr, "Backend Error: Struct assignment target '%s' not found.\n", node->left->name);
					exit(1);
				}
				v_dst = allocate_register();
				int hw_dst = ensure_register_loaded(v_dst);
				if (sym->is_global_var)        printf("    lea %s, dword ptr [%s]\n", reg_names[hw_dst], sym->asm_label);
				else if (sym->offset < 0)      printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_dst], -sym->offset);
				else                           printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_dst], sym->offset);
			}
			else if (node->left->kind == AST_UNOP && node->left->op == TOKEN_STAR) {
				ASTNode* addr_node = node->left->left;
				if (addr_node && addr_node->kind == AST_UNOP && addr_node->op == TOKEN_TYPEDEF) {
					addr_node = addr_node->left;
				}
				emit_code(addr_node);
				v_dst = addr_node->int_val;
			}
			else if (node->left->kind == AST_MEMBER_ACCESS) {
				DataType target_type;
				int calculated_offset = 0;
				if (node->left->op == TOKEN_ARROW) {
					emit_code(node->left->left);
					v_dst = node->left->left->int_val;
					int hw_ptr = ensure_register_loaded(v_dst);
					resolve_member_offset(node->left, &calculated_offset, &target_type);
					if (calculated_offset != 0) {
						printf("    add %s, %d\n", reg_names[hw_ptr], calculated_offset);
					}
				}
				else {
					int v_arr_base = emit_dot_base_address(node->left, &calculated_offset, &target_type);
					if (v_arr_base != -1) {
						v_dst = v_arr_base;
						int hw_arr_base = ensure_register_loaded(v_dst);
						if (calculated_offset != 0) {
							printf("    add %s, %d\n", reg_names[hw_arr_base], calculated_offset);
						}
					}
					else {
						ASTNode* root_id = node->left;
						while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
						Symbol* struct_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
						resolve_member_offset(node->left, &calculated_offset, &target_type);
						v_dst = allocate_register();
						int hw_dst = ensure_register_loaded(v_dst);
						if (struct_sym && struct_sym->is_global_var)
							printf("    lea %s, dword ptr [%s + %d]\n", reg_names[hw_dst], struct_sym->asm_label, calculated_offset - struct_sym->offset);
						else if (calculated_offset < 0)
							printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_dst], -calculated_offset);
						else
							printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_dst], calculated_offset);
					}
				}
			}
			else if (node->left->kind == AST_ARRAY_ACCESS) {
				DataType elem_type;
				v_dst = emit_subscript_address(node->left, &elem_type);
			}
			else {
				fprintf(stderr, "Backend Error: Unsupported l-value in struct assignment.\n");
				exit(1);
			}

			int hw_dst = ensure_register_loaded(v_dst);
			reg_map[hw_dst] = 2;
			int hw_src = ensure_register_loaded(v_src);
			reg_map[hw_dst] = 1;
			emit_memcpy_regs(hw_dst, hw_src, copy_size);
			free_register(v_src);
			node->type = node->left->type;
			node->int_val = v_dst;
			break;
		}

		// Special Case: Address-of Reference Mapping (& optimization)
		if (node->left->kind == AST_IDENT && node->right->kind == AST_UNOP && node->right->op == TOKEN_AMP &&
			node->right->left->kind == AST_IDENT) {
			Symbol* right_sym = lookup_symbol(node->right->left->name);
			Symbol* left_sym = lookup_symbol(node->left->name);
			if (!right_sym || !left_sym) {
				fprintf(stderr, "Backend Error: Symbol resolution failure during reference mapping.\n");
				exit(1);
			}
			if (right_sym->is_register) {
				fprintf(stderr, "Semantic Error: Address of register variable '%s' requested.\n", right_sym->name);
				exit(1);
			}
			int v_addr = allocate_register();
			int hw_addr = ensure_register_loaded(v_addr);
			if (right_sym->type.kind == TYPE_FUNC) printf("    mov %s, offset %s\n", reg_names[hw_addr], right_sym->name);
			else if (right_sym->is_global_var)     printf("    lea %s, dword ptr [%s]\n", reg_names[hw_addr], right_sym->asm_label);
			else if (right_sym->offset < 0)        printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_addr], -right_sym->offset);
			else                                   printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw_addr], right_sym->offset);
			if (left_sym->is_global_var)           printf("    mov dword ptr [%s], %s\n", left_sym->asm_label, reg_names[hw_addr]);
			else if (left_sym->offset < 0)         printf("    mov dword ptr [ebp - %d], %s\n", -left_sym->offset, reg_names[hw_addr]);
			else                                   printf("    mov dword ptr [ebp + %d], %s\n", left_sym->offset, reg_names[hw_addr]);
			node->int_val = v_addr;
			return;
		}
		// Implicit conversion when assigning between float, double, and integer types
		ASTNode* rhs_node = node->right;
		int rhs_is_dbl = is_double_scalar(rhs_node->type);
		int lhs_is_dbl = is_double_scalar(node->left->type);
		emit_code(rhs_node);
		int rv = rhs_node->int_val;
		if (lhs_is_dbl && !rhs_is_dbl) {
			int hw_rv = ensure_register_loaded(rv);
			int tmp = allocate_double_temp();
			if (rhs_node->type.kind == TYPE_FLOAT) {
				printf("    movd xmm0, %s\n", reg_names[hw_rv]);
				printf("    cvtss2sd xmm0, xmm0\n");
			}
			else {
				printf("    cvtsi2sd xmm0, %s\n", reg_names[hw_rv]);
			}
			emit_double_store_xmm0(tmp);
			free_register(rv);
			rv = tmp;
		}
		else if (!lhs_is_dbl && rhs_is_dbl) {
			int v_conv = allocate_register();
			int hw_conv = ensure_register_loaded(v_conv);
			emit_double_load_xmm0(rv);
			if (node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL) {
				printf("    cvtsd2ss xmm0, xmm0\n");
				printf("    movd %s, xmm0\n", reg_names[hw_conv]);
			}
			else {
				printf("    cvttsd2si %s, xmm0\n", reg_names[hw_conv]);
			}
			rv = v_conv;
		}
		else if (!lhs_is_dbl && node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL &&
			(rhs_node->type.kind == TYPE_INT || rhs_node->type.kind == TYPE_SHORT || rhs_node->type.kind == TYPE_CHAR)) {
			int hw_rv = ensure_register_loaded(rv);
			printf("    cvtsi2ss xmm0, %s\n", reg_names[hw_rv]);
			printf("    movd %s, xmm0\n", reg_names[hw_rv]);
		}
		else if (!lhs_is_dbl && (node->left->type.kind == TYPE_INT || node->left->type.kind == TYPE_SHORT || node->left->type.kind == TYPE_CHAR) &&
			node->left->type.base_type == NULL && rhs_node->type.kind == TYPE_FLOAT) {
			int hw_rv = ensure_register_loaded(rv);
			printf("    movd xmm0, %s\n", reg_names[hw_rv]);
			printf("    cvttss2si %s, xmm0\n", reg_names[hw_rv]);
		}
		// Route value to target l-value
		if (node->left->kind == AST_IDENT) {
			Symbol* sym = lookup_symbol(node->left->name);
			if (!sym) {
				fprintf(stderr, "\n; Backend Error: Assignment target variable '%s' not found!\n", node->left->name);
				exit(1);
			}
			char mem_buf[128];
			if (sym->is_global_var)        snprintf(mem_buf, sizeof(mem_buf), "%s", sym->asm_label);
			else if (sym->offset < 0)      snprintf(mem_buf, sizeof(mem_buf), "ebp - %d", -sym->offset);
			else                           snprintf(mem_buf, sizeof(mem_buf), "ebp + %d", sym->offset);
			if (lhs_is_dbl) {
				emit_double_load_xmm0(rv);
				printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
			}
			else {
				int hw_rv = ensure_register_loaded(rv);
				emit_scalar_store_mem(hw_rv, sym->type, mem_buf);
			}
		}
		else if (node->left->kind == AST_UNOP && node->left->op == TOKEN_STAR) {
			ASTNode* addr_node = node->left->left;
			if (addr_node && addr_node->kind == AST_UNOP && addr_node->op == TOKEN_TYPEDEF) {
				addr_node = addr_node->left;
			}
			emit_code(addr_node);
			int hw_addr = ensure_register_loaded(addr_node->int_val);
			if (lhs_is_dbl) {
				emit_double_load_xmm0(rv);
				printf("    movsd qword ptr [%s], xmm0\n", reg_names[hw_addr]);
			}
			else {
				reg_map[hw_addr] = 2;
				int hw_rv = ensure_register_loaded(rv);
				reg_map[hw_addr] = 1;
				emit_scalar_store_mem(hw_rv, node->left->type, reg_names[hw_addr]);
			}
			free_register(addr_node->int_val);
		}
		else if (node->left->kind == AST_MEMBER_ACCESS) {
			DataType target_type;
			int calculated_offset = 0;
			char mem_buf[128];
			if (node->left->op == TOKEN_ARROW) {
				emit_code(node->left->left);
				int hw_ptr = ensure_register_loaded(node->left->left->int_val);
				resolve_member_offset(node->left, &calculated_offset, &target_type);
				snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[hw_ptr], calculated_offset);
				if (lhs_is_dbl) {
					emit_double_load_xmm0(rv);
					printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
				}
				else {
					reg_map[hw_ptr] = 2;
					int hw_rv = ensure_register_loaded(rv);
					reg_map[hw_ptr] = 1;
					emit_scalar_store_mem(hw_rv, target_type, mem_buf);
				}
				free_register(node->left->left->int_val);
			}
			else {
				int v_arr_base = emit_dot_base_address(node->left, &calculated_offset, &target_type);
				if (v_arr_base != -1) {
					int hw_arr_base = ensure_register_loaded(v_arr_base);
					snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[hw_arr_base], calculated_offset);
					if (lhs_is_dbl) {
						emit_double_load_xmm0(rv);
						printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
					}
					else {
						reg_map[hw_arr_base] = 2;
						int hw_rv = ensure_register_loaded(rv);
						reg_map[hw_arr_base] = 1;
						emit_scalar_store_mem(hw_rv, target_type, mem_buf);
					}
					free_register(v_arr_base);
				}
				else {
					ASTNode* root_id = node->left;
					while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
					Symbol* struct_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
					resolve_member_offset(node->left, &calculated_offset, &target_type);
					if (struct_sym && struct_sym->is_global_var)
						snprintf(mem_buf, sizeof(mem_buf), "%s + %d", struct_sym->asm_label, calculated_offset - struct_sym->offset);
					else if (calculated_offset < 0)
						snprintf(mem_buf, sizeof(mem_buf), "ebp - %d", -calculated_offset);
					else
						snprintf(mem_buf, sizeof(mem_buf), "ebp + %d", calculated_offset);
					if (lhs_is_dbl) {
						emit_double_load_xmm0(rv);
						printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
					}
					else {
						int hw_rv = ensure_register_loaded(rv);
						emit_scalar_store_mem(hw_rv, target_type, mem_buf);
					}
				}
			}
		}
		else if (node->left->kind == AST_ARRAY_ACCESS) {
			DataType elem_type;
			int v_ad = emit_subscript_address(node->left, &elem_type);
			int hw_ad = ensure_register_loaded(v_ad);
			if (lhs_is_dbl) {
				emit_double_load_xmm0(rv);
				printf("    movsd qword ptr [%s], xmm0\n", reg_names[hw_ad]);
			}
			else {
				reg_map[hw_ad] = 2;
				int hw_rv = ensure_register_loaded(rv);
				reg_map[hw_ad] = 1;
				emit_scalar_store_mem(hw_rv, elem_type, reg_names[hw_ad]);
			}
			free_register(v_ad);
		}
		node->type = node->left->type;
		node->int_val = rv;
		break;
	}

	case AST_UNOP: {
		if (node->op == TOKEN_INC || node->op == TOKEN_DEC) {
			emit_inc_dec(node, node->op == TOKEN_INC, 0);
			break;
		}
		// Implicit float promotion node
		if (node->op == TOKEN_FLOAT_LIT) {
			emit_code(node->left);
			int v_dest = allocate_register();
			int hw_dest = ensure_register_loaded(v_dest);
			reg_map[hw_dest] = 2;
			int hw_l = ensure_register_loaded(node->left->int_val);
			reg_map[hw_dest] = 1;
			printf("    cvtsi2ss xmm0, %s\n", reg_names[hw_l]);
			printf("    movd %s, xmm0\n", reg_names[hw_dest]);
			free_register(node->left->int_val);
			node->int_val = v_dest;
			break;
		}
		// Implicit double promotion node
		if (node->op == TOKEN_DOUBLE) {
			emit_code(node->left);
			int out_tmp = allocate_double_temp();
			int hw_l = ensure_register_loaded(node->left->int_val);
			if (node->left->type.kind == TYPE_FLOAT) {
				printf("    movd xmm0, %s\n", reg_names[hw_l]);
				printf("    cvtss2sd xmm0, xmm0\n");
			}
			else {
				printf("    cvtsi2sd xmm0, %s\n", reg_names[hw_l]);
			}
			free_register(node->left->int_val);
			emit_double_store_xmm0(out_tmp);
			node->int_val = out_tmp;
			break;
		}
		// Address-of (&)
		if (node->op == TOKEN_AMP) {
			if (node->left->kind == AST_IDENT) {
				Symbol* sym = lookup_symbol(node->left->name);
				if (!sym) { fprintf(stderr, "Semantic Error: %s undefined.\n", node->left->name); exit(1); }
				if (sym->is_register) {
					fprintf(stderr, "Semantic Error: Address of register variable '%s' requested.\n", sym->name);
					exit(1);
				}
				int v = allocate_register();
				int hw = ensure_register_loaded(v);
				if (sym->type.kind == TYPE_FUNC)      printf("    mov %s, offset %s\n", reg_names[hw], sym->name);
				else if (sym->is_global_var)          printf("    lea %s, dword ptr [%s]\n", reg_names[hw], sym->asm_label);
				else if (sym->offset < 0)             printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw], -sym->offset);
				else                                  printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw], sym->offset);
				node->int_val = v;
			}
			else if (node->left->kind == AST_ARRAY_ACCESS) {
				DataType elem_type;
				node->int_val = emit_subscript_address(node->left, &elem_type);
			}
			else if (node->left->kind == AST_MEMBER_ACCESS) {
				DataType target_type;
				int calc_off = 0;
				if (node->left->op == TOKEN_ARROW) {
					resolve_member_offset(node->left, &calc_off, &target_type);
					emit_code(node->left->left);
					int v_ptr = node->left->left->int_val;
					int hw_ptr = ensure_register_loaded(v_ptr);
					printf("    lea %s, dword ptr [%s + %d]\n", reg_names[hw_ptr], reg_names[hw_ptr], calc_off);
					node->int_val = v_ptr;
				}
				else {
					int v_arr_base = emit_dot_base_address(node->left, &calc_off, &target_type);
					if (v_arr_base != -1) {
						int hw_arr_base = ensure_register_loaded(v_arr_base);
						if (calc_off != 0) printf("    add %s, %d\n", reg_names[hw_arr_base], calc_off);
						node->int_val = v_arr_base;
					}
					else {
						resolve_member_offset(node->left, &calc_off, &target_type);
						int v = allocate_register();
						int hw = ensure_register_loaded(v);
						ASTNode* root_id = node->left;
						while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
						Symbol* s_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
						if (s_sym && s_sym->is_global_var)
							printf("    lea %s, dword ptr [%s + %d]\n", reg_names[hw], s_sym->asm_label, calc_off - s_sym->offset);
						else if (calc_off < 0)
							printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw], -calc_off);
						else
							printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[hw], calc_off);
						node->int_val = v;
					}
				}
			}
			else {
				fprintf(stderr, "Backend Error: Lvalue required for '&'.\n");
				exit(1);
			}
			break;
		}
		// Evaluate operand
		emit_code(node->left);
		int vl = node->left->int_val;
		// Explicit Type Cast ((T)expr)
		if (node->op == TOKEN_TYPEDEF) {
			DataTypeKind from_type = node->left->type.kind;
			DataTypeKind to_type = node->type.kind;
			if (node->left->type.base_type != NULL || from_type == TYPE_POINTER) from_type = TYPE_INT;
			int target_is_pointer_cast = (node->type.base_type != NULL || to_type == TYPE_POINTER || node->type.is_array);
			if (target_is_pointer_cast) to_type = TYPE_INT;
			// Case 1: Casting TO double
			if (to_type == TYPE_DOUBLE && !target_is_pointer_cast) {
				if (from_type == TYPE_DOUBLE) {
					node->int_val = vl;
				}
				else {
					int out_tmp = allocate_double_temp();
					int hw_l = ensure_register_loaded(vl);
					if (from_type == TYPE_FLOAT) {
						printf("    movd xmm0, %s\n", reg_names[hw_l]);
						printf("    cvtss2sd xmm0, xmm0\n");
					}
					else {
						printf("    cvtsi2sd xmm0, %s\n", reg_names[hw_l]);
					}
					free_register(vl);
					emit_double_store_xmm0(out_tmp);
					node->int_val = out_tmp;
				}
				break;
			}
			// Case 2: Casting FROM double to non-double
			if (from_type == TYPE_DOUBLE) {
				int v_dest = allocate_register();
				int hw_dest = ensure_register_loaded(v_dest);
				emit_double_load_xmm0(vl);
				if (to_type == TYPE_FLOAT) {
					printf("    cvtsd2ss xmm0, xmm0\n");
					printf("    movd %s, xmm0\n", reg_names[hw_dest]);
				}
				else {
					printf("    cvttsd2si %s, xmm0\n", reg_names[hw_dest]);
					if (to_type == TYPE_CHAR) {
						if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[hw_dest], reg_names_8[hw_dest]);
						else                       printf("    movsx %s, %s\n", reg_names[hw_dest], reg_names_8[hw_dest]);
					}
					else if (to_type == TYPE_SHORT) {
						if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[hw_dest], reg_names_16[hw_dest]);
						else                       printf("    movsx %s, %s\n", reg_names[hw_dest], reg_names_16[hw_dest]);
					}
				}
				node->int_val = v_dest;
				break;
			}
			// Case 3: GPR / float casts
			int hw_l = ensure_register_loaded(vl);
			if ((from_type == TYPE_INT || from_type == TYPE_SHORT || from_type == TYPE_CHAR) && to_type == TYPE_FLOAT) {
				printf("    cvtsi2ss xmm0, %s\n", reg_names[hw_l]);
				printf("    movd %s, xmm0\n", reg_names[hw_l]);
			}
			else if (from_type == TYPE_FLOAT && (to_type == TYPE_INT || to_type == TYPE_SHORT || to_type == TYPE_CHAR)) {
				printf("    movd xmm0, %s\n", reg_names[hw_l]);
				printf("    cvttss2si %s, xmm0\n", reg_names[hw_l]);
			}
			if (to_type == TYPE_CHAR && !target_is_pointer_cast) {
				if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[hw_l], reg_names_8[hw_l]);
				else                       printf("    movsx %s, %s\n", reg_names[hw_l], reg_names_8[hw_l]);
			}
			else if (to_type == TYPE_SHORT && !target_is_pointer_cast) {
				if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[hw_l], reg_names_16[hw_l]);
				else                       printf("    movsx %s, %s\n", reg_names[hw_l], reg_names_16[hw_l]);
			}
			node->int_val = vl;
			break;
		}
		// Pointer Dereference (*)
		if (node->op == TOKEN_STAR) {
			if (node->left->type.kind == TYPE_POINTER && node->left->type.base_type &&
				node->left->type.base_type->kind == TYPE_FUNC) {
				node->int_val = vl;
				break;
			}
			if (is_struct_or_union_val(node->type)) {
				node->int_val = vl;
				break;
			}
			int hw_addr = ensure_register_loaded(vl);
			if (is_double_scalar(node->type)) {
				int tmp = allocate_double_temp();
				printf("    movsd xmm0, qword ptr [%s]\n", reg_names[hw_addr]);
				emit_double_store_xmm0(tmp);
				free_register(vl);
				node->int_val = tmp;
			}
			else {
				emit_scalar_load_mem(hw_addr, node->type, reg_names[hw_addr]);
				node->int_val = vl;
			}
		}
		// Unary Minus (-)
		else if (node->op == TOKEN_MINUS) {
			if (is_double_scalar(node->type)) {
				int lbl = gen_label();
				int out_tmp = allocate_double_temp();
				printf("    .data\ndbl_neg_mask_%d REAL8 -1.0\n    .code\n", lbl);
				emit_double_load_xmm0(vl);
				printf("    mulsd xmm0, qword ptr [dbl_neg_mask_%d]\n", lbl);
				emit_double_store_xmm0(out_tmp);
				node->int_val = out_tmp;
			}
			else {
				int hw_l = ensure_register_loaded(vl);
				if (node->type.kind == TYPE_FLOAT) {
					int lbl = gen_label();
					printf("    .data\nneg_mask_%d REAL4 -1.0\n    .code\n", lbl);
					printf("    movss xmm1, dword ptr [neg_mask_%d]\n", lbl);
					printf("    movd xmm0, %s\n", reg_names[hw_l]);
					printf("    mulss xmm0, xmm1\n");
					printf("    movd %s, xmm0\n", reg_names[hw_l]);
				}
				else {
					printf("    neg %s\n", reg_names[hw_l]);
				}
				node->int_val = vl;
			}
		}
		// Logical NOT (!)
		else if (node->op == TOKEN_NOT) {
			if (is_double_scalar(node->left->type)) {
				int v = allocate_register();
				int hw = ensure_register_loaded(v);
				emit_double_load_xmm0(vl);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    sete %s\n", reg_names_8[hw]);
				printf("    movzx %s, %s\n", reg_names[hw], reg_names_8[hw]);
				node->int_val = v;
			}
			else {
				int hw_l = ensure_register_loaded(vl);
				printf("    cmp %s, 0\n", reg_names[hw_l]);
				printf("    sete %s\n", reg_names_8[hw_l]);
				printf("    movzx %s, %s\n", reg_names[hw_l], reg_names_8[hw_l]);
				node->int_val = vl;
			}
		}
		// Bitwise NOT (~)
		else if (node->op == TOKEN_BITNOT) {
			int hw_l = ensure_register_loaded(vl);
			printf("    not %s\n", reg_names[hw_l]);
			node->int_val = vl;
		}
		break;
	}
	case AST_IF: {
		int l_else = gen_label(), l_end = gen_label();
		emit_code(node->cond);
		if (is_double_scalar(node->cond->type)) {
			int v_cond = allocate_register();
			int hw_cond = ensure_register_loaded(v_cond);
			emit_double_load_xmm0(node->cond->int_val);
			printf("    xorpd xmm1, xmm1\n");
			printf("    ucomisd xmm0, xmm1\n");
			printf("    setne %s\n", reg_names_8[hw_cond]);
			printf("    movzx %s, %s\n", reg_names[hw_cond], reg_names_8[hw_cond]);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[hw_cond], l_else);
			free_register(v_cond);
		}
		else {
			int hw_cond = ensure_register_loaded(node->cond->int_val);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[hw_cond], l_else);
			free_register(node->cond->int_val);
		}
		emit_code(node->body);
		free_expr_result(node->body);
		printf("    jmp $$L%d\n$$L%d:\n", l_end, l_else);
		if (node->else_body) {
			emit_code(node->else_body);
			free_expr_result(node->else_body);
		}
		printf("$$L%d:\n", l_end);
		break;
	}
	case AST_BLOCK: {
		ASTNode* s = node->body;
		while (s) {
			emit_code(s);
			if (s->kind == AST_CALL || s->kind == AST_BINOP || s->kind == AST_LITERAL ||
				s->kind == AST_IDENT || s->kind == AST_ASSIGN || s->kind == AST_UNOP ||
				s->kind == AST_POST_INC || s->kind == AST_POST_DEC || s->kind == AST_TERNARY) {
				free_expr_result(s);
			}
			reset_register_pool();
			reclaim_unused_double_temps();
			s = s->next;
		}
		break;
	}
	case AST_WHILE: {
		int l_co = gen_label(), l_en = gen_label();
		loop_stack[loop_stack_top].cond_lbl = l_co;
		loop_stack[loop_stack_top].end_lbl = l_en;
		loop_stack_top++;
		printf("$$L%d:\n", l_co);
		reset_register_pool();
		emit_code(node->cond);
		int hw_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n    je $$L%d\n", reg_names[hw_cond], l_en);
		free_register(node->cond->int_val);
		emit_code(node->body);
		printf("    jmp $$L%d\n$$L%d:\n", l_co, l_en);
		loop_stack_top--;
		break;
	}
	case AST_DO_WHILE: {
		int l_body = gen_label(), l_cond = gen_label(), l_end = gen_label();
		loop_stack[loop_stack_top].cond_lbl = l_cond;
		loop_stack[loop_stack_top].end_lbl = l_end;
		loop_stack_top++;
		printf("$$L%d:\n", l_body);
		emit_code(node->body);
		printf("$$L%d:\n", l_cond);
		reset_register_pool();
		emit_code(node->cond);
		int hw_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n    jne $$L%d\n", reg_names[hw_cond], l_body);
		free_register(node->cond->int_val);
		printf("$$L%d:\n", l_end);
		loop_stack_top--;
		break;
	}
	case AST_FOR: {
		int l_co = gen_label(), l_st = gen_label(), l_en = gen_label();
		if (node->left) {
			emit_code(node->left);
			free_expr_result(node->left);
		}
		loop_stack[loop_stack_top].cond_lbl = l_st;
		loop_stack[loop_stack_top].end_lbl = l_en;
		loop_stack_top++;
		printf("$$L%d:\n", l_co);
		reset_register_pool();
		if (node->cond) {
			emit_code(node->cond);
			int hw_cond = ensure_register_loaded(node->cond->int_val);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[hw_cond], l_en);
			free_register(node->cond->int_val);
		}
		emit_code(node->body);
		printf("$$L%d:\n", l_st);
		if (node->right) {
			emit_code(node->right);
			free_expr_result(node->right);
		}
		printf("    jmp $$L%d\n$$L%d:\n", l_co, l_en);
		loop_stack_top--;
		break;
	}
	case AST_BREAK:    printf("    jmp $$L%d\n", loop_stack[loop_stack_top - 1].end_lbl); break;
	case AST_CONTINUE: {
		int target_lbl = -1;
		for (int i = loop_stack_top - 1; i >= 0; i--) {
			if (loop_stack[i].cond_lbl != -1) {
				target_lbl = loop_stack[i].cond_lbl;
				break;
			}
		}
		if (target_lbl == -1) {
			fprintf(stderr, "Semantic Error: 'continue' statement not within a loop.\n");
			exit(1);
		}
		printf("    jmp $$L%d\n", target_lbl);
		break;
	}

	case AST_RETURN: {
		if (node->left) {
			emit_code(node->left);
			if (is_struct_or_union_val(node->left->type)) {
				int sz = get_type_size(node->left->type);
				int hw_src = ensure_register_loaded(node->left->int_val);
				if (sz <= 4) {
					printf("    mov eax, dword ptr [%s]\n", reg_names[hw_src]);
				}
				else if (sz <= 8) {
					if (hw_src == 0) {
						printf("    mov edx, dword ptr [eax + 4]\n");
						printf("    mov eax, dword ptr [eax]\n");
					}
					else {
						printf("    mov eax, dword ptr [%s]\n", reg_names[hw_src]);
						printf("    mov edx, dword ptr [%s + 4]\n", reg_names[hw_src]);
					}
				}
				else {
					// Win32 cdecl sret: copy into caller-allocated buffer at [ebp + 8] and return pointer in eax
					reg_map[hw_src] = 2;
					int v_dst = allocate_register();
					int hw_dst = ensure_register_loaded(v_dst);
					reg_map[hw_src] = 1;
					printf("    mov %s, dword ptr [ebp + 8]\n", reg_names[hw_dst]);
					emit_memcpy_regs(hw_dst, hw_src, sz);
					printf("    mov eax, dword ptr [ebp + 8]\n");
					free_register(v_dst);
				}
				free_register(node->left->int_val);
			}
			else if (is_double_scalar(node->left->type)) {
				printf("    fld qword ptr [ebp - %d]\n", node->left->int_val);
			}
			else if (node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL) {
				int hw_val = ensure_register_loaded(node->left->int_val);
				printf("    sub esp, 4\n");
				printf("    mov dword ptr [esp], %s\n", reg_names[hw_val]);
				printf("    fld dword ptr [esp]\n");
				printf("    add esp, 4\n");
				free_register(node->left->int_val);
			}
			else {
				int hw_val = ensure_register_loaded(node->left->int_val);
				if (hw_val != 0) printf("    mov eax, %s\n", reg_names[hw_val]);
				free_register(node->left->int_val);
			}
		}
		printf("    mov esp, ebp\n    pop ebp\n    ret\n");
		break;
	}

	case AST_CALL: {
		ASTNode* args_array[32] = { 0 };
		int count = 0;
		ASTNode* arg = node->left;
		while (arg && count < 32) {
			args_array[count++] = arg;
			arg = arg->next;
		}
		// Save any live hardware registers onto the stack across the cdecl call
		int saved_hw_owners[3];
		for (int i = 0; i < 3; i++) {
			saved_hw_owners[i] = hw_owner[i];
			if (hw_owner[i] != -1) {
				printf("    push %s\n", reg_names[i]);
				hw_owner[i] = -1;
				reg_map[i] = 0;
			}
		}
		Symbol* callee_sym = (!node->is_indirect) ? lookup_symbol(node->name) : NULL;
		int promote_float_to_double = (!callee_sym || callee_sym->is_variadic);
		int total_stack_bytes = 0;
		for (int i = count - 1; i >= 0; i--) {
			ASTNode* curr_arg = args_array[i];
			emit_code(curr_arg);
			DataType arg_type = curr_arg->type;
			if (curr_arg->kind == AST_IDENT) {
				Symbol* sym = lookup_symbol(curr_arg->name);
				if (sym) arg_type = sym->type;
			}
			DataTypeKind arg_kind = arg_type.kind;
			int arg_is_ptr = (arg_type.base_type != NULL || arg_type.is_array);

			if (!arg_is_ptr && (arg_kind == TYPE_STRUCT || arg_kind == TYPE_UNION)) {
				int sz = get_type_size(arg_type);
				int aligned_sz = (sz + 3) & ~3;
				int hw_src = ensure_register_loaded(curr_arg->int_val);
				printf("    sub esp, %d\n", aligned_sz);
				printf("    push esi\n");
				printf("    push edi\n");
				printf("    push ecx\n");
				printf("    mov esi, %s\n", reg_names[hw_src]);
				printf("    lea edi, dword ptr [esp + 12]\n");
				printf("    mov ecx, %d\n", sz);
				printf("    rep movsb\n");
				printf("    pop ecx\n");
				printf("    pop edi\n");
				printf("    pop esi\n");
				total_stack_bytes += aligned_sz;
				free_register(curr_arg->int_val);
			}
			else if (arg_kind == TYPE_DOUBLE && !arg_is_ptr) {
				emit_double_load_xmm0(curr_arg->int_val);
				printf("    sub esp, 8\n");
				printf("    movsd qword ptr [esp], xmm0\n");
				total_stack_bytes += 8;
			}
			else if (arg_kind == TYPE_FLOAT && !arg_is_ptr && promote_float_to_double) {
				int hw_val = ensure_register_loaded(curr_arg->int_val);
				printf("    movd xmm0, %s\n", reg_names[hw_val]);
				printf("    cvtss2sd xmm0, xmm0\n");
				printf("    sub esp, 8\n");
				printf("    movsd qword ptr [esp], xmm0\n");
				total_stack_bytes += 8;
				free_register(curr_arg->int_val);
			}
			else {
				int hw_val = ensure_register_loaded(curr_arg->int_val);
				printf("    push %s\n", reg_names[hw_val]);
				total_stack_bytes += 4;
				free_register(curr_arg->int_val);
			}
		}

		// Determine return type and push hidden sret pointer if returning struct/union > 8 bytes
		DataType ret_t = node->type;
		if (callee_sym && callee_sym->type.kind == TYPE_FUNC && callee_sym->type.base_type) {
			ret_t = *(callee_sym->type.base_type);
		}
		int returns_struct = is_struct_or_union_val(ret_t);
		int struct_ret_size = returns_struct ? get_type_size(ret_t) : 0;
		int struct_ret_tmp = -1;

		if (returns_struct && struct_ret_size > 8) {
			struct_ret_tmp = allocate_struct_temp(struct_ret_size);
			int v_sret = allocate_register();
			int hw_sret = ensure_register_loaded(v_sret);
			printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[hw_sret], struct_ret_tmp);
			printf("    push %s\n", reg_names[hw_sret]);
			free_register(v_sret);
			total_stack_bytes += 4;
		}

		if (node->is_indirect) {
			emit_code(node->right);
			int hw_fn = ensure_register_loaded(node->right->int_val);
			printf("    call %s\n", reg_names[hw_fn]);
			free_register(node->right->int_val);
		}
		else {
			printf("    call %s\n", node->name);
		}
		if (total_stack_bytes > 0) {
			printf("    add esp, %d\n", total_stack_bytes);
		}
		// Clean up any temporary hardware register bindings left from argument/callee evaluation
		for (int i = 0; i < 3; i++) {
			if (hw_owner[i] != -1) {
				spill_hw_reg(i);
			}
		}

		int returns_double = is_double_scalar(ret_t);
		int returns_float = (!returns_double) && (ret_t.kind == TYPE_FLOAT && ret_t.base_type == NULL);

		if (returns_double) {
			int out_tmp = allocate_double_temp();
			printf("    fstp qword ptr [ebp - %d]\n", out_tmp);
			for (int i = 2; i >= 0; i--) {
				if (saved_hw_owners[i] != -1) {
					printf("    pop %s\n", reg_names[i]);
					int owner = saved_hw_owners[i];
					vregs[owner].hw_reg = i;
					vregs[owner].spill_offset = 0;
					hw_owner[i] = owner;
					reg_map[i] = 1;
				}
			}
			node->type.kind = TYPE_DOUBLE;
			node->int_val = out_tmp;
		}
		else {
			// Capture return value in eax (and edx if 5..8 byte struct) before popping saved registers
			int v_ret = -1;
			for (int i = 0; i < MAX_VREGS; i++) {
				if (!vregs[i].active) { v_ret = i; break; }
			}
			if (v_ret == -1) { fprintf(stderr, "Backend Error: Virtual register pool exhausted.\n"); exit(1); }

			if (returns_struct && struct_ret_size <= 8) {
				struct_ret_tmp = allocate_struct_temp(struct_ret_size);
				printf("    mov dword ptr [ebp - %d], eax\n", struct_ret_tmp);
				if (struct_ret_size > 4) {
					printf("    mov dword ptr [ebp - %d], edx\n", struct_ret_tmp - 4);
				}
				printf("    lea eax, dword ptr [ebp - %d]\n", struct_ret_tmp);
			}
			else if (returns_float) {
				printf("    sub esp, 4\n");
				printf("    fstp dword ptr [esp]\n");
				printf("    mov eax, dword ptr [esp]\n");
				printf("    add esp, 4\n");
				node->type.kind = TYPE_FLOAT;
			}
			else if (!returns_struct) {
				if (is_char_scalar(ret_t)) {
					printf("    %s eax, al\n", ret_t.is_unsigned ? "movzx" : "movsx");
				}
				else if (is_short_scalar(ret_t)) {
					printf("    %s eax, ax\n", ret_t.is_unsigned ? "movzx" : "movsx");
				}
			}

			vregs[v_ret].active = 1;
			vregs[v_ret].hw_reg = 0;
			vregs[v_ret].spill_offset = 0;
			hw_owner[0] = v_ret;
			reg_map[0] = 1;
			// If eax was live before the call, spill v_ret to stack before restoring old eax
			if (saved_hw_owners[0] != -1) {
				spill_hw_reg(0);
			}
			for (int i = 2; i >= 0; i--) {
				if (saved_hw_owners[i] != -1) {
					printf("    pop %s\n", reg_names[i]);
					int owner = saved_hw_owners[i];
					vregs[owner].hw_reg = i;
					vregs[owner].spill_offset = 0;
					hw_owner[i] = owner;
					reg_map[i] = 1;
				}
			}
			node->type = ret_t;
			node->int_val = v_ret;
		}
		break;
	}

	case AST_MEMBER_ACCESS: {
		DataType target_type;
		int calculated_offset = 0;
		char mem_buf[128];
		if (node->op == TOKEN_ARROW) {
			emit_code(node->left);
			int hw_ptr = ensure_register_loaded(node->left->int_val);
			resolve_member_offset(node, &calculated_offset, &target_type);
			snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[hw_ptr], calculated_offset);
			if (target_type.is_array || is_struct_or_union_val(target_type)) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[hw_ptr], mem_buf);
				node->int_val = node->left->int_val;
			}
			else if (is_double_scalar(target_type)) {
				int tmp = allocate_double_temp();
				printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
				emit_double_store_xmm0(tmp);
				free_register(node->left->int_val);
				node->int_val = tmp;
			}
			else {
				emit_scalar_load_mem(hw_ptr, target_type, mem_buf);
				node->int_val = node->left->int_val;
			}
			node->type = target_type;
			break;
		}
		else {
			int v_arr_base = emit_dot_base_address(node, &calculated_offset, &target_type);
			if (v_arr_base != -1) {
				int hw_arr_base = ensure_register_loaded(v_arr_base);
				snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[hw_arr_base], calculated_offset);
				if (target_type.is_array || is_struct_or_union_val(target_type)) {
					printf("    lea %s, dword ptr [%s]\n", reg_names[hw_arr_base], mem_buf);
					node->int_val = v_arr_base;
				}
				else if (is_double_scalar(target_type)) {
					int tmp = allocate_double_temp();
					printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
					emit_double_store_xmm0(tmp);
					free_register(v_arr_base);
					node->int_val = tmp;
				}
				else {
					emit_scalar_load_mem(hw_arr_base, target_type, mem_buf);
					node->int_val = v_arr_base;
				}
			}
			else {
				ASTNode* root_id = node;
				while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
				Symbol* struct_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
				resolve_member_offset(node, &calculated_offset, &target_type);
				if (struct_sym && struct_sym->is_global_var)
					snprintf(mem_buf, sizeof(mem_buf), "%s + %d", struct_sym->asm_label, calculated_offset - struct_sym->offset);
				else if (calculated_offset < 0)
					snprintf(mem_buf, sizeof(mem_buf), "ebp - %d", -calculated_offset);
				else
					snprintf(mem_buf, sizeof(mem_buf), "ebp + %d", calculated_offset);
				if (target_type.is_array || is_struct_or_union_val(target_type)) {
					int v = allocate_register();
					int hw = ensure_register_loaded(v);
					printf("    lea %s, dword ptr [%s]\n", reg_names[hw], mem_buf);
					node->int_val = v;
				}
				else if (is_double_scalar(target_type)) {
					int tmp = allocate_double_temp();
					printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
					emit_double_store_xmm0(tmp);
					node->int_val = tmp;
				}
				else {
					int v = allocate_register();
					int hw = ensure_register_loaded(v);
					emit_scalar_load_mem(hw, target_type, mem_buf);
					node->int_val = v;
				}
			}
			node->type = target_type;
			break;
		}
	}
	case AST_SWITCH: {
		int l_end = gen_label();
		int l_default = -1;
		loop_stack[loop_stack_top].cond_lbl = -1;
		loop_stack[loop_stack_top].end_lbl = l_end;
		loop_stack_top++;
		emit_code(node->left);
		int hw_cond = ensure_register_loaded(node->left->int_val);
		printf("    ; --- BEGIN SWITCH JUMP CASCADE --- \n");
		ASTNode* s = (node->body && node->body->kind == AST_BLOCK) ? node->body->body : node->body;
		while (s) {
			if (s->kind == AST_CASE) {
				s->op = gen_label();
				printf("    cmp %s, %d\n", reg_names[hw_cond], s->int_val);
				printf("    je $$L%d\n", s->op);
			}
			else if (s->kind == AST_DEFAULT) {
				s->op = gen_label();
				l_default = s->op;
			}
			s = s->next;
		}
		free_register(node->left->int_val);
		if (l_default != -1) printf("    jmp $$L%d\n", l_default);
		else                 printf("    jmp $$L%d\n", l_end);
		printf("    ; --- BEGIN SWITCH BODY EXECUTION --- \n");
		s = (node->body && node->body->kind == AST_BLOCK) ? node->body->body : node->body;
		while (s) {
			if (s->kind == AST_CASE || s->kind == AST_DEFAULT) {
				printf("$$L%d:\n", s->op);
			}
			else {
				emit_code(s);
				free_expr_result(s);
			}
			s = s->next;
		}
		printf("$$L%d:\n", l_end);
		loop_stack_top--;
		break;
	}
	}
}