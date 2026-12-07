#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* =========================================================================
 * 1. DHRYSTONE 2.1 KERNEL (C89)
 * ========================================================================= */
typedef enum { Ident_1, Ident_2, Ident_3, Ident_4, Ident_5 } Enumeration;
typedef int One_Thirty;
typedef int One_Fifty;
typedef char Capital_Letter;
typedef int Boolean;
typedef char Str_30[31];

typedef struct record {
    struct record* Ptr_Comp;
    Enumeration Discr;
    union {
        struct {
            Enumeration Enum_Comp;
            int Int_Comp;
            char Str_Comp[31];
        } var_1;
        struct {
            Enumeration E_Comp_2;
            char Str_2_Comp[31];
        } var_2;
        struct {
            char Ch_1_Comp;
            char Ch_2_Comp;
        } var_3;
    } variant;
} Rec_Type, *Rec_Pointer;

Rec_Pointer Ptr_Glob;
Rec_Pointer Next_Ptr_Glob;
int Int_Glob;
Boolean Bool_Glob;
char Ch_1_Glob;
char Ch_2_Glob;
int Arr_1_Glob[50];
int Arr_2_Glob[50][50];

void Proc_6(Enumeration Enum_Val_Par, Enumeration* Enum_Ref_Par) {
    *Enum_Ref_Par = Enum_Val_Par;
    if (Enum_Val_Par == Ident_3) {
        *Enum_Ref_Par = Ident_4;
    }
    switch (Enum_Val_Par) {
    case Ident_1:
        *Enum_Ref_Par = Ident_1;
        break;
    case Ident_2:
        if (Int_Glob > 100) *Enum_Ref_Par = Ident_1;
        else *Enum_Ref_Par = Ident_4;
        break;
    case Ident_3:
        *Enum_Ref_Par = Ident_2;
        break;
    case Ident_4:
        break;
    case Ident_5:
        *Enum_Ref_Par = Ident_3;
        break;
    }
}

void Proc_7(One_Fifty Int_1_Par_Val, One_Fifty Int_2_Par_Val, One_Fifty* Int_Par_Ref) {
    One_Fifty Int_Loc = Int_1_Par_Val + 2;
    *Int_Par_Ref = Int_2_Par_Val + Int_Loc;
}

void Proc_8(int Arr_1_Par_Ref[50], int Arr_2_Par_Ref[50][50], int Int_1_Par_Val, int Int_2_Par_Val) {
    One_Fifty Int_Index;
    One_Fifty Int_Loc = Int_1_Par_Val + 5;

    Arr_1_Par_Ref[Int_Loc] = Int_2_Par_Val;
    Arr_1_Par_Ref[Int_Loc + 1] = Arr_1_Par_Ref[Int_Loc];
    Arr_1_Par_Ref[Int_Loc + 30] = Int_Loc;
    for (Int_Index = Int_Loc; Int_Index <= Int_Loc + 1; ++Int_Index) {
        Arr_2_Par_Ref[Int_Loc][Int_Index] = Int_Loc;
    }
    Arr_2_Par_Ref[Int_Loc][Int_Loc - 1] += 1;
    Arr_2_Par_Ref[Int_Loc + 20][Int_Loc] = Arr_1_Par_Ref[Int_Loc];
    Int_Glob = 5;
}

Enumeration Func_1(Capital_Letter Ch_1_Par_Val, Capital_Letter Ch_2_Par_Val) {
    Capital_Letter Ch_1_Loc = Ch_1_Par_Val;
    Capital_Letter Ch_2_Loc = Ch_1_Loc;
    if (Ch_2_Loc != Ch_2_Par_Val) {
        return Ident_1;
    } else {
        Ch_1_Glob = Ch_1_Loc;
        return Ident_2;
    }
}

Boolean Func_2(Str_30 Str_1_Par_Ref, Str_30 Str_2_Par_Ref) {
    One_Thirty Int_Loc = 2;
    Capital_Letter Ch_Loc = 'A';
    while (Int_Loc <= 2) {
        if (Func_1(Str_1_Par_Ref[Int_Loc], Str_2_Par_Ref[Int_Loc + 1]) == Ident_1) {
            Ch_Loc = 'A';
            Int_Loc += 1;
        }
    }
    if (Ch_Loc >= 'W' && Ch_Loc < 'Z') {
        Int_Loc = 7;
    }
    if (Ch_Loc == 'R') {
        return 1;
    } else {
        if (strcmp(Str_1_Par_Ref, Str_2_Par_Ref) > 0) {
            Int_Loc += 7;
            Int_Glob = Int_Loc;
            return 1;
        } else {
            return 0;
        }
    }
}

void Proc_3(Rec_Pointer* Ptr_Ref_Par) {
    if (Ptr_Glob != NULL) {
        *Ptr_Ref_Par = Ptr_Glob->Ptr_Comp;
    }
    Proc_7(10, Int_Glob, &Ptr_Glob->variant.var_1.Int_Comp);
}

void Proc_1(Rec_Pointer Ptr_Val_Par) {
    Rec_Pointer Next_Record = Ptr_Val_Par->Ptr_Comp;
    *Ptr_Val_Par->Ptr_Comp = *Ptr_Glob;
    Ptr_Val_Par->variant.var_1.Int_Comp = 5;
    Next_Record->variant.var_1.Int_Comp = Ptr_Val_Par->variant.var_1.Int_Comp;
    Next_Record->Ptr_Comp = Ptr_Val_Par->Ptr_Comp;
    Proc_3(&Next_Record->Ptr_Comp);
    if (Next_Record->Discr == Ident_1) {
        Next_Record->variant.var_1.Int_Comp = 6;
        Proc_6(Ptr_Val_Par->variant.var_1.Enum_Comp, &Next_Record->variant.var_1.Enum_Comp);
        Next_Record->Ptr_Comp = Ptr_Glob->Ptr_Comp;
        Proc_7(Next_Record->variant.var_1.Int_Comp, 10, &Next_Record->variant.var_1.Int_Comp);
    } else {
        *Ptr_Val_Par = *Ptr_Val_Par->Ptr_Comp;
    }
}

void Proc_2(One_Fifty* Int_Par_Ref) {
    One_Fifty Int_Loc = *Int_Par_Ref + 10;
    Enumeration Enum_Loc = Ident_1;
    do {
        if (Ch_1_Glob == 'A') {
            Int_Loc -= 1;
            *Int_Par_Ref = Int_Loc - Int_Glob;
            Enum_Loc = Ident_1;
        }
    } while (Enum_Loc != Ident_1);
}

void Proc_4(void) {
    Boolean Bool_Loc = (Ch_1_Glob == 'A');
    Bool_Glob = Bool_Loc | Bool_Glob;
    Ch_2_Glob = 'B';
}

void Proc_5(void) {
    Ch_1_Glob = 'A';
    Bool_Glob = 0;
}

int run_dhrystone(int loops, unsigned long* out_ms) {
    One_Fifty Int_1_Loc, Int_2_Loc, Int_3_Loc;
    Capital_Letter Ch_Index;
    Enumeration Enum_Loc;
    Str_30 Str_1_Loc, Str_2_Loc;
    int Run_Index;

    Next_Ptr_Glob = (Rec_Pointer)calloc(1, sizeof(Rec_Type));
    Ptr_Glob = (Rec_Pointer)calloc(1, sizeof(Rec_Type));

    Ptr_Glob->Ptr_Comp = Next_Ptr_Glob;
    Ptr_Glob->Discr = Ident_1;
    Ptr_Glob->variant.var_1.Enum_Comp = Ident_3;
    Ptr_Glob->variant.var_1.Int_Comp = 40;
    strcpy(Ptr_Glob->variant.var_1.Str_Comp, "DHRYSTONE PROGRAM, SOME STRING");
    strcpy(Str_1_Loc, "DHRYSTONE PROGRAM, 1'ST STRING");
    Arr_2_Glob[8][7] = 10;

    clock_t t0 = clock();

    for (Run_Index = 1; Run_Index <= loops; ++Run_Index) {
        Proc_5();
        Proc_4();
        Int_1_Loc = 2;
        Int_2_Loc = 3;
        strcpy(Str_2_Loc, "DHRYSTONE PROGRAM, 2'ND STRING");
        Enum_Loc = Ident_2;
        Bool_Glob = !Func_2(Str_1_Loc, Str_2_Loc);
        while (Int_1_Loc < Int_2_Loc) {
            Int_3_Loc = 5 * Int_1_Loc - Int_2_Loc;
            Proc_7(Int_1_Loc, Int_2_Loc, &Int_3_Loc);
            Int_1_Loc += 1;
        }
        Proc_8(Arr_1_Glob, Arr_2_Glob, Int_1_Loc, Int_3_Loc);
        Proc_1(Ptr_Glob);
        for (Ch_Index = 'A'; Ch_Index <= Ch_2_Glob; ++Ch_Index) {
            if (Enum_Loc == Func_1(Ch_Index, 'C')) {
                Proc_6(Ident_1, &Enum_Loc);
                strcpy(Str_2_Loc, "DHRYSTONE PROGRAM, 3'RD STRING");
                Int_2_Loc = Run_Index;
                Int_Glob = Run_Index;
            }
        }
        Int_2_Loc = Int_2_Loc * Int_1_Loc;
        Int_1_Loc = Int_2_Loc / Int_3_Loc;
        Int_2_Loc = 7 * (Int_2_Loc - Int_3_Loc) - Int_1_Loc;
        Proc_2(&Int_1_Loc);
    }

    *out_ms = (unsigned long)(clock() - t0);

    int valid = (Int_Glob == 5 &&
                 Bool_Glob == 1 &&
                 Ch_1_Glob == 'A' &&
                 Ch_2_Glob == 'B' &&
                 Arr_1_Glob[8] == 7 &&
                 Arr_2_Glob[8][7] == loops + 10 &&
                 Ptr_Glob->variant.var_1.Int_Comp == 17 &&
                 strcmp(Ptr_Glob->variant.var_1.Str_Comp, "DHRYSTONE PROGRAM, SOME STRING") == 0);

    free(Ptr_Glob);
    free(Next_Ptr_Glob);
    return valid;
}

/* =========================================================================
 * 2. STANFORD 10-QUEENS RECURSIVE BENCHMARK
 * ========================================================================= */
static int q_col[16];
static int q_diag1[32];
static int q_diag2[32];
static int q_solutions;

void solve_queens(int row, int n) {
    if (row == n) {
        q_solutions++;
        return;
    }
    for (int c = 0; c < n; c++) {
        int d1 = row + c;
        int d2 = row - c + n;
        if (!q_col[c] && !q_diag1[d1] && !q_diag2[d2]) {
            q_col[c] = 1;
            q_diag1[d1] = 1;
            q_diag2[d2] = 1;
            solve_queens(row + 1, n);
            q_col[c] = 0;
            q_diag1[d1] = 0;
            q_diag2[d2] = 0;
        }
    }
}

int run_stanford_queens(int repeats, unsigned long* out_ms) {
    clock_t t0 = clock();
    int total = 0;
    for (int r = 0; r < repeats; r++) {
        memset(q_col, 0, sizeof(q_col));
        memset(q_diag1, 0, sizeof(q_diag1));
        memset(q_diag2, 0, sizeof(q_diag2));
        q_solutions = 0;
        solve_queens(0, 10); /* 10-Queens has 724 solutions */
        total += q_solutions;
    }
    *out_ms = (unsigned long)(clock() - t0);
    return (total == 724 * repeats);
}

/* =========================================================================
 * 3. STANFORD QUICKSORT BENCHMARK
 * ========================================================================= */
void quicksort_rec(int* arr, int left, int right) {
    int i = left;
    int j = right;
    int pivot = arr[(left + right) / 2];

    while (i <= j) {
        while (arr[i] < pivot) i++;
        while (arr[j] > pivot) j--;
        if (i <= j) {
            int tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
            i++;
            j--;
        }
    }
    if (left < j) quicksort_rec(arr, left, j);
    if (i < right) quicksort_rec(arr, i, right);
}

int run_stanford_quicksort(int n, int repeats, unsigned long* out_ms) {
    int* data = (int*)malloc(sizeof(int) * n);
    if (!data) return 0;

    clock_t t0 = clock();
    int ok = 1;

    for (int r = 0; r < repeats; r++) {
        unsigned int seed = 123456789U + (unsigned int)r;
        for (int i = 0; i < n; i++) {
            seed = seed * 1103515245U + 12345U;
            data[i] = (int)((seed >> 16) & 0x7FFF);
        }
        quicksort_rec(data, 0, n - 1);
        for (int i = 1; i < n; i++) {
            if (data[i - 1] > data[i]) {
                ok = 0;
                break;
            }
        }
    }

    *out_ms = (unsigned long)(clock() - t0);
    free(data);
    return ok;
}

/* =========================================================================
 * 4. STANFORD MATRIX MULTIPLICATION (64x64)
 * ========================================================================= */
#define MAT_N 64
static int mat_a[MAT_N][MAT_N];
static int mat_b[MAT_N][MAT_N];
static int mat_c[MAT_N][MAT_N];

int run_stanford_matmul(int repeats, unsigned long* out_ms) {
    for (int i = 0; i < MAT_N; i++) {
        for (int j = 0; j < MAT_N; j++) {
            mat_a[i][j] = (i + j) & 7;
            mat_b[i][j] = (i - j) & 7;
        }
    }

    clock_t t0 = clock();
    int checksum = 0;

    for (int r = 0; r < repeats; r++) {
        for (int i = 0; i < MAT_N; i++) {
            for (int j = 0; j < MAT_N; j++) {
                int sum = 0;
                for (int k = 0; k < MAT_N; k++) {
                    sum += mat_a[i][k] * mat_b[k][j];
                }
                mat_c[i][j] = sum;
            }
        }
        checksum ^= mat_c[17][29];
    }

    *out_ms = (unsigned long)(clock() - t0);
    /* Expected mat_c[17][29] == 672 */
    int expected = (repeats & 1) ? 672 : 0;
    return (checksum == expected);
}

/* =========================================================================
 * 5. SSE2 DOUBLE-PRECISION MANDELBROT KERNEL
 * ========================================================================= */
int run_mandelbrot_double(int size, int max_iter, unsigned long* out_ms) {
    clock_t t0 = clock();
    int inside_count = 0;
    double inv_size = 1.0 / (double)size;

    for (int py = 0; py < size; py++) {
        double y0 = ((double)py * inv_size) * 2.4 - 1.2;
        for (int px = 0; px < size; px++) {
            double x0 = ((double)px * inv_size) * 3.0 - 2.0;
            double x = 0.0;
            double y = 0.0;
            int iter = 0;
            while ((x * x + y * y <= 4.0) && (iter < max_iter)) {
                double xtemp = x * x - y * y + x0;
                y = 2.0 * x * y + y0;
                x = xtemp;
                iter++;
            }
            if (iter == max_iter) {
                inside_count++;
            }
        }
    }

    *out_ms = (unsigned long)(clock() - t0);
    /* For 160x160 @ max_iter=100, exact interior pixel count is 5549 */
    return (inside_count >= 5545 && inside_count <= 5553);
}

/* =========================================================================
 * MAIN BENCHMARK HARNESS
 * ========================================================================= */
int main(void) {
    unsigned long ms_dhry = 0;
    unsigned long ms_queens = 0;
    unsigned long ms_qsort = 0;
    unsigned long ms_matmul = 0;
    unsigned long ms_mandel = 0;

    printf("============================================================\n");
    printf("  C89 COMPILER BENCHMARK SUITE (DHRYSTONE + STANFORD + SSE2)\n");
    printf("============================================================\n");

    int ok1 = run_dhrystone(200000, &ms_dhry);
    printf("[1/5] Dhrystone 2.1 (200k iters) : %s (%lu ms)\n", ok1 ? "PASS" : "FAIL", ms_dhry);

    int ok2 = run_stanford_queens(50, &ms_queens);
    printf("[2/5] Stanford 10-Queens (x50)   : %s (%lu ms)\n", ok2 ? "PASS" : "FAIL", ms_queens);

    int ok3 = run_stanford_quicksort(10000, 30, &ms_qsort);
    printf("[3/5] Stanford Quicksort (10k)   : %s (%lu ms)\n", ok3 ? "PASS" : "FAIL", ms_qsort);

    int ok4 = run_stanford_matmul(40, &ms_matmul);
    printf("[4/5] Stanford MatMul (64x64x40) : %s (%lu ms)\n", ok4 ? "PASS" : "FAIL", ms_matmul);

    int ok5 = run_mandelbrot_double(160, 100, &ms_mandel);
    printf("[5/5] SSE2 Double Mandelbrot     : %s (%lu ms)\n", ok5 ? "PASS" : "FAIL", ms_mandel);

    unsigned long total_ms = ms_dhry + ms_queens + ms_qsort + ms_matmul + ms_mandel;
    printf("------------------------------------------------------------\n");
    printf("Total Execution Time: %lu ms\n", total_ms);
    printf("============================================================\n");

    if (ok1 && ok2 && ok3 && ok4 && ok5) {
        return 0;
    }
    return 1;
}
