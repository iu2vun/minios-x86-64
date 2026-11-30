#include "types.h"
#include "liveconfig.h"

#define STX 0x02
#define ETX 0x03
#define FRAME_MAX 2048

static lc_param_t params[LC_MAX_PARAMS];
static int nparams = 0;

static void (*passthrough)(char) = 0;
static void (*onupdate)(void) = 0;

/* deframer state */
static int in_frame = 0;
static char frame[FRAME_MAX];
static int flen = 0;

/* ---- tiny string helpers (freestanding) ---- */
static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void s_copy(char *d, const char *s, int max) {
    int i = 0; while (s[i] && i < max - 1) { d[i] = s[i]; i++; } d[i] = 0;
}
static int s_eq(const char *a, const char *b) {
    while (*a && *b) { if (*a++ != *b++) return 0; } return *a == *b;
}
static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* Extract the value for "key" from a flat JSON object [obj, obj+len).
   Walks key:value pairs, skipping each value fully so value contents are
   never mistaken for keys. Strings unquoted; arrays -> inner without quotes;
   numbers/bools raw. Returns 1 if found. */
static int json_get(const char *obj, int len, const char *key, char *out, int outsz) {
    int klen = s_len(key);
    int i = 0;
    while (i < len && obj[i] != '{') i++;
    if (i >= len) return 0;
    i++;
    while (i < len) {
        while (i < len && (is_ws(obj[i]) || obj[i] == ',')) i++;
        if (i >= len || obj[i] == '}') break;
        if (obj[i] != '"') { i++; continue; }
        int ks = ++i;
        while (i < len && obj[i] != '"') i++;
        int matched = ((i - ks) == klen);
        if (matched) for (int j = 0; j < klen; j++) if (obj[ks + j] != key[j]) { matched = 0; break; }
        if (i < len) i++;                          /* skip closing quote */
        while (i < len && is_ws(obj[i])) i++;
        if (i < len && obj[i] == ':') i++;
        while (i < len && is_ws(obj[i])) i++;

        int o = 0;
        if (i < len && obj[i] == '"') {            /* string value */
            i++;
            while (i < len && obj[i] != '"') { if (matched && o < outsz - 1) out[o++] = obj[i]; i++; }
            if (i < len) i++;
        } else if (i < len && (obj[i] == '[' || obj[i] == '{')) {  /* array/object */
            char open = obj[i], close = (open == '[') ? ']' : '}';
            int depth = 0, start = i;
            for (; i < len; i++) { char a = obj[i]; if (a == open) depth++;
                else if (a == close) { depth--; if (depth == 0) { i++; break; } } }
            if (matched)
                for (int j = start + 1; j < i - 1 && o < outsz - 1; j++) {
                    char a = obj[j]; if (a == '"' || a == ' ') continue; out[o++] = a; }
        } else {                                   /* number / bool / null */
            while (i < len && obj[i] != ',' && obj[i] != '}' && !is_ws(obj[i])) {
                if (matched && o < outsz - 1) out[o++] = obj[i];
                i++;
            }
        }
        if (matched) { out[o] = 0; return 1; }
    }
    return 0;
}

static void parse_param(const char *obj, int len, lc_param_t *pp) {
    char tmp[80];
    pp->name[0] = pp->label[0] = pp->type[0] = pp->value[0] = 0;
    pp->unit[0] = pp->options[0] = 0; pp->readonly = 0;

    if (json_get(obj, len, "name", tmp, sizeof tmp))    s_copy(pp->name, tmp, sizeof pp->name);
    if (json_get(obj, len, "label", tmp, sizeof tmp))   s_copy(pp->label, tmp, sizeof pp->label);
    else                                                s_copy(pp->label, pp->name, sizeof pp->label);
    if (json_get(obj, len, "type", tmp, sizeof tmp))    s_copy(pp->type, tmp, sizeof pp->type);
    if (json_get(obj, len, "value", tmp, sizeof tmp))   s_copy(pp->value, tmp, sizeof pp->value);
    if (json_get(obj, len, "unit", tmp, sizeof tmp))    s_copy(pp->unit, tmp, sizeof pp->unit);
    if (json_get(obj, len, "options", tmp, sizeof tmp)) s_copy(pp->options, tmp, sizeof pp->options);
    if (json_get(obj, len, "readonly", tmp, sizeof tmp) && s_eq(tmp, "true")) pp->readonly = 1;
    if (s_eq(pp->type, "readonly")) pp->readonly = 1;
}

static void apply_cfg(const char *json, int len) {
    nparams = 0;
    int i = 0;
    while (i < len && json[i] != '[') i++;         /* the params array */
    if (i >= len) return;
    i++;
    while (i < len && nparams < LC_MAX_PARAMS) {
        while (i < len && json[i] != '{' && json[i] != ']') i++;
        if (i >= len || json[i] == ']') break;
        int start = i, depth = 0;
        for (; i < len; i++) {
            if (json[i] == '{') depth++;
            else if (json[i] == '}') { depth--; if (depth == 0) { i++; break; } }
        }
        parse_param(json + start, i - start, &params[nparams]);
        if (params[nparams].name[0]) nparams++;
    }
}

static void apply_val(const char *json, int len) {
    char name[24], value[40];
    if (!json_get(json, len, "name", name, sizeof name)) return;
    if (!json_get(json, len, "value", value, sizeof value)) return;
    for (int i = 0; i < nparams; i++)
        if (s_eq(params[i].name, name)) { s_copy(params[i].value, value, sizeof params[i].value); break; }
}

static void process_frame(void) {
    if (flen < 3) return;
    const char *type = frame;
    const char *json = frame + 3;
    int jlen = flen - 3;
    if (type[0]=='C'&&type[1]=='F'&&type[2]=='G') apply_cfg(json, jlen);
    else if (type[0]=='V'&&type[1]=='A'&&type[2]=='L') apply_val(json, jlen);
    else return;
    if (onupdate) onupdate();
}

void lc_feed(u8 b) {
    if (b == STX) { in_frame = 1; flen = 0; return; }
    if (b == ETX) {
        if (in_frame) { in_frame = 0; frame[flen] = 0; process_frame(); }
        return;
    }
    if (in_frame) {
        if (flen < FRAME_MAX - 1) frame[flen++] = (char)b;
        return;
    }
    if (passthrough) passthrough((char)b);
}

void lc_reset(void) { nparams = 0; in_frame = 0; flen = 0; }
void lc_set_passthrough(void (*fn)(char)) { passthrough = fn; }
void lc_set_onupdate(void (*fn)(void)) { onupdate = fn; }
int  lc_count(void) { return nparams; }
lc_param_t *lc_get(int i) { return (i >= 0 && i < nparams) ? &params[i] : 0; }

void lc_build_set(int i, const char *newval, char *out, int outsz) {
    lc_param_t *p = lc_get(i);
    int o = 0;
    const char *pre = "SET ";
    for (int k = 0; pre[k] && o < outsz - 1; k++) out[o++] = pre[k];
    if (p) for (int k = 0; p->name[k] && o < outsz - 1; k++) out[o++] = p->name[k];
    if (o < outsz - 1) out[o++] = ' ';
    for (int k = 0; newval[k] && o < outsz - 1; k++) out[o++] = newval[k];
    if (o < outsz - 1) out[o++] = '\r';
    out[o] = 0;
}
