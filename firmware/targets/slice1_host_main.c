/* Drives only the public fake-USB port of the linked assembly. */
#include "slice1_assembly.h"
#include "slice1_fake.h"
#include <stdio.h>
#include <string.h>

enum {
    ROWS = 9, TAGS = 5, REQUEST = 11, REPLY = 67, PACKET = 4,
    GEN_OFFSET = 11, TAG_OFFSET = 2, HEX32 = 8,
    WAIT_TICKS = 64, QUIET_TICKS = 8
};
typedef struct {
    size_t input_size, output_size;
    uint8_t input[REQUEST], want[REPLY], got[REPLY];
} smoke_row;

static const char *const tags[TAGS] = {
    "E204019E", "51CE01A9", "0234C87D", "C565003F", "63F459D0"
};

int mm1_contract_golden(mm1_router *, mm1_session *);

static int hex_digit(char c) {
    const char digits[] = "0123456789ABCDEF";
    for (int i = 0; i < 16; ++i) if (digits[i] == c) return i;
    return -1;
}

static bool midi_packet(const char *text, uint8_t packet[PACKET]) {
    if (strlen(text) != 8 || text[2] != ' ' || text[5] != ' ') return false;
    for (size_t i = 0; i < 3; ++i) {
        const int hi = hex_digit(text[3 * i]), lo = hex_digit(text[3 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        packet[i + 1] = (uint8_t)(16 * hi + lo);
    }
    const uint8_t cin = (uint8_t)(packet[1] >> 4);
    if (cin != 8 && cin != 9) return false;
    packet[0] = cin;
    return true;
}

static bool row_parse(smoke_row *row, unsigned step, char *line) {
    const bool cdc = step % 2 == 0;
    char prefix[24];
    (void)snprintf(prefix, sizeof prefix, "%u\t%s\t", step, cdc ? "CDC" : "MIDI");
    const size_t prefix_size = strlen(prefix);
    if (strncmp(line, prefix, prefix_size) != 0) return false;
    char *input = line + prefix_size;
    char *output = strchr(input, '\t');
    if (!output) return false;
    *output++ = '\0';
    char *lf = strchr(output, '\n');
    if (!lf || lf[1] != '\0') return false;
    *lf = '\0';

    if (!cdc) {
        row->input_size = row->output_size = PACKET;
        return midi_packet(input, row->input) && midi_packet(output, row->want);
    }

    const unsigned tag = step / 2;
    (void)snprintf(prefix, sizeof prefix, "Q J%u", tag);
    if (strcmp(input, prefix) != 0) return false;
    (void)snprintf(prefix, sizeof prefix, "S J%u G ", tag);
    if (strncmp(output, prefix, strlen(prefix)) != 0) return false;

    char request[REQUEST + 1], reply[REPLY + 1];
    if (snprintf(request, sizeof request, "Q %s\n", tags[tag]) != REQUEST ||
        snprintf(reply, sizeof reply, "S %s 00000000 %s\n", tags[tag],
                 output + strlen(prefix)) != REPLY) return false;
    row->input_size = REQUEST;
    row->output_size = REPLY;
    memcpy(row->input, request, REQUEST);
    memcpy(row->want, reply, REPLY);
    return true;
}

static bool load_fixture(const char *path, smoke_row rows[ROWS]) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[128];
    bool good = fgets(line, sizeof line, f) &&
                strcmp(line, "step\tkind\thost_to_device\tdevice_to_host\n") == 0;
    for (unsigned i = 0; good && i < ROWS; ++i) {
        good = fgets(line, sizeof line, f) && row_parse(&rows[i], i, line);
    }
    good = good && fgetc(f) == EOF && !ferror(f);
    (void)fclose(f);
    return good;
}

static bool quiet(mm1_assembly *app) {
    uint8_t extra[PACKET];
    for (unsigned i = 0; i < QUIET_TICKS; ++i) {
        mm1_tick(app);
        if (mm1_fake_take_midi(&app->device, extra) ||
            mm1_fake_take_cdc(&app->device, extra, sizeof extra)) return false;
    }
    return true;
}

static bool exchange(mm1_assembly *app, smoke_row *row) {
    const bool cdc = row->input_size == REQUEST;
    mm1_device *device = &app->device;
    size_t sent = 0, got = 0;
    if (!cdc && !mm1_fake_put_midi(device, row->input)) return false;
    for (unsigned tick = 0; tick < WAIT_TICKS; ++tick) {
        if (cdc && sent < REQUEST) {
            sent += mm1_fake_put_cdc(device, row->input + sent, REQUEST - sent);
        }
        mm1_tick(app);
        uint8_t other[PACKET];
        if (cdc) {
            if (mm1_fake_take_midi(device, other)) return false;
            got += mm1_fake_take_cdc(device, row->got + got, REPLY - got);
            if (got == REPLY) return sent == REQUEST && quiet(app);
        } else {
            if (mm1_fake_take_cdc(device, other, sizeof other)) return false;
            if (mm1_fake_take_midi(device, row->got)) return quiet(app);
        }
    }
    return false;
}

static bool set_generation(smoke_row rows[ROWS]) {
    const uint8_t *g = rows[0].got + GEN_OFFSET;
    bool nonzero = false;
    for (size_t j = 0; j < HEX32; ++j) {
        const int digit = hex_digit((char)g[j]);
        if (digit < 0) return false;
        if (digit != 0) nonzero = true;
    }
    if (!nonzero) return false;
    for (size_t i = 0; i < ROWS; i += 2) {
        memcpy(rows[i].want + GEN_OFFSET, g, HEX32);
    }
    return true;
}

static unsigned first_difference(const smoke_row rows[ROWS]) {
    for (unsigned i = 0; i < ROWS; ++i) {
        if (memcmp(rows[i].got, rows[i].want, rows[i].output_size) != 0) {
            return i + 1;
        }
    }
    return 0;
}

static bool negatives(smoke_row rows[ROWS]) {
    /* Keep the trace shape and counters; corrupt only returned key or echoed tag. */
    rows[1].got[2] ^= 1u;
    const bool bad_key = first_difference(rows) == 2;
    rows[1].got[2] ^= 1u;

    const size_t chosen = 6, other = 2;
    uint8_t original[HEX32];
    memcpy(original, rows[chosen].got + TAG_OFFSET, HEX32);
    memcpy(rows[chosen].got + TAG_OFFSET, rows[other].got + TAG_OFFSET, HEX32);
    const bool crossed = first_difference(rows) == chosen + 1;
    memcpy(rows[chosen].got + TAG_OFFSET, original, HEX32);
    return bad_key && crossed && first_difference(rows) == 0;
}

static void show_midi(const uint8_t packet[PACKET]) {
    for (size_t j = 0; j < PACKET; ++j) {
        printf("%s%02X", j ? " " : "", (unsigned)packet[j]);
    }
}

static void print_trace(const smoke_row rows[ROWS]) {
    for (unsigned i = 0; i < ROWS; ++i) {
        const smoke_row *row = &rows[i];
        if (row->input_size == REQUEST) {
            printf("%u CDC OUT ", i);
            (void)fwrite(row->input, 1, row->input_size, stdout);
            printf("%u CDC IN  ", i);
            (void)fwrite(row->got, 1, row->output_size, stdout);
        } else {
            printf("%u MIDI OUT ", i); show_midi(row->input);
            printf(" -> IN "); show_midi(row->got); putchar('\n');
        }
    }
}

int main(int argc, char **argv) {
    static mm1_assembly app;
    static mm1_router golden_router;
    static mm1_session golden_session;
    smoke_row rows[ROWS] = {0};

    if (argc != 2 || !load_fixture(argv[1], rows)) {
        fputs("FAIL reading frozen slice1_smoke.tsv\n", stderr);
        return 1;
    }
    const int line = mm1_contract_golden(&golden_router, &golden_session);
    if (line != 0) {
        fprintf(stderr, "FAIL linked Router/Session golden at source line %d\n", line);
        return 1;
    }
    puts("PASS linked Router/Session golden (scripted sink)");
    if (!mm1_boot(&app)) {
        fputs("FAIL boot, apply/readback, or Device init\n", stderr);
        return 1;
    }
    mm1_fake_configure(&app.device);
    if (!quiet(&app)) {
        fputs("FAIL unsolicited data at fake configure\n", stderr);
        return 1;
    }
    for (unsigned i = 0; i < ROWS; ++i) {
        if (!exchange(&app, &rows[i])) {
            fprintf(stderr, "FAIL row %u (missing or unexpected fake transport data)\n", i);
            return 1;
        }
    }
    print_trace(rows);
    if (!set_generation(rows)) {
        fputs("FAIL no valid nonzero generation in first snapshot\n", stderr);
        return 1;
    }
    const unsigned diff = first_difference(rows);
    if (diff) {
        fprintf(stderr, "FAIL exact joined trace comparison at row %u\n", diff - 1);
        return 1;
    }
    if (!negatives(rows)) {
        fputs("FAIL comparator negative controls\n", stderr);
        return 1;
    }
    puts("PASS joined 9-row fake-USB trace; wrong key and crossed nonce rejected");
    return 0;
}
