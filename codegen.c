#include "cc.h"
#include <stdarg.h>

#define MAX_SPILLS 2048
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
			int total_elems = 1;
			if (sym->type.is_array) {
				for (int i = 0; i < sym->type.dim_count; i++) {
					total_elems *= sym->type.dimensions[i];
				}
			}

			if (sym->type.is_array || sym->type.kind == TYPE_STRUCT || sym->type.kind == TYPE_UNION) {
				int total_bytes = get_type_size(sym->type);
				if (sym->init_elem_count > 0) {
					// Build a byte-accurate image of the aggregate, zero-initialized by default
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
					printf("%s DB ", sym->asm_label);
					for (int b = 0; b < total_bytes; b++) {
						printf("%s%u", (b > 0) ? ", " : "", (unsigned int)raw[b]);
					}
					printf("\n");
					free(raw);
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
			else {
				printf("%s DD %d\n", sym->asm_label, sym->has_init ? sym->init_int : 0);
			}
		}
		sym = sym->next;
	}
}

static const char* reg_names_8[] = { "al", "cl", "dl" };

// Track the current function's dynamic spilling offset allocation bounds
#define MAX_SPILL_DEPTH 32

// Track the current function's dynamic spilling offset allocation bounds
static int spill_stack_offset = 0;
static int spill_stack[3][MAX_SPILL_DEPTH];
static int spill_depth[3] = { 0, 0, 0 };

static int reg_map[3] = { 0 };
static const char* reg_names[] = { "eax", "ecx", "edx" };
static const char* reg_names_16[] = { "ax", "cx", "dx" };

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

static void emit_scalar_load_mem(int reg, DataType t, const char* mem_addr) {
	if (is_char_scalar(t)) {
		printf("    %s %s, byte ptr [%s]\n", t.is_unsigned ? "movzx" : "movsx", reg_names[reg], mem_addr);
	}
	else if (is_short_scalar(t)) {
		printf("    %s %s, word ptr [%s]\n", t.is_unsigned ? "movzx" : "movsx", reg_names[reg], mem_addr);
	}
	else {
		printf("    mov %s, dword ptr [%s]\n", reg_names[reg], mem_addr);
	}
}

static void emit_scalar_store_mem(int reg, DataType t, const char* mem_addr) {
	if (is_char_scalar(t)) {
		printf("    mov byte ptr [%s], %s\n", mem_addr, reg_names_8[reg]);
	}
	else if (is_short_scalar(t)) {
		printf("    mov word ptr [%s], %s\n", mem_addr, reg_names_16[reg]);
	}
	else {
		printf("    mov dword ptr [%s], %s\n", mem_addr, reg_names[reg]);
	}
}

static void emit_double_load_xmm0(int tmp_offset) {
	printf("    movsd xmm0, qword ptr [ebp - %d]\n", tmp_offset);
}

static void emit_double_store_xmm0(int tmp_offset) {
	printf("    movsd qword ptr [ebp - %d], xmm0\n", tmp_offset);
}

static void reset_register_pool(void) {
	for (int i = 0; i < 3; i++) {
		reg_map[i] = 0;
		spill_depth[i] = 0;
	}
}

static int is_reg_spilled(int r) {
	return (r >= 0 && r < 3 && spill_depth[r] > 0);
}

static void push_spill_slot(int r, int offset) {
	if (spill_depth[r] >= MAX_SPILL_DEPTH) {
		fprintf(stderr, "Backend Error: Per-register spill depth exceeded.\n");
		exit(1);
	}
	spill_stack[r][spill_depth[r]++] = offset;
}

static int pop_spill_slot(int r) {
	if (spill_depth[r] <= 0) return 0;
	return spill_stack[r][--spill_depth[r]];
}

// --- NEW UNIVERSAL WIDTH PROTECTION HOOK ---
const char* get_safe_reg_name(int r_idx, DataType type) {
	if (r_idx < 0 || r_idx >= 3) return "eax"; // Fallback safety bound

	// Force 32-bit registers for ANY pointer type, typedef wrapper, or array offset stride
	int is_ptr = (type.kind == TYPE_POINTER || type.base_type != NULL || type.is_array);

	if (is_ptr) {
		return reg_names[r_idx]; // Always return "eax", "ecx", or "edx"
	}

	if (type.kind == TYPE_CHAR) {
		return reg_names_8[r_idx]; // Returns "al", "cl", or "dl" safely for standalone chars
	}

	return reg_names[r_idx]; // Default to full 32-bit width
}

static int label_id = 0;
int gen_label(void) { return label_id++; }

int allocate_register(void) {
	// 1. STANDARD PASS: Check if a register is immediately available
	for (int i = 0; i < 3; i++) {
		if (!reg_map[i]) {
			reg_map[i] = 1;
			return i;
		}
	}

	// 2. SPILL PASS: All registers are full! Select register 2 ("edx") as the spill victim
	int victim = 2;

	// Grow our spill offset allocation bounds deeper into the reserved tail padding segment
	spill_stack_offset += 4;
	if (spill_stack_offset - spill_base_offset > MAX_SPILLS) {
		fprintf(stderr, "Backend Error: Register spill area exhausted.\n");
		exit(1);
	}
	push_spill_slot(victim, spill_stack_offset);

	// Emit the physical assembly instruction to spill the outer register safely
	printf("    ; --- REGISTER SPILL OUT TRIGGERED --- \n");
	printf("    mov dword ptr [ebp - %d], %s\n", spill_stack_offset, reg_names[victim]);

	reg_map[victim] = 1;
	return victim;
}

void free_register(int r) {
	if (r < 0 || r >= 3) return;

	// If an outer expression's value was spilled underneath this register,
	// immediately restore it so the outer expression still owns hardware register 'r'!
	if (spill_depth[r] > 0) {
		int saved_offset = pop_spill_slot(r);
		printf("    ; --- REGISTER SPILL RESTORE ON FREE --- \n");
		printf("    mov %s, dword ptr [ebp - %d]\n", reg_names[r], saved_offset);
		reg_map[r] = 1;
	}
	else {
		reg_map[r] = 0;
	}
}

static void free_expr_result(ASTNode* expr) {
	if (!expr) return;
	if (is_double_scalar(expr->type)) return; // Double nodes store [ebp - offset], not a GPR
	if (expr->int_val >= 0 && expr->int_val < 3) {
		free_register(expr->int_val);
		expr->int_val = -1;
	}
}

// Ensures a register's original content is restored if it was spilled to the stack frame
int ensure_register_loaded(int r) {
	if (r >= 0 && r < 3 && spill_depth[r] > 0) {
		printf("    ; --- REGISTER UN-SPILL RECOVERY --- \n");
		int saved_offset = pop_spill_slot(r);

		// Find a free register that is NOT 'r'
		for (int i = 0; i < 3; i++) {
			if (!reg_map[i]) {
				reg_map[i] = 1;
				printf("    mov %s, dword ptr [ebp - %d]\n", reg_names[i], saved_offset);
				return i;
			}
		}

		// All 3 registers are currently occupied (the other operand is in 'r'!).
		// Spill register 1 (ecx) instead of 'r' so we never collide with 'r'.
		int alt_victim = (r == 1) ? 0 : 1;
		spill_stack_offset += 4;
		if (spill_stack_offset - spill_base_offset > MAX_SPILLS) {
			fprintf(stderr, "Backend Error: Register spill area exhausted.\n");
			exit(1);
		}
		push_spill_slot(alt_victim, spill_stack_offset);
		printf("    mov dword ptr [ebp - %d], %s\n", spill_stack_offset, reg_names[alt_victim]);
		printf("    mov %s, dword ptr [ebp - %d]\n", reg_names[alt_victim], saved_offset);
		return alt_victim;
	}
	return r;
}

typedef struct { int cond_lbl; int end_lbl; } LoopFrame;
static LoopFrame loop_stack[32];
static int loop_stack_top = 0;

static int get_array_element_size(DataType type) {
	if (type.kind == TYPE_POINTER || type.base_type != NULL) {
		return 4;
	}
	DataType elem_type = type;
	elem_type.is_array = 0;
	elem_type.dim_count = 0;
	return get_type_size(elem_type);
}

void compile_array_offset(ASTNode* node, int* dim, Symbol* sym, int* r_out) {
	if (node->left->kind == AST_ARRAY_ACCESS) {
		compile_array_offset(node->left, dim, sym, r_out);
		(*dim)++;

		int r_mul = allocate_register();
		printf("    mov %s, %d\n", reg_names[r_mul], sym->type.dimensions[*dim]);
		printf("    imul %s, %s\n", reg_names[*r_out], reg_names[r_mul]);
		free_register(r_mul);

		emit_code(node->right);
		int r_next = ensure_register_loaded(node->right->int_val);
		printf("    add %s, %s\n", reg_names[*r_out], reg_names[r_next]);
		free_register(r_next);
	}
	else {
		*dim = 0;
		emit_code(node->right);
		*r_out = ensure_register_loaded(node->right->int_val);
	}
}

static int get_pointer_stride(DataType type);

static int emit_subscript_address(ASTNode* node, DataType* out_elem_type) {
	// Case A: True array variable (e.g., int arr[5], int matrix[3][5], char* argv[4])
	ASTNode* base = node;
	while (base->left && base->left->kind == AST_ARRAY_ACCESS) {
		base = base->left;
	}

	if (base->left && base->left->kind == AST_IDENT) {
		Symbol* sym = lookup_symbol(base->left->name);
		if (sym && sym->type.is_array) {
			int dim = 0, r_off = -1;
			compile_array_offset(node, &dim, sym, &r_off);
			r_off = ensure_register_loaded(r_off);

			// Multiply by any remaining trailing dimensions (for partial indexing like matrix[1])
			for (int rem_d = dim + 1; rem_d < sym->type.dim_count; rem_d++) {
				printf("    imul %s, %d\n", reg_names[r_off], sym->type.dimensions[rem_d]);
			}

			int elem_size = get_array_element_size(sym->type);
			if (elem_size == 4) {
				printf("    shl %s, 2\n", reg_names[r_off]);
			}
			else if (elem_size != 1) {
				printf("    imul %s, %d\n", reg_names[r_off], elem_size);
			}

			int r_ad = allocate_register();
			r_off = ensure_register_loaded(r_off);
			if (sym->is_global_var) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[r_ad], sym->asm_label);
			}
			else if (sym->offset < 0) {
				printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r_ad], -sym->offset);
			}
			else {
				printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r_ad], sym->offset);
			}
			printf("    add %s, %s\n", reg_names[r_ad], reg_names[r_off]);
			free_register(r_off);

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
			return r_ad;
		}
	}

	// Case B: Pointer variable or general pointer expression (e.g., char* s; s[i], pp[i][j], get_ptr()[i])
	emit_code(node->left);
	int r_base = node->left->int_val;

	emit_code(node->right);
	int r_idx = node->right->int_val;

	// Recover spilled operands safely without clobbering each other
	if (r_base >= 0 && r_base < 3 && is_reg_spilled(r_base)) {
		int saved = (r_idx >= 0 && r_idx < 3) ? reg_map[r_idx] : 0;
		if (r_idx >= 0 && r_idx < 3) reg_map[r_idx] = 1;
		r_base = ensure_register_loaded(r_base);
		if (r_idx >= 0 && r_idx < 3) reg_map[r_idx] = saved;
	}
	if (r_idx >= 0 && r_idx < 3 && is_reg_spilled(r_idx)) {
		int saved = (r_base >= 0 && r_base < 3) ? reg_map[r_base] : 0;
		if (r_base >= 0 && r_base < 3) reg_map[r_base] = 1;
		r_idx = ensure_register_loaded(r_idx);
		if (r_base >= 0 && r_base < 3) reg_map[r_base] = saved;
	}

	int stride = get_pointer_stride(node->left->type);
	if (stride == 4) {
		printf("    shl %s, 2\n", reg_names[r_idx]);
	}
	else if (stride > 1) {
		printf("    imul %s, %d\n", reg_names[r_idx], stride);
	}

	printf("    add %s, %s\n", reg_names[r_base], reg_names[r_idx]);
	free_register(r_idx);

	if (out_elem_type) {
		if (node->left->type.kind == TYPE_POINTER && node->left->type.base_type != NULL) {
			*out_elem_type = *(node->left->type.base_type);
		}
		else {
			*out_elem_type = node->type;
		}
	}
	return r_base;
}

static int get_pointer_stride(DataType type) {
	if (type.kind == TYPE_POINTER && type.base_type != NULL) {
		return get_type_size(*(type.base_type));
	}
	if (type.is_array) {
		return get_array_element_size(type);
	}
	return 1;
}

static int emit_dot_base_address(ASTNode* member_node, int* out_total_offset, DataType* out_type);

static void emit_inc_dec(ASTNode* node, int is_inc, int is_postfix) {
	ASTNode* target = node->left;
	int r_addr = allocate_register();
	DataType val_type = target->type;
	int is_byte = 0;

	// 1. Resolve target l-value memory address into r_addr
	if (target->kind == AST_IDENT) {
		Symbol* sym = lookup_symbol(target->name);
		if (!sym) { fprintf(stderr, "Semantic Error: '%s' undefined.\n", target->name); exit(1); }
		if (sym->is_register) { fprintf(stderr, "Semantic Error: Address of register '%s'.\n", sym->name); exit(1); }
		val_type = sym->type;
		is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);

		if (sym->is_global_var) printf("    lea %s, dword ptr [%s]\n", reg_names[r_addr], sym->asm_label);
		else if (sym->offset < 0) printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r_addr], -sym->offset);
		else printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r_addr], sym->offset);
	}
	else if (target->kind == AST_ARRAY_ACCESS) {
		free_register(r_addr);
		r_addr = emit_subscript_address(target, &val_type);
		is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);
	}

	else if (target->kind == AST_MEMBER_ACCESS) {
		int calc_off = 0;

		if (target->op == TOKEN_ARROW) {
			resolve_member_offset(target, &calc_off, &val_type);
			is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);
			emit_code(target->left);
			int r_ptr = ensure_register_loaded(target->left->int_val);
			printf("    lea %s, dword ptr [%s + %d]\n", reg_names[r_addr], reg_names[r_ptr], calc_off);
			free_register(r_ptr);
		}
		else {
			int r_arr_base = emit_dot_base_address(target, &calc_off, &val_type);
			is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);
			if (r_arr_base != -1) {
				free_register(r_addr);
				r_addr = ensure_register_loaded(r_arr_base);
				if (calc_off != 0) {
					printf("    add %s, %d\n", reg_names[r_addr], calc_off);
				}
			}
			else {
				resolve_member_offset(target, &calc_off, &val_type);
				is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);
				ASTNode* root_id = target;
				while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
				Symbol* s_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;

				if (s_sym && s_sym->is_global_var)
					printf("    lea %s, dword ptr [%s + %d]\n", reg_names[r_addr], s_sym->asm_label, calc_off - s_sym->offset);
				else if (calc_off < 0)
					printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r_addr], -calc_off);
				else
					printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r_addr], calc_off);
			}
		}
	}

	else if (target->kind == AST_UNOP && target->op == TOKEN_STAR) {
		emit_code(target->left);
		int r_ptr = ensure_register_loaded(target->left->int_val);
		printf("    mov %s, %s\n", reg_names[r_addr], reg_names[r_ptr]);
		free_register(r_ptr);

		if (target->left->type.kind == TYPE_POINTER && target->left->type.base_type != NULL) {
			val_type = *(target->left->type.base_type);
		}
		is_byte = (val_type.kind == TYPE_CHAR && val_type.base_type == NULL && !val_type.is_array);
	}
	else {
		fprintf(stderr, "Semantic Error: Lvalue required for ++/--.\n");
		exit(1);
	}

	// 2. Handle 64-bit double ++/-- via SSE2 addsd/subsd
	if (is_double_scalar(val_type)) {
		r_addr = ensure_register_loaded(r_addr);
		int old_tmp = allocate_double_temp();
		int new_tmp = allocate_double_temp();
		int lbl = gen_label();

		printf("    .data\ninc_dbl_one_%d REAL8 1.0\n    .code\n", lbl);
		printf("    movsd xmm0, qword ptr [%s]\n", reg_names[r_addr]);
		if (is_postfix) {
			emit_double_store_xmm0(old_tmp);
		}
		printf("    %s xmm0, qword ptr [inc_dbl_one_%d]\n", is_inc ? "addsd" : "subsd", lbl);
		printf("    movsd qword ptr [%s], xmm0\n", reg_names[r_addr]);
		if (!is_postfix) {
			emit_double_store_xmm0(new_tmp);
		}
		free_register(r_addr);

		node->int_val = is_postfix ? old_tmp : new_tmp;
		node->type = val_type;
		return;
	}

	// 3. Load current value, preserve old value if postfix, compute new value, and store back
	int r_val = allocate_register();
	r_addr = ensure_register_loaded(r_addr);
	emit_scalar_load_mem(r_val, val_type, reg_names[r_addr]);

	int r_ret = is_postfix ? allocate_register() : r_val;
	if (is_postfix) {
		r_val = ensure_register_loaded(r_val);
		r_addr = ensure_register_loaded(r_addr);
		printf("    mov %s, %s\n", reg_names[r_ret], reg_names[r_val]);
	}

	// 4. Apply typed pointer stride scaling (sizeof(*ptr)) or scalar +1 / -1
	int stride = 1;
	if (val_type.kind == TYPE_POINTER || val_type.base_type != NULL) {
		stride = get_pointer_stride(val_type);
	}

	if (val_type.kind == TYPE_FLOAT && val_type.base_type == NULL) {
		int lbl = gen_label();
		printf("    .data\ninc_one_%d REAL4 1.0\n    .code\n", lbl);
		printf("    movd xmm0, %s\n", reg_names[r_val]);
		printf("    %s xmm0, dword ptr [inc_one_%d]\n", is_inc ? "addss" : "subss", lbl);
		printf("    movd %s, xmm0\n", reg_names[r_val]);
	}
	else {
		printf("    %s %s, %d\n", is_inc ? "add" : "sub", reg_names[r_val], stride);
	}

	emit_scalar_store_mem(r_val, val_type, reg_names[r_addr]);

	free_register(r_addr);
	if (is_postfix) free_register(r_val);

	node->int_val = r_ret;
	node->type = val_type;
}

static int emit_dot_base_address(ASTNode* member_node, int* out_total_offset, DataType* out_type) {
	ASTNode* root = member_node;
	while (root && root->kind == AST_MEMBER_ACCESS && root->op == TOKEN_PERIOD) {
		root = root->left;
	}

	if (root && (root->kind == AST_ARRAY_ACCESS ||
		(root->kind == AST_MEMBER_ACCESS && root->op == TOKEN_ARROW))) {
		ASTNode* addr_node = create_node(AST_UNOP);
		addr_node->op = TOKEN_AMP;
		addr_node->left = root;
		emit_code(addr_node);
		int r_base = ensure_register_loaded(addr_node->int_val);
		free(addr_node);

		// Compute inner dot-member offsets starting right above 'root'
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
		return r_base;
	}
	return -1; // Standard variable/global struct handled directly via ebp/label
}

static void reclaim_unused_double_temps(void) {
	// Safe to reset spill_stack_offset back to spill_base_offset whenever all 3 GPRs are idle
	if (!reg_map[0] && !reg_map[1] && !reg_map[2] &&
		spill_depth[0] == 0 && spill_depth[1] == 0 && spill_depth[2] == 0) {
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
		int r_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n", reg_names[r_cond]);
		printf("    je $$L%d\n", l_false);
		free_register(r_cond);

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
			int out_reg = allocate_register();

			// True branch
			emit_code(node->left);
			int r_true = ensure_register_loaded(node->left->int_val);
			if (r_true != out_reg) {
				printf("    mov %s, %s\n", reg_names[out_reg], reg_names[r_true]);
			}
			free_register(r_true);
			printf("    jmp $$L%d\n", l_end);

			// False branch
			printf("$$L%d:\n", l_false);
			emit_code(node->right);
			int r_false = ensure_register_loaded(node->right->int_val);
			if (r_false != out_reg) {
				printf("    mov %s, %s\n", reg_names[out_reg], reg_names[r_false]);
			}
			free_register(r_false);

			printf("$$L%d:\n", l_end);
			node->int_val = out_reg;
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
		printf("    sub esp, %d\n", node->int_val + MAX_SPILLS);

		emit_code(node->body);

		printf("    mov esp, ebp\n    pop ebp\n    ret\n%s endp\n\n", node->name);
		break;
	}

	case AST_IDENT: {
		Symbol* sym = lookup_symbol(node->name);
		if (!sym) { fprintf(stderr, "Semantic Error: '%s' unresolved.\n", node->name); exit(1); }

		node->type = sym->type;

		if (sym->type.kind == TYPE_FUNC) {
			int r = allocate_register();
			printf("    mov %s, offset %s\n", reg_names[r], sym->name);
			node->type = make_pointer_to(sym->type);
			node->int_val = r;
			break;
		}

		if (sym->type.is_array) {
			int r = allocate_register();
			if (sym->is_global_var) {
				printf("    lea %s, dword ptr [%s]\n", reg_names[r], sym->asm_label);
			}
			else if (sym->offset < 0) {
				printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r], -sym->offset);
			}
			else {
				printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r], sym->offset);
			}
			DataType elem = sym->type;
			elem.is_array = 0;
			elem.dim_count = 0;
			node->type = make_pointer_to(elem);
			node->int_val = r;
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
			int r = allocate_register();
			emit_scalar_load_mem(r, sym->type, mem_buf);
			node->int_val = r;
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
			int r = allocate_register();
			if (node->type.kind == TYPE_INT) {
				printf("    mov %s, %d\n", reg_names[r], node->int_val);
			}
			else if (node->type.kind == TYPE_FLOAT) {
				int lbl = gen_label();
				add_buffered_float(lbl, node->float_val);
				printf("    mov %s, dword ptr [flt_lbl_%d]\n", reg_names[r], lbl);
			}
			else if (node->type.kind == TYPE_POINTER) {
				int lbl = gen_label();
				add_buffered_string(lbl, node->name, node->int_val);
				printf("    lea %s, str_lbl_%d\n", reg_names[r], lbl);
			}
			node->int_val = r;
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
				int r_tmp = allocate_register();
				emit_double_load_xmm0(node->left->int_val);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    setne %s\n", reg_names_8[r_tmp]);
				printf("    movzx %s, %s\n", reg_names[r_tmp], reg_names_8[r_tmp]);
				printf("    cmp %s, 0\n", reg_names[r_tmp]);
				free_register(r_tmp);
			}
			else {
				int rl = ensure_register_loaded(node->left->int_val);
				printf("    cmp %s, 0\n", reg_names[rl]);
				free_register(rl);
			}

			if (node->op == TOKEN_LOGAND) printf("    je $$L%d\n", shortcut_label);
			else                          printf("    jne $$L%d\n", shortcut_label);

			int out_reg = allocate_register();

			emit_code(node->right);
			if (is_double_scalar(node->right->type)) {
				emit_double_load_xmm0(node->right->int_val);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    setne %s\n", reg_names_8[out_reg]);
				printf("    movzx %s, %s\n", reg_names[out_reg], reg_names_8[out_reg]);
			}
			else {
				int rr = ensure_register_loaded(node->right->int_val);
				printf("    cmp %s, 0\n", reg_names[rr]);
				printf("    setne %s\n", reg_names_8[out_reg]);
				printf("    movzx %s, %s\n", reg_names[out_reg], reg_names_8[out_reg]);
				free_register(rr);
			}

			printf("    jmp $$L%d\n", end_label);
			printf("$$L%d:\n", shortcut_label);
			printf("    mov %s, %d\n", reg_names[out_reg], (node->op == TOKEN_LOGAND) ? 0 : 1);
			printf("$$L%d:\n", end_label);

			node->int_val = out_reg;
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
				int r = allocate_register();
				printf("    comisd xmm0, xmm1\n");
				if (node->op == TOKEN_EQUAL)              printf("    sete %s\n", reg_names_8[r]);
				else if (node->op == TOKEN_NOT_EQUAL)     printf("    setne %s\n", reg_names_8[r]);
				else if (node->op == TOKEN_LESS)          printf("    setb %s\n", reg_names_8[r]);
				else if (node->op == TOKEN_LESS_EQUAL)    printf("    setbe %s\n", reg_names_8[r]);
				else if (node->op == TOKEN_GREATER)       printf("    seta %s\n", reg_names_8[r]);
				else if (node->op == TOKEN_GREATER_EQUAL) printf("    setae %s\n", reg_names_8[r]);
				printf("    movzx %s, %s\n", reg_names[r], reg_names_8[r]);
				node->int_val = r;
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
		int rl = node->left->int_val;

		emit_code(node->right);
		int rr = node->right->int_val;

		// Recover spilled operands safely without clobbering each other
		if (rl >= 0 && rl < 3 && is_reg_spilled(rl)) {
			int saved_rr_state = (rr >= 0 && rr < 3) ? reg_map[rr] : 0;
			if (rr >= 0 && rr < 3) reg_map[rr] = 1;
			rl = ensure_register_loaded(rl);
			if (rr >= 0 && rr < 3) reg_map[rr] = saved_rr_state;
		}
		if (rr >= 0 && rr < 3 && is_reg_spilled(rr)) {
			int saved_rl_state = (rl >= 0 && rl < 3) ? reg_map[rl] : 0;
			if (rl >= 0 && rl < 3) reg_map[rl] = 1;
			rr = ensure_register_loaded(rr);
			if (rl >= 0 && rl < 3) reg_map[rl] = saved_rl_state;
		}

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
						int ext_eax = (reg_map[0] && rl != 0 && rr != 0);
						int ext_edx = (reg_map[2] && rl != 2 && rr != 2);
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
				int save_ecx = (reg_map[1] && rl != 1 && rr != 1);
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
				int ext_eax_active = (reg_map[0] && rl != 0 && rr != 0);
				int ext_edx_active = (reg_map[2] && rl != 2 && rr != 2);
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
				free_register(rr);
				node->int_val = rl;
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
				free_register(rr);
				node->int_val = rl;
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
			free_register(rr);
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
				node->int_val = rl;
				node->type.kind = TYPE_INT;
			}
			else {
				if (node->op == TOKEN_PLUS)       printf("    addss xmm0, xmm1\n");
				else if (node->op == TOKEN_MINUS) printf("    subss xmm0, xmm1\n");
				else if (node->op == TOKEN_STAR)  printf("    mulss xmm0, xmm1\n");
				else if (node->op == TOKEN_SLASH) printf("    divss xmm0, xmm1\n");
				printf("    movd %s, xmm0\n", reg_names[rl]);
				node->int_val = rl;
				node->type.kind = TYPE_FLOAT;
			}
		}
		break;
	}

	case AST_ARRAY_ACCESS: {
		DataType elem_type;
		int r_ad = emit_subscript_address(node, &elem_type);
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
			node->int_val = r_ad;
		}
		else if (is_double_scalar(elem_type)) {
			node->type = elem_type;
			int tmp = allocate_double_temp();
			printf("    movsd xmm0, qword ptr [%s]\n", reg_names[r_ad]);
			emit_double_store_xmm0(tmp);
			free_register(r_ad);
			node->int_val = tmp;
		}
		else {
			node->type = elem_type;
			emit_scalar_load_mem(r_ad, elem_type, reg_names[r_ad]);
			node->int_val = r_ad;
		}
		break;
	}

	case AST_ASSIGN: {
		node->int_val = -1;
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
			int r_addr = allocate_register();
			if (right_sym->type.kind == TYPE_FUNC) printf("    mov %s, offset %s\n", reg_names[r_addr], right_sym->name);
			else if (right_sym->is_global_var)     printf("    lea %s, dword ptr [%s]\n", reg_names[r_addr], right_sym->asm_label);
			else if (right_sym->offset < 0)        printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r_addr], -right_sym->offset);
			else                                   printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r_addr], right_sym->offset);
			if (left_sym->is_global_var)           printf("    mov dword ptr [%s], %s\n", left_sym->asm_label, reg_names[r_addr]);
			else if (left_sym->offset < 0)         printf("    mov dword ptr [ebp - %d], %s\n", -left_sym->offset, reg_names[r_addr]);
			else                                   printf("    mov dword ptr [ebp + %d], %s\n", left_sym->offset, reg_names[r_addr]);
			node->int_val = r_addr;
			return;
		}
		// Implicit conversion when assigning between float, double, and integer types
		ASTNode* rhs_node = node->right;
		int rhs_is_dbl = is_double_scalar(rhs_node->type);
		int lhs_is_dbl = is_double_scalar(node->left->type);
		emit_code(rhs_node);
		int rv = rhs_node->int_val;
		// Normalize rv into a stack temp offset if LHS is double, or into a GPR if LHS is non-double
		if (lhs_is_dbl && !rhs_is_dbl) {
			rv = ensure_register_loaded(rv);
			int tmp = allocate_double_temp();
			if (rhs_node->type.kind == TYPE_FLOAT) {
				printf("    movd xmm0, %s\n", reg_names[rv]);
				printf("    cvtss2sd xmm0, xmm0\n");
			}
			else {
				printf("    cvtsi2sd xmm0, %s\n", reg_names[rv]);
			}
			emit_double_store_xmm0(tmp);
			free_register(rv);
			rv = tmp;
		}
		else if (!lhs_is_dbl && rhs_is_dbl) {
			int r_conv = allocate_register();
			emit_double_load_xmm0(rv);
			if (node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL) {
				printf("    cvtsd2ss xmm0, xmm0\n");
				printf("    movd %s, xmm0\n", reg_names[r_conv]);
			}
			else {
				printf("    cvttsd2si %s, xmm0\n", reg_names[r_conv]);
			}
			rv = r_conv;
		}
		else if (!lhs_is_dbl && node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL &&
			(rhs_node->type.kind == TYPE_INT || rhs_node->type.kind == TYPE_SHORT || rhs_node->type.kind == TYPE_CHAR)) {
			rv = ensure_register_loaded(rv);
			printf("    cvtsi2ss xmm0, %s\n", reg_names[rv]);
			printf("    movd %s, xmm0\n", reg_names[rv]);
		}
		else if (!lhs_is_dbl && (node->left->type.kind == TYPE_INT || node->left->type.kind == TYPE_SHORT || node->left->type.kind == TYPE_CHAR) &&
			node->left->type.base_type == NULL && rhs_node->type.kind == TYPE_FLOAT) {
			rv = ensure_register_loaded(rv);
			printf("    movd xmm0, %s\n", reg_names[rv]);
			printf("    cvttss2si %s, xmm0\n", reg_names[rv]);
		}
		else if (!lhs_is_dbl) {
			rv = ensure_register_loaded(rv);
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
				emit_scalar_store_mem(rv, sym->type, mem_buf);
			}
		}
		else if (node->left->kind == AST_UNOP && node->left->op == TOKEN_STAR) {
			ASTNode* addr_node = node->left->left;
			if (addr_node && addr_node->kind == AST_UNOP && addr_node->op == TOKEN_TYPEDEF) {
				addr_node = addr_node->left;
			}
			emit_code(addr_node);
			int r_addr = ensure_register_loaded(addr_node->int_val);
			if (lhs_is_dbl) {
				emit_double_load_xmm0(rv);
				printf("    movsd qword ptr [%s], xmm0\n", reg_names[r_addr]);
			}
			else {
				emit_scalar_store_mem(rv, node->left->type, reg_names[r_addr]);
			}
			free_register(r_addr);
		}
		else if (node->left->kind == AST_MEMBER_ACCESS) {
			DataType target_type;
			int calculated_offset = 0;
			char mem_buf[128];
			if (node->left->op == TOKEN_ARROW) {
				emit_code(node->left->left);
				int r_ptr = ensure_register_loaded(node->left->left->int_val);
				resolve_member_offset(node->left, &calculated_offset, &target_type);
				snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[r_ptr], calculated_offset);
				if (lhs_is_dbl) {
					emit_double_load_xmm0(rv);
					printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
				}
				else {
					emit_scalar_store_mem(rv, target_type, mem_buf);
				}
				free_register(r_ptr);
			}
			else {
				int r_arr_base = emit_dot_base_address(node->left, &calculated_offset, &target_type);
				if (r_arr_base != -1) {
					snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[r_arr_base], calculated_offset);
					if (lhs_is_dbl) {
						emit_double_load_xmm0(rv);
						printf("    movsd qword ptr [%s], xmm0\n", mem_buf);
					}
					else {
						emit_scalar_store_mem(rv, target_type, mem_buf);
					}
					free_register(r_arr_base);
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
						emit_scalar_store_mem(rv, target_type, mem_buf);
					}
				}
			}
		}
		else if (node->left->kind == AST_ARRAY_ACCESS) {
			DataType elem_type;
			int r_ad = emit_subscript_address(node->left, &elem_type);
			if (lhs_is_dbl) {
				emit_double_load_xmm0(rv);
				printf("    movsd qword ptr [%s], xmm0\n", reg_names[r_ad]);
			}
			else {
				rv = ensure_register_loaded(rv);
				emit_scalar_store_mem(rv, elem_type, reg_names[r_ad]);
			}
			free_register(r_ad);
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
			int rl = ensure_register_loaded(node->left->int_val);
			int r_dest = allocate_register();
			printf("    cvtsi2ss xmm0, %s\n", reg_names[rl]);
			printf("    movd %s, xmm0\n", reg_names[r_dest]);
			free_register(rl);
			node->int_val = r_dest;
			break;
		}
		// Implicit double promotion node
		if (node->op == TOKEN_DOUBLE) {
			emit_code(node->left);
			int out_tmp = allocate_double_temp();
			int rl = ensure_register_loaded(node->left->int_val);
			if (node->left->type.kind == TYPE_FLOAT) {
				printf("    movd xmm0, %s\n", reg_names[rl]);
				printf("    cvtss2sd xmm0, xmm0\n");
			}
			else {
				printf("    cvtsi2sd xmm0, %s\n", reg_names[rl]);
			}
			free_register(rl);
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
				int r = allocate_register();
				if (sym->type.kind == TYPE_FUNC)      printf("    mov %s, offset %s\n", reg_names[r], sym->name);
				else if (sym->is_global_var)          printf("    lea %s, dword ptr [%s]\n", reg_names[r], sym->asm_label);
				else if (sym->offset < 0)             printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r], -sym->offset);
				else                                  printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r], sym->offset);
				node->int_val = r;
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
					int r = allocate_register();
					emit_code(node->left->left);
					int r_ptr = ensure_register_loaded(node->left->left->int_val);
					printf("    lea %s, dword ptr [%s + %d]\n", reg_names[r], reg_names[r_ptr], calc_off);
					free_register(r_ptr);
					node->int_val = r;
				}
				else {
					int r_arr_base = emit_dot_base_address(node->left, &calc_off, &target_type);
					if (r_arr_base != -1) {
						r_arr_base = ensure_register_loaded(r_arr_base);
						if (calc_off != 0) printf("    add %s, %d\n", reg_names[r_arr_base], calc_off);
						node->int_val = r_arr_base;
					}
					else {
						resolve_member_offset(node->left, &calc_off, &target_type);
						int r = allocate_register();
						ASTNode* root_id = node->left;
						while (root_id && root_id->kind == AST_MEMBER_ACCESS) root_id = root_id->left;
						Symbol* s_sym = (root_id && root_id->kind == AST_IDENT) ? lookup_symbol(root_id->name) : NULL;
						if (s_sym && s_sym->is_global_var)
							printf("    lea %s, dword ptr [%s + %d]\n", reg_names[r], s_sym->asm_label, calc_off - s_sym->offset);
						else if (calc_off < 0)
							printf("    lea %s, dword ptr [ebp - %d]\n", reg_names[r], -calc_off);
						else
							printf("    lea %s, dword ptr [ebp + %d]\n", reg_names[r], calc_off);
						node->int_val = r;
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
		int rl = node->left->int_val;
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
					node->int_val = rl;
				}
				else {
					int out_tmp = allocate_double_temp();
					int rl_loaded = ensure_register_loaded(rl);
					if (from_type == TYPE_FLOAT) {
						printf("    movd xmm0, %s\n", reg_names[rl_loaded]);
						printf("    cvtss2sd xmm0, xmm0\n");
					}
					else {
						printf("    cvtsi2sd xmm0, %s\n", reg_names[rl_loaded]);
					}
					free_register(rl_loaded);
					emit_double_store_xmm0(out_tmp);
					node->int_val = out_tmp;
				}
				break;
			}
			// Case 2: Casting FROM double to non-double
			if (from_type == TYPE_DOUBLE) {
				int r_dest = allocate_register();
				emit_double_load_xmm0(rl);
				if (to_type == TYPE_FLOAT) {
					printf("    cvtsd2ss xmm0, xmm0\n");
					printf("    movd %s, xmm0\n", reg_names[r_dest]);
				}
				else {
					printf("    cvttsd2si %s, xmm0\n", reg_names[r_dest]);
					if (to_type == TYPE_CHAR) {
						if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[r_dest], reg_names_8[r_dest]);
						else                       printf("    movsx %s, %s\n", reg_names[r_dest], reg_names_8[r_dest]);
					}
					else if (to_type == TYPE_SHORT) {
						if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[r_dest], reg_names_16[r_dest]);
						else                       printf("    movsx %s, %s\n", reg_names[r_dest], reg_names_16[r_dest]);
					}
				}
				node->int_val = r_dest;
				break;
			}
			// Case 3: GPR / float casts
			int r_dest = allocate_register();
			int rl_loaded = ensure_register_loaded(rl);
			if ((from_type == TYPE_INT || from_type == TYPE_SHORT || from_type == TYPE_CHAR) && to_type == TYPE_FLOAT) {
				printf("    cvtsi2ss xmm0, %s\n", reg_names[rl_loaded]);
				printf("    movd %s, xmm0\n", reg_names[r_dest]);
			}
			else if (from_type == TYPE_FLOAT && (to_type == TYPE_INT || to_type == TYPE_SHORT || to_type == TYPE_CHAR)) {
				printf("    movd xmm0, %s\n", reg_names[rl_loaded]);
				printf("    cvttss2si %s, xmm0\n", reg_names[r_dest]);
			}
			else {
				printf("    mov %s, %s\n", reg_names[r_dest], reg_names[rl_loaded]);
			}
			if (to_type == TYPE_CHAR && !target_is_pointer_cast) {
				if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[r_dest], reg_names_8[r_dest]);
				else                       printf("    movsx %s, %s\n", reg_names[r_dest], reg_names_8[r_dest]);
			}
			else if (to_type == TYPE_SHORT && !target_is_pointer_cast) {
				if (node->type.is_unsigned) printf("    movzx %s, %s\n", reg_names[r_dest], reg_names_16[r_dest]);
				else                       printf("    movsx %s, %s\n", reg_names[r_dest], reg_names_16[r_dest]);
			}
			free_register(rl_loaded);
			node->int_val = r_dest;
			break;
		}
		// Pointer Dereference (*)
		if (node->op == TOKEN_STAR) {
			if (node->left->type.kind == TYPE_POINTER && node->left->type.base_type &&
				node->left->type.base_type->kind == TYPE_FUNC) {
				node->int_val = rl;
				break;
			}
			int r_addr = ensure_register_loaded(rl);
			if (is_double_scalar(node->type)) {
				int tmp = allocate_double_temp();
				printf("    movsd xmm0, qword ptr [%s]\n", reg_names[r_addr]);
				emit_double_store_xmm0(tmp);
				free_register(r_addr);
				node->int_val = tmp;
			}
			else {
				int r = allocate_register();
				emit_scalar_load_mem(r, node->type, reg_names[r_addr]);
				free_register(r_addr);
				node->int_val = r;
			}
		}
		// Unary Minus (-)
		else if (node->op == TOKEN_MINUS) {
			if (is_double_scalar(node->type)) {
				int lbl = gen_label();
				int out_tmp = allocate_double_temp();
				printf("    .data\ndbl_neg_mask_%d REAL8 -1.0\n    .code\n", lbl);
				emit_double_load_xmm0(rl);
				printf("    mulsd xmm0, qword ptr [dbl_neg_mask_%d]\n", lbl);
				emit_double_store_xmm0(out_tmp);
				node->int_val = out_tmp;
			}
			else {
				int rl_loaded = ensure_register_loaded(rl);
				if (node->type.kind == TYPE_FLOAT) {
					int lbl = gen_label();
					printf("    .data\nneg_mask_%d REAL4 -1.0\n    .code\n", lbl);
					printf("    movss xmm1, dword ptr [neg_mask_%d]\n", lbl);
					printf("    movd xmm0, %s\n", reg_names[rl_loaded]);
					printf("    mulss xmm0, xmm1\n");
					printf("    movd %s, xmm0\n", reg_names[rl_loaded]);
				}
				else {
					printf("    neg %s\n", reg_names[rl_loaded]);
				}
				node->int_val = rl_loaded;
			}
		}
		// Logical NOT (!)
		else if (node->op == TOKEN_NOT) {
			if (is_double_scalar(node->left->type)) {
				int r = allocate_register();
				emit_double_load_xmm0(rl);
				printf("    xorpd xmm1, xmm1\n");
				printf("    ucomisd xmm0, xmm1\n");
				printf("    sete %s\n", reg_names_8[r]);
				printf("    movzx %s, %s\n", reg_names[r], reg_names_8[r]);
				node->int_val = r;
			}
			else {
				int rl_loaded = ensure_register_loaded(rl);
				printf("    cmp %s, 0\n", reg_names[rl_loaded]);
				printf("    sete %s\n", reg_names_8[rl_loaded]);
				printf("    movzx %s, %s\n", reg_names[rl_loaded], reg_names_8[rl_loaded]);
				node->int_val = rl_loaded;
			}
		}
		// Bitwise NOT (~)
		else if (node->op == TOKEN_BITNOT) {
			int rl_loaded = ensure_register_loaded(rl);
			printf("    not %s\n", reg_names[rl_loaded]);
			node->int_val = rl_loaded;
		}
		break;
	}
	case AST_IF: {
		int l_else = gen_label(), l_end = gen_label();
		emit_code(node->cond);
		if (is_double_scalar(node->cond->type)) {
			int r_cond = allocate_register();
			emit_double_load_xmm0(node->cond->int_val);
			printf("    xorpd xmm1, xmm1\n");
			printf("    ucomisd xmm0, xmm1\n");
			printf("    setne %s\n", reg_names_8[r_cond]);
			printf("    movzx %s, %s\n", reg_names[r_cond], reg_names_8[r_cond]);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[r_cond], l_else);
			free_register(r_cond);
		}
		else {
			int r_cond = ensure_register_loaded(node->cond->int_val);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[r_cond], l_else);
			free_register(r_cond);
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
				reclaim_unused_double_temps();
			}
			s = s->next;
		}
		break;
	}
	case AST_WHILE: {
		int l_co = gen_label(), l_en = gen_label();
		loop_stack[loop_stack_top++] = (LoopFrame){ l_co, l_en };
		printf("$$L%d:\n", l_co);
		reset_register_pool();
		emit_code(node->cond);
		int r_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n    je $$L%d\n", reg_names[r_cond], l_en);
		free_register(r_cond);
		emit_code(node->body);
		printf("    jmp $$L%d\n$$L%d:\n", l_co, l_en);
		loop_stack_top--;
		break;
	}
	case AST_DO_WHILE: {
		int l_body = gen_label(), l_cond = gen_label(), l_end = gen_label();
		loop_stack[loop_stack_top++] = (LoopFrame){ l_cond, l_end };
		printf("$$L%d:\n", l_body);
		emit_code(node->body);
		printf("$$L%d:\n", l_cond);
		reset_register_pool();
		emit_code(node->cond);
		int r_cond = ensure_register_loaded(node->cond->int_val);
		printf("    cmp %s, 0\n    jne $$L%d\n", reg_names[r_cond], l_body);
		free_register(r_cond);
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
		loop_stack[loop_stack_top++] = (LoopFrame){ l_st, l_en };
		printf("$$L%d:\n", l_co);
		reset_register_pool();
		if (node->cond) {
			emit_code(node->cond);
			int r_cond = ensure_register_loaded(node->cond->int_val);
			printf("    cmp %s, 0\n    je $$L%d\n", reg_names[r_cond], l_en);
			free_register(r_cond);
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
			if (is_double_scalar(node->left->type)) {
				printf("    fld qword ptr [ebp - %d]\n", node->left->int_val);
			}
			else if (node->left->type.kind == TYPE_FLOAT && node->left->type.base_type == NULL) {
				int r_val = ensure_register_loaded(node->left->int_val);
				printf("    sub esp, 4\n");
				printf("    mov dword ptr [esp], %s\n", reg_names[r_val]);
				printf("    fld dword ptr [esp]\n");
				printf("    add esp, 4\n");
				free_register(r_val);
			}
			else {
				int r_val = ensure_register_loaded(node->left->int_val);
				printf("    mov eax, %s\n", reg_names[r_val]);
				free_register(r_val);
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
		int call_base_reg_map[3];
		int call_base_spill_depth[3];
		int call_base_spill_stack[3][MAX_SPILL_DEPTH];
		for (int i = 0; i < 3; i++) {
			call_base_reg_map[i] = reg_map[i];
			call_base_spill_depth[i] = spill_depth[i];
			for (int d = 0; d < spill_depth[i]; d++) {
				call_base_spill_stack[i][d] = spill_stack[i][d];
			}
		}
		int saved_caller_regs[3] = { 0 };
		for (int i = 0; i < 3; i++) {
			if (call_base_reg_map[i]) {
				printf("    push %s\n", reg_names[i]);
				saved_caller_regs[i] = 1;
			}
		}

		Symbol* callee_sym = (!node->is_indirect) ? lookup_symbol(node->name) : NULL;
		int promote_float_to_double = (!callee_sym || callee_sym->is_variadic);

		int total_stack_bytes = 0;
		for (int i = count - 1; i >= 0; i--) {
			ASTNode* curr_arg = args_array[i];
			for (int j = 0; j < 3; j++) {
				reg_map[j] = call_base_reg_map[j];
				spill_depth[j] = call_base_spill_depth[j];
				for (int d = 0; d < spill_depth[j]; d++) {
					spill_stack[j][d] = call_base_spill_stack[j][d];
				}
			}
			emit_code(curr_arg);
			DataTypeKind arg_kind = curr_arg->type.kind;
			int arg_is_ptr = (curr_arg->type.base_type != NULL || curr_arg->type.is_array);
			if (curr_arg->kind == AST_IDENT) {
				Symbol* sym = lookup_symbol(curr_arg->name);
				if (sym) {
					arg_kind = sym->type.kind;
					arg_is_ptr = (sym->type.base_type != NULL || sym->type.is_array);
				}
			}
			if (arg_kind == TYPE_DOUBLE && !arg_is_ptr) {
				emit_double_load_xmm0(curr_arg->int_val);
				printf("    sub esp, 8\n");
				printf("    movsd qword ptr [esp], xmm0\n");
				total_stack_bytes += 8;
			}
			else if (arg_kind == TYPE_FLOAT && !arg_is_ptr && promote_float_to_double) {
				int r_val = ensure_register_loaded(curr_arg->int_val);
				printf("    movd xmm0, %s\n", reg_names[r_val]);
				printf("    cvtss2sd xmm0, xmm0\n");
				printf("    sub esp, 8\n");
				printf("    movsd qword ptr [esp], xmm0\n");
				total_stack_bytes += 8;
				free_register(r_val);
			}
			else {
				int r_val = ensure_register_loaded(curr_arg->int_val);
				printf("    push %s\n", reg_names[r_val]);
				total_stack_bytes += 4;
				free_register(r_val);
			}
		}

		for (int i = 0; i < 3; i++) {
			reg_map[i] = call_base_reg_map[i];
			spill_depth[i] = call_base_spill_depth[i];
			for (int d = 0; d < spill_depth[i]; d++) {
				spill_stack[i][d] = call_base_spill_stack[i][d];
			}
		}
		if (node->is_indirect) {
			emit_code(node->right);
			int r_fn = ensure_register_loaded(node->right->int_val);
			printf("    call %s\n", reg_names[r_fn]);
			free_register(r_fn);
		}
		else {
			printf("    call %s\n", node->name);
		}
		if (total_stack_bytes > 0) {
			printf("    add esp, %d\n", total_stack_bytes);
		}
		Symbol* func_sym = (!node->is_indirect) ? lookup_symbol(node->name) : NULL;
		int returns_double = is_double_scalar(node->type) ||
			(func_sym && func_sym->type.kind == TYPE_FUNC && func_sym->type.base_type &&
				is_double_scalar(*(func_sym->type.base_type)));
		int returns_float = (!returns_double) && ((node->type.kind == TYPE_FLOAT && node->type.base_type == NULL) ||
			(func_sym && func_sym->type.kind == TYPE_FUNC && func_sym->type.base_type &&
				func_sym->type.base_type->kind == TYPE_FLOAT && func_sym->type.base_type->base_type == NULL));
		if (returns_double) {
			int out_tmp = allocate_double_temp();
			printf("    fstp qword ptr [ebp - %d]\n", out_tmp);
			for (int i = 2; i >= 0; i--) {
				if (saved_caller_regs[i]) printf("    pop %s\n", reg_names[i]);
			}
			node->type.kind = TYPE_DOUBLE;
			node->int_val = out_tmp;
		}
		else {
			int r = allocate_register();
			int r_was_spilled = is_reg_spilled(r);
			if (returns_float) {
				printf("    sub esp, 4\n");
				printf("    fstp dword ptr [esp]\n");
				printf("    mov %s, dword ptr [esp]\n", reg_names[r]);
				printf("    add esp, 4\n");
				node->type.kind = TYPE_FLOAT;
			}
			else {
				printf("    mov %s, eax\n", reg_names[r]);
				DataType ret_t = node->type;
				if (func_sym && func_sym->type.kind == TYPE_FUNC && func_sym->type.base_type) {
					ret_t = *(func_sym->type.base_type);
				}
				if (is_char_scalar(ret_t)) {
					printf("    %s %s, %s\n", ret_t.is_unsigned ? "movzx" : "movsx", reg_names[r], reg_names_8[r]);
				}
				else if (is_short_scalar(ret_t)) {
					printf("    %s %s, %s\n", ret_t.is_unsigned ? "movzx" : "movsx", reg_names[r], reg_names_16[r]);
				}
			}
			if (r_was_spilled) {
				for (int i = 2; i >= 0; i--) {
					if (saved_caller_regs[i]) {
						if (i == r) printf("    add esp, 4\n");
						else        printf("    pop %s\n", reg_names[i]);
					}
				}
			}
			else {
				for (int i = 2; i >= 0; i--) {
					if (saved_caller_regs[i]) printf("    pop %s\n", reg_names[i]);
				}
			}
			node->int_val = r;
		}
		break;
	}
	case AST_MEMBER_ACCESS: {
		DataType target_type;
		int calculated_offset = 0;
		char mem_buf[128];
		if (node->op == TOKEN_ARROW) {
			emit_code(node->left);
			int r_ptr = ensure_register_loaded(node->left->int_val);
			resolve_member_offset(node, &calculated_offset, &target_type);
			snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[r_ptr], calculated_offset);
			if (is_double_scalar(target_type)) {
				int tmp = allocate_double_temp();
				printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
				emit_double_store_xmm0(tmp);
				node->int_val = tmp;
			}
			else {
				int r = allocate_register();
				emit_scalar_load_mem(r, target_type, mem_buf);
				node->int_val = r;
			}
			free_register(r_ptr);
			node->type = target_type;
			break;
		}
		else {
			int r_arr_base = emit_dot_base_address(node, &calculated_offset, &target_type);
			if (r_arr_base != -1) {
				r_arr_base = ensure_register_loaded(r_arr_base);
				snprintf(mem_buf, sizeof(mem_buf), "%s + %d", reg_names[r_arr_base], calculated_offset);
				if (is_double_scalar(target_type)) {
					int tmp = allocate_double_temp();
					printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
					emit_double_store_xmm0(tmp);
					node->int_val = tmp;
				}
				else {
					int r = allocate_register();
					emit_scalar_load_mem(r, target_type, mem_buf);
					node->int_val = r;
				}
				free_register(r_arr_base);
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
				if (is_double_scalar(target_type)) {
					int tmp = allocate_double_temp();
					printf("    movsd xmm0, qword ptr [%s]\n", mem_buf);
					emit_double_store_xmm0(tmp);
					node->int_val = tmp;
				}
				else {
					int r = allocate_register();
					emit_scalar_load_mem(r, target_type, mem_buf);
					node->int_val = r;
				}
			}
			node->type = target_type;
			break;
		}
	}
	case AST_SWITCH: {
		int l_end = gen_label();
		int l_default = -1;
		loop_stack[loop_stack_top++] = (LoopFrame){ -1, l_end };
		emit_code(node->left);
		int r_cond = ensure_register_loaded(node->left->int_val);
		printf("    ; --- BEGIN SWITCH JUMP CASCADE --- \n");
		ASTNode* s = (node->body && node->body->kind == AST_BLOCK) ? node->body->body : node->body;
		while (s) {
			if (s->kind == AST_CASE) {
				s->op = gen_label();
				printf("    cmp %s, %d\n", reg_names[r_cond], s->int_val);
				printf("    je $$L%d\n", s->op);
			}
			else if (s->kind == AST_DEFAULT) {
				s->op = gen_label();
				l_default = s->op;
			}
			s = s->next;
		}
		free_register(r_cond);
		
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