#pragma once
#include "types.h"

/* ── Pin screen positions ─────────────────────────────────────────── */
void canvas_node_input_pin_pos (Canvas *c, int ni, int pin, int *ox, int *oy);
void canvas_node_output_pin_pos(Canvas *c, int ni, int pin, int *ox, int *oy);
void canvas_left_pin_pos       (Canvas *c, int pi, int *ox, int *oy);
void canvas_right_pin_pos      (Canvas *c, int pi, int *ox, int *oy);

/* Y for the "add pin" button: one slot past the last existing pin */
int canvas_next_left_y (Canvas *c);
int canvas_next_right_y(Canvas *c);

/* ── Layout ───────────────────────────────────────────────────────── */
void canvas_recenter_pins(Canvas *c);

/* ── Node management ──────────────────────────────────────────────── */
void canvas_add_node          (App *a, Canvas *c, int type_idx, int screen_x, int screen_y);
void canvas_del_node          (Canvas *c, int idx);
void canvas_del_selected_nodes(Canvas *c);

/* ── Pin management ───────────────────────────────────────────────── */
void canvas_add_left_pin (Canvas *c, const char *name);
void canvas_del_left_pin (Canvas *c, int idx);
void canvas_add_right_pin(Canvas *c, const char *name);
void canvas_del_right_pin(Canvas *c, int idx);

/* ── Wire management ──────────────────────────────────────────────── */
void canvas_add_wire    (Canvas *c, int sn, int sp, int dn, int dp);
void canvas_del_wire    (Canvas *c, int idx);
int  canvas_find_wire_at(Canvas *c, int mx, int my);

/* ── Hit testing ──────────────────────────────────────────────────── */
int canvas_find_node_at      (Canvas *c, int mx, int my);
int canvas_find_output_pin_at(Canvas *c, int mx, int my, int *pin);
int canvas_find_input_pin_at (Canvas *c, int mx, int my, int *pin);
int canvas_find_left_pin_at  (Canvas *c, int mx, int my);
int canvas_find_right_pin_at (Canvas *c, int mx, int my);

/* ── Interaction ──────────────────────────────────────────────────── */
void canvas_handle_click  (App *a, Canvas *c, int mx, int my, bool shift);
void canvas_handle_release(Canvas *c, int mx, int my);
void canvas_handle_motion (Canvas *c, int mx, int my);
