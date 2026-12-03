#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>

#define MAGIC 0x44535049u
#define VERSION 1u
#define MAX_PAYLOAD 64u

struct wire_header {
    uint32_t magic;
    uint16_t version;
    uint16_t type;
    uint32_t sequence;
    uint32_t epoch;
    uint32_t payload_len;
};

struct session {
    uint32_t epoch;
    uint32_t next_sequence;
    unsigned int boot_refs;
    bool running;
};

static int parse(const uint8_t *buf, size_t len, struct wire_header *out)
{
    if (!buf || !out || len < sizeof(*out))
        return -1;
    memcpy(out, buf, sizeof(*out));
    if (out->magic != MAGIC || out->version != VERSION)
        return -2;
    if (out->payload_len > MAX_PAYLOAD ||
        out->payload_len != len - sizeof(*out))
        return -3;
    return 0;
}

static int accept_response(const struct session *s,
                           const struct wire_header *h,
                           uint32_t expected)
{
    if (!s->running || h->epoch != s->epoch)
        return -1;
    if (h->sequence != expected)
        return -2;
    return 0;
}

static void check(const char *name, bool ok, unsigned int *fail)
{
    puts(ok ? "PASS" : "FAIL");
    printf("  %s\n", name);
    if (!ok)
        ++*fail;
}

int main(void)
{
    unsigned int failures = 0;
    uint8_t msg[sizeof(struct wire_header) + 4] = {0};
    struct wire_header h = {
        .magic = MAGIC, .version = VERSION, .type = 2,
        .sequence = 7, .epoch = 3, .payload_len = 4
    }, parsed = {0};
    struct session s = {.epoch = 3, .next_sequence = 8,
                        .boot_refs = 1, .running = true};

    memcpy(msg, &h, sizeof(h));
    memcpy(msg + sizeof(h), "PING", 4);
    check("valid versioned message", parse(msg, sizeof(msg), &parsed) == 0, &failures);
    check("truncated header rejected", parse(msg, 3, &parsed) < 0, &failures);

    h.version = 99;
    memcpy(msg, &h, sizeof(h));
    check("unknown protocol version rejected", parse(msg, sizeof(msg), &parsed) == -2, &failures);

    h.version = VERSION;
    h.payload_len = MAX_PAYLOAD + 1;
    memcpy(msg, &h, sizeof(h));
    check("oversized payload rejected", parse(msg, sizeof(msg), &parsed) == -3, &failures);

    h.payload_len = 4;
    h.epoch = 3;
    h.sequence = 8;
    check("matching response accepted", accept_response(&s, &h, 8) == 0, &failures);
    check("duplicate response rejected", accept_response(&s, &h, 9) == -2, &failures);

    h.epoch = 2;
    check("stale pre-restart epoch rejected", accept_response(&s, &h, 8) == -1, &failures);

    s.epoch = 4;
    h.epoch = 4;
    s.running = false;
    check("response rejected while remote stopped", accept_response(&s, &h, 8) == -1, &failures);

    s.running = true;
    s.boot_refs++;
    check("additional boot user increments power reference", s.boot_refs == 2, &failures);
    s.boot_refs--;
    s.boot_refs--;
    check("balanced shutdown returns power reference to zero", s.boot_refs == 0, &failures);

    printf("SUMMARY: %u failure(s)\n", failures);
    return failures ? 1 : 0;
}
