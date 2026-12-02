/*
 * Copyright 2026 BeatBax FM-1 Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "song_parse.h"
#include "bax_libc.h"
#include "bax_rt.h"
#include <stdarg.h>

/* Allocation failure while parsing: refuse (the song does not fit in memory)
 * rather than continue with a half-built model. */
#define PARSE_OOM()                                                                          \
    do {                                                                                     \
        bax_error_set(out_err, BAX_ERR_OUT_OF_MEMORY, line_start, col_start, "alloc",        \
                      "song exceeds device memory");                                         \
        bax_song_free(out_song);                                                             \
        return false;                                                                        \
    } while (0)

void bax_error_init(bax_error_t *err) {
    if (!err) return;
    err->code = BAX_OK;
    err->line = 0;
    err->column = 0;
    err->construct[0] = '\0';
    err->message[0] = '\0';
}

void bax_error_set(bax_error_t *err, bax_error_code_t code, int line, int col,
                  const char *construct, const char *fmt, ...) {
    if (!err) return;
    err->code = code;
    err->line = line;
    err->column = col;
    if (construct) {
        strncpy(err->construct, construct, sizeof(err->construct) - 1);
        err->construct[sizeof(err->construct) - 1] = '\0';
    } else {
        err->construct[0] = '\0';
    }
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        bax_vsnprintf(err->message, sizeof(err->message), fmt, args);
        va_end(args);
    } else {
        err->message[0] = '\0';
    }
}

typedef struct {
    const char *src;
    size_t len;
    size_t pos;
    int line;
    int col;
} parser_ctx_t;

static char peek_char(parser_ctx_t *ctx) {
    if (ctx->pos >= ctx->len) return '\0';
    return ctx->src[ctx->pos];
}

static char next_char(parser_ctx_t *ctx) {
    if (ctx->pos >= ctx->len) return '\0';
    char c = ctx->src[ctx->pos++];
    if (c == '\n') {
        ctx->line++;
        ctx->col = 1;
    } else {
        ctx->col++;
    }
    return c;
}

static void skip_whitespace_inline(parser_ctx_t *ctx) {
    while (ctx->pos < ctx->len) {
        char c = peek_char(ctx);
        if (c == ' ' || c == '\t' || c == '\r') {
            next_char(ctx);
        } else {
            break;
        }
    }
}

static void skip_comment(parser_ctx_t *ctx) {
    if (peek_char(ctx) == '#') {
        while (ctx->pos < ctx->len && peek_char(ctx) != '\n') {
            next_char(ctx);
        }
    }
}

static void skip_whitespace_and_comments(parser_ctx_t *ctx) {
    while (ctx->pos < ctx->len) {
        char c = peek_char(ctx);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            next_char(ctx);
        } else if (c == '#') {
            skip_comment(ctx);
        } else {
            break;
        }
    }
}

static bool read_ident(parser_ctx_t *ctx, char *buf, size_t buf_size) {
    skip_whitespace_inline(ctx);
    size_t idx = 0;
    while (ctx->pos < ctx->len) {
        char c = peek_char(ctx);
        if (isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.' || c == ':') {
            if (idx + 1 < buf_size) {
                buf[idx++] = c;
            }
            next_char(ctx);
        } else {
            break;
        }
    }
    buf[idx] = '\0';
    return idx > 0;
}

/* Read a raw whitespace/comma/newline/# delimited token. Unlike read_ident this
 * keeps '=', '+', '(' and ')' so forms like "lock=root+fifth" and ":inst(x)"
 * survive intact. */
static bool read_raw_token(parser_ctx_t *ctx, char *buf, size_t buf_size) {
    size_t idx = 0;
    while (ctx->pos < ctx->len) {
        char c = peek_char(ctx);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',' || c == '#') break;
        if (idx + 1 < buf_size) {
            buf[idx++] = c;
        }
        next_char(ctx);
    }
    buf[idx] = '\0';
    return idx > 0;
}

/* Capture the rest of the current line as a whitespace-normalized string (no
 * trailing comment, no surrounding whitespace). Does not advance ctx. Used to
 * preserve pattern RHS (group repeats, token repeats) verbatim. */
static char *capture_rhs(parser_ctx_t *ctx) {
    size_t start = ctx->pos;
    size_t end = ctx->pos;
    while (end < ctx->len && ctx->src[end] != '\n' && ctx->src[end] != '#') end++;
    while (end > start && (ctx->src[end - 1] == ' ' || ctx->src[end - 1] == '\t' || ctx->src[end - 1] == '\r')) end--;

    char *out = (char *)bax_malloc(end - start + 1);
    if (!out) return NULL;
    size_t o = 0;
    bool in_ws = false;
    for (size_t i = start; i < end; i++) {
        char c = ctx->src[i];
        if (c == ' ' || c == '\t' || c == '\r') {
            if (o > 0) in_ws = true;
        } else {
            if (in_ws && o > 0) out[o++] = ' ';
            in_ws = false;
            out[o++] = c;
        }
    }
    out[o] = '\0';
    return out;
}

/* Returns false only on allocation failure. */
static bool section_add_part(bax_section_t *sec, const char *role, const char *pattern) {
    if (sec->part_count >= BAX_MAX_CHANNELS) return true;
    bax_section_part_t *part = &sec->parts[sec->part_count++];
    strncpy(part->part_name, role, sizeof(part->part_name) - 1);
    part->patterns = (char **)bax_malloc(sizeof(char *));
    if (!part->patterns) return false;
    part->patterns[0] = bax_strdup(pattern);
    part->pattern_count = 1;
    part->pattern_capacity = 1;
    return part->patterns[0] != NULL;
}

static bool read_string_literal(parser_ctx_t *ctx, char *buf, size_t buf_size) {
    skip_whitespace_inline(ctx);
    if (ctx->pos + 2 < ctx->len &&
        ctx->src[ctx->pos] == '"' &&
        ctx->src[ctx->pos + 1] == '"' &&
        ctx->src[ctx->pos + 2] == '"') {
        /* Triple-quoted string */
        next_char(ctx);
        next_char(ctx);
        next_char(ctx);
        size_t idx = 0;
        while (ctx->pos + 2 < ctx->len) {
            if (ctx->src[ctx->pos] == '"' &&
                ctx->src[ctx->pos + 1] == '"' &&
                ctx->src[ctx->pos + 2] == '"') {
                next_char(ctx);
                next_char(ctx);
                next_char(ctx);
                buf[idx] = '\0';
                return true;
            }
            char c = next_char(ctx);
            if (idx + 1 < buf_size) {
                buf[idx++] = c;
            }
        }
        buf[idx] = '\0';
        return false;
    } else if (peek_char(ctx) == '"') {
        next_char(ctx);
        size_t idx = 0;
        while (ctx->pos < ctx->len) {
            char c = next_char(ctx);
            if (c == '"') {
                buf[idx] = '\0';
                return true;
            }
            if (c == '\\' && ctx->pos < ctx->len) {
                char esc = next_char(ctx);
                if (esc == 'n') c = '\n';
                else if (esc == 't') c = '\t';
                else if (esc == 'r') c = '\r';
                else c = esc;
            }
            if (idx + 1 < buf_size) {
                buf[idx++] = c;
            }
        }
        buf[idx] = '\0';
        return false;
    }
    return false;
}

typedef enum {
    ARR_OK = 0,
    ARR_NOT_ARRAY = 1,   /* input is not a [..] array (or no wave samples) */
    ARR_OVERFLOW = 2     /* more elements than the fixed model capacity */
} array_result_t;

static array_result_t parse_macro_array(const char *str, bax_macro_env_t *macro) {
    macro->count = 0;
    macro->loop_point = -1;
    const char *p = strchr(str, '[');
    if (!p) return ARR_NOT_ARRAY;
    p++;
    size_t total = 0;
    while (*p && *p != ']') {
        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        if (*p == ']') break;
        if (*p == '|') {
            p++;
            macro->loop_point = (int)strtol(p, (char **)&p, 10);
            continue;
        }
        char *end;
        long val = strtol(p, &end, 10);
        if (end == p) break;
        if (macro->count < BAX_MAX_MACRO_LEN) {
            macro->values[macro->count++] = (int8_t)val;
        }
        total++;
        p = end;
    }
    if (total > BAX_MAX_MACRO_LEN) return ARR_OVERFLOW;
    return ARR_OK;
}

static array_result_t parse_wave_array(const char *str, bax_gb_wave_t *wave) {
    wave->count = 0;
    const char *p = str;
    while (*p == '"' || *p == '\'' || *p == ' ' || *p == '\t') p++;

    /* hUGETracker hex form: one hex digit per nibble, e.g. "0478ABBB…" (unquoted or quoted). */
    if (*p != '[') {
        size_t total = 0;
        while (*p && *p != '"' && *p != '\'') {
            char c = *p;
            int v = -1;
            if (c >= '0' && c <= '9') v = c - '0';
            else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
            if (v >= 0) {
                if (wave->count < BAX_MAX_WAVE_SAMPLES) {
                    wave->samples[wave->count++] = (uint8_t)v;
                }
                total++;
            }
            p++;
        }
        if (total > BAX_MAX_WAVE_SAMPLES) return ARR_OVERFLOW;
        return (wave->count > 0) ? ARR_OK : ARR_NOT_ARRAY;
    }

    p++;
    size_t total = 0;
    while (*p && *p != ']') {
        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        if (*p == ']') break;
        char *end;
        long val = strtol(p, &end, 10);
        if (end == p) break;
        if (wave->count < BAX_MAX_WAVE_SAMPLES) {
            wave->samples[wave->count++] = (uint8_t)val;
        }
        total++;
        p = end;
    }
    if (total > BAX_MAX_WAVE_SAMPLES) return ARR_OVERFLOW;
    return ARR_OK;
}

static void parse_json_object(const char *str, const char *key, char *out_val, size_t out_size) {
    out_val[0] = '\0';
    char search[64];
    bax_snprintf(search, sizeof(search), "\"%s\"", key);
    const char *p = strstr(str, search);
    if (!p) return;
    p += strlen(search);
    while (*p == ' ' || *p == ':') p++;
    if (*p == '"') {
        p++;
        size_t idx = 0;
        while (*p && *p != '"' && idx + 1 < out_size) {
            out_val[idx++] = *p++;
        }
        out_val[idx] = '\0';
    } else {
        size_t idx = 0;
        while (*p && *p != ',' && *p != '}' && *p != ' ' && idx + 1 < out_size) {
            out_val[idx++] = *p++;
        }
        out_val[idx] = '\0';
    }
}

static void parse_env_compact(const char *str, bax_instrument_t *inst) {
    inst->env.level = (uint8_t)atoi(str);
    const char *c1 = strchr(str, ',');
    if (!c1) return;
    c1++;
    if (strncmp(c1, "up", 2) == 0) inst->env.direction = BAX_ENV_DIR_UP;
    else if (strncmp(c1, "flat", 4) == 0) inst->env.direction = BAX_ENV_DIR_FLAT;
    else inst->env.direction = BAX_ENV_DIR_DOWN;
    const char *c2 = strchr(c1, ',');
    if (c2) {
        inst->env.period = (uint8_t)atoi(c2 + 1);
    } else {
        /* BeatBax defaults a missing period to 1 (flat forces 0). */
        inst->env.period = (inst->env.direction == BAX_ENV_DIR_FLAT) ? 0 : 1;
    }
}

static void parse_sweep_compact(const char *str, bax_instrument_t *inst) {
    inst->sweep.time = (uint8_t)atoi(str);
    const char *c1 = strchr(str, ',');
    if (!c1) return;
    c1++;
    inst->sweep.direction = (strncmp(c1, "down", 4) == 0) ? BAX_SWEEP_DIR_DOWN : BAX_SWEEP_DIR_UP;
    const char *c2 = strchr(c1, ',');
    if (c2) inst->sweep.shift = (uint8_t)atoi(c2 + 1);
}

typedef enum {
    OPT_OK = 0,
    OPT_UNSUPPORTED = 1,
    OPT_OVERFLOW = 2
} opt_result_t;

static opt_result_t parse_instrument_option(bax_instrument_t *inst, const char *opt) {
    if (strncmp(opt, "type=", 5) == 0) {
        const char *val = opt + 5;
        if (strcmp(val, "pulse1") == 0) inst->type = BAX_VOICE_PULSE1;
        else if (strcmp(val, "pulse2") == 0) inst->type = BAX_VOICE_PULSE2;
        else if (strcmp(val, "wave") == 0) inst->type = BAX_VOICE_WAVE;
        else if (strcmp(val, "noise") == 0) inst->type = BAX_VOICE_NOISE;
        else return OPT_UNSUPPORTED;
    } else if (strncmp(opt, "duty=", 5) == 0) {
        /* Percent, stored x1000 and rounded half up at the fourth decimal. */
        inst->duty_x1000 = (int32_t)bax_decimal_scaled(opt + 5, 1000, true);
    } else if (strncmp(opt, "env=", 4) == 0) {
        const char *val = opt + 4;
        inst->env.present = true;
        if (*val == '{') {
            inst->has_env_object_syntax = true;
            char buf[32];
            parse_json_object(val, "level", buf, sizeof(buf));
            inst->env.level = (uint8_t)atoi(buf);
            parse_json_object(val, "direction", buf, sizeof(buf));
            if (strcmp(buf, "up") == 0) inst->env.direction = BAX_ENV_DIR_UP;
            else if (strcmp(buf, "flat") == 0) inst->env.direction = BAX_ENV_DIR_FLAT;
            else inst->env.direction = BAX_ENV_DIR_DOWN;
            parse_json_object(val, "period", buf, sizeof(buf));
            inst->env.period = (uint8_t)atoi(buf);
        } else {
            if (strncmp(val, "gb:", 3) == 0) val += 3;
            parse_env_compact(val, inst);
        }
    } else if (strncmp(opt, "sweep=", 6) == 0) {
        const char *val = opt + 6;
        inst->sweep.present = true;
        if (*val == '{') {
            inst->has_sweep_object_syntax = true;
            char buf[32];
            parse_json_object(val, "time", buf, sizeof(buf));
            inst->sweep.time = (uint8_t)atoi(buf);
            parse_json_object(val, "direction", buf, sizeof(buf));
            inst->sweep.direction = (strcmp(buf, "down") == 0) ? BAX_SWEEP_DIR_DOWN : BAX_SWEEP_DIR_UP;
            parse_json_object(val, "shift", buf, sizeof(buf));
            inst->sweep.shift = (uint8_t)atoi(buf);
        } else {
            parse_sweep_compact(val, inst);
        }
    } else if (strncmp(opt, "volume=", 7) == 0) {
        inst->wave_volume = (uint8_t)atoi(opt + 7);
    } else if (strncmp(opt, "wave=", 5) == 0) {
        if (parse_wave_array(opt + 5, &inst->wave) == ARR_OVERFLOW) return OPT_OVERFLOW;
    } else if (strncmp(opt, "gb:width=", 9) == 0) {
        inst->noise_width = (uint8_t)atoi(opt + 9);
    } else if (strncmp(opt, "width=", 6) == 0) {
        inst->noise_width = (uint8_t)atoi(opt + 6);
    } else if (strncmp(opt, "uge_note=", 9) == 0) {
        strncpy(inst->uge_note, opt + 9, sizeof(inst->uge_note) - 1);
    } else if (strncmp(opt, "note=", 5) == 0) {
        strncpy(inst->note, opt + 5, sizeof(inst->note) - 1);
    } else if (strncmp(opt, "length=", 7) == 0) {
        inst->length = atoi(opt + 7);
    } else if (strncmp(opt, "vol=", 4) == 0) {
        inst->vol = atoi(opt + 4);
    } else if (strncmp(opt, "gm=", 3) == 0) {
        inst->gm = atoi(opt + 3);
    } else if (strncmp(opt, "subpat=", 7) == 0) {
        strncpy(inst->subpat, opt + 7, sizeof(inst->subpat) - 1);
    } else if (strncmp(opt, "vol_env=", 8) == 0) {
        if (parse_macro_array(opt + 8, &inst->vol_env) == ARR_OVERFLOW) return OPT_OVERFLOW;
    } else if (strncmp(opt, "pitch_env=", 10) == 0) {
        if (parse_macro_array(opt + 10, &inst->pitch_env) == ARR_OVERFLOW) return OPT_OVERFLOW;
    } else if (strncmp(opt, "duty_env=", 9) == 0) {
        if (parse_macro_array(opt + 9, &inst->duty_env) == ARR_OVERFLOW) return OPT_OVERFLOW;
    } else if (strncmp(opt, "arp_env=", 8) == 0) {
        if (parse_macro_array(opt + 8, &inst->arp_env) == ARR_OVERFLOW) return OPT_OVERFLOW;
    } else if (strncmp(opt, "gb:pan=", 7) == 0) {
        strncpy(inst->pan, opt + 7, sizeof(inst->pan) - 1);
        inst->pan_gb = true;
    } else if (strncmp(opt, "pan=", 4) == 0) {
        strncpy(inst->pan, opt + 4, sizeof(inst->pan) - 1);
        inst->pan_gb = false;
    } else {
        /* Unsupported option — do not silently drop it. */
        return OPT_UNSUPPORTED;
    }
    return OPT_OK;
}

static bool parse_pattern_token(const char *tok, bax_pat_token_t *ptok) {
    memset(ptok, 0, sizeof(bax_pat_token_t));
    ptok->duration = 1;
    ptok->semitone = -1;
    ptok->octave = -1;

    if (strcmp(tok, ".") == 0) {
        ptok->kind = BAX_TOKEN_REST;
        strncpy(ptok->text, ".", sizeof(ptok->text) - 1);
        return true;
    }
    if (strcmp(tok, "-") == 0) {
        ptok->kind = BAX_TOKEN_HOLD;
        strncpy(ptok->text, "-", sizeof(ptok->text) - 1);
        return true;
    }
    if (strncmp(tok, "vol:", 4) == 0) {
        ptok->kind = BAX_TOKEN_INLINE_VOL;
        ptok->vol_level = atoi(tok + 4);
        strncpy(ptok->text, tok, sizeof(ptok->text) - 1);
        return true;
    }
    if (strncmp(tok, "inst(", 5) == 0) {
        ptok->kind = BAX_TOKEN_INLINE_INST;
        strncpy(ptok->text, tok, sizeof(ptok->text) - 1);
        return true;
    }

    /* Check for note or token with modifiers: NOTE<effect>:dur or NOTE:dur */
    char base[BAX_MAX_NAME_LEN];
    base[0] = '\0';
    const char *p = tok;
    size_t bi = 0;
    while (*p && *p != '<' && *p != ':') {
        if (bi + 1 < sizeof(base)) base[bi++] = *p;
        p++;
    }
    base[bi] = '\0';

    if (*p == '<') {
        p++;
        size_t ei = 0;
        while (*p && *p != '>') {
            if (ei + 1 < sizeof(ptok->effect_name)) ptok->effect_name[ei++] = *p;
            p++;
        }
        ptok->effect_name[ei] = '\0';
        if (*p == '>') p++;
    }

    if (*p == ':') {
        p++;
        ptok->duration = atoi(p);
    }

    strncpy(ptok->text, base, sizeof(ptok->text) - 1);

    /* Determine if base is a musical note (e.g. C3, D#4, Eb5, etc.) */
    char note_letter = (char)toupper((unsigned char)base[0]);
    if (note_letter >= 'A' && note_letter <= 'G') {
        /* Calculate semitone and octave if present */
        int semi = 0;
        switch (note_letter) {
            case 'C': semi = 0; break;
            case 'D': semi = 2; break;
            case 'E': semi = 4; break;
            case 'F': semi = 5; break;
            case 'G': semi = 7; break;
            case 'A': semi = 9; break;
            case 'B': semi = 11; break;
        }
        const char *np = base + 1;
        if (*np == '#') { semi++; np++; }
        else if (*np == 'b') { semi--; np++; }
        else if (*np == '-') { np++; }

        if (isdigit((unsigned char)*np)) {
            ptok->kind = BAX_TOKEN_NOTE;
            int octave = *np - '0';
            /* Accidentals that cross the octave boundary (B# -> next C, Cb ->
             * previous B) adjust the octave rather than wrapping the semitone
             * back into 0..11. */
            if (semi >= 12) { semi -= 12; octave++; }
            else if (semi < 0) { semi += 12; octave--; }
            ptok->octave = octave;
            ptok->semitone = semi;
        } else {
            /* A-G prefix but no octave digit -> named instrument hit (e.g. "closed_hat"). */
            ptok->kind = BAX_TOKEN_INLINE_INST;
        }
    } else {
        ptok->kind = BAX_TOKEN_INLINE_INST;
    }

    return true;
}

static bool parse_seq_item(const char *tok, bax_seq_item_t *item) {
    memset(item, 0, sizeof(bax_seq_item_t));
    item->vol_override = -1;
    strncpy(item->raw, tok, sizeof(item->raw) - 1);

    char base[BAX_MAX_NAME_LEN];
    base[0] = '\0';
    const char *p = tok;
    size_t bi = 0;
    while (*p && *p != ':') {
        if (bi + 1 < sizeof(base)) base[bi++] = *p;
        p++;
    }
    base[bi] = '\0';
    strncpy(item->pattern_name, base, sizeof(item->pattern_name) - 1);

    while (*p == ':') {
        p++;
        if (strncmp(p, "inst(", 5) == 0) {
            p += 5;
            size_t ii = 0;
            while (*p && *p != ')') {
                if (ii + 1 < sizeof(item->inst_override)) item->inst_override[ii++] = *p;
                p++;
            }
            item->inst_override[ii] = '\0';
            if (*p == ')') p++;
        } else if (strncmp(p, "oct(", 4) == 0) {
            p += 4;
            item->oct_offset = atoi(p);
            while (*p && *p != ')') p++;
            if (*p == ')') p++;
        } else if (strncmp(p, "vol(", 4) == 0) {
            p += 4;
            item->vol_override = atoi(p);
            while (*p && *p != ')') p++;
            if (*p == ')') p++;
        } else {
            /* Named effect: `pattern:effect` applies the named effect as a per-note
             * fallback. Capture the identifier (before any `:…` or `*N`). */
            size_t ei = 0;
            while (*p && *p != ':' && *p != '*' && ei + 1 < sizeof(item->effect)) {
                item->effect[ei++] = *p;
                p++;
            }
            item->effect[ei] = '\0';
            while (*p && *p != ':') p++; /* skip any trailing repetition `*N` */
        }
    }
    return true;
}

/* Parse an effect expression ("vib:…", "arp:…", "port:…", "bend:…", or other)
 * into `eff` (type + params). Returns the resolved type. */
static bax_effect_type_t parse_effect_expr(const char *expr, bax_effect_t *eff) {
    bax_effect_type_t etype = BAX_EFFECT_OTHER;
    if (strncmp(expr, "vib:", 4) == 0) etype = BAX_EFFECT_VIBRATO;
    else if (strncmp(expr, "arp:", 4) == 0) etype = BAX_EFFECT_ARPEGGIO;
    else if (strncmp(expr, "port:", 5) == 0) etype = BAX_EFFECT_PORTAMENTO;
    else if (strncmp(expr, "bend:", 5) == 0) etype = BAX_EFFECT_BEND;

    eff->type = etype;
    if (etype == BAX_EFFECT_VIBRATO) {
        const char *p = expr + 4;
        eff->params.vib.speed = atoi(p);
        const char *c1 = strchr(p, ',');
        if (c1) {
            eff->params.vib.depth = atoi(c1 + 1);
            const char *c2 = strchr(c1 + 1, ',');
            if (c2) {
                /* waveform is the token between the 2nd and 3rd comma. */
                const char *c3 = strchr(c2 + 1, ',');
                size_t wlen = c3 ? (size_t)(c3 - (c2 + 1)) : strlen(c2 + 1);
                if (wlen >= sizeof(eff->params.vib.waveform)) wlen = sizeof(eff->params.vib.waveform) - 1;
                memcpy(eff->params.vib.waveform, c2 + 1, wlen);
                eff->params.vib.waveform[wlen] = '\0';
                if (c3) {
                    eff->params.vib.duration_rows = atoi(c3 + 1);
                    const char *c4 = strchr(c3 + 1, ',');
                    if (c4) {
                        eff->params.vib.delay_rows = atoi(c4 + 1);
                    }
                }
            }
        }
    } else if (etype == BAX_EFFECT_ARPEGGIO) {
        const char *p = expr + 4;
        eff->params.arp.semi1 = atoi(p);
        const char *c1 = strchr(p, ',');
        if (c1) {
            eff->params.arp.semi2 = atoi(c1 + 1);
            const char *c2 = strchr(c1 + 1, ',');
            if (c2) {
                eff->params.arp.semi3 = atoi(c2 + 1);
            }
        }
    } else if (etype == BAX_EFFECT_PORTAMENTO) {
        eff->params.port.speed = atoi(expr + 5);
    }
    return etype;
}

/* True when a `<…>` effect reference is a raw inline expression (not a named
 * effect). Named effects are plain identifiers; inline expressions carry a
 * `vib:`/`arp:`/`port:`/`bend:` prefix. */
static bool is_inline_effect_expr(const char *name) {
    return strncmp(name, "vib:", 4) == 0 || strncmp(name, "arp:", 4) == 0 ||
           strncmp(name, "port:", 5) == 0 || strncmp(name, "bend:", 5) == 0;
}

/* Find-or-register an inline effect expression (dedup by name). */
static bax_effect_t *register_inline_effect(bax_song_t *song, const char *expr) {
    bax_effect_t *existing = (bax_effect_t *)bax_song_find_effect(song, expr);
    if (existing) {
        return existing;
    }
    bax_effect_t *eff = bax_song_add_effect(song, expr, BAX_EFFECT_OTHER);
    if (!eff) {
        return NULL;
    }
    strncpy(eff->raw_expr, expr, sizeof(eff->raw_expr) - 1);
    eff->is_inline = true;
    parse_effect_expr(expr, eff);
    return eff;
}

/* Auto-register inline `<vib:…>` / `<bend:…>` / `<arp:…>` / `<port:…>` note
 * effects so `bax_song_find_effect` resolves them exactly like named effects. */
static void register_inline_effects(bax_song_t *song) {
    for (size_t pi = 0; pi < song->pattern_count; pi++) {
        const bax_pattern_t *pat = &song->patterns[pi];
        for (size_t ti = 0; ti < pat->token_count; ti++) {
            const char *ename = pat->tokens[ti].effect_name;
            if (ename[0] != '\0' && is_inline_effect_expr(ename)) {
                register_inline_effect(song, ename);
            }
        }
    }
}

static bool is_top_level_directive(const char *word) {
    static const char *const directives[] = {
        "song", "chip", "bpm", "stepsPerBar", "scale", "import",
        "inst", "effect", "subpat", "pat", "seq", "section", "form",
        "channel", "play"
    };
    for (size_t i = 0; i < sizeof(directives) / sizeof(directives[0]); i++) {
        if (strcmp(word, directives[i]) == 0) return true;
    }
    return false;
}

bool bax_song_parse(const char *text, size_t len, bax_song_t *out_song, bax_error_t *out_err) {
    if (!text || len == 0) {
        bax_error_set(out_err, BAX_ERR_EMPTY_FILE, 1, 1, "song", "empty song file");
        return false;
    }

    parser_ctx_t ctx = { text, len, 0, 1, 1 };
    bax_song_init(out_song);
    bax_error_init(out_err);

    bool has_any_content = false;

    while (ctx.pos < ctx.len) {
        skip_whitespace_and_comments(&ctx);
        if (ctx.pos >= ctx.len) break;

        has_any_content = true;
        int line_start = ctx.line;
        int col_start = ctx.col;

        char keyword[BAX_MAX_NAME_LEN];
        if (!read_ident(&ctx, keyword, sizeof(keyword))) {
            bax_error_set(out_err, BAX_ERR_SYNTAX, ctx.line, ctx.col, "token", "unexpected character");
            bax_song_free(out_song);
            return false;
        }

        if (strcmp(keyword, "song") == 0) {
            char subkey[BAX_MAX_NAME_LEN];
            if (!read_ident(&ctx, subkey, sizeof(subkey))) {
                bax_error_set(out_err, BAX_ERR_SYNTAX, ctx.line, ctx.col, "song", "missing song metadata key");
                bax_song_free(out_song);
                return false;
            }
            char str_val[BAX_MAX_DESC_LEN];
            if (!read_string_literal(&ctx, str_val, sizeof(str_val))) {
                bax_error_set(out_err, BAX_ERR_SYNTAX, ctx.line, ctx.col, subkey, "missing or malformed string literal");
                bax_song_free(out_song);
                return false;
            }
            if (strcmp(subkey, "name") == 0) {
                strncpy(out_song->name, str_val, sizeof(out_song->name) - 1);
            } else if (strcmp(subkey, "artist") == 0) {
                strncpy(out_song->artist, str_val, sizeof(out_song->artist) - 1);
            } else if (strcmp(subkey, "description") == 0) {
                strncpy(out_song->description, str_val, sizeof(out_song->description) - 1);
            } else if (strcmp(subkey, "tags") == 0) {
                strncpy(out_song->tags, str_val, sizeof(out_song->tags) - 1);
            } else {
                bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                              "song", "unsupported song metadata key: %s", subkey);
                bax_song_free(out_song);
                return false;
            }
        } else if (strcmp(keyword, "chip") == 0) {
            char chip_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, chip_name, sizeof(chip_name));
            strncpy(out_song->chip_raw, chip_name, sizeof(out_song->chip_raw) - 1);

            if (strcmp(chip_name, "gameboy") == 0 ||
                strcmp(chip_name, "gb") == 0 ||
                strcmp(chip_name, "dmg") == 0) {
                out_song->chip = BAX_CHIP_GAMEBOY;
            } else {
                bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CHIP, line_start, col_start,
                              "chip", "unsupported chip: %s", chip_name);
                bax_song_free(out_song);
                return false;
            }
        } else if (strcmp(keyword, "bpm") == 0) {
            char bpm_str[32];
            read_ident(&ctx, bpm_str, sizeof(bpm_str));
            out_song->bpm = atoi(bpm_str);
        } else if (strcmp(keyword, "stepsPerBar") == 0) {
            char spb_str[32];
            read_ident(&ctx, spb_str, sizeof(spb_str));
            out_song->steps_per_bar = atoi(spb_str);
        } else if (strcmp(keyword, "scale") == 0) {
            read_ident(&ctx, out_song->scale_root, sizeof(out_song->scale_root));
            read_ident(&ctx, out_song->scale_mode, sizeof(out_song->scale_mode));
            skip_whitespace_inline(&ctx);
            if (ctx.pos < ctx.len && peek_char(&ctx) != '\n' && peek_char(&ctx) != '#') {
                char warn_token[16];
                read_ident(&ctx, warn_token, sizeof(warn_token));
                if (strcmp(warn_token, "warn") == 0) {
                    out_song->scale_warn = true;
                }
            }
        } else if (strcmp(keyword, "import") == 0) {
            char import_path[BAX_MAX_STR_LEN];
            read_string_literal(&ctx, import_path, sizeof(import_path));
            bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                          "import", "unsupported directive: import (device songs must be self-contained)");
            bax_song_free(out_song);
            return false;
        } else if (strcmp(keyword, "inst") == 0) {
            char inst_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, inst_name, sizeof(inst_name));
            bax_instrument_t *inst = bax_song_add_instrument(out_song, inst_name, BAX_VOICE_UNKNOWN);
            if (!inst) PARSE_OOM();

            /* Parse key=val options on the line (or continuation lines) */
            while (ctx.pos < ctx.len) {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0') {
                    next_char(&ctx);
                    skip_whitespace_inline(&ctx);
                    /* If next line starts with '#' or is not an option continuation, break */
                    if (peek_char(&ctx) == '#' || isalpha((unsigned char)peek_char(&ctx))) {
                        /* Check if next token is a keyword */
                        size_t save_pos = ctx.pos;
                        int save_line = ctx.line;
                        int save_col = ctx.col;
                        char next_word[32];
                        read_ident(&ctx, next_word, sizeof(next_word));
                        ctx.pos = save_pos;
                        ctx.line = save_line;
                        ctx.col = save_col;
                        if (is_top_level_directive(next_word)) {
                            break;
                        }
                    } else {
                        break;
                    }
                }
                if (peek_char(&ctx) == '#') {
                    skip_comment(&ctx);
                    continue;
                }

                /* Read key=value token */
                char opt_buf[BAX_MAX_STR_LEN];
                size_t oi = 0;
                bool in_quote = false;
                bool in_bracket = false;
                bool in_brace = false;

                while (ctx.pos < ctx.len) {
                    char c = peek_char(&ctx);
                    if (c == '"') in_quote = !in_quote;
                    else if (!in_quote) {
                        if (c == '[') in_bracket = true;
                        else if (c == ']') in_bracket = false;
                        else if (c == '{') in_brace = true;
                        else if (c == '}') in_brace = false;
                        else if ((c == ' ' || c == '\t' || c == '\r' || c == '\n') && !in_bracket && !in_brace) {
                            break;
                        }
                    }
                    if (oi + 1 < sizeof(opt_buf)) {
                        opt_buf[oi++] = c;
                    }
                    next_char(&ctx);
                }
                opt_buf[oi] = '\0';
                if (oi > 0) {
                    opt_result_t opt_res = parse_instrument_option(inst, opt_buf);
                    if (opt_res != OPT_OK) {
                        char opt_key[64];
                        const char *eq = strchr(opt_buf, '=');
                        size_t klen = eq ? (size_t)(eq - opt_buf) : strlen(opt_buf);
                        if (klen >= sizeof(opt_key)) klen = sizeof(opt_key) - 1;
                        memcpy(opt_key, opt_buf, klen);
                        opt_key[klen] = '\0';
                        if (opt_res == OPT_OVERFLOW) {
                            bax_error_set(out_err, BAX_ERR_CAPACITY, line_start, col_start,
                                          "inst", "instrument option '%s' exceeds capacity", opt_key);
                        } else {
                            bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                                          "inst", "unsupported instrument option: %s", opt_key);
                        }
                        bax_song_free(out_song);
                        return false;
                    }
                }
            }
        } else if (strcmp(keyword, "effect") == 0) {
            char eff_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, eff_name, sizeof(eff_name));
            skip_whitespace_inline(&ctx);
            if (peek_char(&ctx) == '=') next_char(&ctx);
            skip_whitespace_inline(&ctx);

            char eff_expr[BAX_MAX_STR_LEN];
            size_t ei = 0;
            while (ctx.pos < ctx.len && peek_char(&ctx) != '\n' && peek_char(&ctx) != '#') {
                char c = peek_char(&ctx);
                if (c == ' ' || c == '\t' || c == '\r') break;
                if (ei + 1 < sizeof(eff_expr)) eff_expr[ei++] = c;
                next_char(&ctx);
            }
            eff_expr[ei] = '\0';

            bax_effect_t *eff = bax_song_add_effect(out_song, eff_name, BAX_EFFECT_OTHER);
            if (!eff) PARSE_OOM();
            strncpy(eff->raw_expr, eff_expr, sizeof(eff->raw_expr) - 1);
            parse_effect_expr(eff_expr, eff);
        } else if (strcmp(keyword, "subpat") == 0) {
            char sub_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, sub_name, sizeof(sub_name));
            skip_whitespace_inline(&ctx);
            if (peek_char(&ctx) == '=') next_char(&ctx);

            bax_subpat_t *sub = bax_song_add_subpat(out_song, sub_name);
            if (!sub) PARSE_OOM();

            /* Read lines until next top-level keyword */
            while (ctx.pos < ctx.len) {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n') {
                    next_char(&ctx);
                    continue;
                }
                if (peek_char(&ctx) == '#') {
                    skip_comment(&ctx);
                    continue;
                }

                /* Check if next token is top-level definition */
                size_t save_pos = ctx.pos;
                int save_line = ctx.line;
                int save_col = ctx.col;
                char next_tok[32];
                read_ident(&ctx, next_tok, sizeof(next_tok));
                ctx.pos = save_pos;
                ctx.line = save_line;
                ctx.col = save_col;

                if (is_top_level_directive(next_tok)) {
                    break;
                }

                /* Read full line as step */
                char step_line[BAX_MAX_STR_LEN];
                size_t si = 0;
                while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                    if (si + 1 < sizeof(step_line)) {
                        step_line[si++] = next_char(&ctx);
                    } else {
                        next_char(&ctx);
                    }
                }
                step_line[si] = '\0';
                if (peek_char(&ctx) == '\n') next_char(&ctx);

                if (sub->step_count >= sub->step_capacity) {
                    size_t new_cap = sub->step_capacity == 0 ? 8 : sub->step_capacity * 2;
                    bax_subpat_step_t *new_steps = (bax_subpat_step_t *)bax_realloc(sub->steps, new_cap * sizeof(bax_subpat_step_t));
                    if (!new_steps) PARSE_OOM();
                    sub->steps = new_steps;
                    sub->step_capacity = new_cap;
                }
                strncpy(sub->steps[sub->step_count++].raw_line, step_line, sizeof(sub->steps[0].raw_line) - 1);
            }
        } else if (strcmp(keyword, "pat") == 0) {
            char pat_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, pat_name, sizeof(pat_name));
            skip_whitespace_inline(&ctx);
            if (peek_char(&ctx) == '=') next_char(&ctx);

            bax_pattern_t *pat = bax_song_add_pattern(out_song, pat_name);
            if (!pat) PARSE_OOM();
            pat->rhs = capture_rhs(&ctx);
            if (!pat->rhs) PARSE_OOM();

            /* Read tokens until newline */
            while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0') break;
                if (peek_char(&ctx) == '#') {
                    skip_comment(&ctx);
                    break;
                }

                char tok[BAX_MAX_NAME_LEN];
                size_t ti = 0;
                while (ctx.pos < ctx.len) {
                    char c = peek_char(&ctx);
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '#') break;
                    if (ti + 1 < sizeof(tok)) tok[ti++] = c;
                    next_char(&ctx);
                }
                tok[ti] = '\0';
                if (ti == 0) continue;

                if (strcmp(tok, "inst") == 0) {
                    /* Read the instrument name following 'inst' */
                    skip_whitespace_inline(&ctx);
                    char inst_tok[BAX_MAX_NAME_LEN];
                    read_ident(&ctx, inst_tok, sizeof(inst_tok));
                    if (pat->token_count >= pat->token_capacity) {
                        size_t new_cap = pat->token_capacity == 0 ? 16 : pat->token_capacity * 2;
                        bax_pat_token_t *narr = (bax_pat_token_t *)bax_realloc(pat->tokens, new_cap * sizeof(bax_pat_token_t));
                        if (!narr) PARSE_OOM();
                        pat->tokens = narr;
                        pat->token_capacity = new_cap;
                    }
                    bax_pat_token_t *ptok = &pat->tokens[pat->token_count++];
                    memset(ptok, 0, sizeof(bax_pat_token_t));
                    ptok->kind = BAX_TOKEN_INLINE_INST;
                    /* "inst " + name; clamp long names to avoid truncation. */
                    size_t ilen = strlen(inst_tok);
                    if (ilen > sizeof(ptok->text) - 6) {
                        ilen = sizeof(ptok->text) - 6;
                    }
                    memcpy(ptok->text, "inst ", 5);
                    memcpy(ptok->text + 5, inst_tok, ilen);
                    ptok->text[5 + ilen] = '\0';
                    continue;
                }

                if (pat->token_count >= pat->token_capacity) {
                    size_t new_cap = pat->token_capacity == 0 ? 16 : pat->token_capacity * 2;
                    bax_pat_token_t *narr = (bax_pat_token_t *)bax_realloc(pat->tokens, new_cap * sizeof(bax_pat_token_t));
                    if (!narr) PARSE_OOM();
                    pat->tokens = narr;
                    pat->token_capacity = new_cap;
                }

                bax_pat_token_t *ptok = &pat->tokens[pat->token_count++];
                parse_pattern_token(tok, ptok);
            }
        } else if (strcmp(keyword, "seq") == 0) {
            char seq_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, seq_name, sizeof(seq_name));
            skip_whitespace_inline(&ctx);
            if (peek_char(&ctx) == '=') next_char(&ctx);

            bax_sequence_t *seq = bax_song_add_sequence(out_song, seq_name);
            if (!seq) PARSE_OOM();

            /* Read pattern references until newline */
            while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0') break;
                if (peek_char(&ctx) == '#') {
                    skip_comment(&ctx);
                    break;
                }

                char item_tok[BAX_MAX_STR_LEN];
                size_t ii = 0;
                bool item_overflow = false;
                while (ctx.pos < ctx.len) {
                    char c = peek_char(&ctx);
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '#') break;
                    if (ii + 1 < sizeof(item_tok)) {
                        item_tok[ii++] = c;
                    } else {
                        item_overflow = true;
                    }
                    next_char(&ctx);
                }
                item_tok[ii] = '\0';
                if (ii == 0) continue;
                if (item_overflow) {
                    bax_error_set(out_err, BAX_ERR_CAPACITY, line_start, col_start,
                                  "seq", "sequence reference exceeds %d bytes", (int)sizeof(item_tok) - 1);
                    bax_song_free(out_song);
                    return false;
                }

                if (seq->item_count >= seq->item_capacity) {
                    size_t new_cap = seq->item_capacity == 0 ? 8 : seq->item_capacity * 2;
                    bax_seq_item_t *narr = (bax_seq_item_t *)bax_realloc(seq->items, new_cap * sizeof(bax_seq_item_t));
                    if (!narr) PARSE_OOM();
                    seq->items = narr;
                    seq->item_capacity = new_cap;
                }
                bax_seq_item_t *item = &seq->items[seq->item_count++];
                parse_seq_item(item_tok, item);
            }
        } else if (strcmp(keyword, "section") == 0) {
            char sec_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, sec_name, sizeof(sec_name));

            /* Beginner Mode `section <name> use p1 p2 p3 p4` → block with the
             * Game Boy default roles mel/harm/bass/perc (BeatBax's own desugar). */
            skip_whitespace_inline(&ctx);
            if (ctx.pos + 3 <= ctx.len &&
                strncmp(ctx.src + ctx.pos, "use", 3) == 0 &&
                (ctx.pos + 3 == ctx.len ||
                 !(isalnum((unsigned char)ctx.src[ctx.pos + 3]) || ctx.src[ctx.pos + 3] == '_'))) {
                ctx.pos += 3;
                ctx.col += 3;
                char lanes[4][BAX_MAX_NAME_LEN];
                size_t lane_count = 0;
                for (size_t i = 0; i < 4; i++) {
                    skip_whitespace_inline(&ctx);
                    if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0' || peek_char(&ctx) == '#') break;
                    if (!read_ident(&ctx, lanes[i], sizeof(lanes[i]))) break;
                    lane_count++;
                }
                if (lane_count != 4) {
                    bax_error_set(out_err, BAX_ERR_SYNTAX, line_start, col_start,
                                  "section", "section '%s' use requires exactly 4 lanes (mel harm bass perc)", sec_name);
                    bax_song_free(out_song);
                    return false;
                }
                bax_section_t *sec = bax_song_add_section(out_song, sec_name);
                if (!sec) PARSE_OOM();
                if (!section_add_part(sec, "mel", lanes[0]) ||
                    !section_add_part(sec, "harm", lanes[1]) ||
                    !section_add_part(sec, "bass", lanes[2]) ||
                    !section_add_part(sec, "perc", lanes[3])) {
                    PARSE_OOM();
                }
                /* Consume the rest of the line. */
                while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') next_char(&ctx);
                continue;
            }

            skip_whitespace_and_comments(&ctx);
            if (peek_char(&ctx) == '{') next_char(&ctx);

            bax_section_t *sec = bax_song_add_section(out_song, sec_name);
            if (!sec) PARSE_OOM();

            while (ctx.pos < ctx.len) {
                skip_whitespace_and_comments(&ctx);
                if (ctx.pos >= ctx.len) break;
                if (peek_char(&ctx) == '}') {
                    next_char(&ctx);
                    break;
                }

                char part_name[BAX_MAX_NAME_LEN];
                if (!read_ident(&ctx, part_name, sizeof(part_name))) {
                    break;
                }
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '=') next_char(&ctx);

                if (sec->part_count < BAX_MAX_CHANNELS) {
                    bax_section_part_t *part = &sec->parts[sec->part_count++];
                    strncpy(part->part_name, part_name, sizeof(part->part_name) - 1);
                    part->pattern_count = 0;
                    part->pattern_capacity = 0;
                    part->patterns = NULL;

                    while (ctx.pos < ctx.len && peek_char(&ctx) != '\n' && peek_char(&ctx) != '}') {
                        skip_whitespace_inline(&ctx);
                        if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '}' || peek_char(&ctx) == '\0') break;
                        if (peek_char(&ctx) == '#') {
                            skip_comment(&ctx);
                            break;
                        }
                        char pat_tok[BAX_MAX_NAME_LEN];
                        read_ident(&ctx, pat_tok, sizeof(pat_tok));
                        if (pat_tok[0] == '\0') break;

                        if (part->pattern_count >= part->pattern_capacity) {
                            size_t new_cap = part->pattern_capacity == 0 ? 8 : part->pattern_capacity * 2;
                            char **narr = (char **)bax_realloc(part->patterns, new_cap * sizeof(char *));
                            if (!narr) PARSE_OOM();
                            part->patterns = narr;
                            part->pattern_capacity = new_cap;
                        }
                        part->patterns[part->pattern_count] = bax_strdup(pat_tok);
                        if (!part->patterns[part->pattern_count]) PARSE_OOM();
                        part->pattern_count++;
                    }
                }
            }
        } else if (strcmp(keyword, "form") == 0) {
            char form_name[BAX_MAX_NAME_LEN];
            read_ident(&ctx, form_name, sizeof(form_name));
            skip_whitespace_inline(&ctx);
            if (peek_char(&ctx) == '=') next_char(&ctx);

            bax_form_t *frm = bax_song_add_form(out_song, form_name);
            if (!frm) PARSE_OOM();
            while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0') break;
                if (peek_char(&ctx) == '#') {
                    skip_comment(&ctx);
                    break;
                }
                if (peek_char(&ctx) == '>' || peek_char(&ctx) == ',') {
                    next_char(&ctx);
                    continue;
                }
                char sname[BAX_MAX_NAME_LEN];
                read_ident(&ctx, sname, sizeof(sname));
                if (sname[0] == '\0') break;

                if (frm->section_count >= frm->section_capacity) {
                    size_t new_cap = frm->section_capacity == 0 ? 4 : frm->section_capacity * 2;
                    char **narr = (char **)bax_realloc(frm->section_names, new_cap * sizeof(char *));
                    if (!narr) PARSE_OOM();
                    frm->section_names = narr;
                    frm->section_capacity = new_cap;
                }
                frm->section_names[frm->section_count] = bax_strdup(sname);
                if (!frm->section_names[frm->section_count]) PARSE_OOM();
                frm->section_count++;
            }
        } else if (strcmp(keyword, "channel") == 0) {
            skip_whitespace_inline(&ctx);
            size_t save_pos = ctx.pos;
            int save_line = ctx.line;
            int save_col = ctx.col;
            char maybe_auto[32];
            read_ident(&ctx, maybe_auto, sizeof(maybe_auto));
            if (strcmp(maybe_auto, "auto") == 0) {
                char form_kw[32];
                read_ident(&ctx, form_kw, sizeof(form_kw));
                read_ident(&ctx, out_song->auto_form_name, sizeof(out_song->auto_form_name));
                if (strcmp(form_kw, "form") != 0 || out_song->auto_form_name[0] == '\0') {
                    bax_error_set(out_err, BAX_ERR_SYNTAX, line_start, col_start,
                                  "channel", "channel auto requires 'form <name>'");
                    bax_song_free(out_song);
                    return false;
                }
                out_song->channel_auto_form = true;
                skip_whitespace_inline(&ctx);
                while (ctx.pos < ctx.len && peek_char(&ctx) != '\n' && peek_char(&ctx) != '#') {
                    skip_whitespace_inline(&ctx);
                    if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '#' || peek_char(&ctx) == '\0') break;
                    char opt[BAX_MAX_STR_LEN];
                    size_t oi = 0;
                    while (ctx.pos < ctx.len && peek_char(&ctx) != ' ' && peek_char(&ctx) != '\t' &&
                           peek_char(&ctx) != '\r' && peek_char(&ctx) != '\n' && peek_char(&ctx) != '#') {
                        if (oi + 1 < sizeof(opt)) opt[oi++] = next_char(&ctx);
                        else next_char(&ctx);
                    }
                    opt[oi] = '\0';
                    if (opt[0] != '\0') {
                        if (strncmp(opt, "inst=", 5) == 0) {
                            strncpy(out_song->auto_form_inst, opt + 5, sizeof(out_song->auto_form_inst) - 1);
                        } else {
                            bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                                          "channel", "unsupported channel-auto option: %s", opt);
                            bax_song_free(out_song);
                            return false;
                        }
                    }
                }
            } else {
                ctx.pos = save_pos;
                ctx.line = save_line;
                ctx.col = save_col;
                char ch_num_str[16];
                read_ident(&ctx, ch_num_str, sizeof(ch_num_str));
                int ch_num = atoi(ch_num_str);
                if (ch_num < 1 || ch_num > BAX_MAX_CHANNELS) {
                    bax_error_set(out_err, BAX_ERR_INVALID_CHANNEL, line_start, col_start,
                                  "channel", "channel number %d out of range (1..%d)", ch_num, BAX_MAX_CHANNELS);
                    bax_song_free(out_song);
                    return false;
                }
                bax_channel_t *ch = &out_song->channels[ch_num - 1];

                skip_whitespace_inline(&ctx);
                if (ctx.pos + 1 < ctx.len && ctx.src[ctx.pos] == '=' && ctx.src[ctx.pos + 1] == '>') {
                    next_char(&ctx);
                    next_char(&ctx);
                }

                while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                    skip_whitespace_inline(&ctx);
                    if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0') break;
                    if (peek_char(&ctx) == '#') {
                        skip_comment(&ctx);
                        break;
                    }

                    char tok[BAX_MAX_NAME_LEN];
                    if (!read_raw_token(&ctx, tok, sizeof(tok))) {
                        /* Guarantee progress on unexpected characters. */
                        next_char(&ctx);
                        continue;
                    }

                    if (strcmp(tok, "inst") == 0) {
                        read_ident(&ctx, ch->default_inst, sizeof(ch->default_inst));
                    } else if (strcmp(tok, "seq") == 0 || strcmp(tok, "pat") == 0) {
                        ch->ref_is_pat = (strcmp(tok, "pat") == 0);
                        /* Following raw tokens are pattern/sequence refs (until lock=/end). */
                        while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                            skip_whitespace_inline(&ctx);
                            if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0' || peek_char(&ctx) == '#') break;
                            char rname[BAX_MAX_NAME_LEN];
                            if (!read_raw_token(&ctx, rname, sizeof(rname))) {
                                next_char(&ctx);
                                continue;
                            }
                            if (strncmp(rname, "lock=", 5) == 0) {
                                strncpy(ch->lock_mode, rname + 5, sizeof(ch->lock_mode) - 1);
                                continue;
                            }
                            if (ch->ref_count >= ch->ref_capacity) {
                                size_t new_cap = ch->ref_capacity == 0 ? 4 : ch->ref_capacity * 2;
                                char **narr = (char **)bax_realloc(ch->ref_names, new_cap * sizeof(char *));
                                if (!narr) PARSE_OOM();
                                ch->ref_names = narr;
                                ch->ref_capacity = new_cap;
                            }
                            ch->ref_names[ch->ref_count] = bax_strdup(rname);
                            if (!ch->ref_names[ch->ref_count]) PARSE_OOM();
                            ch->ref_count++;
                        }
                    } else if (strcmp(tok, "role") == 0) {
                        read_ident(&ctx, ch->role, sizeof(ch->role));
                    } else if (strcmp(tok, "form") == 0) {
                        read_ident(&ctx, ch->form_ref, sizeof(ch->form_ref));
                    } else if (strncmp(tok, "lock=", 5) == 0) {
                        strncpy(ch->lock_mode, tok + 5, sizeof(ch->lock_mode) - 1);
                    } else if (strncmp(tok, "speed=", 6) == 0 || strcmp(tok, "speed") == 0 ||
                               strncmp(tok, "bpm=", 4) == 0 || strcmp(tok, "bpm") == 0) {
                        bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                                      tok, "unsupported channel directive: %s (channel-level timing)", tok);
                        bax_song_free(out_song);
                        return false;
                    } else {
                        bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                                      tok, "unsupported channel directive: %s", tok);
                        bax_song_free(out_song);
                        return false;
                    }
                }

                if ((ch->role[0] != '\0') != (ch->form_ref[0] != '\0')) {
                    bax_error_set(out_err, BAX_ERR_SYNTAX, line_start, col_start,
                                  "channel", "channel %d: 'role' and 'form' are required together", ch_num);
                    bax_song_free(out_song);
                    return false;
                }
            }
        } else if (strcmp(keyword, "play") == 0) {
            out_song->has_play = true;
            while (ctx.pos < ctx.len && peek_char(&ctx) != '\n') {
                skip_whitespace_inline(&ctx);
                if (peek_char(&ctx) == '\n' || peek_char(&ctx) == '\0' || peek_char(&ctx) == '#') break;
                char flag[32];
                read_ident(&ctx, flag, sizeof(flag));
                if (flag[0] == '\0') {
                    next_char(&ctx);
                    continue;
                }
                if (strcmp(flag, "auto") == 0) {
                    out_song->play_auto = true;
                } else if (strcmp(flag, "repeat") == 0) {
                    out_song->play_repeat = true;
                } else {
                    bax_error_set(out_err, BAX_ERR_SYNTAX, line_start, col_start,
                                  "play", "unknown 'play' flag: %s (valid: auto, repeat)", flag);
                    bax_song_free(out_song);
                    return false;
                }
            }
        } else {
            /* Unknown top-level directive */
            bax_error_set(out_err, BAX_ERR_UNSUPPORTED_CONSTRUCT, line_start, col_start,
                          keyword, "unsupported top-level directive: %s", keyword);
            bax_song_free(out_song);
            return false;
        }
    }

    if (!has_any_content) {
        bax_error_set(out_err, BAX_ERR_EMPTY_FILE, 1, 1, "song", "empty song file");
        bax_song_free(out_song);
        return false;
    }

    bax_mem_clear_failed();
    register_inline_effects(out_song);
    if (bax_mem_failed()) {
        bax_error_set(out_err, BAX_ERR_OUT_OF_MEMORY, 0, 0, "alloc", "song exceeds device memory");
        bax_song_free(out_song);
        return false;
    }

    return true;
}
