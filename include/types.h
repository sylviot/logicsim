#pragma once
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdint.h>

/* ── Size limits ──────────────────────────────────────────────────── */
#define MAX_NODES        64
#define MAX_WIRES       128
#define MAX_PINS          8
#define MAX_NAME_LEN     32
#define MAX_COMP_TYPES   32
#define WIN_W          1024
#define WIN_H           640
#define FLOW_PATH_LEN   256
#define MAX_FLOW_FILES   16

/* ── Layout constants ─────────────────────────────────────────────── */
#define PANEL_IN_W       140
#define PANEL_OUT_W      140
#define PANEL_CANVAS_X   (PANEL_IN_W)
#define PANEL_CANVAS_W   (WIN_W - PANEL_IN_W - PANEL_OUT_W)
#define TOPBAR_H          36
#define BOTTOMBAR_H       36

/* ── Colors ───────────────────────────────────────────────────────── */
#define COL_BG        { 28, 28, 30,255}
#define COL_PANEL     { 38, 38, 42,255}
#define COL_BORDER    { 60, 60, 66,255}
#define COL_NODE_AND  { 49,110,160,255}
#define COL_NODE_CUST {110, 70,160,255}
#define COL_INPUT     { 30,140,110,255}
#define COL_OUTPUT    {200, 80, 50,255}
#define COL_WIRE_OFF  { 80, 80, 88,255}
#define COL_WIRE_ON   { 80,220,120,255}
#define COL_TEXT      {220,220,220,255}
#define COL_TEXT_DIM  {130,130,140,255}
#define COL_SELECT    {255,200, 50,255}
#define COL_BTN       { 55, 55, 62,255}
#define COL_BTN_HOV   { 75, 75, 84,255}

/* Wire-endpoint sentinel: node index -1 = panel pin, not a canvas node */
#define PIN_SRC (-1)
#define PIN_DST (-1)

/* ── Node ─────────────────────────────────────────────────────────── */
/* Unified for main-canvas live nodes AND component internal nodes     */
typedef struct {
    char      type_name[MAX_NAME_LEN]; /* "AND", "NOT", "CLOCK", or custom */
    int       type_idx;                /* into app->comp_types; -1 = unresolved */
    int       x, y, w, h;
    int       n_inputs, n_outputs;
    bool      input_val[MAX_PINS];
    bool      output_val[MAX_PINS];
    bool      selected;
    SDL_Color color;
} Node;

/* ── Wire ─────────────────────────────────────────────────────────── */
/* src_node == PIN_SRC (-1) → source is left  panel pin[src_pin]      */
/* dst_node == PIN_DST (-1) → dest   is right panel pin[dst_pin]      */
typedef struct {
    int  src_node, src_pin;
    int  dst_node, dst_pin;
    bool value;
    bool active;
} Wire;

/* ── Panel pin (left = inputs, right = outputs) ───────────────────── */
typedef struct {
    char name[MAX_NAME_LEN];
    bool value;  /* logical value; left pins on main canvas are toggleable */
    int  y;      /* absolute screen-y; updated by canvas_recenter_pins()  */
} Pin;

/* ── Canvas ───────────────────────────────────────────────────────── */
typedef struct {
    /* Screen region */
    int sx, sy, sw, sh;
    int pin_spacing;    /* pixels between adjacent pins (60 main, 30 creator) */

    /* Graph */
    int  n_nodes;
    Node nodes[MAX_NODES];
    int  n_wires;
    Wire wires[MAX_WIRES];

    /* Per-instance internal state for custom component nodes.
       inst_states[ni][i][p] = saved output pin p of internal node i
       for the canvas node at index ni.  Replaces the (shared, buggy)
       ct->nodes[i].output_val approach so that multiple instances of
       the same component type maintain independent latch state.      */
    bool inst_states[MAX_NODES][MAX_NODES][MAX_PINS];

    /* Panel pins */
    int n_left;
    Pin left[MAX_PINS];
    int n_right;
    Pin right[MAX_PINS];

    /* Camera */
    int cam_x, cam_y;

    /* Wiring interaction */
    bool wiring;
    int  wire_src_node;  /* PIN_SRC = from left pin */
    int  wire_src_pin;

    /* Drag interaction */
    int drag_node;       /* -1 = none */
    int drag_ox, drag_oy;
} Canvas;

/* ── Component type template ──────────────────────────────────────── */
typedef struct {
    char      name[MAX_NAME_LEN];
    int       num_inputs, num_outputs;
    bool      is_builtin;
    SDL_Color color;
    /* Internal graph (empty for builtins); same Node/Wire types */
    int  n_nodes;
    Node nodes[MAX_NODES];
    int  n_wires;
    Wire wires[MAX_WIRES];
} CompType;

/* ── Creator state ────────────────────────────────────────────────── */
typedef struct {
    bool      open;
    char      name_buf[MAX_NAME_LEN];
    SDL_Color color;
    int       slider_drag;  /* -1=none, 0=R, 1=G, 2=B */
    Canvas    canvas;       /* the mini-canvas for building internal graph */
    int       comp_scroll;  /* horizontal scroll offset for bottom button row */
} CreatorState;

/* ── File picker ──────────────────────────────────────────────────── */
typedef struct {
    bool open;
    char paths[MAX_FLOW_FILES][FLOW_PATH_LEN];
    char names[MAX_FLOW_FILES][64];
    int  n_entries;
    int  hov;
} FilePicker;

/* ── App ──────────────────────────────────────────────────────────── */
typedef struct {
    SDL_Window   *win;
    SDL_Renderer *ren;

    SDL_mutex   *sim_mutex;
    SDL_Thread  *sim_thread;
    volatile int sim_running;
    int          sim_hz;

    /* Component library */
    int      n_comp_types;
    CompType comp_types[MAX_COMP_TYPES];

    /* Main canvas */
    Canvas canvas;

    /* Creator */
    CreatorState creator;

    /* UI hover state */
    int hov_btn;
    int comp_scroll;  /* horizontal scroll offset for bottom bar component list */

    /* Flow persistence */
    char       flow_path[FLOW_PATH_LEN];
    FilePicker flow_picker;
    int        flow_name_dialog;
    char       flow_name_buf[64];
} App;
