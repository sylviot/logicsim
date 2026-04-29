#include "persist.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>

/* ── Writer ─────────────────────────────────────────────────────── */

int comp_save(const CompType *ct, const char *dir) {
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.json", dir, ct->name);
    FILE *f = fopen(path, "w");
    if (!f) return -1;

    fprintf(f, "{\n");
    fprintf(f, "  \"name\": \"%s\",\n", ct->name);
    fprintf(f, "  \"num_inputs\": %d,\n", ct->num_inputs);
    fprintf(f, "  \"num_outputs\": %d,\n", ct->num_outputs);
    fprintf(f, "  \"color\": [%d,%d,%d],\n", ct->color.r, ct->color.g, ct->color.b);
    fprintf(f, "  \"nodes\": [\n");
    for (int i = 0; i < ct->n_nodes; i++) {
        const Node *nd = &ct->nodes[i];
        fprintf(f, "    {\"type\":\"%s\",\"x\":%d,\"y\":%d,\"ni\":%d,\"no\":%d}%s\n",
            nd->type_name, nd->x, nd->y, nd->n_inputs, nd->n_outputs,
            i < ct->n_nodes-1 ? "," : "");
    }
    fprintf(f, "  ],\n");
    fprintf(f, "  \"wires\": [\n");
    for (int i = 0; i < ct->n_wires; i++) {
        const Wire *w = &ct->wires[i];
        fprintf(f, "    {\"sn\":%d,\"sp\":%d,\"dn\":%d,\"dp\":%d}%s\n",
            w->src_node, w->src_pin, w->dst_node, w->dst_pin,
            i < ct->n_wires-1 ? "," : "");
    }
    fprintf(f, "  ]\n}\n");

    fclose(f);
    printf("[persist] Saved component %s\n", path);
    return 0;
}

/* ── Tiny JSON reader helpers ───────────────────────────────────── */

static const char *skip_ws(const char *p) {
    while (*p && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    return p;
}

static const char *read_str(const char *p, char *out, int max) {
    p = skip_ws(p);
    if (*p != '"') return p;
    p++;
    int i = 0;
    while (*p && *p != '"' && i < max-1) out[i++] = *p++;
    out[i] = '\0';
    if (*p == '"') p++;
    return p;
}

static const char *read_int(const char *p, int *out) {
    p = skip_ws(p);
    int sign = 1;
    if (*p == '-') { sign=-1; p++; }
    *out = 0;
    while (*p >= '0' && *p <= '9') { *out = *out*10 + (*p-'0'); p++; }
    *out *= sign;
    return p;
}

static const char *after_key(const char *p, const char *key) {
    int kl = (int)strlen(key);
    while (*p) {
        if (*p == '"') {
            p++;
            if (strncmp(p, key, kl) == 0 && p[kl] == '"') {
                p += kl+1;
                p = skip_ws(p);
                if (*p == ':') p++;
                return skip_ws(p);
            }
        }
        p++;
    }
    return p;
}

/* ── Component loader ───────────────────────────────────────────── */

int comp_load_file(App *a, const char *path) {
    if (a->n_comp_types >= MAX_COMP_TYPES) return -1;

    FILE *f = fopen(path, "r");
    if (!f) return -1;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(sz+1);
    if (!buf) { fclose(f); return -1; }
    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);

    CompType *ct = &a->comp_types[a->n_comp_types];
    memset(ct, 0, sizeof(*ct));
    ct->is_builtin = false;

    const char *p = buf;
    p = after_key(p, "name");        read_str(p, ct->name, MAX_NAME_LEN);
    p = buf;
    p = after_key(p, "num_inputs");  read_int(p, &ct->num_inputs);
    p = buf;
    p = after_key(p, "num_outputs"); read_int(p, &ct->num_outputs);

    /* Color */
    {
        const char *cp = buf;
        cp = after_key(cp, "color");
        cp = skip_ws(cp);
        if (*cp == '[') {
            int r=0,g=0,b=0; cp++;
            cp = read_int(cp,&r); cp=skip_ws(cp); if(*cp==',')cp++;
            cp = read_int(cp,&g); cp=skip_ws(cp); if(*cp==',')cp++;
            cp = read_int(cp,&b);
            ct->color.r=(uint8_t)r; ct->color.g=(uint8_t)g;
            ct->color.b=(uint8_t)b; ct->color.a=255;
        }
    }

    /* Nodes array */
    p = buf;
    const char *nodes_start = strstr(p, "\"nodes\"");
    if (nodes_start) {
        const char *arr = strchr(nodes_start, '[');
        if (arr) {
            arr++;
            while (*arr) {
                arr = skip_ws(arr);
                if (*arr == ']') break;
                if (*arr == '{') {
                    if (ct->n_nodes >= MAX_NODES) break;
                    Node *nd = &ct->nodes[ct->n_nodes++];
                    memset(nd, 0, sizeof(*nd));
                    nd->type_idx = -1;
                    const char *obj_end = strchr(arr, '}');
                    if (!obj_end) break;
                    int olen = (int)(obj_end - arr + 1);
                    char tmp[512]; if (olen >= 512) olen = 511;
                    strncpy(tmp, arr, olen); tmp[olen] = '\0';
                    const char *tp;
                    tp = tmp; tp = after_key(tp, "type"); read_str(tp, nd->type_name, MAX_NAME_LEN);
                    tp = tmp; tp = after_key(tp, "x");    read_int(tp, &nd->x);
                    tp = tmp; tp = after_key(tp, "y");    read_int(tp, &nd->y);
                    tp = tmp; tp = after_key(tp, "ni");   read_int(tp, &nd->n_inputs);
                    tp = tmp; tp = after_key(tp, "no");   read_int(tp, &nd->n_outputs);
                    nd->w = 80;
                    int mx = nd->n_inputs > nd->n_outputs ? nd->n_inputs : nd->n_outputs;
                    nd->h = 20 + 20*mx; if (nd->h < 50) nd->h = 50;
                    arr = obj_end + 1;
                } else { arr++; }
            }
        }
    }

    /* Wires array */
    p = buf;
    const char *wires_start = strstr(p, "\"wires\"");
    if (wires_start) {
        const char *arr = strchr(wires_start, '[');
        if (arr) {
            arr++;
            while (*arr) {
                arr = skip_ws(arr);
                if (*arr == ']') break;
                if (*arr == '{') {
                    if (ct->n_wires >= MAX_WIRES) break;
                    Wire *w = &ct->wires[ct->n_wires++];
                    memset(w, 0, sizeof(*w));
                    w->active = true;
                    const char *obj_end = strchr(arr, '}');
                    if (!obj_end) break;
                    int olen = (int)(obj_end - arr + 1);
                    char tmp[256]; if (olen >= 256) olen = 255;
                    strncpy(tmp, arr, olen); tmp[olen] = '\0';
                    const char *tp;
                    tp = tmp; tp = after_key(tp, "sn"); read_int(tp, &w->src_node);
                    tp = tmp; tp = after_key(tp, "sp"); read_int(tp, &w->src_pin);
                    tp = tmp; tp = after_key(tp, "dn"); read_int(tp, &w->dst_node);
                    tp = tmp; tp = after_key(tp, "dp"); read_int(tp, &w->dst_pin);
                    /* Backward compat: old format used -2 for panel endpoints */
                    if (w->src_node == -2) w->src_node = PIN_SRC;
                    if (w->dst_node == -2) w->dst_node = PIN_DST;
                    arr = obj_end + 1;
                } else { arr++; }
            }
        }
    }

    free(buf);
    printf("[persist] Loaded component '%s' (%d in, %d out)\n",
           ct->name, ct->num_inputs, ct->num_outputs);
    a->n_comp_types++;
    return 0;
}

int comp_load_all(App *a, const char *dir) {
    DIR *d = opendir(dir);
    if (!d) { printf("[persist] No components dir: %s\n", dir); return 0; }
    struct dirent *ent;
    int count = 0;
    while ((ent = readdir(d))) {
        int nl = (int)strlen(ent->d_name);
        if (nl < 6) continue;
        if (strcmp(ent->d_name + nl - 5, ".json") != 0) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, ent->d_name);
        if (comp_load_file(a, path) == 0) count++;
    }
    closedir(d);
    return count;
}

/* ── Flow save ──────────────────────────────────────────────────── */

int flow_save(App *a, const char *path) {
#ifdef _WIN32
    system("mkdir flows 2>NUL");
#else
    system("mkdir -p flows");
#endif
    FILE *f = fopen(path, "w");
    if (!f) return -1;

    Canvas *c = &a->canvas;
    fprintf(f, "{\n  \"cam_x\":%d,\"cam_y\":%d,\n", c->cam_x, c->cam_y);

    fprintf(f, "  \"inputs\":[\n");
    for (int i = 0; i < c->n_left; i++)
        fprintf(f, "    {\"name\":\"%s\",\"y\":%d,\"val\":%d}%s\n",
                c->left[i].name, c->left[i].y, c->left[i].value ? 1 : 0,
                i < c->n_left-1 ? "," : "");
    fprintf(f, "  ],\n");

    fprintf(f, "  \"outputs\":[\n");
    for (int i = 0; i < c->n_right; i++)
        fprintf(f, "    {\"name\":\"%s\",\"y\":%d}%s\n",
                c->right[i].name, c->right[i].y,
                i < c->n_right-1 ? "," : "");
    fprintf(f, "  ],\n");

    fprintf(f, "  \"nodes\":[\n");
    for (int i = 0; i < c->n_nodes; i++) {
        Node *n = &c->nodes[i];
        fprintf(f, "    {\"type\":\"%s\",\"x\":%d,\"y\":%d}%s\n",
                n->type_name, n->x, n->y,
                i < c->n_nodes-1 ? "," : "");
    }
    fprintf(f, "  ],\n");

    int act = 0;
    for (int i = 0; i < c->n_wires; i++) if (c->wires[i].active) act++;
    fprintf(f, "  \"wires\":[\n");
    int wr = 0;
    for (int i = 0; i < c->n_wires; i++) {
        Wire *w = &c->wires[i];
        if (!w->active) continue;
        wr++;
        fprintf(f, "    {\"sn\":%d,\"sp\":%d,\"dn\":%d,\"dp\":%d}%s\n",
                w->src_node, w->src_pin, w->dst_node, w->dst_pin,
                wr < act ? "," : "");
    }
    fprintf(f, "  ]\n}\n");
    fclose(f);
    strncpy(a->flow_path, path, FLOW_PATH_LEN-1);
    printf("[persist] Flow saved: %s\n", path);
    return 0;
}

/* ── Flow load ──────────────────────────────────────────────────── */

int flow_load(App *a, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc(sz+1);
    if (!buf) { fclose(f); return -1; }
    fread(buf, 1, sz, f); buf[sz] = '\0'; fclose(f);

    Canvas *c = &a->canvas;
    c->n_nodes = 0; c->n_wires = 0; c->n_left = 0; c->n_right = 0;
    c->wiring = false; c->drag_node = -1;

    { const char *p = buf; p = after_key(p, "cam_x"); read_int(p, &c->cam_x); }
    { const char *p = buf; p = after_key(p, "cam_y"); read_int(p, &c->cam_y); }

    /* inputs */
    const char *sec = strstr(buf, "\"inputs\"");
    if (sec) {
        const char *arr = strchr(sec, '[');
        while (arr && *++arr) {
            arr = skip_ws(arr);
            if (*arr == ']') break;
            if (*arr == '{') {
                const char *e = strchr(arr, '}'); if (!e) break;
                int ol = (int)(e-arr+1); char tmp[256]; if(ol>=256)ol=255;
                strncpy(tmp,arr,ol); tmp[ol]='\0';
                if (c->n_left >= MAX_PINS) { arr=e+1; continue; }
                Pin *pi = &c->left[c->n_left++];
                memset(pi, 0, sizeof(*pi));
                const char *tp;
                tp=tmp; tp=after_key(tp,"name"); read_str(tp, pi->name, MAX_NAME_LEN);
                tp=tmp; tp=after_key(tp,"y");    read_int(tp, &pi->y);
                int v=0; tp=tmp; tp=after_key(tp,"val"); read_int(tp,&v); pi->value=v!=0;
                arr=e+1;
            } else arr++;
        }
    }

    /* outputs */
    sec = strstr(buf, "\"outputs\"");
    if (sec) {
        const char *arr = strchr(sec, '[');
        while (arr && *++arr) {
            arr = skip_ws(arr);
            if (*arr == ']') break;
            if (*arr == '{') {
                const char *e = strchr(arr, '}'); if (!e) break;
                int ol = (int)(e-arr+1); char tmp[256]; if(ol>=256)ol=255;
                strncpy(tmp,arr,ol); tmp[ol]='\0';
                if (c->n_right >= MAX_PINS) { arr=e+1; continue; }
                Pin *pi = &c->right[c->n_right++];
                memset(pi, 0, sizeof(*pi));
                const char *tp;
                tp=tmp; tp=after_key(tp,"name"); read_str(tp, pi->name, MAX_NAME_LEN);
                tp=tmp; tp=after_key(tp,"y");    read_int(tp, &pi->y);
                arr=e+1;
            } else arr++;
        }
    }

    /* nodes */
    sec = strstr(buf, "\"nodes\"");
    if (sec) {
        const char *arr = strchr(sec, '[');
        while (arr && *++arr && c->n_nodes < MAX_NODES) {
            arr = skip_ws(arr);
            if (*arr == ']') break;
            if (*arr == '{') {
                const char *e = strchr(arr, '}'); if (!e) break;
                int ol = (int)(e-arr+1); char tmp[256]; if(ol>=256)ol=255;
                strncpy(tmp,arr,ol); tmp[ol]='\0';
                char type[MAX_NAME_LEN]=""; int nx=0,ny=0;
                const char *tp;
                tp=tmp; tp=after_key(tp,"type"); read_str(tp, type, MAX_NAME_LEN);
                tp=tmp; tp=after_key(tp,"x");    read_int(tp, &nx);
                tp=tmp; tp=after_key(tp,"y");    read_int(tp, &ny);
                int tidx=-1;
                for (int i=0; i<a->n_comp_types; i++)
                    if (strcmp(a->comp_types[i].name, type)==0) { tidx=i; break; }
                if (tidx >= 0) {
                    Node *n = &c->nodes[c->n_nodes++];
                    memset(n, 0, sizeof(*n));
                    CompType *ct = &a->comp_types[tidx];
                    n->type_idx  = tidx;
                    n->x = nx; n->y = ny;
                    strncpy(n->type_name, ct->name, MAX_NAME_LEN-1);
                    n->n_inputs  = ct->num_inputs;
                    n->n_outputs = ct->num_outputs;
                    n->color     = ct->color;
                    n->w = 80;
                    int mx2 = n->n_inputs > n->n_outputs ? n->n_inputs : n->n_outputs;
                    n->h = 20 + 20*mx2; if (n->h < 50) n->h = 50;
                }
                arr=e+1;
            } else arr++;
        }
    }

    /* wires */
    sec = strstr(buf, "\"wires\"");
    if (sec) {
        const char *arr = strchr(sec, '[');
        while (arr && *++arr && c->n_wires < MAX_WIRES) {
            arr = skip_ws(arr);
            if (*arr == ']') break;
            if (*arr == '{') {
                const char *e = strchr(arr, '}'); if (!e) break;
                int ol = (int)(e-arr+1); char tmp[256]; if(ol>=256)ol=255;
                strncpy(tmp,arr,ol); tmp[ol]='\0';
                Wire *w = &c->wires[c->n_wires++];
                memset(w, 0, sizeof(*w)); w->active = true;
                const char *tp;
                tp=tmp; tp=after_key(tp,"sn"); read_int(tp, &w->src_node);
                tp=tmp; tp=after_key(tp,"sp"); read_int(tp, &w->src_pin);
                tp=tmp; tp=after_key(tp,"dn"); read_int(tp, &w->dst_node);
                tp=tmp; tp=after_key(tp,"dp"); read_int(tp, &w->dst_pin);
                /* Backward compat: old format used -2 for panel endpoints */
                if (w->src_node == -2) w->src_node = PIN_SRC;
                if (w->dst_node == -2) w->dst_node = PIN_DST;
                arr=e+1;
            } else arr++;
        }
    }

    free(buf);
    strncpy(a->flow_path, path, FLOW_PATH_LEN-1);
    printf("[persist] Flow loaded: %s\n", path);
    return 0;
}

/* ── Flow scanner ───────────────────────────────────────────────── */

int flow_scan(const char *dir,
              char paths[][FLOW_PATH_LEN],
              char names[][64], int max) {
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *ent;
    int count = 0;
    while ((ent = readdir(d)) && count < max) {
        int nl = (int)strlen(ent->d_name);
        if (nl < 6) continue;
        if (strcmp(ent->d_name + nl - 5, ".json") != 0) continue;
        snprintf(paths[count], FLOW_PATH_LEN, "%s/%s", dir, ent->d_name);
        /* copy filename, then strip .json extension */
        int copy_len = nl < 63 ? nl : 63;
        memcpy(names[count], ent->d_name, copy_len);
        names[count][copy_len] = '\0';
        names[count][nl > 5 ? nl-5 : 0] = '\0';
        count++;
    }
    closedir(d);
    return count;
}

/* ── Build CompType from creator canvas ─────────────────────────── */

int creator_build_comptype(App *a, CompType *out) {
    CreatorState *cr = &a->creator;
    if (strlen(cr->name_buf) == 0) return -1;
    memset(out, 0, sizeof(*out));
    memcpy(out->name, cr->name_buf, MAX_NAME_LEN);
    out->name[MAX_NAME_LEN-1] = '\0';
    out->num_inputs  = cr->canvas.n_left;
    out->num_outputs = cr->canvas.n_right;
    out->is_builtin  = false;
    out->n_nodes     = cr->canvas.n_nodes;
    out->n_wires     = cr->canvas.n_wires;
    memcpy(out->nodes, cr->canvas.nodes, sizeof(Node) * cr->canvas.n_nodes);
    memcpy(out->wires, cr->canvas.wires, sizeof(Wire) * cr->canvas.n_wires);
    out->color = (cr->color.a > 0) ? cr->color : (SDL_Color){100, 100, 200, 255};
    return 0;
}
