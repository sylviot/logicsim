/*
 * LogicSim — Unit tests for simulation logic
 *
 * Compile & run:   bash build_tests.sh
 *                  ./test_sim.exe
 *
 * Each test function returns the number of failures it found.
 * main() accumulates them and exits non-zero if any test failed.
 */

#define SDL_MAIN_HANDLED   /* prevent SDL from hijacking main() on Windows */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "types.h"
#include "canvas.h"
#include "sim.h"

/* ── Minimal test framework ─────────────────────────────────────── */

static int g_total   = 0;
static int g_passed  = 0;
static int g_failed  = 0;

#define CHECK(expr) do {                                                  \
    g_total++;                                                            \
    if (expr) {                                                           \
        g_passed++;                                                       \
        printf("  PASS  %s\n", #expr);                                   \
    } else {                                                              \
        g_failed++;                                                       \
        printf("  FAIL  %s  (line %d)\n", #expr, __LINE__);             \
    }                                                                     \
} while (0)

#define CHECK_EQ(a, b) do {                                               \
    g_total++;                                                            \
    if ((a) == (b)) {                                                     \
        g_passed++;                                                       \
        printf("  PASS  %s == %s\n", #a, #b);                           \
    } else {                                                              \
        g_failed++;                                                       \
        printf("  FAIL  %s == %s  (got %d, expected %d, line %d)\n",    \
               #a, #b, (int)(a), (int)(b), __LINE__);                   \
    }                                                                     \
} while (0)

static void section(const char *name) {
    printf("\n──────────────────────────────\n");
    printf("  %s\n", name);
    printf("──────────────────────────────\n");
}

/* ── App bootstrap helpers ──────────────────────────────────────── */

/*
 * init_app: zero-fill and register all built-in component types.
 * Does NOT open a window or renderer — safe to call in tests.
 */
static void init_app(App *a) {
    memset(a, 0, sizeof(*a));

    CompType *ct;

    ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "AND",   MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){49, 110, 160, 255};

    ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "NOT",   MAX_NAME_LEN-1);
    ct->num_inputs = 1; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){110, 60, 160, 255};

    ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "CLOCK", MAX_NAME_LEN-1);
    ct->num_inputs = 0; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){160, 130, 20, 255};

    /* Canvas geometry — values don't affect simulation results */
    Canvas *c = &a->canvas;
    c->sx = 140; c->sy = 36; c->sw = 744; c->sh = 568;
    c->pin_spacing = 60;
    c->drag_node   = -1;
}

/*
 * type_idx: find a component type by name, return its index.
 */
static int type_idx(App *a, const char *name) {
    for (int i = 0; i < a->n_comp_types; i++)
        if (strcmp(a->comp_types[i].name, name) == 0) return i;
    return -1;
}

/*
 * eval: shorthand — run one simulation step on a fully set-up app.
 */
static void eval(App *a) { sim_evaluate(a); }

/* ══════════════════════════════════════════════════════════════════
 *  TestAND
 *  2 inputs, 1 output — truth table must cover all 4 combinations.
 *
 *  A  B  |  Y
 *  0  0  |  0
 *  0  1  |  0
 *  1  0  |  0
 *  1  1  |  1
 * ══════════════════════════════════════════════════════════════════ */
static void test_AND(void) {
    section("TestAND — porta AND (2 entradas, 1 saída)");

    /* Truth-table: {A, B, expected_Y} */
    const struct { bool a, b, y; } cases[4] = {
        {false, false, false},   /* 00 => 0 */
        {false, true,  false},   /* 01 => 0 */
        {true,  false, false},   /* 10 => 0 */
        {true,  true,  true },   /* 11 => 1 */
    };

    for (int i = 0; i < 4; i++) {
        App a;
        init_app(&a);
        Canvas *c = &a.canvas;

        /* Two input pins, one output pin */
        canvas_add_left_pin(c, "A");
        canvas_add_left_pin(c, "B");
        canvas_add_right_pin(c, "Y");

        /* Place AND node at centre of canvas */
        int ti = type_idx(&a, "AND");
        canvas_add_node(&a, c, ti, c->sx + c->sw/2, c->sy + c->sh/2);

        /* Wire A → AND.in[0],  B → AND.in[1],  AND.out[0] → Y */
        canvas_add_wire(c, PIN_SRC, 0, 0, 0);
        canvas_add_wire(c, PIN_SRC, 1, 0, 1);
        canvas_add_wire(c, 0, 0, PIN_DST, 0);

        /* Drive inputs */
        c->left[0].value = cases[i].a;
        c->left[1].value = cases[i].b;

        eval(&a);

        bool got = c->right[0].value;
        printf("  AND(%d, %d) => got=%d  expected=%d  ",
               (int)cases[i].a, (int)cases[i].b, (int)got, (int)cases[i].y);
        g_total++;
        if (got == cases[i].y) {
            g_passed++;
            printf("[PASS]\n");
        } else {
            g_failed++;
            printf("[FAIL]  <── linha %d\n", __LINE__);
        }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestNOT
 *  1 input, 1 output — 2 combinations.
 *
 *  A  |  Y
 *  0  |  1
 *  1  |  0
 * ══════════════════════════════════════════════════════════════════ */
static void test_NOT(void) {
    section("TestNOT — porta NOT (1 entrada, 1 saída)");

    const struct { bool a, y; } cases[2] = {
        {false, true },   /* 0 => 1 */
        {true,  false},   /* 1 => 0 */
    };

    for (int i = 0; i < 2; i++) {
        App a;
        init_app(&a);
        Canvas *c = &a.canvas;

        canvas_add_left_pin(c, "A");
        canvas_add_right_pin(c, "Y");

        int ti = type_idx(&a, "NOT");
        canvas_add_node(&a, c, ti, c->sx + c->sw/2, c->sy + c->sh/2);

        canvas_add_wire(c, PIN_SRC, 0, 0, 0);
        canvas_add_wire(c, 0, 0, PIN_DST, 0);

        c->left[0].value = cases[i].a;
        eval(&a);

        bool got = c->right[0].value;
        printf("  NOT(%d) => got=%d  expected=%d  ",
               (int)cases[i].a, (int)got, (int)cases[i].y);
        g_total++;
        if (got == cases[i].y) { g_passed++; printf("[PASS]\n"); }
        else                   { g_failed++; printf("[FAIL]  <── linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestCLOCK
 *  No inputs.  Each call to sim_evaluate() toggles the output.
 *  Starts at 0, so:  eval#1 => 1,  eval#2 => 0,  eval#3 => 1 …
 * ══════════════════════════════════════════════════════════════════ */
static void test_CLOCK(void) {
    section("TestCLOCK — oscilador (0 entradas, 1 saída)");

    App a;
    init_app(&a);
    Canvas *c = &a.canvas;

    canvas_add_right_pin(c, "CLK");

    int ti = type_idx(&a, "CLOCK");
    canvas_add_node(&a, c, ti, c->sx + c->sw/2, c->sy + c->sh/2);

    canvas_add_wire(c, 0, 0, PIN_DST, 0);

    /* Initial state: output_val[0] == false (memset'd to 0) */
    CHECK_EQ(c->nodes[0].output_val[0], false);

    eval(&a);   /* toggle: false => true */
    CHECK_EQ(c->right[0].value, true);

    eval(&a);   /* toggle: true => false */
    CHECK_EQ(c->right[0].value, false);

    eval(&a);   /* toggle again */
    CHECK_EQ(c->right[0].value, true);
}

/* ══════════════════════════════════════════════════════════════════
 *  TestAND_chain
 *  Two AND gates in series:
 *      A ─┐
 *         AND1 ─── AND2 ─── Y
 *      B ─┘         │
 *      C ───────────┘
 *
 *  Y = (A AND B) AND C
 *  Only {1,1,1} => 1; everything else => 0.
 * ══════════════════════════════════════════════════════════════════ */
static void test_AND_chain(void) {
    section("TestAND_chain — dois AND em série: Y = (A AND B) AND C");

    /* Truth table: all 8 combinations of 3 bits */
    const struct { bool a,b,c, y; } cases[8] = {
        {0,0,0, 0}, {0,0,1, 0}, {0,1,0, 0}, {0,1,1, 0},
        {1,0,0, 0}, {1,0,1, 0}, {1,1,0, 0}, {1,1,1, 1},
    };

    for (int i = 0; i < 8; i++) {
        App a;
        init_app(&a);
        Canvas *c = &a.canvas;

        canvas_add_left_pin(c, "A");
        canvas_add_left_pin(c, "B");
        canvas_add_left_pin(c, "C");
        canvas_add_right_pin(c, "Y");

        int ti = type_idx(&a, "AND");
        /* node 0 = AND1 (A,B), node 1 = AND2 (AND1_out, C) */
        canvas_add_node(&a, c, ti, c->sx + c->sw/3,   c->sy + c->sh/2);
        canvas_add_node(&a, c, ti, c->sx + 2*c->sw/3, c->sy + c->sh/2);

        /* AND1 inputs */
        canvas_add_wire(c, PIN_SRC, 0, 0, 0);   /* A  -> AND1.in0 */
        canvas_add_wire(c, PIN_SRC, 1, 0, 1);   /* B  -> AND1.in1 */
        /* AND2 inputs */
        canvas_add_wire(c, 0, 0, 1, 0);          /* AND1.out -> AND2.in0 */
        canvas_add_wire(c, PIN_SRC, 2, 1, 1);   /* C  -> AND2.in1 */
        /* Output */
        canvas_add_wire(c, 1, 0, PIN_DST, 0);   /* AND2.out -> Y */

        c->left[0].value = cases[i].a;
        c->left[1].value = cases[i].b;
        c->left[2].value = cases[i].c;
        eval(&a);

        bool got = c->right[0].value;
        printf("  (A=%d AND B=%d) AND C=%d => got=%d  expected=%d  ",
               (int)cases[i].a, (int)cases[i].b, (int)cases[i].c,
               (int)got, (int)cases[i].y);
        g_total++;
        if (got == cases[i].y) { g_passed++; printf("[PASS]\n"); }
        else                   { g_failed++; printf("[FAIL]  <── linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestNOT_AND
 *  NOT gate feeding one input of an AND gate:
 *      A ──NOT──┐
 *               AND ── Y      Y = (NOT A) AND B
 *      B ───────┘
 *
 *  A  B  |  NOT(A)  |  Y
 *  0  0  |    1     |  0
 *  0  1  |    1     |  1
 *  1  0  |    0     |  0
 *  1  1  |    0     |  0
 * ══════════════════════════════════════════════════════════════════ */
static void test_NOT_AND(void) {
    section("TestNOT_AND — NOT → AND: Y = (NOT A) AND B");

    const struct { bool a, b, y; } cases[4] = {
        {0, 0, 0},
        {0, 1, 1},
        {1, 0, 0},
        {1, 1, 0},
    };

    for (int i = 0; i < 4; i++) {
        App a;
        init_app(&a);
        Canvas *c = &a.canvas;

        canvas_add_left_pin(c, "A");
        canvas_add_left_pin(c, "B");
        canvas_add_right_pin(c, "Y");

        int ti_not = type_idx(&a, "NOT");
        int ti_and = type_idx(&a, "AND");
        /* node 0 = NOT, node 1 = AND */
        canvas_add_node(&a, c, ti_not, c->sx + c->sw/3,   c->sy + c->sh/2);
        canvas_add_node(&a, c, ti_and, c->sx + 2*c->sw/3, c->sy + c->sh/2);

        canvas_add_wire(c, PIN_SRC, 0, 0, 0);   /* A       -> NOT.in0       */
        canvas_add_wire(c, 0, 0,       1, 0);   /* NOT.out -> AND.in0       */
        canvas_add_wire(c, PIN_SRC, 1, 1, 1);   /* B       -> AND.in1       */
        canvas_add_wire(c, 1, 0, PIN_DST, 0);   /* AND.out -> Y             */

        c->left[0].value = cases[i].a;
        c->left[1].value = cases[i].b;
        eval(&a);

        bool got = c->right[0].value;
        printf("  (NOT %d) AND %d => got=%d  expected=%d  ",
               (int)cases[i].a, (int)cases[i].b, (int)got, (int)cases[i].y);
        g_total++;
        if (got == cases[i].y) { g_passed++; printf("[PASS]\n"); }
        else                   { g_failed++; printf("[FAIL]  <── linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestWire_passthrough
 *  Direct wire from left pin to right pin (no node): Y = A.
 * ══════════════════════════════════════════════════════════════════ */
static void test_wire_passthrough(void) {
    section("TestWire_passthrough — fio direto: Y = A");

    App a;
    init_app(&a);
    Canvas *c = &a.canvas;

    canvas_add_left_pin(c, "A");
    canvas_add_right_pin(c, "Y");
    canvas_add_wire(c, PIN_SRC, 0, PIN_DST, 0);

    c->left[0].value = false;
    eval(&a);
    CHECK_EQ(c->right[0].value, false);

    c->left[0].value = true;
    eval(&a);
    CHECK_EQ(c->right[0].value, true);
}

/* ══════════════════════════════════════════════════════════════════
 *  TestAND_feedback
 *
 *  Dois AND gates com saídas cruzadas (feedback):
 *
 *      A ──┬── X.in[0]          X.out ── Y.in[1]
 *          └── Y.in[0]          Y.out ── X.in[1]
 *
 *  X.out e Y.out também vão para as saídas finais.
 *
 *  Propriedades esperadas:
 *
 *  1. Estado inicial zero (X=0, Y=0), A=1
 *     → Ambos ficam em 0 (não há como "ligar" o ciclo a partir do zero,
 *       pois AND(1,0)=0 para os dois lados).
 *
 *  2. Estado estável um (X=1, Y=1), A=1
 *     → Ambos mantêm 1 (AND(1,1)=1 para os dois lados).
 *
 *  3. Estado estável zero, A=0
 *     → Independente do estado anterior, AND(0,*)=0 força tudo a 0.
 *
 *  4. Estado instável (X=1, Y=0), A=1
 *     → O avaliador deve produzir um resultado determinístico (sem loop
 *       infinito).  O resultado exato depende da fase-1 sincronizada,
 *       mas o importante é: sem travar e sem output indefinido.
 * ══════════════════════════════════════════════════════════════════ */

/* Helper: monta o circuito de feedback com dois AND gates.
 *   node 0 = AND_X   (in[0]=A, in[1]=Y.out)
 *   node 1 = AND_Y   (in[0]=A, in[1]=X.out)
 *   right[0] = X.out,  right[1] = Y.out
 */
static void build_and_feedback(App *a) {
    Canvas *c = &a->canvas;
    canvas_add_left_pin(c,  "A");
    canvas_add_right_pin(c, "X");
    canvas_add_right_pin(c, "Y");

    int ti = type_idx(a, "AND");
    canvas_add_node(a, c, ti, c->sx + c->sw/3,   c->sy + c->sh/2); /* node 0 = X */
    canvas_add_node(a, c, ti, c->sx + 2*c->sw/3, c->sy + c->sh/2); /* node 1 = Y */

    canvas_add_wire(c, PIN_SRC, 0,  0, 0);   /* A      → X.in[0] */
    canvas_add_wire(c, PIN_SRC, 0,  1, 0);   /* A      → Y.in[0] */
    canvas_add_wire(c,  0, 0,       1, 1);   /* X.out  → Y.in[1] */
    canvas_add_wire(c,  1, 0,       0, 1);   /* Y.out  → X.in[1] */
    canvas_add_wire(c,  0, 0, PIN_DST, 0);   /* X.out  → saída X */
    canvas_add_wire(c,  1, 0, PIN_DST, 1);   /* Y.out  → saída Y */
}

static void test_AND_feedback(void) {
    section("TestAND_feedback — dois AND com saídas cruzadas");

    /* ── Caso 1: estado inicial 0, A=1 → ambos ficam em 0 ── */
    {
        App a; init_app(&a);
        build_and_feedback(&a);
        a.canvas.left[0].value = true;
        /* output_val começa em 0 (memset) */
        eval(&a);
        bool x = a.canvas.right[0].value;
        bool y = a.canvas.right[1].value;
        printf("  Caso 1 (start=0,0 A=1): X=%d Y=%d  ", (int)x, (int)y);
        g_total++;
        if (x == false && y == false) { g_passed++; printf("[PASS]  X=0 Y=0 (estado zero estável)\n"); }
        else                          { g_failed++; printf("[FAIL]  esperado X=0 Y=0  linha %d\n", __LINE__); }
    }

    /* ── Caso 2: estado inicial 1, A=1 → ambos mantêm 1 ── */
    {
        App a; init_app(&a);
        build_and_feedback(&a);
        a.canvas.left[0].value = true;
        /* Força estado inicial {X=1, Y=1} */
        a.canvas.nodes[0].output_val[0] = true;
        a.canvas.nodes[1].output_val[0] = true;
        eval(&a);
        bool x = a.canvas.right[0].value;
        bool y = a.canvas.right[1].value;
        printf("  Caso 2 (start=1,1 A=1): X=%d Y=%d  ", (int)x, (int)y);
        g_total++;
        if (x == true && y == true)   { g_passed++; printf("[PASS]  X=1 Y=1 (estado um estável)\n"); }
        else                          { g_failed++; printf("[FAIL]  esperado X=1 Y=1  linha %d\n", __LINE__); }
    }

    /* ── Caso 3: A=0 → independente do estado, ambos vão a 0 ── */
    {
        App a; init_app(&a);
        build_and_feedback(&a);
        a.canvas.left[0].value = false;
        a.canvas.nodes[0].output_val[0] = true;   /* estado anterior = 1 */
        a.canvas.nodes[1].output_val[0] = true;
        eval(&a);
        bool x = a.canvas.right[0].value;
        bool y = a.canvas.right[1].value;
        printf("  Caso 3 (start=1,1 A=0): X=%d Y=%d  ", (int)x, (int)y);
        g_total++;
        if (x == false && y == false) { g_passed++; printf("[PASS]  X=0 Y=0 (A=0 reseta tudo)\n"); }
        else                          { g_failed++; printf("[FAIL]  esperado X=0 Y=0  linha %d\n", __LINE__); }
    }

    /* ── Caso 4: estado instável (X=1,Y=0), A=1 → sem travar, resultado determinístico ── */
    {
        App a; init_app(&a);
        build_and_feedback(&a);
        a.canvas.left[0].value = true;
        a.canvas.nodes[0].output_val[0] = true;    /* X=1 */
        a.canvas.nodes[1].output_val[0] = false;   /* Y=0 */
        eval(&a);
        /* Não testa valor exato — apenas verifica que a simulação terminou
           e produziu 0 ou 1 (sem UB ou estado indefinido). */
        bool x = a.canvas.right[0].value;
        bool y = a.canvas.right[1].value;
        printf("  Caso 4 (start=1,0 A=1): X=%d Y=%d  ", (int)x, (int)y);
        g_total++;
        /* Resultado deve ser determinístico: fase-1 dá X=0,Y=1 */
        if (x == false && y == true) { g_passed++; printf("[PASS]  X=0 Y=1 (fase-1 snapshot)\n"); }
        else                         { g_failed++; printf("[FAIL]  esperado X=0 Y=1  linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  SR-LATCH component registration helpers
 *
 *  The SR-LATCH component is built from nested custom types:
 *    SR-LATCH → NOR → OR → NAND
 *                        → NOT (builtin)
 *               → NOT (builtin)
 *
 *  Each register_* function appends one CompType to a->comp_types.
 *  Call them in dependency order: NAND, OR, NOR, SR-LATCH.
 * ══════════════════════════════════════════════════════════════════ */

/* NAND = AND + NOT (from NAND.json) */
static void register_nand(App *a) {
    CompType *ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "NAND", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 1;
    ct->n_nodes = 2;
    strncpy(ct->nodes[0].type_name, "AND",  MAX_NAME_LEN-1); ct->nodes[0].n_inputs = 2;
    strncpy(ct->nodes[1].type_name, "NOT",  MAX_NAME_LEN-1); ct->nodes[1].n_inputs = 1;
    ct->n_wires = 4;
    /* NAND.json wire order */
    ct->wires[0] = (Wire){0,0,       1,0,       false, true}; /* AND.out  → NOT.in[0]  */
    ct->wires[1] = (Wire){PIN_SRC,0, 0,0,       false, true}; /* in[0]   → AND.in[0]  */
    ct->wires[2] = (Wire){PIN_SRC,1, 0,1,       false, true}; /* in[1]   → AND.in[1]  */
    ct->wires[3] = (Wire){1,0,       PIN_DST,0, false, true}; /* NOT.out → out[0]     */
}

/* OR = NOT(A) + NOT(B) + NAND(¬A,¬B)  [De Morgan]  (from OR.json) */
static void register_or(App *a) {
    CompType *ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "OR", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 1;
    ct->n_nodes = 3;
    strncpy(ct->nodes[0].type_name, "NOT",  MAX_NAME_LEN-1); ct->nodes[0].n_inputs = 1;
    strncpy(ct->nodes[1].type_name, "NOT",  MAX_NAME_LEN-1); ct->nodes[1].n_inputs = 1;
    strncpy(ct->nodes[2].type_name, "NAND", MAX_NAME_LEN-1); ct->nodes[2].n_inputs = 2;
    ct->n_wires = 5;
    /* OR.json wire order */
    ct->wires[0] = (Wire){PIN_SRC,0, 1,0,       false, true}; /* in[0]    → NOT1.in[0]   */
    ct->wires[1] = (Wire){PIN_SRC,1, 0,0,       false, true}; /* in[1]    → NOT0.in[0]   */
    ct->wires[2] = (Wire){1,0,       2,0,       false, true}; /* NOT1.out → NAND2.in[0]  */
    ct->wires[3] = (Wire){0,0,       2,1,       false, true}; /* NOT0.out → NAND2.in[1]  */
    ct->wires[4] = (Wire){2,0,       PIN_DST,0, false, true}; /* NAND2.out → out[0]      */
}

/* NOR = OR + NOT  (from NOR.json) */
static void register_nor(App *a) {
    CompType *ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "NOR", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 1;
    ct->n_nodes = 2;
    strncpy(ct->nodes[0].type_name, "OR",  MAX_NAME_LEN-1); ct->nodes[0].n_inputs = 2;
    strncpy(ct->nodes[1].type_name, "NOT", MAX_NAME_LEN-1); ct->nodes[1].n_inputs = 1;
    ct->n_wires = 4;
    /* NOR.json wire order */
    ct->wires[0] = (Wire){0,0,       1,0,       false, true}; /* OR.out  → NOT.in[0] */
    ct->wires[1] = (Wire){1,0,       PIN_DST,0, false, true}; /* NOT.out → out[0]    */
    ct->wires[2] = (Wire){PIN_SRC,0, 0,0,       false, true}; /* in[0]  → OR.in[0]   */
    ct->wires[3] = (Wire){PIN_SRC,1, 0,1,       false, true}; /* in[1]  → OR.in[1]   */
}

/*
 * SR-LATCH = two cross-coupled NOR gates  (from SR-LATCH.json)
 *
 *   node 0 (lower NOR):  in[1](R) + NOR1.out → out[1]
 *   node 1 (upper NOR):  in[0](S) + NOR0.out → out[0]
 *
 *   With in[0]=1, in[1]=0  →  out[0]=0, out[1]=1
 *   With in[0]=0, in[1]=1  →  out[0]=1, out[1]=0
 *   With in[0]=0, in[1]=0  →  holds previous state
 *   With in[0]=1, in[1]=1  →  out[0]=0, out[1]=0 (forbidden)
 */
static void register_sr_latch(App *a) {
    CompType *ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "SR-LATCH", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 2;
    ct->n_nodes = 2;
    strncpy(ct->nodes[0].type_name, "NOR", MAX_NAME_LEN-1); ct->nodes[0].n_inputs = 2;
    strncpy(ct->nodes[1].type_name, "NOR", MAX_NAME_LEN-1); ct->nodes[1].n_inputs = 2;
    ct->n_wires = 6;
    /* SR-LATCH.json wire order */
    ct->wires[0] = (Wire){PIN_SRC,0, 1,0,       false, true}; /* in[0] → NOR1.in[0]      */
    ct->wires[1] = (Wire){PIN_SRC,1, 0,0,       false, true}; /* in[1] → NOR0.in[0]      */
    ct->wires[2] = (Wire){0,0,       PIN_DST,1, false, true}; /* NOR0.out → out[1]       */
    ct->wires[3] = (Wire){1,0,       PIN_DST,0, false, true}; /* NOR1.out → out[0]       */
    ct->wires[4] = (Wire){1,0,       0,1,       false, true}; /* NOR1.out → NOR0.in[1]   */
    ct->wires[5] = (Wire){0,0,       1,1,       false, true}; /* NOR0.out → NOR1.in[1]   */
}

/* init_app variant that also registers NAND, OR, NOR, SR-LATCH */
static void init_app_with_sr_latch(App *a) {
    init_app(a);
    register_nand(a);
    register_or(a);
    register_nor(a);
    register_sr_latch(a);
}

/*
 * D-LATCH = NOT + AND(D,E) + AND(NOT(D),E) + SR-LATCH  (from D-LATCH.json)
 *
 *   in[0]=D, in[1]=E
 *   S = AND(D, E)      → SR-LATCH.in[0]
 *   R = AND(NOT(D), E) → SR-LATCH.in[1]
 *   out[0] = SR.out[0], out[1] = SR.out[1]
 */
static void register_d_latch(App *a) {
    CompType *ct = &a->comp_types[a->n_comp_types++];
    strncpy(ct->name, "D-LATCH", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 2;
    ct->n_nodes = 4;
    strncpy(ct->nodes[0].type_name, "NOT",      MAX_NAME_LEN-1); ct->nodes[0].n_inputs = 1;
    strncpy(ct->nodes[1].type_name, "AND",      MAX_NAME_LEN-1); ct->nodes[1].n_inputs = 2;
    strncpy(ct->nodes[2].type_name, "AND",      MAX_NAME_LEN-1); ct->nodes[2].n_inputs = 2;
    strncpy(ct->nodes[3].type_name, "SR-LATCH", MAX_NAME_LEN-1); ct->nodes[3].n_inputs = 2;
    ct->n_wires = 9;
    /* D-LATCH.json wire order */
    ct->wires[0] = (Wire){PIN_SRC,0, 1,0,       false, true}; /* in[0]=D → AND1.in[0]     */
    ct->wires[1] = (Wire){PIN_SRC,0, 0,0,       false, true}; /* in[0]=D → NOT.in[0]      */
    ct->wires[2] = (Wire){0,0,       2,0,       false, true}; /* NOT.out → AND2.in[0]     */
    ct->wires[3] = (Wire){PIN_SRC,1, 1,1,       false, true}; /* in[1]=E → AND1.in[1]     */
    ct->wires[4] = (Wire){PIN_SRC,1, 2,1,       false, true}; /* in[1]=E → AND2.in[1]     */
    ct->wires[5] = (Wire){1,0,       3,0,       false, true}; /* AND1.out(S) → SR.in[0]   */
    ct->wires[6] = (Wire){2,0,       3,1,       false, true}; /* AND2.out(R) → SR.in[1]   */
    ct->wires[7] = (Wire){3,0,       PIN_DST,0, false, true}; /* SR.out[0] → out[0]       */
    ct->wires[8] = (Wire){3,1,       PIN_DST,1, false, true}; /* SR.out[1] → out[1]       */
}

/* init_app variant with the full D-LATCH chain */
static void init_app_with_d_latch(App *a) {
    init_app(a);
    register_nand(a);
    register_or(a);
    register_nor(a);
    register_sr_latch(a);
    register_d_latch(a);
}

/* ══════════════════════════════════════════════════════════════════
 *  TestSR_LATCH
 *
 *  Uses a single persistent App so latch state carries across evals.
 *
 *  Canvas circuit:
 *    left[0] = in0,  left[1] = in1
 *    node 0  = SR-LATCH
 *    right[0] = out0,  right[1] = out1
 *
 *  SR-LATCH truth table (from SR-LATCH.json wiring):
 *    in0=1, in1=0  →  out0=0, out1=1
 *    in0=0, in1=1  →  out0=1, out1=0
 *    in0=0, in1=0  →  hold previous state  ← THE BUG FIX BEING TESTED
 *    in0=1, in1=1  →  out0=0, out1=0  (forbidden)
 * ══════════════════════════════════════════════════════════════════ */
static void test_SR_LATCH(void) {
    section("TestSR_LATCH — latch NOR: set, hold, reset, hold, forbidden");

    App a;
    init_app_with_sr_latch(&a);

    Canvas *c = &a.canvas;
    canvas_add_left_pin(c,  "in0");
    canvas_add_left_pin(c,  "in1");
    canvas_add_right_pin(c, "out0");
    canvas_add_right_pin(c, "out1");

    int ti = type_idx(&a, "SR-LATCH");
    canvas_add_node(&a, c, ti, c->sx + c->sw/2, c->sy + c->sh/2);

    canvas_add_wire(c, PIN_SRC, 0, 0, 0);   /* in0 → LATCH.in[0]  */
    canvas_add_wire(c, PIN_SRC, 1, 0, 1);   /* in1 → LATCH.in[1]  */
    canvas_add_wire(c, 0, 0, PIN_DST, 0);   /* LATCH.out[0] → out0 */
    canvas_add_wire(c, 0, 1, PIN_DST, 1);   /* LATCH.out[1] → out1 */

    /* ── Caso 1: in0=1, in1=0 → força out0=0, out1=1 ── */
    c->left[0].value = true;
    c->left[1].value = false;
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 1 (in0=1 in1=0): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (!p && q) { g_passed++; printf("[PASS]  out0=0 out1=1\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=0 out1=1  linha %d\n", __LINE__); }
    }

    /* ── Caso 2: hold — in0=0, in1=0 → mantém out0=0, out1=1 ── */
    c->left[0].value = false;
    c->left[1].value = false;
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 2 (hold após 1): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (!p && q) { g_passed++; printf("[PASS]  out0=0 out1=1 (hold)\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=0 out1=1  linha %d\n", __LINE__); }
    }

    /* ── Caso 3: in0=0, in1=1 → força out0=1, out1=0 ── */
    c->left[0].value = false;
    c->left[1].value = true;
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 3 (in0=0 in1=1): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (p && !q) { g_passed++; printf("[PASS]  out0=1 out1=0\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=1 out1=0  linha %d\n", __LINE__); }
    }

    /* ── Caso 4: hold — in0=0, in1=0 → mantém out0=1, out1=0 ── */
    c->left[0].value = false;
    c->left[1].value = false;
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 4 (hold após 3): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (p && !q) { g_passed++; printf("[PASS]  out0=1 out1=0 (hold)\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=1 out1=0  linha %d\n", __LINE__); }
    }

    /* ── Caso 5: forbidden — in0=1, in1=1 → out0=0, out1=0 ── */
    c->left[0].value = true;
    c->left[1].value = true;
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 5 (in0=1 in1=1 — proibido): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (!p && !q) { g_passed++; printf("[PASS]  out0=0 out1=0\n"); }
        else          { g_failed++; printf("[FAIL]  esperado out0=0 out1=0  linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestD_LATCH
 *
 *  D-LATCH (transparent latch): in[0]=D, in[1]=E (enable)
 *
 *  Behavior:
 *    E=1 → latch is transparent: output follows D
 *    E=0 → latch holds: output keeps last value when E was 1
 *
 *  Canvas circuit:
 *    left[0]=D, left[1]=E
 *    node 0 = D-LATCH
 *    right[0]=out0, right[1]=out1
 *
 *  Expected (from SR-LATCH wiring: in[0]=1 → out[0]=0,out[1]=1):
 *    E=1,D=1 → out0=0, out1=1
 *    E=0,D=0 → hold: out0=0, out1=1  ← THE BUG BEING TESTED
 *    E=1,D=0 → out0=1, out1=0
 *    E=0,D=1 → hold: out0=1, out1=0  ← THE BUG BEING TESTED
 * ══════════════════════════════════════════════════════════════════ */
static void test_D_LATCH(void) {
    section("TestD_LATCH — latch transparente D: enable, hold, reset, hold");

    App a;
    init_app_with_d_latch(&a);

    Canvas *c = &a.canvas;
    canvas_add_left_pin(c,  "D");
    canvas_add_left_pin(c,  "E");
    canvas_add_right_pin(c, "out0");
    canvas_add_right_pin(c, "out1");

    int ti = type_idx(&a, "D-LATCH");
    canvas_add_node(&a, c, ti, c->sx + c->sw/2, c->sy + c->sh/2);

    canvas_add_wire(c, PIN_SRC, 0, 0, 0);   /* D → LATCH.in[0] */
    canvas_add_wire(c, PIN_SRC, 1, 0, 1);   /* E → LATCH.in[1] */
    canvas_add_wire(c, 0, 0, PIN_DST, 0);   /* LATCH.out[0] → out0 */
    canvas_add_wire(c, 0, 1, PIN_DST, 1);   /* LATCH.out[1] → out1 */

    /* ── Caso 1: E=1, D=1 → out0=0, out1=1 (set) ── */
    c->left[0].value = true;   /* D=1 */
    c->left[1].value = true;   /* E=1 */
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 1 (E=1 D=1): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (!p && q) { g_passed++; printf("[PASS]  out0=0 out1=1\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=0 out1=1  linha %d\n", __LINE__); }
    }

    /* ── Caso 2: E=0, D=0 → hold: out0=0, out1=1 ── */
    c->left[0].value = false;  /* D=0 */
    c->left[1].value = false;  /* E=0 */
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 2 (E=0 D=0 — hold): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (!p && q) { g_passed++; printf("[PASS]  out0=0 out1=1 (hold)\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=0 out1=1  linha %d\n", __LINE__); }
    }

    /* ── Caso 3: E=1, D=0 → out0=1, out1=0 (reset) ── */
    c->left[0].value = false;  /* D=0 */
    c->left[1].value = true;   /* E=1 */
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 3 (E=1 D=0): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (p && !q) { g_passed++; printf("[PASS]  out0=1 out1=0\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=1 out1=0  linha %d\n", __LINE__); }
    }

    /* ── Caso 4: E=0, D=1 → hold: out0=1, out1=0 ── */
    c->left[0].value = true;   /* D=1 */
    c->left[1].value = false;  /* E=0 */
    eval(&a);
    {
        bool p = c->right[0].value, q = c->right[1].value;
        printf("  Caso 4 (E=0 D=1 — hold): out0=%d out1=%d  ", (int)p, (int)q);
        g_total++;
        if (p && !q) { g_passed++; printf("[PASS]  out0=1 out1=0 (hold)\n"); }
        else         { g_failed++; printf("[FAIL]  esperado out0=1 out1=0  linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  TestDual_SR_LATCH
 *
 *  Two independent SR-LATCH instances on the same canvas must keep
 *  completely separate latch state — the bug being fixed here.
 *
 *  Canvas layout (mirrors fluxo_srlatch_unico.json):
 *    left[0]=S0, left[1]=R0  → SR-LATCH node 0 (first instance)
 *    left[2]=S1, left[3]=R1  → SR-LATCH node 1 (second instance)
 *    right[0..1] = SR-LATCH_0 outputs
 *    right[2..3] = SR-LATCH_1 outputs
 *
 *  Test sequence (proving independence):
 *    Step 1 — set latch 0, leave latch 1 in reset:
 *      SR0: S0=1, R0=0 → out0_0=0, out0_1=1
 *      SR1: S1=0, R1=1 → out1_0=1, out1_1=0
 *
 *    Step 2 — hold both (S=R=0): each must keep its own state.
 *      SR0 holds: out0_0=0, out0_1=1
 *      SR1 holds: out1_0=1, out1_1=0
 *
 *    Step 3 — swap: set latch 1, reset latch 0.
 *      SR0: S0=0, R0=1 → out0_0=1, out0_1=0
 *      SR1: S1=1, R1=0 → out1_0=0, out1_1=1
 *
 *    Step 4 — hold again.
 *      SR0 holds: out0_0=1, out0_1=0
 *      SR1 holds: out1_0=0, out1_1=1
 * ══════════════════════════════════════════════════════════════════ */
static void test_dual_SR_LATCH(void) {
    section("TestDual_SR_LATCH — dois SR-LATCH com estado independente");

    App a;
    init_app_with_sr_latch(&a);

    Canvas *c = &a.canvas;
    canvas_add_left_pin(c,  "S0");
    canvas_add_left_pin(c,  "R0");
    canvas_add_left_pin(c,  "S1");
    canvas_add_left_pin(c,  "R1");
    canvas_add_right_pin(c, "Q0");
    canvas_add_right_pin(c, "Qb0");
    canvas_add_right_pin(c, "Q1");
    canvas_add_right_pin(c, "Qb1");

    int ti = type_idx(&a, "SR-LATCH");
    /* node 0 = SR-LATCH instance 0 */
    canvas_add_node(&a, c, ti, c->sx + c->sw/3,   c->sy + c->sh/2);
    /* node 1 = SR-LATCH instance 1 */
    canvas_add_node(&a, c, ti, c->sx + 2*c->sw/3, c->sy + c->sh/2);

    /* SR-LATCH_0: left[0]=S0 → in[0], left[1]=R0 → in[1] */
    canvas_add_wire(c, PIN_SRC, 0,  0, 0);
    canvas_add_wire(c, PIN_SRC, 1,  0, 1);
    canvas_add_wire(c, 0, 0, PIN_DST, 0);
    canvas_add_wire(c, 0, 1, PIN_DST, 1);

    /* SR-LATCH_1: left[2]=S1 → in[0], left[3]=R1 → in[1] */
    canvas_add_wire(c, PIN_SRC, 2,  1, 0);
    canvas_add_wire(c, PIN_SRC, 3,  1, 1);
    canvas_add_wire(c, 1, 0, PIN_DST, 2);
    canvas_add_wire(c, 1, 1, PIN_DST, 3);

    /* ── Passo 1: SR0 set, SR1 reset ── */
    c->left[0].value = true;  c->left[1].value = false; /* S0=1 R0=0 */
    c->left[2].value = false; c->left[3].value = true;  /* S1=0 R1=1 */
    eval(&a);
    {
        bool q0  = c->right[0].value, qb0 = c->right[1].value;
        bool q1  = c->right[2].value, qb1 = c->right[3].value;
        printf("  Passo 1 (SR0:S=1,R=0 / SR1:S=0,R=1): "
               "SR0=[%d,%d] SR1=[%d,%d]  ", (int)q0,(int)qb0,(int)q1,(int)qb1);
        g_total++;
        if (!q0 && qb0 && q1 && !qb1)
            { g_passed++; printf("[PASS]  SR0=[0,1] SR1=[1,0]\n"); }
        else
            { g_failed++; printf("[FAIL]  esperado SR0=[0,1] SR1=[1,0]  linha %d\n", __LINE__); }
    }

    /* ── Passo 2: ambos em hold ── */
    c->left[0].value = false; c->left[1].value = false;
    c->left[2].value = false; c->left[3].value = false;
    eval(&a);
    {
        bool q0  = c->right[0].value, qb0 = c->right[1].value;
        bool q1  = c->right[2].value, qb1 = c->right[3].value;
        printf("  Passo 2 (hold): SR0=[%d,%d] SR1=[%d,%d]  ",
               (int)q0,(int)qb0,(int)q1,(int)qb1);
        g_total++;
        if (!q0 && qb0 && q1 && !qb1)
            { g_passed++; printf("[PASS]  SR0=[0,1] SR1=[1,0] (hold independente)\n"); }
        else
            { g_failed++; printf("[FAIL]  esperado SR0=[0,1] SR1=[1,0]  linha %d\n", __LINE__); }
    }

    /* ── Passo 3: SR0 reset, SR1 set (troca) ── */
    c->left[0].value = false; c->left[1].value = true;  /* S0=0 R0=1 */
    c->left[2].value = true;  c->left[3].value = false; /* S1=1 R1=0 */
    eval(&a);
    {
        bool q0  = c->right[0].value, qb0 = c->right[1].value;
        bool q1  = c->right[2].value, qb1 = c->right[3].value;
        printf("  Passo 3 (SR0:S=0,R=1 / SR1:S=1,R=0): "
               "SR0=[%d,%d] SR1=[%d,%d]  ", (int)q0,(int)qb0,(int)q1,(int)qb1);
        g_total++;
        if (q0 && !qb0 && !q1 && qb1)
            { g_passed++; printf("[PASS]  SR0=[1,0] SR1=[0,1]\n"); }
        else
            { g_failed++; printf("[FAIL]  esperado SR0=[1,0] SR1=[0,1]  linha %d\n", __LINE__); }
    }

    /* ── Passo 4: ambos em hold novamente ── */
    c->left[0].value = false; c->left[1].value = false;
    c->left[2].value = false; c->left[3].value = false;
    eval(&a);
    {
        bool q0  = c->right[0].value, qb0 = c->right[1].value;
        bool q1  = c->right[2].value, qb1 = c->right[3].value;
        printf("  Passo 4 (hold): SR0=[%d,%d] SR1=[%d,%d]  ",
               (int)q0,(int)qb0,(int)q1,(int)qb1);
        g_total++;
        if (q0 && !qb0 && !q1 && qb1)
            { g_passed++; printf("[PASS]  SR0=[1,0] SR1=[0,1] (hold independente)\n"); }
        else
            { g_failed++; printf("[FAIL]  esperado SR0=[1,0] SR1=[0,1]  linha %d\n", __LINE__); }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  Entry point
 * ══════════════════════════════════════════════════════════════════ */
int main(void) {
    printf("╔══════════════════════════════╗\n");
    printf("║  LogicSim — Testes Unitários ║\n");
    printf("╚══════════════════════════════╝\n");

    test_AND();
    test_NOT();
    test_CLOCK();
    test_AND_chain();
    test_NOT_AND();
    test_wire_passthrough();
    test_AND_feedback();
    test_SR_LATCH();
    test_D_LATCH();
    test_dual_SR_LATCH();

    printf("\n══════════════════════════════\n");
    printf("  Total:   %d\n", g_total);
    printf("  Passou:  %d\n", g_passed);
    printf("  Falhou:  %d\n", g_failed);
    printf("══════════════════════════════\n");

    return g_failed > 0 ? 1 : 0;
}
