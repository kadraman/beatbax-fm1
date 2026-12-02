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

/* Host-only .bax file I/O (feature 009). See song_io.h. */

#include "song_io.h"
#include "bax_rt.h"
#include "song_write.h"

#include <stdio.h>

bool bax_song_parse_file(const char *path, bax_song_t *out_song, bax_error_t *out_err) {
    if (!path || !out_song) {
        bax_error_set(out_err, BAX_ERR_IO, 0, 0, "file", "invalid parameters");
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (!f) {
        bax_error_set(out_err, BAX_ERR_IO, 0, 0, "file", "failed to open file '%s'", path);
        return false;
    }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (sz < 0) {
        fclose(f);
        bax_error_set(out_err, BAX_ERR_IO, 0, 0, "file", "failed to determine file size '%s'", path);
        return false;
    }
    if (sz == 0) {
        fclose(f);
        bax_error_set(out_err, BAX_ERR_EMPTY_FILE, 1, 1, "song", "empty file '%s'", path);
        return false;
    }

    char *buf = (char *)bax_malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        bax_error_set(out_err, BAX_ERR_OUT_OF_MEMORY, 0, 0, "alloc", "out of memory reading '%s'", path);
        return false;
    }

    size_t rd = fread(buf, 1, (size_t)sz, f);
    int read_err = ferror(f);
    fclose(f);
    if (read_err || rd != (size_t)sz) {
        bax_free(buf);
        bax_error_set(out_err, BAX_ERR_IO, 0, 0, "file", "incomplete or failed read of '%s'", path);
        return false;
    }
    buf[rd] = '\0';

    bool ok = bax_song_parse(buf, rd, out_song, out_err);
    bax_free(buf);
    return ok;
}

bool bax_song_write_file(const bax_song_t *song, const char *path) {
    if (!song || !path) return false;
    char *str = NULL;
    size_t len = 0;
    if (!bax_song_write_alloc(song, &str, &len)) return false;

    FILE *f = fopen(path, "wb");
    if (!f) {
        bax_free(str);
        return false;
    }
    size_t written = fwrite(str, 1, len, f);
    int close_rc = fclose(f);
    bax_free(str);
    return (written == len && close_rc == 0);
}
