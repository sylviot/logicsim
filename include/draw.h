#pragma once
#include "types.h"

/* ── Primitives ───────────────────────────────────────────────────── */
void draw_rect_filled  (App *a, int x, int y, int w, int h, SDL_Color c);
void draw_rect_outline (App *a, int x, int y, int w, int h, SDL_Color c, int t);
void draw_line         (App *a, int x1, int y1, int x2, int y2, SDL_Color c);
void draw_circle_filled(App *a, int cx, int cy, int r, SDL_Color c);
void draw_text         (App *a, const char *s, int x, int y, SDL_Color c);
void draw_text_centered(App *a, const char *s, int x, int y, int w, int h, SDL_Color c);

/* ── Shared canvas rendering ──────────────────────────────────────── */
void canvas_draw                (App *a, Canvas *c);
void canvas_draw_wiring_preview (App *a, Canvas *c, int mx, int my);

/* ── High-level screen sections ───────────────────────────────────── */
void draw_panels          (App *a);   /* backgrounds + main-canvas terminals */
void draw_topbar          (App *a);
void draw_bottombar       (App *a);
void draw_creator         (App *a);
void draw_flow_picker     (App *a);
void draw_flow_name_dialog(App *a);
