/* Touch queue and finger tracker of the Tab5 (src/app/meshcore_touch.c):
 * quick taps between two LVGL reads, two thumbs, frozen slots, a full queue. */
#include "app/meshcore_touch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);                                   \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static bool next_is(meshcore_touch_queue_t *q, bool pressed, uint16_t x, uint16_t y)
{
    meshcore_touch_event_t e;
    (void)meshcore_touch_queue_next(q, &e);
    return e.pressed == pressed && e.x == x && e.y == y;
}

static void test_queue(void)
{
    meshcore_touch_queue_t q;
    meshcore_touch_queue_init(&q);
    meshcore_touch_event_t e;
    /* Nothing yet: released at 0,0. */
    CHECK(!meshcore_touch_queue_next(&q, &e) && !e.pressed);

    /* Two quick taps between two LVGL reads: both, in order. */
    meshcore_touch_queue_report(&q, 0, 100, 200);
    meshcore_touch_queue_report(&q, -1, 0, 0);
    meshcore_touch_queue_report(&q, 1, 300, 400);
    meshcore_touch_queue_report(&q, -1, 0, 0);
    CHECK(q.count == 4);
    CHECK(meshcore_touch_queue_next(&q, &e) && e.pressed && e.x == 100 && e.y == 200);
    CHECK(next_is(&q, false, 100, 200)); /* released where it was */
    CHECK(next_is(&q, true, 300, 400));
    CHECK(next_is(&q, false, 300, 400));
    /* Then the last state again, without new events. */
    CHECK(!meshcore_touch_queue_next(&q, &e) && !e.pressed && e.x == 300);

    /* A drag: the press stays where the finger landed; unread moves merge. */
    meshcore_touch_queue_report(&q, 2, 10, 10);
    meshcore_touch_queue_report(&q, 2, 20, 10);
    meshcore_touch_queue_report(&q, 2, 30, 10);
    meshcore_touch_queue_report(&q, 2, 30, 10); /* no move: nothing */
    CHECK(q.count == 2);
    CHECK(next_is(&q, true, 10, 10));
    CHECK(next_is(&q, true, 30, 10));
    /* Held still, read again: still pressed there. */
    CHECK(next_is(&q, true, 30, 10));
    meshcore_touch_queue_report(&q, 2, 40, 10); /* the reader saw the last move: a new one */
    CHECK(q.count == 1 && next_is(&q, true, 40, 10));

    /* Another finger takes over: release of the first, press of the second. */
    meshcore_touch_queue_report(&q, 5, 500, 100);
    CHECK(q.count == 2);
    CHECK(next_is(&q, false, 40, 10));
    CHECK(next_is(&q, true, 500, 100));
    meshcore_touch_queue_report(&q, -1, 0, 0);
    CHECK(next_is(&q, false, 500, 100));

    /* A full queue drops the oldest and counts it; it never overflows. */
    meshcore_touch_queue_init(&q);
    for (int i = 0; i < 40; ++i) {
        meshcore_touch_queue_report(&q, 0, (uint16_t)i, 0);
        meshcore_touch_queue_report(&q, -1, 0, 0);
    }
    CHECK(q.count == MESHCORE_TOUCH_QUEUE && q.dropped == 48);
    CHECK(next_is(&q, true, 24, 0)); /* the last 16 taps are all there */
    unsigned int taken = 1; /* the press just read */
    while (q.count > 0) {
        (void)meshcore_touch_queue_next(&q, &e);
        ++taken;
    }
    CHECK(taken == MESHCORE_TOUCH_QUEUE && !e.pressed && e.x == 39);
}

static void set(meshcore_touch_slot_t s[MESHCORE_TOUCH_SLOTS], int i, bool valid, uint16_t x)
{
    s[i].valid = valid;
    s[i].stale = false;
    s[i].x = x;
    s[i].y = 0;
}

static void test_tracker(void)
{
    meshcore_touch_tracker_t t;
    meshcore_touch_tracker_init(&t);
    meshcore_touch_slot_t s[MESHCORE_TOUCH_SLOTS];
    memset(s, 0, sizeof(s));
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);

    /* One finger in slot 0. */
    set(s, 0, true, 10);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 0);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 0);
    /* A second thumb lands in slot 1 while the first is down: it wins. */
    set(s, 1, true, 20);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 1);
    /* The second lifts, the first still down: ignored, no second press. */
    set(s, 1, false, 0);
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);
    /* The first lifts, then lands again: a new finger. */
    set(s, 0, false, 0);
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);
    set(s, 0, true, 30);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 0);

    /* The finger followed lifts while an older one is still down (one that
     * was never replaced): the older one is followed again. */
    meshcore_touch_tracker_init(&t);
    memset(s, 0, sizeof(s));
    set(s, 3, true, 1);
    set(s, 4, true, 2); /* both appear at the same poll: the first one wins */
    CHECK(meshcore_touch_tracker_pick(&t, s) == 3);
    set(s, 3, false, 0);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 4);

    /* A frozen slot (stale) is never followed, even when it is new. */
    meshcore_touch_tracker_init(&t);
    memset(s, 0, sizeof(s));
    set(s, 2, true, 5);
    s[2].stale = true;
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);
    set(s, 6, true, 7);
    CHECK(meshcore_touch_tracker_pick(&t, s) == 6);
    /* The finger followed freezes: let go. */
    s[6].stale = true;
    CHECK(meshcore_touch_tracker_pick(&t, s) == -1);
    /* The frozen slot moves again: followed (the panel's run restarted). */
    s[2].stale = false;
    CHECK(meshcore_touch_tracker_pick(&t, s) == 2);
}

/* Tracker and queue together: two thumbs typing "ab" with overlap. */
static void test_typing(void)
{
    meshcore_touch_tracker_t t;
    meshcore_touch_queue_t q;
    meshcore_touch_tracker_init(&t);
    meshcore_touch_queue_init(&q);
    meshcore_touch_slot_t s[MESHCORE_TOUCH_SLOTS];
    memset(s, 0, sizeof(s));
    int c;
#define POLL()                                                                                                         \
    do {                                                                                                               \
        c = meshcore_touch_tracker_pick(&t, s);                                                                        \
        meshcore_touch_queue_report(&q, c, c >= 0 ? s[c].x : 0, c >= 0 ? s[c].y : 0);                                  \
    } while (0)
    set(s, 0, true, 100); /* left thumb on "a" */
    POLL();
    set(s, 1, true, 900); /* right thumb on "b", "a" still down */
    POLL();
    set(s, 0, false, 0); /* "a" lifts */
    POLL();
    set(s, 1, false, 0); /* "b" lifts */
    POLL();
#undef POLL
    CHECK(next_is(&q, true, 100, 0));
    CHECK(next_is(&q, false, 100, 0)); /* "a" typed when "b" landed */
    CHECK(next_is(&q, true, 900, 0));
    CHECK(next_is(&q, false, 900, 0)); /* then "b" */
    CHECK(q.count == 0);
}

/* Two fingers (0.9.5): gestures counted, the one with two fingers marked,
 * the events handed over between fingers tagged with it. */
static void test_fingers(void)
{
    meshcore_touch_queue_t q;
    meshcore_touch_tracker_t t;
    meshcore_touch_queue_init(&q);
    meshcore_touch_tracker_init(&t);
    meshcore_touch_slot_t s[MESHCORE_TOUCH_SLOTS];
    memset(s, 0, sizeof(s));
    meshcore_touch_fingers_t f = meshcore_touch_queue_fingers(&q);
    CHECK(f.count == 0 && f.gesture == 0 && f.multi_gesture == 0);
    /* One finger: gesture 1, no pinch. */
    s[0] = (meshcore_touch_slot_t){.x = 100, .y = 600, .valid = true};
    meshcore_touch_queue_slots(&q, s);
    meshcore_touch_queue_report(&q, meshcore_touch_tracker_pick(&t, s), 100, 600);
    f = meshcore_touch_queue_fingers(&q);
    CHECK(f.count == 1 && f.gesture == 1 && f.multi_gesture == 0 && f.x[0] == 100 && f.y[0] == 600);
    meshcore_touch_event_t e;
    meshcore_touch_queue_next(&q, &e);
    CHECK(e.pressed && e.gesture == 1);
    /* A second finger: the same gesture, now a pinch; the tracker hands the
     * press over (release, press), both tagged with that gesture. */
    s[3] = (meshcore_touch_slot_t){.x = 300, .y = 700, .valid = true};
    meshcore_touch_queue_slots(&q, s);
    int slot = meshcore_touch_tracker_pick(&t, s);
    CHECK(slot == 3);
    meshcore_touch_queue_report(&q, slot, 300, 700);
    f = meshcore_touch_queue_fingers(&q);
    CHECK(f.count == 2 && f.gesture == 1 && f.multi_gesture == 1 && f.x[1] == 300 && f.y[1] == 700);
    meshcore_touch_queue_next(&q, &e);
    CHECK(!e.pressed && e.gesture == 1);
    meshcore_touch_queue_next(&q, &e);
    CHECK(e.pressed && e.gesture == 1 && e.x == 300);
    /* A frozen slot does not count as a finger. */
    s[3].stale = true;
    meshcore_touch_queue_slots(&q, s);
    CHECK(meshcore_touch_queue_fingers(&q).count == 1);
    s[3].stale = false;
    /* All up, then one finger: gesture 2, not a pinch. */
    memset(s, 0, sizeof(s));
    meshcore_touch_queue_slots(&q, s);
    meshcore_touch_queue_report(&q, meshcore_touch_tracker_pick(&t, s), 0, 0);
    CHECK(meshcore_touch_queue_fingers(&q).count == 0);
    s[1] = (meshcore_touch_slot_t){.x = 50, .y = 50, .valid = true};
    meshcore_touch_queue_slots(&q, s);
    f = meshcore_touch_queue_fingers(&q);
    CHECK(f.count == 1 && f.gesture == 2 && f.multi_gesture == 1);
    meshcore_touch_queue_slots(&q, NULL); /* no slots at all: nobody */
    CHECK(meshcore_touch_queue_fingers(&q).count == 0);
}

int main(void)
{
    test_fingers();
    test_queue();
    test_tracker();
    test_typing();
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    puts("test_meshcore_touch: OK");
    return EXIT_SUCCESS;
}
