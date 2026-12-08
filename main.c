#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <string.h>
#include <io.h>
#include "cc.h"
#include "emit.h"

#define MAX_LINE 256

int is_codegen_phase = 0;

extern Token cur_tok;
void optimize_and_emit(FILE* out_file, const char* raw_line);
void flush_peephole(FILE* out_file);

// External entry points from preprocessor.c
extern int run_preprocessor(const char* input_filename, const char* output_filename);
extern void add_include_dir(const char* dir);

static int ends_with_obj(const char* path) {
	if (!path) return 0;
	size_t len = strlen(path);
	if (len < 4) return 0;
	const char* ext = path + len - 4;
	return ((ext[0] == '.') &&
		(ext[1] == 'o' || ext[1] == 'O') &&
		(ext[2] == 'b' || ext[2] == 'B') &&
		(ext[3] == 'j' || ext[3] == 'J'));
}

static void make_default_obj_name(const char* input_file, char* out_buf, size_t max_len) {
	strncpy(out_buf, input_file, max_len - 5);
	out_buf[max_len - 5] = '\0';
	char* dot = strrchr(out_buf, '.');
	char* slash = strrchr(out_buf, '/');
	char* bslash = strrchr(out_buf, '\\');
	if (dot && (!slash || dot > slash) && (!bslash || dot > bslash)) {
		strcpy(dot, ".obj");
	}
	else {
		strcat(out_buf, ".obj");
	}
}

int main(int argc, char* argv[]) {
	setvbuf(stdout, NULL, _IONBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);

	// Parse CLI arguments: [-I<dir>] [-c] [-S] [-o <out>] <source.c> [output_file]
	const char* input_file = NULL;
	const char* output_file = NULL;
	int force_obj = 0;
	int force_asm = 0;

	for (int i = 1; i < argc; i++) {
		if (strncmp(argv[i], "-I", 2) == 0) {
			if (argv[i][2] != '\0') {
				add_include_dir(argv[i] + 2);
			}
			else if (i + 1 < argc) {
				add_include_dir(argv[++i]);
			}
			else {
				fprintf(stderr, "Error: Missing directory path after -I option.\n");
				return 1;
			}
		}
		else if (strcmp(argv[i], "-c") == 0) {
			force_obj = 1;
		}
		else if (strcmp(argv[i], "-S") == 0) {
			force_asm = 1;
		}
		else if (strcmp(argv[i], "-o") == 0) {
			if (i + 1 < argc) {
				output_file = argv[++i];
			}
			else {
				fprintf(stderr, "Error: Missing filename after -o option.\n");
				return 1;
			}
		}
		else if (!input_file) {
			input_file = argv[i];
		}
		else if (!output_file) {
			output_file = argv[i];
		}
		else {
			fprintf(stderr, "Usage: cc_compiler [-I<dir>] [-c|-S] [-o <out>] <source.c> [output]\n");
			return 1;
		}
	}

	if (!input_file) {
		fprintf(stderr, "Usage: cc_compiler [-I<dir>] [-c|-S] [-o <out>] <source.c> [output]\n");
		return 1;
	}

	int use_obj_mode = 0;
	char default_obj_path[260];
	if (force_obj || (!force_asm && ends_with_obj(output_file))) {
		use_obj_mode = 1;
		if (!output_file) {
			make_default_obj_name(input_file, default_obj_path, sizeof(default_obj_path));
			output_file = default_obj_path;
		}
	}

	// --- PHASE 1: STANDALONE COHESIVE MACRO PREPROCESSOR PASS ---
	const char* staging_file = "cc_preprocessed_source.i";

	if (!run_preprocessor(input_file, staging_file)) {
		fprintf(stderr, "Fatal Error: Macro preprocessing phase failed.\n");
		return 1;
	}

	FILE* f = fopen(staging_file, "rb");
	if (!f) {
		fprintf(stderr, "Error: Could not open preprocessed staging source stream.\n");
		return 1;
	}

	// --- OBJ OUTPUT PIPELINE (DIRECT COFF .OBJ EMISSION) ---
	if (use_obj_mode) {
		emit_init(EMIT_MODE_OBJ);
		emit_set_obj_output(output_file);
		emit_begin_module();

		is_codegen_phase = 0;
		init_lexer(f);
		cur_tok = next_token();

		while (cur_tok.type != TOKEN_EOF) {
			ASTNode* ast = parse_program();

			is_codegen_phase = 1;
			emit_code(ast);
			is_codegen_phase = 0;

			void clear_local_symbols(void);
			clear_local_symbols();
		}

		emit_external_declarations();
		emit_global_variables();
		void flush_global_data_segment(void);
		flush_global_data_segment();

		emit_end_module();

		fclose(f);
		remove(staging_file);
		return 0;
	}

	// --- ASM OUTPUT PIPELINE (MASM TEXT + TWO-PASS PEEPHOLE OPTIMIZER) ---
	FILE* final_output = stdout;
	if (output_file != NULL) {
		final_output = fopen(output_file, "w");
		if (!final_output) {
			fprintf(stderr, "Error: Could not create output assembly file %s\n", output_file);
			fclose(f);
			remove(staging_file);
			return 1;
		}
	}

	int orig_stdout_fd = _dup(_fileno(stdout));

	if (freopen("cc_compiler_temp.asm", "w+", stdout) == NULL) {
		fprintf(stderr, "Compiler internal file streaming failure.\n");
		fclose(f);
		remove(staging_file);
		if (final_output != stdout) fclose(final_output);
		return 1;
	}

	emit_init(EMIT_MODE_ASM);
	emit_begin_module();

	is_codegen_phase = 0;
	init_lexer(f);
	cur_tok = next_token();

	while (cur_tok.type != TOKEN_EOF) {
		ASTNode* ast = parse_program();

		is_codegen_phase = 1;
		emit_code(ast);
		is_codegen_phase = 0;

		void clear_local_symbols(void);
		clear_local_symbols();
	}

	emit_external_declarations();
	emit_global_variables();
	void flush_global_data_segment(void);
	flush_global_data_segment();

	emit_end_module();
	fflush(stdout);

	_dup2(orig_stdout_fd, _fileno(stdout));
	_close(orig_stdout_fd);
	freopen("CONOUT$", "w", stdout);

	fclose(f);
	remove(staging_file);

	FILE* raw_asm = fopen("cc_compiler_temp.asm", "r");
	if (!raw_asm) {
		fprintf(stderr, "Error: Could not open unoptimized assembly stream file.\n");
		if (final_output != stdout) fclose(final_output);
		return 1;
	}

	char line_buffer[MAX_LINE];
	void peephole_scan_labels(const char* raw_line);
	while (fgets(line_buffer, sizeof(line_buffer), raw_asm)) {
		peephole_scan_labels(line_buffer);
	}

	rewind(raw_asm);
	while (fgets(line_buffer, sizeof(line_buffer), raw_asm)) {
		line_buffer[strcspn(line_buffer, "\r\n")] = '\0';
		optimize_and_emit(final_output, line_buffer);
	}
	flush_peephole(final_output);

	fclose(raw_asm);
	if (final_output != stdout) fclose(final_output);
	remove("cc_compiler_temp.asm");

	return 0;
}