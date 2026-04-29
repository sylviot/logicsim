#include "draw.h"
#include "canvas.h"
#include <string.h>
#include <stdio.h>

static SDL_Color C_PANEL  = COL_PANEL;
static SDL_Color C_BG     = COL_BG;
static SDL_Color C_BORDER = COL_BORDER;
static SDL_Color C_TEXT   = COL_TEXT;
static SDL_Color C_DIM    = COL_TEXT_DIM;
static SDL_Color C_SEL    = COL_SELECT;
static SDL_Color C_BTN    = COL_BTN;
static SDL_Color C_BTN_H  = COL_BTN_HOV;

static inline int mouse_over(int mx, int my, int x, int y, int w, int h) {
    return mx>=x && mx<=x+w && my>=y && my<=y+h;
}

/* ── Primitives ───────────────────────────────────────────────────── */

void draw_rect_filled(App *a, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    SDL_Rect r = {x,y,w,h};
    SDL_RenderFillRect(a->ren, &r);
}

void draw_rect_outline(App *a, int x, int y, int w, int h, SDL_Color c, int t) {
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    for (int i = 0; i < t; i++) {
        SDL_Rect r = {x+i, y+i, w-i*2, h-i*2};
        SDL_RenderDrawRect(a->ren, &r);
    }
}

void draw_line(App *a, int x1, int y1, int x2, int y2, SDL_Color c) {
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(a->ren, x1, y1, x2, y2);
}

void draw_circle_filled(App *a, int cx, int cy, int r, SDL_Color c) {
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    for (int dy=-r; dy<=r; dy++)
        for (int dx=-r; dx<=r; dx++)
            if (dx*dx+dy*dy <= r*r)
                SDL_RenderDrawPoint(a->ren, cx+dx, cy+dy);
}

/* Compact 6×8 bitmap font (ASCII 32–127) */
static const uint8_t FONT[96][8] = {
{0,0,0,0,0,0,0,0},           /* space */
{4,4,4,4,0,4,0,0},           /* ! */
{10,10,0,0,0,0,0,0},         /* " */
{10,31,10,10,31,10,0,0},     /* # */
{4,15,20,14,5,30,4,0},       /* $ */
{24,25,2,4,19,3,0,0},        /* % */
{12,18,20,8,21,18,13,0},     /* & */
{4,4,0,0,0,0,0,0},           /* ' */
{2,4,8,8,8,4,2,0},           /* ( */
{8,4,2,2,2,4,8,0},           /* ) */
{0,4,21,14,21,4,0,0},        /* * */
{0,4,4,31,4,4,0,0},          /* + */
{0,0,0,0,0,4,8,0},           /* , */
{0,0,0,31,0,0,0,0},          /* - */
{0,0,0,0,0,4,0,0},           /* . */
{0,1,2,4,8,16,0,0},          /* / */
{14,17,19,21,25,17,14,0},    /* 0 */
{4,12,4,4,4,4,14,0},         /* 1 */
{14,17,1,6,8,16,31,0},       /* 2 */
{31,2,4,2,1,17,14,0},        /* 3 */
{2,6,10,18,31,2,2,0},        /* 4 */
{31,16,30,1,1,17,14,0},      /* 5 */
{6,8,16,30,17,17,14,0},      /* 6 */
{31,1,2,4,8,8,8,0},          /* 7 */
{14,17,17,14,17,17,14,0},    /* 8 */
{14,17,17,15,1,2,12,0},      /* 9 */
{0,4,0,0,4,0,0,0},           /* : */
{0,4,0,0,4,8,0,0},           /* ; */
{2,4,8,16,8,4,2,0},          /* < */
{0,0,31,0,31,0,0,0},         /* = */
{16,8,4,2,4,8,16,0},         /* > */
{14,17,1,6,4,0,4,0},         /* ? */
{14,17,23,21,23,16,14,0},    /* @ */
{4,10,17,17,31,17,17,0},     /* A */
{30,17,17,30,17,17,30,0},    /* B */
{14,17,16,16,16,17,14,0},    /* C */
{28,18,17,17,17,18,28,0},    /* D */
{31,16,16,30,16,16,31,0},    /* E */
{31,16,16,30,16,16,16,0},    /* F */
{14,17,16,23,17,17,15,0},    /* G */
{17,17,17,31,17,17,17,0},    /* H */
{14,4,4,4,4,4,14,0},         /* I */
{7,2,2,2,2,18,12,0},         /* J */
{17,18,20,24,20,18,17,0},    /* K */
{16,16,16,16,16,16,31,0},    /* L */
{17,27,21,21,17,17,17,0},    /* M */
{17,25,21,19,17,17,17,0},    /* N */
{14,17,17,17,17,17,14,0},    /* O */
{30,17,17,30,16,16,16,0},    /* P */
{14,17,17,17,21,18,13,0},    /* Q */
{30,17,17,30,20,18,17,0},    /* R */
{15,16,16,14,1,1,30,0},      /* S */
{31,4,4,4,4,4,4,0},          /* T */
{17,17,17,17,17,17,14,0},    /* U */
{17,17,17,17,17,10,4,0},     /* V */
{17,17,17,21,21,27,17,0},    /* W */
{17,17,10,4,10,17,17,0},     /* X */
{17,17,10,4,4,4,4,0},        /* Y */
{31,1,2,4,8,16,31,0},        /* Z */
{14,8,8,8,8,8,14,0},         /* [ */
{0,16,8,4,2,1,0,0},          /* \ */
{14,2,2,2,2,2,14,0},         /* ] */
{4,10,17,0,0,0,0,0},         /* ^ */
{0,0,0,0,0,0,31,0},          /* _ */
{8,4,0,0,0,0,0,0},           /* ` */
{0,0,14,1,15,17,15,0},       /* a */
{16,16,30,17,17,17,30,0},    /* b */
{0,0,14,16,16,17,14,0},      /* c */
{1,1,15,17,17,17,15,0},      /* d */
{0,0,14,17,31,16,14,0},      /* e */
{6,9,8,28,8,8,8,0},          /* f */
{0,0,15,17,17,15,1,14},      /* g */
{16,16,22,25,17,17,17,0},    /* h */
{4,0,12,4,4,4,14,0},         /* i */
{2,0,6,2,2,18,12,0},         /* j */
{16,16,18,20,24,20,18,0},    /* k */
{12,4,4,4,4,4,14,0},         /* l */
{0,0,26,21,21,17,17,0},      /* m */
{0,0,22,25,17,17,17,0},      /* n */
{0,0,14,17,17,17,14,0},      /* o */
{0,0,30,17,30,16,16,0},      /* p */
{0,0,15,17,15,1,1,0},        /* q */
{0,0,22,25,16,16,16,0},      /* r */
{0,0,15,16,14,1,30,0},       /* s */
{8,8,30,8,8,9,6,0},          /* t */
{0,0,17,17,17,19,13,0},      /* u */
{0,0,17,17,17,10,4,0},       /* v */
{0,0,17,21,21,21,10,0},      /* w */
{0,0,17,10,4,10,17,0},       /* x */
{0,0,17,17,15,1,14,0},       /* y */
{0,0,31,2,4,8,31,0},         /* z */
{6,8,8,16,8,8,6,0},          /* { */
{4,4,4,0,4,4,4,0},           /* | */
{12,2,2,1,2,2,12,0},         /* } */
{8,21,2,0,0,0,0,0},          /* ~ */
};

#define FONT_CW    6
#define FONT_CH    8
#define FONT_SCALE 2

void draw_text(App *a, const char *s, int x, int y, SDL_Color c) {
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    int cx = x;
    for (; *s; s++, cx += FONT_CW*FONT_SCALE) {
        int idx = (unsigned char)*s - 32;
        if (idx < 0 || idx >= 96) continue;
        for (int row = 0; row < FONT_CH; row++) {
            uint8_t bits = FONT[idx][row];
            for (int col = 0; col < FONT_CW; col++) {
                if (bits & (1 << (FONT_CW-1-col))) {
                    SDL_Rect p = {cx+col*FONT_SCALE, y+row*FONT_SCALE, FONT_SCALE, FONT_SCALE};
                    SDL_RenderFillRect(a->ren, &p);
                }
            }
        }
    }
}

void draw_text_centered(App *a, const char *s, int x, int y, int w, int h, SDL_Color c) {
    int tw = (int)strlen(s)*FONT_CW*FONT_SCALE;
    int th = FONT_CH*FONT_SCALE;
    draw_text(a, s, x+(w-tw)/2, y+(h-th)/2, c);
}

/* ── Shared wire path ─────────────────────────────────────────────── */

static void draw_wire_path(App *a, int x1, int y1, int x2, int y2, SDL_Color c) {
    int mx = (x1+x2)/2;
    SDL_SetRenderDrawColor(a->ren, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(a->ren, x1, y1, mx, y1);
    SDL_RenderDrawLine(a->ren, mx, y1, mx, y2);
    SDL_RenderDrawLine(a->ren, mx, y2, x2, y2);
}

/* ── Shared canvas draw ───────────────────────────────────────────── */

void canvas_draw(App *a, Canvas *c) {
    int hmx, hmy; SDL_GetMouseState(&hmx, &hmy);

    /* Grid dots (clipped to canvas region) */
    SDL_SetRenderDrawColor(a->ren, 50, 50, 58, 255);
    int grid = 32;
    int gox  = ((c->cam_x % grid) + grid) % grid;
    int goy  = ((c->cam_y % grid) + grid) % grid;
    for (int gx = c->sx - gox; gx < c->sx+c->sw; gx += grid)
        for (int gy = c->sy - goy; gy < c->sy+c->sh; gy += grid)
            if (gx > c->sx && gy > c->sy)
                SDL_RenderDrawPoint(a->ren, gx, gy);

    /* Wires */
    for (int i = 0; i < c->n_wires; i++) {
        Wire *w = &c->wires[i];
        if (!w->active) continue;
        int x1,y1,x2,y2;
        if (w->src_node == PIN_SRC) canvas_left_pin_pos (c, w->src_pin, &x1, &y1);
        else                        canvas_node_output_pin_pos(c, w->src_node, w->src_pin, &x1, &y1);
        if (w->dst_node == PIN_DST) canvas_right_pin_pos(c, w->dst_pin, &x2, &y2);
        else                        canvas_node_input_pin_pos (c, w->dst_node, w->dst_pin, &x2, &y2);
        int hov = (canvas_find_wire_at(c, hmx, hmy) == i);
        SDL_Color wc = hov              ? (SDL_Color){220,80,80,255}
                     : w->value         ? (SDL_Color)COL_WIRE_ON
                                        : (SDL_Color)COL_WIRE_OFF;
        draw_wire_path(a, x1, y1, x2, y2, wc);
    }

    /* Nodes */
    for (int i = 0; i < c->n_nodes; i++) {
        Node *n = &c->nodes[i];
        int sx = c->sx + n->x - c->cam_x;
        int sy = c->sy + n->y - c->cam_y;

        SDL_Color col = n->color.a > 0 ? n->color : (SDL_Color)COL_NODE_CUST;
        if (strcmp(n->type_name, "CLOCK") == 0 && n->output_val[0])
            col = (SDL_Color){220, 185, 30, 255};

        draw_rect_filled(a, sx+3, sy+3, n->w, n->h, (SDL_Color){0,0,0,60});
        draw_rect_filled(a, sx,   sy,   n->w, n->h, col);
        if (n->selected)
            draw_rect_outline(a, sx-2, sy-2, n->w+4, n->h+4, C_SEL, 2);
        draw_text_centered(a, n->type_name, sx, sy, n->w, n->h, C_TEXT);

        /* × delete button */
        SDL_Color dc = mouse_over(hmx,hmy,sx+n->w-12,sy,12,12)
                       ? (SDL_Color){210,60,60,255} : (SDL_Color){160,50,50,255};
        draw_rect_filled(a, sx+n->w-12, sy, 12, 12, dc);
        draw_text_centered(a, "x", sx+n->w-12, sy, 12, 12, C_TEXT);

        /* Input pin circles */
        for (int p = 0; p < n->n_inputs; p++) {
            int px,py; canvas_node_input_pin_pos(c,i,p,&px,&py);
            SDL_Color pc = n->input_val[p] ? (SDL_Color)COL_WIRE_ON : (SDL_Color)COL_WIRE_OFF;
            draw_circle_filled(a, px, py, 5, pc);
            draw_line(a, px, py, px-10, py, pc);
        }
        /* Output pin circles */
        for (int p = 0; p < n->n_outputs; p++) {
            int px,py; canvas_node_output_pin_pos(c,i,p,&px,&py);
            SDL_Color pc = n->output_val[p] ? (SDL_Color)COL_WIRE_ON : (SDL_Color)COL_WIRE_OFF;
            draw_circle_filled(a, px, py, 5, pc);
            draw_line(a, px, py, px+10, py, pc);
        }
    }
}

void canvas_draw_wiring_preview(App *a, Canvas *c, int mx, int my) {
    if (!c->wiring) return;
    int x1, y1;
    if (c->wire_src_node == PIN_SRC)
        canvas_left_pin_pos(c, c->wire_src_pin, &x1, &y1);
    else
        canvas_node_output_pin_pos(c, c->wire_src_node, c->wire_src_pin, &x1, &y1);
    draw_wire_path(a, x1, y1, mx, my, (SDL_Color){180,200,80,200});
}

/* ── Main canvas terminal widgets ─────────────────────────────────── */

static void draw_pin_input(App *a, int idx) {
    Pin *t = &a->canvas.left[idx];
    int y = t->y;
    int mx, my; SDL_GetMouseState(&mx, &my);

    /* × delete button */
    SDL_Color del = mouse_over(mx,my,2,y-8,16,16)
                    ? (SDL_Color){185,65,65,255} : (SDL_Color){140,50,50,255};
    draw_rect_filled(a, 2, y-8, 16, 16, del);
    draw_text_centered(a, "x", 2, y-8, 16, 16, C_TEXT);

    /* Terminal box */
    SDL_Color col = t->value ? (SDL_Color){80,220,120,255} : (SDL_Color){48,52,58,255};
    draw_rect_filled(a,  22, y-14, 90, 28, col);
    draw_rect_outline(a, 22, y-14, 90, 28, C_BORDER, 1);
    draw_text_centered(a, t->name, 22, y-14, 90, 28, C_TEXT);

    /* LED */
    SDL_Color led = t->value ? (SDL_Color)COL_WIRE_ON : (SDL_Color){55,55,65,255};
    draw_circle_filled(a, PANEL_IN_W-12, y, 7, led);

    /* Nub */
    SDL_Color nub = t->value ? (SDL_Color){80,220,120,255} : (SDL_Color){70,70,82,255};
    draw_circle_filled(a, PANEL_IN_W, y, 5, nub);
}

static void draw_pin_output(App *a, int idx) {
    Pin *t = &a->canvas.right[idx];
    int y = t->y;
    int px = WIN_W - PANEL_OUT_W;
    int mx, my; SDL_GetMouseState(&mx, &my);

    /* Nub */
    SDL_Color nub = t->value ? (SDL_Color){80,220,120,255} : (SDL_Color){70,70,82,255};
    draw_circle_filled(a, px, y, 5, nub);

    /* Terminal box */
    SDL_Color col = t->value ? (SDL_Color){80,220,120,255} : (SDL_Color){48,52,58,255};
    draw_rect_filled(a,  px+8, y-14, 90, 28, col);
    draw_rect_outline(a, px+8, y-14, 90, 28, C_BORDER, 1);
    draw_text_centered(a, t->name, px+8, y-14, 90, 28, C_TEXT);

    /* LED */
    SDL_Color led = t->value ? (SDL_Color)COL_WIRE_ON : (SDL_Color){55,55,65,255};
    draw_circle_filled(a, px+106, y, 7, led);

    /* × delete button */
    SDL_Color del = mouse_over(mx,my,WIN_W-18,y-8,16,16)
                    ? (SDL_Color){185,65,65,255} : (SDL_Color){140,50,50,255};
    draw_rect_filled(a, WIN_W-18, y-8, 16, 16, del);
    draw_text_centered(a, "x", WIN_W-18, y-8, 16, 16, C_TEXT);
}

/* ── Panels ───────────────────────────────────────────────────────── */

void draw_panels(App *a) {
    int canvas_h = WIN_H - TOPBAR_H - BOTTOMBAR_H;
    draw_rect_filled(a, 0, TOPBAR_H, WIN_W, canvas_h, C_BG);

    /* Left panel */
    draw_rect_filled(a,  0, TOPBAR_H, PANEL_IN_W, canvas_h, C_PANEL);
    draw_rect_outline(a, PANEL_IN_W-1, TOPBAR_H, 1, canvas_h, C_BORDER, 1);
    int hmx, hmy; SDL_GetMouseState(&hmx, &hmy);
    draw_text(a, "INPUTS", 8, TOPBAR_H+6, C_DIM);
    SDL_Color c_ai = mouse_over(hmx,hmy,PANEL_IN_W-22,TOPBAR_H+3,16,16)
                     ? (SDL_Color){70,160,100,255} : (SDL_Color){50,120,80,255};
    draw_rect_filled(a, PANEL_IN_W-22, TOPBAR_H+3, 16, 16, c_ai);
    draw_text_centered(a, "+", PANEL_IN_W-22, TOPBAR_H+3, 16, 16, C_TEXT);
    for (int i = 0; i < a->canvas.n_left; i++) draw_pin_input(a, i);

    /* Right panel */
    draw_rect_filled(a,  WIN_W-PANEL_OUT_W, TOPBAR_H, PANEL_OUT_W, canvas_h, C_PANEL);
    draw_rect_outline(a, WIN_W-PANEL_OUT_W, TOPBAR_H, 1, canvas_h, C_BORDER, 1);
    draw_text(a, "OUTPUTS", WIN_W-PANEL_OUT_W+8, TOPBAR_H+6, C_DIM);
    SDL_Color c_ao = mouse_over(hmx,hmy,WIN_W-22,TOPBAR_H+3,16,16)
                     ? (SDL_Color){70,160,100,255} : (SDL_Color){50,120,80,255};
    draw_rect_filled(a, WIN_W-22, TOPBAR_H+3, 16, 16, c_ao);
    draw_text_centered(a, "+", WIN_W-22, TOPBAR_H+3, 16, 16, C_TEXT);
    for (int i = 0; i < a->canvas.n_right; i++) draw_pin_output(a, i);
}

/* ── Top bar ──────────────────────────────────────────────────────── */

#define TB_BTN_W  100
#define TB_BTN_H   26
#define _SIM_BTN_W  24
#define _SIM_VAL_W  68
#define _SIM_PLUS_X (WIN_W - 36)
#define _SIM_VAL_X  (_SIM_PLUS_X - _SIM_VAL_W - 4)
#define _SIM_MINUS_X (_SIM_VAL_X - _SIM_BTN_W - 4)

void draw_topbar(App *a) {
    draw_rect_filled(a,  0, 0, WIN_W, TOPBAR_H, C_PANEL);
    draw_rect_outline(a, 0, TOPBAR_H-1, WIN_W, 1, C_BORDER, 1);
    draw_text(a, "LogicSim", 8, 10, C_TEXT);

    /* NEW COMP */
    SDL_Color bc = (a->hov_btn==0) ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  110, 5, TB_BTN_W, TB_BTN_H, bc);
    draw_rect_outline(a, 110, 5, TB_BTN_W, TB_BTN_H, C_BORDER, 1);
    draw_text_centered(a, "NEW COMP", 110, 5, TB_BTN_W, TB_BTN_H, C_TEXT);

    /* SAVE */
    SDL_Color bs = (a->hov_btn==3) ? C_BTN_H : (SDL_Color){45,110,70,255};
    draw_rect_filled(a,  218, 5, 60, TB_BTN_H, bs);
    draw_rect_outline(a, 218, 5, 60, TB_BTN_H, C_BORDER, 1);
    draw_text_centered(a, "SAVE", 218, 5, 60, TB_BTN_H, C_TEXT);

    /* LOAD */
    SDL_Color bl = (a->hov_btn==4) ? C_BTN_H : (SDL_Color){45,80,130,255};
    draw_rect_filled(a,  286, 5, 60, TB_BTN_H, bl);
    draw_rect_outline(a, 286, 5, 60, TB_BTN_H, C_BORDER, 1);
    draw_text_centered(a, "LOAD", 286, 5, 60, TB_BTN_H, C_TEXT);

    /* Current flow name hint */
    if (a->flow_path[0]) {
        const char *base = strrchr(a->flow_path, '/');
        base = base ? base+1 : a->flow_path;
        static char disp[64];
        strncpy(disp, base, 63); disp[63] = '\0';
        char *dot = strrchr(disp, '.'); if (dot) *dot = '\0';
        draw_text(a, disp, 354, 10, C_DIM);
    }

    /* SIM label */
    draw_text(a, "SIM:", _SIM_MINUS_X-52, 10, C_DIM);

    /* SIM - */
    SDL_Color cm = (a->hov_btn==1) ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  _SIM_MINUS_X, 5, _SIM_BTN_W, TB_BTN_H, cm);
    draw_rect_outline(a, _SIM_MINUS_X, 5, _SIM_BTN_W, TB_BTN_H, C_BORDER, 1);
    draw_text_centered(a, "-", _SIM_MINUS_X, 5, _SIM_BTN_W, TB_BTN_H, C_TEXT);

    /* SIM value */
    draw_rect_filled(a,  _SIM_VAL_X, 5, _SIM_VAL_W, TB_BTN_H, C_BG);
    draw_rect_outline(a, _SIM_VAL_X, 5, _SIM_VAL_W, TB_BTN_H, C_BORDER, 1);
    char spd[16];
    if (a->sim_hz == 0)         snprintf(spd, sizeof(spd), "PAUSED");
    else if (a->sim_hz >= 1000) snprintf(spd, sizeof(spd), "%dKHz", a->sim_hz/1000);
    else                        snprintf(spd, sizeof(spd), "%dHz",  a->sim_hz);
    draw_text_centered(a, spd, _SIM_VAL_X, 5, _SIM_VAL_W, TB_BTN_H, C_TEXT);

    /* SIM + */
    SDL_Color cp = (a->hov_btn==2) ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  _SIM_PLUS_X, 5, _SIM_BTN_W, TB_BTN_H, cp);
    draw_rect_outline(a, _SIM_PLUS_X, 5, _SIM_BTN_W, TB_BTN_H, C_BORDER, 1);
    draw_text_centered(a, "+", _SIM_PLUS_X, 5, _SIM_BTN_W, TB_BTN_H, C_TEXT);
}

/* ── Bottom bar ───────────────────────────────────────────────────── */

/* Geometry (must match BB_* defines in main.c) */
#define BB_LA_X    8                              /* left arrow x         */
#define BB_ARW_W  20                              /* arrow button width   */
#define BB_IX0    (BB_LA_X + BB_ARW_W + 2)        /* inner clip x0 = 30  */
#define BB_RA_X   (WIN_W - 104 - BB_ARW_W)        /* right arrow x = 900 */
#define BB_IX1    BB_RA_X                         /* inner clip x1 = 900 */

void draw_bottombar(App *a) {
    int by = WIN_H - BOTTOMBAR_H;
    int ph = BOTTOMBAR_H - 8;
    draw_rect_filled(a,  0, by, WIN_W, BOTTOMBAR_H, C_PANEL);
    draw_rect_outline(a, 0, by, WIN_W, 1, C_BORDER, 1);

    int mx, my; SDL_GetMouseState(&mx, &my);

    /* Compute total button width to determine scroll range */
    int total_w = 0;
    for (int i = 0; i < a->n_comp_types; i++) {
        int pw = (int)strlen(a->comp_types[i].name)*FONT_CW*FONT_SCALE + 16 + 14;
        total_w += pw + 6;
    }
    int inner_w = BB_IX1 - BB_IX0;
    int max_scroll = total_w - inner_w;
    if (max_scroll < 0) max_scroll = 0;
    if (a->comp_scroll > max_scroll) a->comp_scroll = max_scroll;
    if (a->comp_scroll < 0) a->comp_scroll = 0;

    /* Left arrow < */
    bool can_scroll_left  = (a->comp_scroll > 0);
    bool can_scroll_right = (a->comp_scroll < max_scroll);
    SDL_Color la_c = (can_scroll_left && mouse_over(mx,my,BB_LA_X,by+4,BB_ARW_W,ph))
                     ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  BB_LA_X, by+4, BB_ARW_W, ph, la_c);
    draw_rect_outline(a, BB_LA_X, by+4, BB_ARW_W, ph, C_BORDER, 1);
    draw_text_centered(a, "<", BB_LA_X, by+4, BB_ARW_W, ph,
                       can_scroll_left ? C_TEXT : C_DIM);

    /* Right arrow > */
    SDL_Color ra_c = (can_scroll_right && mouse_over(mx,my,BB_RA_X,by+4,BB_ARW_W,ph))
                     ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  BB_RA_X, by+4, BB_ARW_W, ph, ra_c);
    draw_rect_outline(a, BB_RA_X, by+4, BB_ARW_W, ph, C_BORDER, 1);
    draw_text_centered(a, ">", BB_RA_X, by+4, BB_ARW_W, ph,
                       can_scroll_right ? C_TEXT : C_DIM);

#define CR_COMP_BTN(bx_, by_, bw_, bh_, col_, name_) do {              \
    draw_rect_filled(a, (bx_),(by_),(bw_),(bh_),(col_));                \
    draw_rect_outline(a,(bx_),(by_),(bw_),(bh_),C_BORDER,1);           \
    draw_text_centered(a,(name_),(bx_),(by_),(bw_)-13,(bh_),C_TEXT);   \
    draw_rect_filled(a,(bx_)+(bw_)-13,(by_),13,13,(SDL_Color){40,160,70,255}); \
    draw_text_centered(a,"+",(bx_)+(bw_)-13,(by_),13,13,C_TEXT);       \
} while(0)

    /* Clip to inner area and draw buttons offset by scroll */
    SDL_Rect clip = {BB_IX0, by, inner_w, BOTTOMBAR_H};
    SDL_RenderSetClipRect(a->ren, &clip);

    int px = BB_IX0 - a->comp_scroll;
    for (int i = 0; i < a->n_comp_types; i++) {
        CompType *ct = &a->comp_types[i];
        int pw = (int)strlen(ct->name)*FONT_CW*FONT_SCALE + 16 + 14;
        SDL_Color base = ct->color.a > 0 ? ct->color : C_BTN;
        SDL_Color col  = mouse_over(mx,my,px,by+4,pw,ph)
                         ? (SDL_Color){(uint8_t)SDL_min(base.r+40,255),
                                       (uint8_t)SDL_min(base.g+40,255),
                                       (uint8_t)SDL_min(base.b+40,255),255}
                         : base;
        CR_COMP_BTN(px, by+4, pw, ph, col, ct->name);
        px += pw + 6;
    }

    SDL_RenderSetClipRect(a->ren, NULL);
#undef CR_COMP_BTN

    /* CLEAR */
    SDL_Color c_cl = mouse_over(mx,my,WIN_W-104,by+4,88,ph)
                     ? (SDL_Color){160,55,55,255} : (SDL_Color){120,40,40,255};
    draw_rect_filled(a,  WIN_W-104, by+4, 88, ph, c_cl);
    draw_rect_outline(a, WIN_W-104, by+4, 88, ph, C_BORDER, 1);
    draw_text_centered(a, "CLEAR", WIN_W-104, by+4, 88, ph, C_TEXT);
}

#undef BB_LA_X
#undef BB_ARW_W
#undef BB_IX0
#undef BB_RA_X
#undef BB_IX1

/* ── Creator ──────────────────────────────────────────────────────── */

#define CR_X    200
#define CR_Y     60
#define CR_W    620
#define CR_H    500
#define CR_MC_Y  120
#define CR_MC_DH 180
#define SL_X  (CR_X+40)
#define SL_W  210
#define SL_H   13

/* Helper: draw left (input) pins + × delete + + add buttons */
static void draw_creator_left_pins(App *a) {
    CreatorState *cr = &a->creator;
    Canvas *c = &cr->canvas;
    int mc_x = c->sx;
    int pmx, pmy; SDL_GetMouseState(&pmx, &pmy);

    for (int p = 0; p < c->n_left; p++) {
        int py = c->left[p].y;
        draw_circle_filled(a, mc_x, py, 5, (SDL_Color)COL_INPUT);
        SDL_Color dc = mouse_over(pmx,pmy,mc_x+8,py-7,14,14)
                       ? (SDL_Color){185,65,65,255} : (SDL_Color){140,50,50,255};
        draw_rect_filled(a, mc_x+8, py-7, 14, 14, dc);
        draw_text_centered(a, "x", mc_x+8, py-7, 14, 14, C_TEXT);
        char lb[8]; snprintf(lb, 8, "I%d", p);
        draw_text(a, lb, mc_x+24, py-6, C_DIM);
    }
    if (c->n_left < MAX_PINS) {
        int py = canvas_next_left_y(c);
        SDL_Color ac = mouse_over(pmx,pmy,mc_x+8,py-7,14,14)
                       ? (SDL_Color){70,160,100,255} : (SDL_Color){50,120,80,255};
        draw_rect_filled(a, mc_x+8, py-7, 14, 14, ac);
        draw_text_centered(a, "+", mc_x+8, py-7, 14, 14, C_TEXT);
    }
}

/* Helper: draw right (output) pins */
static void draw_creator_right_pins(App *a) {
    CreatorState *cr = &a->creator;
    Canvas *c = &cr->canvas;
    int mc_x = c->sx, mc_w = c->sw;
    int pmx, pmy; SDL_GetMouseState(&pmx, &pmy);

    for (int p = 0; p < c->n_right; p++) {
        int py = c->right[p].y;
        draw_circle_filled(a, mc_x+mc_w, py, 5, (SDL_Color)COL_OUTPUT);
        SDL_Color dc = mouse_over(pmx,pmy,mc_x+mc_w-22,py-7,14,14)
                       ? (SDL_Color){185,65,65,255} : (SDL_Color){140,50,50,255};
        draw_rect_filled(a, mc_x+mc_w-22, py-7, 14, 14, dc);
        draw_text_centered(a, "x", mc_x+mc_w-22, py-7, 14, 14, C_TEXT);
        char lb[8]; snprintf(lb, 8, "O%d", p);
        draw_text(a, lb, mc_x+mc_w-42, py-6, C_DIM);
    }
    if (c->n_right < MAX_PINS) {
        int py = canvas_next_right_y(c);
        SDL_Color ac = mouse_over(pmx,pmy,mc_x+mc_w-22,py-7,14,14)
                       ? (SDL_Color){70,160,100,255} : (SDL_Color){50,120,80,255};
        draw_rect_filled(a, mc_x+mc_w-22, py-7, 14, 14, ac);
        draw_text_centered(a, "+", mc_x+mc_w-22, py-7, 14, 14, C_TEXT);
    }
}

void draw_creator(App *a) {
    CreatorState *cr = &a->creator;
    if (!cr->open) return;

    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(a->ren, 0,0,0,140);
    SDL_Rect ov = {0,0,WIN_W,WIN_H};
    SDL_RenderFillRect(a->ren, &ov);
    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_NONE);

    draw_rect_filled(a,  CR_X, CR_Y, CR_W, CR_H, C_PANEL);
    draw_rect_outline(a, CR_X, CR_Y, CR_W, CR_H, C_BORDER, 2);

    /* ── Header row 1: title ── */
    draw_text(a, "CREATE COMPONENT", CR_X+12, CR_Y+10, C_TEXT);

    /* ── Header row 2: Name | In | Out | color preview ── */
    draw_text(a, "Name:", CR_X+12, CR_Y+36, C_DIM);
    draw_rect_filled(a,  CR_X+66, CR_Y+30, 170, 22, C_BG);
    draw_rect_outline(a, CR_X+66, CR_Y+30, 170, 22, C_BORDER, 1);
    draw_text(a, cr->name_buf, CR_X+70, CR_Y+35, C_TEXT);

    char buf[16];
    draw_text(a, "In:", CR_X+248, CR_Y+36, C_DIM);
    snprintf(buf, 16, "%d", cr->canvas.n_left);
    draw_rect_filled(a,  CR_X+278, CR_Y+30, 28, 22, C_BG);
    draw_rect_outline(a, CR_X+278, CR_Y+30, 28, 22, C_BORDER, 1);
    draw_text_centered(a, buf, CR_X+278, CR_Y+30, 28, 22, C_TEXT);

    draw_text(a, "Out:", CR_X+318, CR_Y+36, C_DIM);
    snprintf(buf, 16, "%d", cr->canvas.n_right);
    draw_rect_filled(a,  CR_X+354, CR_Y+30, 28, 22, C_BG);
    draw_rect_outline(a, CR_X+354, CR_Y+30, 28, 22, C_BORDER, 1);
    draw_text_centered(a, buf, CR_X+354, CR_Y+30, 28, 22, C_TEXT);

    SDL_Color prev = {cr->color.r, cr->color.g, cr->color.b, 255};
    draw_rect_filled(a,  CR_X+396, CR_Y+28, 28, 26, prev);
    draw_rect_outline(a, CR_X+396, CR_Y+28, 28, 26, C_BORDER, 1);

    /* ── Header row 3: RGB sliders ── */
    static const char *SL_LABELS[] = {"R","G","B"};
    static const SDL_Color SL_FILL[] = {
        {200,55,55,255},{55,190,55,255},{55,100,210,255}
    };
    uint8_t chans[3] = {cr->color.r, cr->color.g, cr->color.b};
    for (int i = 0; i < 3; i++) {
        int sy = CR_Y + 60 + i*18;
        draw_text(a, SL_LABELS[i], CR_X+12, sy+2, C_DIM);
        draw_rect_filled(a,  SL_X, sy, SL_W, SL_H, C_BG);
        draw_rect_outline(a, SL_X, sy, SL_W, SL_H, C_BORDER, 1);
        int fw = (int)chans[i] * SL_W / 255;
        draw_rect_filled(a, SL_X, sy, fw, SL_H, SL_FILL[i]);
        char nb[6]; snprintf(nb, 6, "%d", chans[i]);
        draw_text(a, nb, SL_X+SL_W+8, sy+2, C_TEXT);
    }

    /* ── Mini-canvas background ── */
    Canvas *cc = &cr->canvas;
    int mc_x = cc->sx, mc_y = cc->sy, mc_w = cc->sw, mc_h = cc->sh;
    draw_rect_filled(a,  mc_x, mc_y, mc_w, mc_h, C_BG);
    draw_rect_outline(a, mc_x, mc_y, mc_w, mc_h, C_BORDER, 1);

    /* Shared canvas draw (grid + wires + nodes) */
    canvas_draw(a, cc);

    /* Creator-specific pin UI */
    draw_creator_left_pins(a);
    draw_creator_right_pins(a);

    /* Wire preview */
    int pmx, pmy; SDL_GetMouseState(&pmx, &pmy);
    canvas_draw_wiring_preview(a, cc, pmx, pmy);

    /* ── Bottom button row ── */
    /* Available area: CR_X+12=212 .. CR_X+CR_W-196-8=616; arrows 18px each */
#define CR_BTN_ARW_W  18
#define CR_BTN_LA_X   (CR_X + 12)
#define CR_BTN_IX0    (CR_X + 12 + CR_BTN_ARW_W + 2)   /* 232 */
#define CR_BTN_RA_X   (CR_X + CR_W - 222)               /* 598 */
#define CR_BTN_IX1    CR_BTN_RA_X

#define CR_COMP_BTN(bx_, by_, bw_, bh_, col_, name_) do {              \
    draw_rect_filled(a, (bx_),(by_),(bw_),(bh_),(col_));                \
    draw_rect_outline(a,(bx_),(by_),(bw_),(bh_),C_BORDER,1);           \
    draw_text_centered(a,(name_),(bx_),(by_),(bw_)-13,(bh_),C_TEXT);   \
    draw_rect_filled(a,(bx_)+(bw_)-13,(by_),13,13,(SDL_Color){40,160,70,255}); \
    draw_text_centered(a,"+",(bx_)+(bw_)-13,(by_),13,13,C_TEXT);       \
} while(0)

    int by = CR_Y+CR_H-48;

    /* Compute total button width */
    int cr_bw_and = 3*FONT_CW*FONT_SCALE+16+13;
    int cr_bw_not = 3*FONT_CW*FONT_SCALE+16+13;
    int cr_total_w = cr_bw_and + 6 + cr_bw_not + 6;
    for (int i = 0; i < a->n_comp_types; i++) {
        if (a->comp_types[i].is_builtin) continue;
        cr_total_w += (int)strlen(a->comp_types[i].name)*FONT_CW*FONT_SCALE+16+13+6;
    }
    int cr_inner_w = CR_BTN_IX1 - CR_BTN_IX0;
    int cr_max_scroll = cr_total_w - cr_inner_w;
    if (cr_max_scroll < 0) cr_max_scroll = 0;
    if (cr->comp_scroll > cr_max_scroll) cr->comp_scroll = cr_max_scroll;
    if (cr->comp_scroll < 0) cr->comp_scroll = 0;

    /* Left arrow < */
    bool cr_can_left  = (cr->comp_scroll > 0);
    bool cr_can_right = (cr->comp_scroll < cr_max_scroll);
    SDL_Color cr_la_c = (cr_can_left && mouse_over(pmx,pmy,CR_BTN_LA_X,by,CR_BTN_ARW_W,28))
                        ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  CR_BTN_LA_X, by, CR_BTN_ARW_W, 28, cr_la_c);
    draw_rect_outline(a, CR_BTN_LA_X, by, CR_BTN_ARW_W, 28, C_BORDER, 1);
    draw_text_centered(a, "<", CR_BTN_LA_X, by, CR_BTN_ARW_W, 28,
                       cr_can_left ? C_TEXT : C_DIM);

    /* Right arrow > */
    SDL_Color cr_ra_c = (cr_can_right && mouse_over(pmx,pmy,CR_BTN_RA_X,by,CR_BTN_ARW_W,28))
                        ? C_BTN_H : C_BTN;
    draw_rect_filled(a,  CR_BTN_RA_X, by, CR_BTN_ARW_W, 28, cr_ra_c);
    draw_rect_outline(a, CR_BTN_RA_X, by, CR_BTN_ARW_W, 28, C_BORDER, 1);
    draw_text_centered(a, ">", CR_BTN_RA_X, by, CR_BTN_ARW_W, 28,
                       cr_can_right ? C_TEXT : C_DIM);

    /* Clip to inner area and draw buttons offset by scroll */
    SDL_Rect cr_clip = {CR_BTN_IX0, by, cr_inner_w, 30};
    SDL_RenderSetClipRect(a->ren, &cr_clip);

    int bx = CR_BTN_IX0 - cr->comp_scroll;
    CR_COMP_BTN(bx, by, cr_bw_and, 28, (SDL_Color)COL_NODE_AND, "AND");
    bx += cr_bw_and+6;
    CR_COMP_BTN(bx, by, cr_bw_not, 28, (SDL_Color)COL_NODE_CUST, "NOT");
    bx += cr_bw_not+6;

    for (int i = 0; i < a->n_comp_types; i++) {
        CompType *ct = &a->comp_types[i];
        if (ct->is_builtin) continue;
        int cbw = (int)strlen(ct->name)*FONT_CW*FONT_SCALE+16+13;
        SDL_Color cc2 = ct->color.a > 0 ? ct->color : (SDL_Color)COL_NODE_CUST;
        CR_COMP_BTN(bx, by, cbw, 28, cc2, ct->name);
        bx += cbw+6;
    }

    SDL_RenderSetClipRect(a->ren, NULL);
#undef CR_COMP_BTN
#undef CR_BTN_ARW_W
#undef CR_BTN_LA_X
#undef CR_BTN_IX0
#undef CR_BTN_RA_X
#undef CR_BTN_IX1

    /* CANCEL / SAVE buttons */
    draw_rect_filled(a,  CR_X+CR_W-196, by, 88, 28, (SDL_Color){140,50,50,255});
    draw_rect_outline(a, CR_X+CR_W-196, by, 88, 28, C_BORDER, 1);
    draw_text_centered(a, "CANCEL", CR_X+CR_W-196, by, 88, 28, C_TEXT);
    draw_rect_filled(a,  CR_X+CR_W-100, by, 88, 28, (SDL_Color){50,140,80,255});
    draw_rect_outline(a, CR_X+CR_W-100, by, 88, 28, C_BORDER, 1);
    draw_text_centered(a, "SAVE", CR_X+CR_W-100, by, 88, 28, C_TEXT);
}

/* ── Flow pickers / dialogs ───────────────────────────────────────── */

void draw_flow_name_dialog(App *a) {
    if (!a->flow_name_dialog) return;

    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(a->ren, 0,0,0,150);
    SDL_Rect ov = {0,0,WIN_W,WIN_H};
    SDL_RenderFillRect(a->ren, &ov);
    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_NONE);

    int pw=360, ph=148, px=(WIN_W-pw)/2, py=(WIN_H-ph)/2;
    draw_rect_filled(a,  px, py, pw, ph, C_PANEL);
    draw_rect_outline(a, px, py, pw, ph, C_BORDER, 2);
    draw_text(a, "SALVAR FLUXO", px+12, py+12, C_TEXT);

    draw_text(a, "Nome:", px+12, py+46, C_DIM);
    int fx=px+72, fy=py+38, fw=pw-84, fh=26;
    draw_rect_filled(a,  fx, fy, fw, fh, C_BG);
    draw_rect_outline(a, fx, fy, fw, fh, C_BORDER, 1);
    draw_text(a, a->flow_name_buf, fx+6, fy+5, C_TEXT);
    int tlen = (int)strlen(a->flow_name_buf)*FONT_CW*FONT_SCALE;
    draw_rect_filled(a, fx+6+tlen, fy+5, 2, FONT_CH*FONT_SCALE, C_DIM);

    int bby = py+ph-38;
    draw_rect_filled(a,  px+pw-200, bby, 92, 28, (SDL_Color){140,50,50,255});
    draw_rect_outline(a, px+pw-200, bby, 92, 28, C_BORDER, 1);
    draw_text_centered(a, "CANCELAR", px+pw-200, bby, 92, 28, C_TEXT);
    SDL_Color ok = a->flow_name_buf[0] ? (SDL_Color){50,140,80,255} : (SDL_Color){45,70,50,255};
    draw_rect_filled(a,  px+pw-100, bby, 88, 28, ok);
    draw_rect_outline(a, px+pw-100, bby, 88, 28, C_BORDER, 1);
    draw_text_centered(a, "SALVAR", px+pw-100, bby, 88, 28, C_TEXT);
}

void draw_flow_picker(App *a) {
    FilePicker *fp = &a->flow_picker;
    if (!fp->open) return;

    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(a->ren, 0,0,0,150);
    SDL_Rect ov = {0,0,WIN_W,WIN_H};
    SDL_RenderFillRect(a->ren, &ov);
    SDL_SetRenderDrawBlendMode(a->ren, SDL_BLENDMODE_NONE);

    int pw=320, ph=300, px=(WIN_W-pw)/2, py=(WIN_H-ph)/2;
    draw_rect_filled(a,  px, py, pw, ph, C_PANEL);
    draw_rect_outline(a, px, py, pw, ph, C_BORDER, 2);
    draw_text(a, "SELECT FLOW", px+12, py+10, C_TEXT);

    int hmx, hmy; SDL_GetMouseState(&hmx, &hmy);
    if (fp->n_entries == 0) {
        draw_text(a, "No flows found in flows/", px+12, py+44, C_DIM);
    } else {
        for (int i = 0; i < fp->n_entries; i++) {
            int fy = py+38+i*30;
            SDL_Color fc = mouse_over(hmx,hmy,px+8,fy,pw-16,26) ? C_BTN_H : C_BTN;
            draw_rect_filled(a,  px+8, fy, pw-16, 26, fc);
            draw_rect_outline(a, px+8, fy, pw-16, 26, C_BORDER, 1);
            draw_text(a, fp->names[i], px+16, fy+7, C_TEXT);
        }
    }
    int cby = py+ph-36;
    draw_rect_filled(a,  px+pw-96, cby, 88, 28, (SDL_Color){140,50,50,255});
    draw_rect_outline(a, px+pw-96, cby, 88, 28, C_BORDER, 1);
    draw_text_centered(a, "CANCEL", px+pw-96, cby, 88, 28, C_TEXT);
}
