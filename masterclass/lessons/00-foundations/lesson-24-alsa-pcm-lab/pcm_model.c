#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum direction { PLAYBACK, CAPTURE };
enum pcm_state { SETUP, PREPARED, RUNNING, PAUSED, XRUN, STOPPED };

struct pcm_model {
    enum direction dir;
    enum pcm_state state;
    uint64_t hw_total;
    uint64_t appl_total;
    uint64_t period_total;
    uint64_t period_events;
    size_t buffer_frames;
    size_t period_frames;
};

static unsigned tests;
static unsigned failures;

#define CHECK(cond, name) do { \
    tests++; \
    if (cond) printf("PASS: %s\n", name); \
    else { printf("FAIL: %s\n", name); failures++; } \
} while (0)

static int pcm_init(struct pcm_model *p, enum direction dir,
                    size_t buffer_frames, size_t period_frames)
{
    if (!p || !buffer_frames || !period_frames ||
        period_frames > buffer_frames || buffer_frames % period_frames)
        return -1;

    memset(p, 0, sizeof(*p));
    p->dir = dir;
    p->state = SETUP;
    p->buffer_frames = buffer_frames;
    p->period_frames = period_frames;
    return 0;
}

static int pcm_prepare(struct pcm_model *p)
{
    if (!p || (p->state != SETUP && p->state != XRUN &&
               p->state != STOPPED))
        return -1;
    p->hw_total = 0;
    p->appl_total = 0;
    p->period_total = 0;
    p->period_events = 0;
    p->state = PREPARED;
    return 0;
}

static int pcm_start(struct pcm_model *p)
{
    if (!p || p->state != PREPARED)
        return -1;
    p->state = RUNNING;
    return 0;
}

static int pcm_pause(struct pcm_model *p)
{
    if (!p || p->state != RUNNING)
        return -1;
    p->state = PAUSED;
    return 0;
}

static int pcm_resume(struct pcm_model *p)
{
    if (!p || p->state != PAUSED)
        return -1;
    p->state = RUNNING;
    return 0;
}

static int pcm_stop(struct pcm_model *p)
{
    if (!p || (p->state != RUNNING && p->state != PAUSED &&
               p->state != PREPARED))
        return -1;
    p->state = STOPPED;
    return 0;
}

static int pcm_queue_playback(struct pcm_model *p, uint64_t frames)
{
    uint64_t queued;

    if (!p || p->dir != PLAYBACK || p->state == XRUN)
        return -1;
    queued = p->appl_total - p->hw_total;
    if (frames > p->buffer_frames - queued)
        return -1;
    p->appl_total += frames;
    return 0;
}

static int pcm_consume_capture(struct pcm_model *p, uint64_t frames)
{
    uint64_t available;

    if (!p || p->dir != CAPTURE || p->state == XRUN)
        return -1;
    available = p->hw_total - p->appl_total;
    if (frames > available)
        return -1;
    p->appl_total += frames;
    return 0;
}

static int pcm_hw_advance(struct pcm_model *p, uint64_t frames)
{
    uint64_t new_hw;

    if (!p || p->state != RUNNING || !frames)
        return -1;

    new_hw = p->hw_total + frames;
    if (p->dir == PLAYBACK && new_hw > p->appl_total) {
        p->state = XRUN;
        return -2;
    }
    if (p->dir == CAPTURE && new_hw - p->appl_total > p->buffer_frames) {
        p->state = XRUN;
        return -3;
    }

    p->hw_total = new_hw;
    while (p->period_total + p->period_frames <= p->hw_total) {
        p->period_total += p->period_frames;
        p->period_events++;
    }
    return 0;
}

static size_t pcm_pointer_frames(const struct pcm_model *p)
{
    return (size_t)(p->hw_total % p->buffer_frames);
}

static int frame_bytes(unsigned channels, unsigned container_bits,
                       size_t *bytes)
{
    if (!channels || !container_bits || !bytes || container_bits % 8)
        return -1;
    *bytes = (size_t)channels * (container_bits / 8);
    return 0;
}

static uint64_t bclk_hz(uint64_t rate, unsigned slots, unsigned slot_bits)
{
    return rate * (uint64_t)slots * slot_bits;
}

int main(void)
{
    struct pcm_model p;
    size_t bytes = 0;
    int ret;

    CHECK(frame_bytes(2, 32, &bytes) == 0 && bytes == 8,
          "stereo S32_LE uses eight bytes per frame");
    CHECK(frame_bytes(2, 24, &bytes) == 0 && bytes == 6,
          "stereo packed S24_3LE uses six bytes per frame");
    CHECK(bclk_hz(48000, 2, 32) == 3072000,
          "48 kHz stereo with 32-bit slots requires 3.072 MHz BCLK");
    CHECK(bclk_hz(48000, 2, 24) == 2304000,
          "48 kHz stereo with 24-bit slots requires 2.304 MHz BCLK");

    CHECK(pcm_init(&p, PLAYBACK, 1024, 256) == 0,
          "valid playback ring geometry accepted");
    CHECK(pcm_init(&p, PLAYBACK, 1000, 256) != 0,
          "non-integral period geometry rejected");
    CHECK(pcm_init(&p, PLAYBACK, 1024, 0) != 0,
          "zero-sized period rejected");

    ret = pcm_init(&p, PLAYBACK, 1024, 256);
    ret |= pcm_prepare(&p);
    ret |= pcm_queue_playback(&p, 1024);
    ret |= pcm_start(&p);
    ret |= pcm_hw_advance(&p, 896);
    CHECK(ret == 0 && pcm_pointer_frames(&p) == 896 &&
          p.period_events == 3,
          "playback pointer and period count advance before ring end");
    ret = pcm_hw_advance(&p, 128);
    CHECK(ret == 0 && pcm_pointer_frames(&p) == 0 &&
          p.period_events == 4,
          "hardware pointer wraps at buffer boundary and emits fourth period");
    CHECK(pcm_pause(&p) == 0 && p.state == PAUSED &&
          pcm_resume(&p) == 0 && p.state == RUNNING,
          "pause and resume preserve a running stream state");
    CHECK(pcm_stop(&p) == 0 && p.state == STOPPED,
          "stop transitions a prepared/running stream to stopped");

    ret = pcm_init(&p, PLAYBACK, 1024, 256);
    ret |= pcm_prepare(&p);
    ret |= pcm_queue_playback(&p, 512);
    ret |= pcm_start(&p);
    CHECK(ret == 0 && pcm_hw_advance(&p, 513) == -2 && p.state == XRUN,
          "playback hardware consuming beyond queued frames triggers XRUN");

    ret = pcm_init(&p, CAPTURE, 1024, 256);
    ret |= pcm_prepare(&p);
    ret |= pcm_start(&p);
    ret |= pcm_hw_advance(&p, 1024);
    ret |= pcm_consume_capture(&p, 256);
    CHECK(ret == 0 && p.hw_total - p.appl_total == 768,
          "capture application consumes frames produced by hardware");
    CHECK(pcm_hw_advance(&p, 257) == -3 && p.state == XRUN,
          "capture producer overrunning unread ring data triggers XRUN");

    ret = pcm_init(&p, PLAYBACK, 1024, 256);
    ret |= pcm_prepare(&p);
    CHECK(ret == 0 && pcm_queue_playback(&p, 1025) != 0,
          "application cannot queue more than one ring of playback data");

    printf("SUMMARY: %u checks, %u failure(s)\n", tests, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
