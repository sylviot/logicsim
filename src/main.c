#include <SDL2/SDL.h>
#include <SDL2/SDL_main.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include "types.h"
#include "canvas.h"
#include "draw.h"
#include "sim.h"
#include "persist.h"

/* ── Forward declarations ───────────────────────────────────────── */
static void app_init        (App *a);
static void app_handle_event(App *a, SDL_Event *e);
static void app_render      (App *a);
static void topbar_click    (App *a, int mx, int my);
static void bottombar_click (App *a, int mx, int my);
static void creator_click   (App *a, int mx, int my);
static void canvas_click    (App *a, int mx, int my, bool shift);
static int  topbar_btn_at   (int mx, int my);

/* ── Simulation thread ──────────────────────────────────────────── */

static const int SIM_PRESETS[] = {0, 1, 2, 5, 10, 25, 60, 120, 500, 1000};
#define N_SIM_PRESETS 10

static void sim_hz_step(App *a, int dir) {
    int idx = 0;
    for (int i = 0; i < N_SIM_PRESETS; i++)
        if (SIM_PRESETS[i] == a->sim_hz) { idx = i; break; }
    idx += dir;
    if (idx < 0) idx = 0;
    if (idx >= N_SIM_PRESETS) idx = N_SIM_PRESETS - 1;
    a->sim_hz = SIM_PRESETS[idx];
}

static int sim_thread_func(void *ptr) {
    App *a = (App *)ptr;
    while (a->sim_running) {
        int hz = a->sim_hz;
        if (hz > 0) {
            SDL_LockMutex(a->sim_mutex);
            sim_evaluate(a);
            SDL_UnlockMutex(a->sim_mutex);
            Uint32 ms = (Uint32)(1000 / hz);
            if (ms < 1) ms = 1;
            SDL_Delay(ms);
        } else {
            SDL_Delay(16);
        }
    }
    return 0;
}

/* ── Init ───────────────────────────────────────────────────────── */

static void app_init(App *a) {
    memset(a, 0, sizeof(*a));

    /* Built-in component types */
    CompType *ct = &a->comp_types[0];
    strncpy(ct->name, "AND", MAX_NAME_LEN-1);
    ct->num_inputs = 2; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){49, 110, 160, 255};
    a->n_comp_types++;

    ct = &a->comp_types[1];
    strncpy(ct->name, "NOT", MAX_NAME_LEN-1);
    ct->num_inputs = 1; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){110, 60, 160, 255};
    a->n_comp_types++;

    ct = &a->comp_types[2];
    strncpy(ct->name, "CLOCK", MAX_NAME_LEN-1);
    ct->num_inputs = 0; ct->num_outputs = 1; ct->is_builtin = true;
    ct->color = (SDL_Color){160, 130, 20, 255};
    a->n_comp_types++;

    /* Main canvas geometry */
    Canvas *c = &a->canvas;
    c->sx          = PANEL_CANVAS_X;
    c->sy          = TOPBAR_H;
    c->sw          = PANEL_CANVAS_W;
    c->sh          = WIN_H - TOPBAR_H - BOTTOMBAR_H;
    c->pin_spacing = 60;
    c->drag_node   = -1;

    /* Default I/O pins */
    canvas_add_left_pin(c, "A");
    canvas_add_left_pin(c, "B");
    canvas_add_right_pin(c, "Y");

    a->hov_btn = -1;
    a->sim_hz  = 60;
}

/* ── Top-bar hit testing ────────────────────────────────────────── */

/* Must match the exact positions drawn in draw_topbar (draw.c):
   NEW COMP  x=110 w=100
   SAVE      x=218 w=60
   LOAD      x=286 w=60
   SIM-      x=_SIM_MINUS_X w=24
   SIM+      x=_SIM_PLUS_X  w=24  */
#define _TB_H         26
#define _TB_NEWCOMP_X 110
#define _TB_NEWCOMP_W 100
#define _TB_SAVE_X    218
#define _TB_SAVE_W     60
#define _TB_LOAD_X    286
#define _TB_LOAD_W     60
#define _SIM_BTN_W     24
#define _SIM_PLUS_X   (WIN_W - 36)
#define _SIM_VAL_W     68
#define _SIM_VAL_X    (_SIM_PLUS_X - _SIM_VAL_W - 4)
#define _SIM_MINUS_X  (_SIM_VAL_X  - _SIM_BTN_W - 4)

static int topbar_btn_at(int mx, int my) {
    if (my < 5 || my > 5+_TB_H) return -1;
    if (mx >= _TB_NEWCOMP_X && mx <= _TB_NEWCOMP_X+_TB_NEWCOMP_W) return 0; /* NEW COMP */
    if (mx >= _TB_SAVE_X    && mx <= _TB_SAVE_X+_TB_SAVE_W)       return 3; /* SAVE */
    if (mx >= _TB_LOAD_X    && mx <= _TB_LOAD_X+_TB_LOAD_W)       return 4; /* LOAD */
    if (mx >= _SIM_MINUS_X  && mx <= _SIM_MINUS_X+_SIM_BTN_W)     return 1; /* SIM - */
    if (mx >= _SIM_PLUS_X   && mx <= _SIM_PLUS_X +_SIM_BTN_W)     return 2; /* SIM + */
    return -1;
}

/* ── Bottom-bar interaction ─────────────────────────────────────── */

/* Geometry — must match BB_* defines in draw.c */
#define BB_LA_X    8
#define BB_ARW_W  20
#define BB_IX0    (BB_LA_X + BB_ARW_W + 2)    /* 30  */
#define BB_RA_X   (WIN_W - 104 - BB_ARW_W)    /* 900 */
#define BB_IX1    BB_RA_X

static void bottombar_click(App *a, int mx, int my) {
    (void)my;
    /* CLEAR button */
    if (mx >= WIN_W-104 && mx <= WIN_W-16) {
        if (a->flow_path[0]) { remove(a->flow_path); a->flow_path[0] = '\0'; }
        Canvas *c = &a->canvas;
        c->n_nodes = 0; c->n_wires = 0; c->n_left = 0; c->n_right = 0;
        c->wiring = false; c->drag_node = -1;
        canvas_add_left_pin(c, "A");
        canvas_add_left_pin(c, "B");
        canvas_add_right_pin(c, "Y");
        return;
    }
    /* Left scroll arrow < */
    if (mx >= BB_LA_X && mx < BB_LA_X+BB_ARW_W) {
        a->comp_scroll -= 60;
        if (a->comp_scroll < 0) a->comp_scroll = 0;
        return;
    }
    /* Right scroll arrow > */
    if (mx >= BB_RA_X && mx < BB_RA_X+BB_ARW_W) {
        a->comp_scroll += 60;
        return;
    }
    /* Component buttons — only respond in the clipped inner area */
    if (mx < BB_IX0 || mx >= BB_IX1) return;
    int px = BB_IX0 - a->comp_scroll;
    for (int i = 0; i < a->n_comp_types; i++) {
        CompType *ct = &a->comp_types[i];
        int pw = (int)strlen(ct->name)*6*2 + 16 + 14; /* label + badge */
        if (mx >= px && mx < px+pw) {
            canvas_add_node(a, &a->canvas, i, WIN_W/2, WIN_H/2);
            return;
        }
        px += pw + 6;
    }
}

#undef BB_LA_X
#undef BB_ARW_W
#undef BB_IX0
#undef BB_RA_X
#undef BB_IX1

/* ── Top-bar interaction ────────────────────────────────────────── */

static void topbar_click(App *a, int mx, int my) {
    int b = topbar_btn_at(mx, my);
    if (b == 1) {
        SDL_LockMutex(a->sim_mutex); sim_hz_step(a,-1); SDL_UnlockMutex(a->sim_mutex);
        return;
    }
    if (b == 2) {
        SDL_LockMutex(a->sim_mutex); sim_hz_step(a, 1); SDL_UnlockMutex(a->sim_mutex);
        return;
    }
    if (b == 3) {
        /* Open save-name dialog, pre-fill from current path */
        if (a->flow_path[0]) {
            const char *base = strrchr(a->flow_path, '/');
            base = base ? base+1 : a->flow_path;
            strncpy(a->flow_name_buf, base, 63);
            a->flow_name_buf[63] = '\0';
            char *dot = strrchr(a->flow_name_buf, '.');
            if (dot) *dot = '\0';
        } else {
            a->flow_name_buf[0] = '\0';
        }
        a->flow_name_dialog = 1;
        return;
    }
    if (b == 4) {
        FilePicker *fp = &a->flow_picker;
        fp->n_entries = flow_scan("flows", fp->paths, fp->names, MAX_FLOW_FILES);
        fp->open = true;
        return;
    }
    if (b != 0) return;

    /* NEW COMP — open creator */
    CreatorState *cr = &a->creator;
    memset(cr, 0, sizeof(*cr));
    cr->open       = true;
    cr->color      = (SDL_Color){100, 100, 200, 255};
    cr->slider_drag = -1;

    /* Mini-canvas geometry must match CR_X/Y/W/H/MC_Y/MC_DH in draw.c */
    Canvas *cc = &cr->canvas;
    cc->sx          = 200 + 12;   /* CR_X + 12 */
    cc->sy          = 60 + 120;   /* CR_Y + CR_MC_Y */
    cc->sw          = 620 - 24;   /* CR_W - 24 */
    cc->sh          = 500 - 180;  /* CR_H - CR_MC_DH */
    cc->pin_spacing = 30;
    cc->drag_node   = -1;
    canvas_add_left_pin(cc, "A");
    canvas_add_left_pin(cc, "B");
    canvas_add_right_pin(cc, "Y");
}

/* ── Flow picker interaction ────────────────────────────────────── */

static void flow_picker_click(App *a, int mx, int my) {
    FilePicker *fp = &a->flow_picker;
    int pw=320, ph=300, px=(WIN_W-pw)/2, py=(WIN_H-ph)/2;
    /* Cancel */
    if (mx>=px+pw-96 && mx<=px+pw-8 && my>=py+ph-36 && my<=py+ph-8) {
        fp->open = false; return;
    }
    /* File entries */
    for (int i = 0; i < fp->n_entries; i++) {
        int fy = py+38+i*30;
        if (mx>=px+8 && mx<=px+pw-8 && my>=fy && my<=fy+26) {
            SDL_LockMutex(a->sim_mutex);
            flow_load(a, fp->paths[i]);
            SDL_UnlockMutex(a->sim_mutex);
            fp->open = false;
            return;
        }
    }
}

/* ── Flow name dialog interaction ───────────────────────────────── */

static void flow_name_save(App *a) {
    if (!a->flow_name_buf[0]) return;
    char path[FLOW_PATH_LEN];
    snprintf(path, sizeof(path), "flows/%s.json", a->flow_name_buf);
    SDL_LockMutex(a->sim_mutex);
    flow_save(a, path);
    SDL_UnlockMutex(a->sim_mutex);
    a->flow_name_dialog = 0;
}

static void flow_name_dialog_click(App *a, int mx, int my) {
    int pw=360, ph=148, px=(WIN_W-pw)/2, py=(WIN_H-ph)/2;
    int bby = py+ph-38;
    /* CANCELAR */
    if (mx>=px+pw-200 && mx<=px+pw-108 && my>=bby && my<=bby+28) {
        a->flow_name_dialog = 0; return;
    }
    /* SALVAR */
    if (mx>=px+pw-100 && mx<=px+pw-12 && my>=bby && my<=bby+28) {
        flow_name_save(a); return;
    }
}

/* ── Creator interaction ────────────────────────────────────────── */

/* Must match draw.c creator constants */
#define CR_X    200
#define CR_Y     60
#define CR_W    620
#define CR_H    500
#define SL_X   (CR_X+40)
#define SL_W    210

static void creator_click(App *a, int mx, int my) {
    CreatorState *cr = &a->creator;
    Canvas *cc = &cr->canvas;
    int by = CR_Y + CR_H - 48;

    /* ── Component add buttons ── */
    /* Geometry — must match CR_BTN_* defines in draw.c */
#define CR_BTN_ARW_W  18
#define CR_BTN_LA_X   (CR_X + 12)
#define CR_BTN_IX0    (CR_X + 12 + CR_BTN_ARW_W + 2)   /* 232 */
#define CR_BTN_RA_X   (CR_X + CR_W - 222)               /* 598 */
#define CR_BTN_IX1    CR_BTN_RA_X

    if (my >= by && my <= by+28) {
        /* Scroll arrows */
        if (mx >= CR_BTN_LA_X && mx < CR_BTN_LA_X+CR_BTN_ARW_W) {
            cr->comp_scroll -= 60;
            if (cr->comp_scroll < 0) cr->comp_scroll = 0;
            return;
        }
        if (mx >= CR_BTN_RA_X && mx < CR_BTN_RA_X+CR_BTN_ARW_W) {
            cr->comp_scroll += 60;
            return;
        }
        /* Buttons — only in clipped inner area */
        if (mx >= CR_BTN_IX0 && mx < CR_BTN_IX1) {
            int bw_and = 3*6*2+16+13;
            int bw_not = 3*6*2+16+13;
            int bx = CR_BTN_IX0 - cr->comp_scroll;
            /* AND */
            if (mx >= bx && mx < bx+bw_and) {
                int ti = -1;
                for (int i=0; i<a->n_comp_types; i++)
                    if (strcmp(a->comp_types[i].name,"AND")==0) { ti=i; break; }
                if (ti >= 0)
                    canvas_add_node(a, cc, ti, cc->sx+cc->sw/2, cc->sy+cc->sh/2);
                return;
            }
            bx += bw_and+6;
            /* NOT */
            if (mx >= bx && mx < bx+bw_not) {
                int ti = -1;
                for (int i=0; i<a->n_comp_types; i++)
                    if (strcmp(a->comp_types[i].name,"NOT")==0) { ti=i; break; }
                if (ti >= 0)
                    canvas_add_node(a, cc, ti, cc->sx+cc->sw/2, cc->sy+cc->sh/2);
                return;
            }
            bx += bw_not+6;
            /* Custom */
            for (int i = 0; i < a->n_comp_types; i++) {
                CompType *ct = &a->comp_types[i];
                if (ct->is_builtin) continue;
                int bw = (int)strlen(ct->name)*6*2+16+13;
                if (mx >= bx && mx < bx+bw) {
                    canvas_add_node(a, cc, i, cc->sx+cc->sw/2, cc->sy+cc->sh/2);
                    return;
                }
                bx += bw+6;
            }
            return; /* click in button row inner area but not on a button */
        }
    }

#undef CR_BTN_ARW_W
#undef CR_BTN_LA_X
#undef CR_BTN_IX0
#undef CR_BTN_RA_X
#undef CR_BTN_IX1

    /* ── RGB sliders ── */
    for (int i = 0; i < 3; i++) {
        int sy = CR_Y + 60 + i*18;
        if (mx >= SL_X && mx <= SL_X+SL_W && my >= sy && my <= sy+13) {
            int val = (mx - SL_X) * 255 / SL_W;
            if (val < 0) val = 0;
            if (val > 255) val = 255;
            if      (i==0) cr->color.r = (uint8_t)val;
            else if (i==1) cr->color.g = (uint8_t)val;
            else           cr->color.b = (uint8_t)val;
            cr->color.a = 255;
            cr->slider_drag = i;
            return;
        }
    }

    /* ── CANCEL / SAVE ── */
    if (mx>=CR_X+CR_W-196 && mx<=CR_X+CR_W-108 && my>=by && my<=by+28) {
        cr->open = false; return;
    }
    if (mx>=CR_X+CR_W-100 && mx<=CR_X+CR_W-12 && my>=by && my<=by+28) {
        CompType ct2;
        if (creator_build_comptype(a, &ct2) == 0) {
            bool dup = false;
            for (int i = 0; i < a->n_comp_types; i++)
                if (strcmp(a->comp_types[i].name, ct2.name)==0) { dup=true; break; }
            if (!dup && a->n_comp_types < MAX_COMP_TYPES) {
                a->comp_types[a->n_comp_types++] = ct2;
                comp_save(&ct2, "components");
            }
            cr->open = false;
        }
        return;
    }

    /* ── Name field (absorb click) ── */
    if (mx>=CR_X+66 && mx<=CR_X+236 && my>=CR_Y+30 && my<=CR_Y+52) return;

    /* ── Mini-canvas area ── */
    if (mx < cc->sx || mx >= cc->sx+cc->sw || my < cc->sy || my >= cc->sy+cc->sh)
        return;

    /* Left pin × delete */
    for (int p = 0; p < cc->n_left; p++) {
        int py = cc->left[p].y;
        if (mx>=cc->sx+8 && mx<=cc->sx+22 && my>=py-7 && my<=py+7) {
            if (cc->n_left > 1) canvas_del_left_pin(cc, p);
            return;
        }
    }
    /* Left pin + add */
    if (cc->n_left < MAX_PINS) {
        int py = canvas_next_left_y(cc);
        if (mx>=cc->sx+8 && mx<=cc->sx+22 && my>=py-7 && my<=py+7) {
            char name[8]; snprintf(name, 8, "I%d", cc->n_left);
            canvas_add_left_pin(cc, name);
            return;
        }
    }
    /* Right pin × delete */
    for (int p = 0; p < cc->n_right; p++) {
        int py = cc->right[p].y;
        if (mx>=cc->sx+cc->sw-22 && mx<=cc->sx+cc->sw-8 && my>=py-7 && my<=py+7) {
            if (cc->n_right > 1) canvas_del_right_pin(cc, p);
            return;
        }
    }
    /* Right pin + add */
    if (cc->n_right < MAX_PINS) {
        int py = canvas_next_right_y(cc);
        if (mx>=cc->sx+cc->sw-22 && mx<=cc->sx+cc->sw-8 && my>=py-7 && my<=py+7) {
            char name[8]; snprintf(name, 8, "O%d", cc->n_right);
            canvas_add_right_pin(cc, name);
            return;
        }
    }

    /* Delegate node/wire interactions to shared canvas handler */
    canvas_handle_click(a, cc, mx, my, false);
}

/* ── Main canvas interaction ────────────────────────────────────── */

static void canvas_click(App *a, int mx, int my, bool shift) {
    Canvas *c = &a->canvas;

    /* "+" add input button (panel header) */
    if (mx >= PANEL_IN_W-22 && mx <= PANEL_IN_W-6 && my >= TOPBAR_H+3 && my <= TOPBAR_H+19) {
        char name[16]; snprintf(name, sizeof(name), "I%d", c->n_left);
        canvas_add_left_pin(c, name);
        return;
    }
    /* "+" add output button (panel header) */
    if (mx >= WIN_W-22 && mx <= WIN_W-6 && my >= TOPBAR_H+3 && my <= TOPBAR_H+19) {
        char name[16]; snprintf(name, sizeof(name), "O%d", c->n_right);
        canvas_add_right_pin(c, name);
        return;
    }

    /* Left panel: × delete and toggle (not the nub — that's handled by canvas_handle_click) */
    if (mx < PANEL_IN_W && my >= TOPBAR_H) {
        for (int i = 0; i < c->n_left; i++) {
            int ty = c->left[i].y;
            if (my < ty-14 || my > ty+14) continue;
            /* × delete button */
            if (mx >= 2 && mx <= 18) { canvas_del_left_pin(c, i); return; }
            /* Near nub (right edge of panel) → start wire */
            if (mx >= PANEL_IN_W-16) {
                c->wiring        = true;
                c->wire_src_node = PIN_SRC;
                c->wire_src_pin  = i;
                return;
            }
            /* Terminal body → toggle value */
            c->left[i].value ^= 1;
            return;
        }
        return;
    }

    /* Right panel: × delete (nub wire completion is in canvas_handle_click) */
    if (mx >= WIN_W - PANEL_OUT_W && my >= TOPBAR_H) {
        for (int i = 0; i < c->n_right; i++) {
            int ty = c->right[i].y;
            if (my >= ty-14 && my <= ty+14 && mx >= WIN_W-18) {
                canvas_del_right_pin(c, i); return;
            }
        }
        /* Fall through: let canvas_handle_click handle right-pin wire completion */
    }

    /* Canvas area: nodes, wires, drag — shared handler */
    canvas_handle_click(a, c, mx, my, shift);
}

/* ── Event handler ──────────────────────────────────────────────── */

static void app_handle_event(App *a, SDL_Event *e) {
    switch (e->type) {

    case SDL_QUIT:
        SDL_Quit(); exit(0);

    case SDL_KEYDOWN: {
        SDL_Keycode k = e->key.keysym.sym;
        if (a->flow_name_dialog) {
            int nl = (int)strlen(a->flow_name_buf);
            if (k == SDLK_BACKSPACE && nl > 0) {
                a->flow_name_buf[nl-1] = '\0';
            } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                flow_name_save(a);
            } else if (k == SDLK_ESCAPE) {
                a->flow_name_dialog = 0;
            }
        } else if (a->creator.open) {
            CreatorState *cr = &a->creator;
            int nl = (int)strlen(cr->name_buf);
            if (k == SDLK_BACKSPACE && nl > 0) {
                cr->name_buf[nl-1] = '\0';
            } else if (k == SDLK_ESCAPE) {
                cr->open = false;
            }
        } else {
            if (k == SDLK_DELETE || k == SDLK_BACKSPACE)
                canvas_del_selected_nodes(&a->canvas);
            if (k == SDLK_ESCAPE) {
                a->canvas.wiring = false;
                for (int i = 0; i < a->canvas.n_nodes; i++)
                    a->canvas.nodes[i].selected = false;
            }
        }
        break;
    }

    case SDL_TEXTINPUT: {
        if (a->flow_name_dialog) {
            int nl = (int)strlen(a->flow_name_buf);
            if (nl < 63) {
                a->flow_name_buf[nl]   = e->text.text[0];
                a->flow_name_buf[nl+1] = '\0';
            }
        } else if (a->creator.open) {
            CreatorState *cr = &a->creator;
            int nl = (int)strlen(cr->name_buf);
            if (nl < MAX_NAME_LEN-2) {
                cr->name_buf[nl]   = e->text.text[0];
                cr->name_buf[nl+1] = '\0';
            }
        }
        break;
    }

    case SDL_MOUSEBUTTONDOWN: {
        int mx = e->button.x, my = e->button.y;
        bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
        if (e->button.button == SDL_BUTTON_LEFT) {
            if (a->flow_name_dialog) {
                flow_name_dialog_click(a, mx, my);
            } else if (a->flow_picker.open) {
                flow_picker_click(a, mx, my);
            } else if (a->creator.open) {
                creator_click(a, mx, my);
            } else if (my < TOPBAR_H) {
                topbar_click(a, mx, my);
            } else if (my >= WIN_H - BOTTOMBAR_H) {
                bottombar_click(a, mx, my);
            } else {
                canvas_click(a, mx, my, shift);
            }
        } else if (e->button.button == SDL_BUTTON_RIGHT) {
            if (a->creator.open) {
                a->creator.canvas.wiring = false;
            } else if (a->canvas.wiring) {
                a->canvas.wiring = false;
            } else if (my >= TOPBAR_H && my < WIN_H - BOTTOMBAR_H) {
                int wi = canvas_find_wire_at(&a->canvas, mx, my);
                if (wi >= 0) canvas_del_wire(&a->canvas, wi);
            }
        }
        break;
    }

    case SDL_MOUSEBUTTONUP: {
        if (e->button.button == SDL_BUTTON_LEFT) {
            a->creator.slider_drag = -1;
            /* Reset drag (wiring is click-to-click, not drag) */
            if (a->creator.open)
                a->creator.canvas.drag_node = -1;
            else
                a->canvas.drag_node = -1;
        }
        break;
    }

    case SDL_MOUSEMOTION: {
        int mx = e->motion.x, my = e->motion.y;
        a->hov_btn = (my < TOPBAR_H) ? topbar_btn_at(mx, my) : -1;

        if (a->creator.open) {
            CreatorState *cr = &a->creator;
            /* RGB slider drag */
            if (cr->slider_drag >= 0) {
                int val = (mx - SL_X) * 255 / SL_W;
                if (val < 0) val = 0;
                if (val > 255) val = 255;
                if      (cr->slider_drag==0) cr->color.r = (uint8_t)val;
                else if (cr->slider_drag==1) cr->color.g = (uint8_t)val;
                else                         cr->color.b = (uint8_t)val;
                cr->color.a = 255;
            }
            /* Node drag in mini-canvas */
            canvas_handle_motion(&cr->canvas, mx, my);
        } else {
            canvas_handle_motion(&a->canvas, mx, my);
        }
        break;
    }

    case SDL_MOUSEWHEEL: {
        int wmx, wmy; SDL_GetMouseState(&wmx, &wmy);
        if (a->creator.open) {
            /* Scroll the button row if wheel is over it */
            int cr_by = CR_Y + CR_H - 48;
            if (wmy >= cr_by && wmy <= cr_by+30 &&
                wmx >= CR_X+12 && wmx < CR_X+CR_W-196) {
                int delta = (e->wheel.x != 0 ? e->wheel.x : -e->wheel.y) * 30;
                a->creator.comp_scroll += delta;
                if (a->creator.comp_scroll < 0) a->creator.comp_scroll = 0;
            } else {
                a->creator.canvas.cam_x -= e->wheel.x * 20;
                a->creator.canvas.cam_y -= e->wheel.y * 20;
            }
        } else if (wmy >= WIN_H - BOTTOMBAR_H) {
            /* Scroll the component list in the bottom bar */
            int delta = (e->wheel.x != 0 ? e->wheel.x : -e->wheel.y) * 30;
            a->comp_scroll += delta;
            if (a->comp_scroll < 0) a->comp_scroll = 0;
        } else {
            a->canvas.cam_x -= e->wheel.x * 20;
            a->canvas.cam_y -= e->wheel.y * 20;
        }
        break;
    }
    } /* switch */
}

/* ── Render ─────────────────────────────────────────────────────── */

static void app_render(App *a) {
    SDL_SetRenderDrawColor(a->ren, 20, 20, 22, 255);
    SDL_RenderClear(a->ren);

    draw_panels(a);
    draw_topbar(a);
    canvas_draw(a, &a->canvas);

    int mx, my;
    SDL_GetMouseState(&mx, &my);
    canvas_draw_wiring_preview(a, &a->canvas, mx, my);

    draw_creator(a);
    draw_bottombar(a);
    draw_flow_picker(a);
    draw_flow_name_dialog(a);

    SDL_RenderPresent(a->ren);
}

/* ── Entry point ────────────────────────────────────────────────── */

int main(int argc, char **argv) {
    (void)argc; (void)argv;

    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow(
        "LogicSim",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_W, WIN_H,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!win) { fprintf(stderr, "Window: %s\n", SDL_GetError()); return 1; }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "Renderer: %s\n", SDL_GetError()); return 1; }
    SDL_RendererInfo rinfo;
    SDL_GetRendererInfo(ren, &rinfo);
    fprintf(stderr, "Using renderer: %s\n", rinfo.name);

    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_StartTextInput();

    App app;
    app_init(&app);
    app.win = win;
    app.ren = ren;

    /* Load saved components */
    SDL_RWops *rw = SDL_RWFromFile("components", "r");
    if (!rw) {
#ifdef _WIN32
        system("mkdir components 2>NUL");
#else
        system("mkdir -p components");
#endif
    } else {
        SDL_RWclose(rw);
    }
    comp_load_all(&app, "components");

    /* Start simulation thread */
    app.sim_mutex   = SDL_CreateMutex();
    app.sim_running = 1;
    app.sim_thread  = SDL_CreateThread(sim_thread_func, "sim", &app);

    SDL_Event ev;
    while (1) {
        while (SDL_PollEvent(&ev)) {
            SDL_LockMutex(app.sim_mutex);
            app_handle_event(&app, &ev);
            SDL_UnlockMutex(app.sim_mutex);
        }
        app_render(&app);
        SDL_Delay(16);
    }

    app.sim_running = 0;
    SDL_WaitThread(app.sim_thread, NULL);
    SDL_DestroyMutex(app.sim_mutex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
