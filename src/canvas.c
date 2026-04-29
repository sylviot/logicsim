#include "canvas.h"
#include <string.h>

/* ── Pin screen positions ─────────────────────────────────────────── */

void canvas_node_input_pin_pos(Canvas *c, int ni, int pin, int *ox, int *oy) {
    Node *n = &c->nodes[ni];
    int sp = n->h / (n->n_inputs + 1);
    *ox = c->sx + n->x - c->cam_x;
    *oy = c->sy + n->y - c->cam_y + sp*(pin+1);
}

void canvas_node_output_pin_pos(Canvas *c, int ni, int pin, int *ox, int *oy) {
    Node *n = &c->nodes[ni];
    int sp = n->h / (n->n_outputs + 1);
    *ox = c->sx + n->x - c->cam_x + n->w;
    *oy = c->sy + n->y - c->cam_y + sp*(pin+1);
}

void canvas_left_pin_pos(Canvas *c, int pi, int *ox, int *oy) {
    *ox = c->sx;
    *oy = c->left[pi].y;
}

void canvas_right_pin_pos(Canvas *c, int pi, int *ox, int *oy) {
    *ox = c->sx + c->sw;
    *oy = c->right[pi].y;
}

int canvas_next_left_y(Canvas *c) {
    if (c->n_left == 0) return c->sy + c->sh / 2;
    return c->left[c->n_left-1].y + c->pin_spacing;
}

int canvas_next_right_y(Canvas *c) {
    if (c->n_right == 0) return c->sy + c->sh / 2;
    return c->right[c->n_right-1].y + c->pin_spacing;
}

/* ── Layout ───────────────────────────────────────────────────────── */

void canvas_recenter_pins(Canvas *c) {
    int sp = c->pin_spacing > 0 ? c->pin_spacing : 40;
    if (c->n_left > 0) {
        int total = (c->n_left - 1) * sp;
        int start = c->sy + (c->sh - total) / 2;
        for (int i = 0; i < c->n_left; i++)
            c->left[i].y = start + i * sp;
    }
    if (c->n_right > 0) {
        int total = (c->n_right - 1) * sp;
        int start = c->sy + (c->sh - total) / 2;
        for (int i = 0; i < c->n_right; i++)
            c->right[i].y = start + i * sp;
    }
}

/* ── Node management ──────────────────────────────────────────────── */

void canvas_add_node(App *a, Canvas *c, int type_idx, int screen_x, int screen_y) {
    if (c->n_nodes >= MAX_NODES) return;
    if (type_idx < 0 || type_idx >= a->n_comp_types) return;
    CompType *ct = &a->comp_types[type_idx];
    int ni = c->n_nodes;
    Node *n = &c->nodes[c->n_nodes++];
    memset(n, 0, sizeof(*n));
    strncpy(n->type_name, ct->name, MAX_NAME_LEN-1);
    n->type_idx  = type_idx;
    n->n_inputs  = ct->num_inputs;
    n->n_outputs = ct->num_outputs;
    n->color     = ct->color;
    n->x = screen_x - c->sx + c->cam_x;
    n->y = screen_y - c->sy + c->cam_y;
    n->w = 80;
    int mx = n->n_inputs > n->n_outputs ? n->n_inputs : n->n_outputs;
    n->h = 20 + 20 * mx;
    if (n->h < 50) n->h = 50;
    /* Zero the per-instance state slot for this new node */
    memset(c->inst_states[ni], 0, sizeof(c->inst_states[ni]));
}

void canvas_del_node(Canvas *c, int idx) {
    if (idx < 0 || idx >= c->n_nodes) return;
    /* Remove connected wires */
    int nw = 0;
    for (int w = 0; w < c->n_wires; w++) {
        Wire *wr = &c->wires[w];
        if (wr->src_node == idx || wr->dst_node == idx) continue;
        if (wr->src_node >= 0 && wr->src_node > idx) wr->src_node--;
        if (wr->dst_node >= 0 && wr->dst_node > idx) wr->dst_node--;
        c->wires[nw++] = *wr;
    }
    c->n_wires = nw;
    /* Compact nodes and their per-instance state slots together */
    for (int i = idx; i < c->n_nodes - 1; i++) {
        c->nodes[i] = c->nodes[i+1];
        memcpy(c->inst_states[i], c->inst_states[i+1], sizeof(c->inst_states[0]));
    }
    c->n_nodes--;
    memset(c->inst_states[c->n_nodes], 0, sizeof(c->inst_states[0]));
    /* Fix drag state */
    if (c->drag_node == idx) c->drag_node = -1;
    else if (c->drag_node > idx) c->drag_node--;
}

void canvas_del_selected_nodes(Canvas *c) {
    for (int i = c->n_nodes - 1; i >= 0; i--)
        if (c->nodes[i].selected) canvas_del_node(c, i);
}

/* ── Pin management ───────────────────────────────────────────────── */

void canvas_add_left_pin(Canvas *c, const char *name) {
    if (c->n_left >= MAX_PINS) return;
    Pin *p = &c->left[c->n_left++];
    memset(p, 0, sizeof(*p));
    strncpy(p->name, name, MAX_NAME_LEN-1);
    canvas_recenter_pins(c);
}

void canvas_del_left_pin(Canvas *c, int idx) {
    if (idx < 0 || idx >= c->n_left) return;
    int nw = 0;
    for (int w = 0; w < c->n_wires; w++) {
        Wire *wr = &c->wires[w];
        if (wr->src_node == PIN_SRC && wr->src_pin == idx) continue;
        if (wr->src_node == PIN_SRC && wr->src_pin  > idx) wr->src_pin--;
        c->wires[nw++] = *wr;
    }
    c->n_wires = nw;
    for (int i = idx; i < c->n_left - 1; i++) c->left[i] = c->left[i+1];
    c->n_left--;
    canvas_recenter_pins(c);
}

void canvas_add_right_pin(Canvas *c, const char *name) {
    if (c->n_right >= MAX_PINS) return;
    Pin *p = &c->right[c->n_right++];
    memset(p, 0, sizeof(*p));
    strncpy(p->name, name, MAX_NAME_LEN-1);
    canvas_recenter_pins(c);
}

void canvas_del_right_pin(Canvas *c, int idx) {
    if (idx < 0 || idx >= c->n_right) return;
    int nw = 0;
    for (int w = 0; w < c->n_wires; w++) {
        Wire *wr = &c->wires[w];
        if (wr->dst_node == PIN_DST && wr->dst_pin == idx) continue;
        if (wr->dst_node == PIN_DST && wr->dst_pin  > idx) wr->dst_pin--;
        c->wires[nw++] = *wr;
    }
    c->n_wires = nw;
    for (int i = idx; i < c->n_right - 1; i++) c->right[i] = c->right[i+1];
    c->n_right--;
    canvas_recenter_pins(c);
}

/* ── Wire management ──────────────────────────────────────────────── */

void canvas_add_wire(Canvas *c, int sn, int sp, int dn, int dp) {
    if (c->n_wires >= MAX_WIRES) return;
    Wire *w = &c->wires[c->n_wires++];
    w->src_node = sn; w->src_pin = sp;
    w->dst_node = dn; w->dst_pin = dp;
    w->value  = false;
    w->active = true;
}

void canvas_del_wire(Canvas *c, int idx) {
    if (idx < 0 || idx >= c->n_wires) return;
    for (int i = idx; i < c->n_wires - 1; i++)
        c->wires[i] = c->wires[i+1];
    c->n_wires--;
}

/* Squared distance from point to segment */
static int dist_sq_seg(int px, int py, int ax, int ay, int bx, int by) {
    int dx = bx-ax, dy = by-ay;
    if (!dx && !dy) { int ex=px-ax, ey=py-ay; return ex*ex+ey*ey; }
    long long t  = (long long)(px-ax)*dx + (long long)(py-ay)*dy;
    long long d2 = (long long)dx*dx + (long long)dy*dy;
    if (t < 0) t = 0;
    if (t > d2) t = d2;
    int cx = ax+(int)(t*dx/d2), cy = ay+(int)(t*dy/d2);
    int ex=px-cx, ey=py-cy; return ex*ex+ey*ey;
}

int canvas_find_wire_at(Canvas *c, int mx, int my) {
    for (int i = 0; i < c->n_wires; i++) {
        Wire *w = &c->wires[i];
        if (!w->active) continue;
        int x1,y1,x2,y2;
        if (w->src_node == PIN_SRC) canvas_left_pin_pos (c, w->src_pin, &x1, &y1);
        else                        canvas_node_output_pin_pos(c, w->src_node, w->src_pin, &x1, &y1);
        if (w->dst_node == PIN_DST) canvas_right_pin_pos(c, w->dst_pin, &x2, &y2);
        else                        canvas_node_input_pin_pos (c, w->dst_node, w->dst_pin, &x2, &y2);
        int xm = (x1+x2)/2;
        if (dist_sq_seg(mx,my,x1,y1,xm,y1) <= 64) return i;
        if (dist_sq_seg(mx,my,xm,y1,xm,y2) <= 64) return i;
        if (dist_sq_seg(mx,my,xm,y2,x2,y2) <= 64) return i;
    }
    return -1;
}

/* ── Hit testing ──────────────────────────────────────────────────── */

static bool node_hit(Canvas *c, int ni, int mx, int my) {
    Node *n = &c->nodes[ni];
    int sx = c->sx + n->x - c->cam_x;
    int sy = c->sy + n->y - c->cam_y;
    return mx >= sx && mx <= sx+n->w && my >= sy && my <= sy+n->h;
}

int canvas_find_node_at(Canvas *c, int mx, int my) {
    for (int i = c->n_nodes-1; i >= 0; i--)
        if (node_hit(c, i, mx, my)) return i;
    return -1;
}

int canvas_find_output_pin_at(Canvas *c, int mx, int my, int *pin) {
    for (int i = 0; i < c->n_nodes; i++)
        for (int p = 0; p < c->nodes[i].n_outputs; p++) {
            int px,py; canvas_node_output_pin_pos(c,i,p,&px,&py);
            int dx=mx-px, dy=my-py;
            if (dx*dx+dy*dy <= 100) { *pin=p; return i; }
        }
    return -1;
}

int canvas_find_input_pin_at(Canvas *c, int mx, int my, int *pin) {
    for (int i = 0; i < c->n_nodes; i++)
        for (int p = 0; p < c->nodes[i].n_inputs; p++) {
            int px,py; canvas_node_input_pin_pos(c,i,p,&px,&py);
            int dx=mx-px, dy=my-py;
            if (dx*dx+dy*dy <= 100) { *pin=p; return i; }
        }
    return -1;
}

int canvas_find_left_pin_at(Canvas *c, int mx, int my) {
    for (int i = 0; i < c->n_left; i++) {
        int px,py; canvas_left_pin_pos(c,i,&px,&py);
        int dx=mx-px, dy=my-py;
        if (dx*dx+dy*dy <= 256) return i;
    }
    return -1;
}

int canvas_find_right_pin_at(Canvas *c, int mx, int my) {
    for (int i = 0; i < c->n_right; i++) {
        int px,py; canvas_right_pin_pos(c,i,&px,&py);
        int dx=mx-px, dy=my-py;
        if (dx*dx+dy*dy <= 256) return i;
    }
    return -1;
}

/* ── Interaction ──────────────────────────────────────────────────── */

void canvas_handle_click(App *a, Canvas *c, int mx, int my, bool shift) {
    (void)a;

    /* Right panel pin → complete wire */
    int rp = canvas_find_right_pin_at(c, mx, my);
    if (rp >= 0) {
        if (c->wiring)
            canvas_add_wire(c, c->wire_src_node, c->wire_src_pin, PIN_DST, rp);
        c->wiring = false;
        return;
    }

    /* Left panel pin nub → start wire */
    int lp = canvas_find_left_pin_at(c, mx, my);
    if (lp >= 0) {
        c->wiring        = true;
        c->wire_src_node = PIN_SRC;
        c->wire_src_pin  = lp;
        return;
    }

    /* Ignore clicks outside canvas area from here on */
    if (mx < c->sx || mx >= c->sx+c->sw || my < c->sy || my >= c->sy+c->sh)
        return;

    /* Node × delete button */
    for (int i = 0; i < c->n_nodes; i++) {
        Node *n = &c->nodes[i];
        int sx = c->sx + n->x - c->cam_x;
        int sy = c->sy + n->y - c->cam_y;
        if (mx >= sx+n->w-12 && mx <= sx+n->w && my >= sy && my <= sy+12) {
            for (int j = 0; j < c->n_nodes; j++) c->nodes[j].selected = false;
            n->selected = true;
            canvas_del_selected_nodes(c);
            return;
        }
    }

    /* Node output pin → start wire */
    int pin;
    int ni = canvas_find_output_pin_at(c, mx, my, &pin);
    if (ni >= 0) {
        c->wiring        = true;
        c->wire_src_node = ni;
        c->wire_src_pin  = pin;
        return;
    }

    /* Node input pin → complete wire */
    ni = canvas_find_input_pin_at(c, mx, my, &pin);
    if (ni >= 0 && c->wiring) {
        canvas_add_wire(c, c->wire_src_node, c->wire_src_pin, ni, pin);
        c->wiring = false;
        return;
    }

    /* Node body → select + drag */
    ni = canvas_find_node_at(c, mx, my);
    if (ni >= 0) {
        if (!shift)
            for (int j = 0; j < c->n_nodes; j++) c->nodes[j].selected = false;
        c->nodes[ni].selected = !c->nodes[ni].selected;
        c->drag_node = ni;
        Node *n = &c->nodes[ni];
        c->drag_ox = mx - (c->sx + n->x - c->cam_x);
        c->drag_oy = my - (c->sy + n->y - c->cam_y);
        c->wiring  = false;
        return;
    }

    /* Empty canvas → deselect */
    if (!shift)
        for (int j = 0; j < c->n_nodes; j++) c->nodes[j].selected = false;
}

void canvas_handle_release(Canvas *c, int mx, int my) {
    if (c->wiring) {
        int pin;
        int ni = canvas_find_input_pin_at(c, mx, my, &pin);
        if (ni >= 0)
            canvas_add_wire(c, c->wire_src_node, c->wire_src_pin, ni, pin);
        else {
            int rp = canvas_find_right_pin_at(c, mx, my);
            if (rp >= 0)
                canvas_add_wire(c, c->wire_src_node, c->wire_src_pin, PIN_DST, rp);
        }
        c->wiring = false;
    }
    c->drag_node = -1;
}

void canvas_handle_motion(Canvas *c, int mx, int my) {
    if (c->drag_node >= 0 && c->drag_node < c->n_nodes) {
        Node *n = &c->nodes[c->drag_node];
        n->x = mx - c->drag_ox + c->cam_x - c->sx;
        n->y = my - c->drag_oy + c->cam_y - c->sy;
    }
}
