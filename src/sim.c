#include "sim.h"
#include "canvas.h"
#include <string.h>

/* ── Forward declaration ────────────────────────────────────────────── */

static void sim_eval_custom(App *a, CompType *ct, bool *ins, bool *outs,
                             bool inst_state[MAX_NODES][MAX_PINS]);

/* ── Node evaluation ────────────────────────────────────────────────── */

static void sim_eval_node(App *a, int ni) {
    Node *nd     = &a->canvas.nodes[ni];
    CompType *ct = &a->comp_types[nd->type_idx];

    if (ct->is_builtin) {
        if (strcmp(ct->name, "NOT") == 0) {
            nd->output_val[0] = !nd->input_val[0];
            return;
        }
        /* CLOCK: already toggled once per tick in sim_evaluate */
        if (strcmp(ct->name, "CLOCK") == 0) return;

        if (ct->num_inputs < 1) { nd->output_val[0] = false; return; }
        bool out = nd->input_val[0];
        for (int p = 1; p < ct->num_inputs; p++)
            out = out && nd->input_val[p];   /* AND for all unknown builtins */
        nd->output_val[0] = out;
    } else {
        /* Pass this canvas node's own inst_state slot so multiple instances
           of the same CompType never share internal latch state. */
        sim_eval_custom(a, ct, nd->input_val, nd->output_val,
                        a->canvas.inst_states[ni]);
    }
}

/* ── Custom component evaluation ────────────────────────────────────── */

/*
 * Evaluate a single internal node of a custom component.
 * in_v  : input values (already propagated from wires)
 * out_v : output values to update
 */
static void eval_cnode(App *a, Node *nd, bool *in_v, bool *out_v) {
    if (strcmp(nd->type_name, "NOT") == 0) {
        out_v[0] = !in_v[0];
    } else if (strcmp(nd->type_name, "AND") == 0) {
        bool r = in_v[0];
        for (int p = 1; p < nd->n_inputs; p++) r = r && in_v[p];
        out_v[0] = r;
    } else if (strcmp(nd->type_name, "CLOCK") == 0) {
        /* CLOCK frozen inside a component — don't toggle */
    } else if (strcmp(nd->type_name, "CLOCK2") == 0) {
        /*
         * CLOCK2 is a custom XOR+AND rising-edge / divide-by-2 generator.
         *
         * Circuit: XOR.in[0]=in[0], XOR.in[1]=XOR.out (self-feedback),
         *          AND.in[0]=in[0], AND.in[1]=XOR.out, out[0]=AND.out.
         *
         * The two-phase sim resolves to:
         *   xor_new = in[0] ^ prev_xor
         *   out[0]  = in[0] & xor_new
         *
         * XOR.out (prev_xor) is purely internal — no output wire carries it,
         * so the generic back-mapping approach always initialises it to 0,
         * which breaks the state machine.  Instead we handle CLOCK2 explicitly
         * and stash XOR.out in out_v[1] (an otherwise unused extra slot).
         * out_v lives in the parent's inode_out[this_node] and is persisted
         * via the parent's inst_state, so the state survives across ticks
         * just like every other node's output.
         */
        bool prev_xor = out_v[1];
        bool xor_new  = in_v[0] ^ prev_xor;
        out_v[0] = in_v[0] & xor_new;
        out_v[1] = xor_new;
    } else {
        /* Nested custom component — look it up and recurse */
        CompType *nested = NULL;
        for (int j = 0; j < a->n_comp_types; j++)
            if (strcmp(a->comp_types[j].name, nd->type_name) == 0) {
                nested = &a->comp_types[j]; break;
            }
        if (nested && !nested->is_builtin) {
            /*
             * Derive initial inst_state for the nested component from
             * the CURRENT out_v values via the component's output wires.
             *
             * For every output wire  src_node → PIN_DST[dst_pin]  we know:
             *   nested_inst[src_node][src_pin] = out_v[dst_pin]
             *
             * This works because for any bistable component (SR-LATCH, etc.)
             * the output pins fully determine the internal node states in
             * stable equilibrium, allowing correct hold/set/reset behaviour
             * without needing a separate per-call persistent slab.
             * out_v is itself persisted by the PARENT's inst_state[i],
             * so each parent instance carries its own copy.
             */
            bool nested_inst[MAX_NODES][MAX_PINS];
            memset(nested_inst, 0, sizeof(nested_inst));
            for (int w = 0; w < nested->n_wires; w++) {
                Wire *iw = &nested->wires[w];
                if (iw->dst_node == PIN_DST && iw->src_node >= 0)
                    nested_inst[iw->src_node][iw->src_pin] = out_v[iw->dst_pin];
            }
            sim_eval_custom(a, nested, in_v, out_v, nested_inst);
        } else {
            /* Unknown type fallback: AND */
            bool r = in_v[0];
            for (int p = 1; p < nd->n_inputs; p++) r = r && in_v[p];
            out_v[0] = r;
        }
    }
}

/*
 * Propagate ct's wires once and evaluate every internal node.
 *
 * src_tbl: if non-NULL, node-to-node sources are read from src_tbl
 *          (snapshot mode — breaks feedback cycles).
 *          If NULL, sources are read from inode_out (live mode).
 *
 * After the pass, outs[] is updated for every wire whose dst == PIN_DST.
 */
static void custom_propagate(App *a, CompType *ct, bool *ins, bool *outs,
                              bool (*src_tbl)[MAX_PINS],
                              bool inode_out[MAX_NODES][MAX_PINS]) {
    bool inode_in[MAX_NODES][MAX_PINS];
    memset(inode_in, 0, sizeof(inode_in));

    for (int w = 0; w < ct->n_wires; w++) {
        Wire *iw = &ct->wires[w];
        bool val;
        if (iw->src_node == PIN_SRC)
            val = ins[iw->src_pin];
        else if (src_tbl)
            val = src_tbl[iw->src_node][iw->src_pin];
        else
            val = inode_out[iw->src_node][iw->src_pin];

        if (iw->dst_node == PIN_DST) outs[iw->dst_pin] = val;
        else                         inode_in[iw->dst_node][iw->dst_pin] = val;
    }

    for (int i = 0; i < ct->n_nodes; i++)
        eval_cnode(a, &ct->nodes[i], inode_in[i], inode_out[i]);
}

/*
 * Flush outs[] from the final inode_out state (for output wires only).
 */
static void custom_flush_outs(CompType *ct, bool *outs,
                               bool inode_out[MAX_NODES][MAX_PINS]) {
    for (int w = 0; w < ct->n_wires; w++) {
        Wire *iw = &ct->wires[w];
        if (iw->dst_node == PIN_DST)
            outs[iw->dst_pin] = inode_out[iw->src_node][iw->src_pin];
    }
}

/*
 * Evaluate a custom component with per-instance state.
 *
 * inst_state[i][p] — the saved output pin p of internal node i from the
 *                    previous tick.  Owned by the calling canvas node (or
 *                    derived on-the-fly for nested components).  Written
 *                    back at the end so state persists across ticks.
 *
 * This replaces the old ct->nodes[i].output_val approach, which was shared
 * across all canvas instances of the same CompType and caused multiple
 * instances to corrupt each other's latch state.
 */
static void sim_eval_custom(App *a, CompType *ct, bool *ins, bool *outs,
                             bool inst_state[MAX_NODES][MAX_PINS]) {
    int n = ct->n_nodes;

    /* ── 1. Initialize inode_out from per-instance state.
            This is the "memory" that survives across ticks.  For purely
            combinational sub-components the starting value does not affect
            the final result; for components with feedback (SR-LATCH, etc.)
            it is essential for correct hold / set / reset behaviour.    ── */
    bool inode_out[MAX_NODES][MAX_PINS];
    memset(inode_out, 0, sizeof(inode_out));
    for (int i = 0; i < n; i++)
        memcpy(inode_out[i], inst_state[i], MAX_PINS * sizeof(bool));

    /* ── 2. Snapshot (same role as in sim_evaluate) ── */
    bool snap[MAX_NODES][MAX_PINS];
    memcpy(snap, inode_out, sizeof(snap));

    /* ── 3. Phase 1: one snapshot-driven pass — deterministically breaks
            every internal feedback cycle.                               ── */
    custom_propagate(a, ct, ins, outs, snap, inode_out);

    /* ── 4. Phase 2: iterative live passes — converges feed-forward
            chains; detects period-2 oscillation and stops.             ── */
    bool prev2[MAX_NODES][MAX_PINS];
    memcpy(prev2, inode_out, sizeof(prev2));

    for (int iter = 0; iter < n; iter++) {
        bool prev1[MAX_NODES][MAX_PINS];
        memcpy(prev1, inode_out, sizeof(prev1));

        custom_propagate(a, ct, ins, outs, NULL, inode_out);

        /* Convergence */
        bool same1 = true;
        for (int i = 0; i < n && same1; i++)
            for (int p = 0; p < MAX_PINS && same1; p++)
                if (inode_out[i][p] != prev1[i][p]) same1 = false;
        if (same1) break;

        /* Oscillation (period-2): flush outs from current state and stop */
        bool same2 = true;
        for (int i = 0; i < n && same2; i++)
            for (int p = 0; p < MAX_PINS && same2; p++)
                if (inode_out[i][p] != prev2[i][p]) same2 = false;
        if (same2) {
            custom_flush_outs(ct, outs, inode_out);
            break;
        }

        memcpy(prev2, prev1, sizeof(prev2));
    }

    /* ── 5. Persist final internal state into the per-instance slot.
            Each canvas node has its own inst_state so concurrent
            instances of the same CompType are fully independent.      ── */
    for (int i = 0; i < n; i++)
        memcpy(inst_state[i], inode_out[i], MAX_PINS * sizeof(bool));
}

/* ── Main simulation step ───────────────────────────────────────────── */

/*
 * Wire propagation helper.
 * snap != NULL → node-to-node sources are read from snap[][] (breaks cycles).
 * snap == NULL → node-to-node sources are read from nodes[].output_val (live).
 */
static void propagate_wires(App *a, bool (*snap)[MAX_PINS]) {
    Canvas *c = &a->canvas;

    /* Reset every node's input before driving it from wires */
    for (int i = 0; i < c->n_nodes; i++)
        memset(c->nodes[i].input_val, 0, MAX_PINS * sizeof(bool));

    for (int w = 0; w < c->n_wires; w++) {
        Wire *wr = &c->wires[w];
        if (!wr->active) continue;

        bool val;
        if (wr->src_node == PIN_SRC)
            val = c->left[wr->src_pin].value;
        else if (snap)
            val = snap[wr->src_node][wr->src_pin];
        else
            val = c->nodes[wr->src_node].output_val[wr->src_pin];

        wr->value = val;

        if (wr->dst_node == PIN_DST)
            c->right[wr->dst_pin].value = val;
        else
            c->nodes[wr->dst_node].input_val[wr->dst_pin] = val;
    }
}

void sim_evaluate(App *a) {
    Canvas *c = &a->canvas;
    int n = c->n_nodes;

    /* ── 1. Tick CLOCK nodes ── */
    for (int i = 0; i < n; i++)
        if (strcmp(c->nodes[i].type_name, "CLOCK") == 0)
            c->nodes[i].output_val[0] ^= 1;

    /* ── 2. Snapshot outputs — these are the "registered" values for this
            tick and will be used for every node-to-node back-edge, so that
            feedback cycles never oscillate inside a single evaluation. ── */
    bool snap[MAX_NODES][MAX_PINS];
    for (int i = 0; i < n; i++)
        memcpy(snap[i], c->nodes[i].output_val, MAX_PINS * sizeof(bool));

    /* ── 3. Phase 1: one pass driven by the snapshot.
            Every node reads its inputs from the previous tick's outputs,
            which deterministically breaks all combinational cycles. ── */
    propagate_wires(a, snap);
    for (int i = 0; i < n; i++) sim_eval_node(a, i);

    /* ── 4. Phase 2: iterative passes using live outputs.
            Pure feed-forward chains (A→B→C) converge in depth-of-chain
            passes.  For cycles that still oscillate we detect a period-2
            loop (current == state-two-passes-ago) and stop, keeping the
            phase-1 (snapshot) result as the stable answer. ── */

    /* prev2 starts as the phase-1 result */
    bool prev2[MAX_NODES][MAX_PINS];
    for (int i = 0; i < n; i++)
        memcpy(prev2[i], c->nodes[i].output_val, MAX_PINS * sizeof(bool));

    for (int iter = 0; iter < n; iter++) {
        bool prev1[MAX_NODES][MAX_PINS];
        for (int i = 0; i < n; i++)
            memcpy(prev1[i], c->nodes[i].output_val, MAX_PINS * sizeof(bool));

        propagate_wires(a, NULL);          /* NULL = use live output_val */
        for (int i = 0; i < n; i++) sim_eval_node(a, i);

        /* Convergence: same as the pass that just ran → stable, done */
        bool same1 = true;
        for (int i = 0; i < n && same1; i++)
            for (int p = 0; p < MAX_PINS && same1; p++)
                if (c->nodes[i].output_val[p] != prev1[i][p]) same1 = false;
        if (same1) break;

        /* Oscillation: same as two passes ago → period-2 cycle detected.
           At this point output_val already holds prev2 (the phase-1
           snapshot result), so just flush wr->value and right[] from
           it and stop — no extra eval needed. */
        bool same2 = true;
        for (int i = 0; i < n && same2; i++)
            for (int p = 0; p < MAX_PINS && same2; p++)
                if (c->nodes[i].output_val[p] != prev2[i][p]) same2 = false;
        if (same2) {
            /* Flush derived outputs so callers see consistent state */
            for (int w = 0; w < c->n_wires; w++) {
                Wire *wr = &c->wires[w];
                if (!wr->active) continue;
                bool val = (wr->src_node == PIN_SRC)
                           ? c->left[wr->src_pin].value
                           : c->nodes[wr->src_node].output_val[wr->src_pin];
                wr->value = val;
                if (wr->dst_node == PIN_DST)
                    c->right[wr->dst_pin].value = val;
            }
            break;
        }

        for (int i = 0; i < n; i++)
            memcpy(prev2[i], prev1[i], MAX_PINS * sizeof(bool));
    }
}
