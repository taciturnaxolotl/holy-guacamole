#include "log_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char     magic[4];
    uint16_t version;
    uint16_t sample_size;
    uint32_t n_events;
    uint32_t n_samples;
} file_header_t;

_Static_assert(sizeof(file_header_t) == 16, "log file header layout");

bool log_file_read(const char *path, log_file_t *out) {
    *out = (log_file_t){0};
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return false; }
    file_header_t h;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && memcmp(h.magic, "GUAC", 4) == 0;
    if (!ok) fprintf(stderr, "%s: not a flight log\n", path);
    if (ok && (h.version != LOG_FORMAT_VERSION || h.sample_size != sizeof(fault_record_t))) {
        fprintf(stderr, "%s: log format %u, this tool reads %u\n", path, h.version,
                LOG_FORMAT_VERSION);
        ok = false;
    }
    if (ok && (h.n_events > FAULT_LOG_EVENTS || h.n_samples > FAULT_LOG_SAMPLES)) {
        fprintf(stderr, "%s: damaged header\n", path);
        ok = false;
    }
    if (ok) {
        out->n_events = h.n_events;
        out->n_samples = h.n_samples;
        out->events = calloc(h.n_events + 1u, sizeof *out->events);
        out->samples = calloc(h.n_samples + 1u, sizeof *out->samples);
        ok = out->events && out->samples &&
             fread(out->events, sizeof *out->events, h.n_events, f) == h.n_events &&
             fread(out->samples, sizeof *out->samples, h.n_samples, f) == h.n_samples;
        if (!ok) fprintf(stderr, "%s: cut short\n", path);
    }
    fclose(f);
    if (!ok) log_file_free(out);
    return ok;
}

bool log_file_write(const char *path, const log_file_t *in) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return false; }
    file_header_t h = { { 'G', 'U', 'A', 'C' }, LOG_FORMAT_VERSION, sizeof(fault_record_t),
                        in->n_events, in->n_samples };
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 &&
              fwrite(in->events, sizeof *in->events, in->n_events, f) == in->n_events &&
              fwrite(in->samples, sizeof *in->samples, in->n_samples, f) == in->n_samples;
    if (fclose(f) != 0) ok = false;
    if (!ok) fprintf(stderr, "%s: write failed\n", path);
    return ok;
}

void log_file_free(log_file_t *f) {
    free(f->samples);
    free(f->events);
    *f = (log_file_t){0};
}
