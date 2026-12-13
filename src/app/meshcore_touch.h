#ifndef MESHCORE_TOUCH_H
#define MESHCORE_TOUCH_H
/* Touch input between a polling task and LVGL (Tab5).
 *
 * LVGL read the touch panel once per frame: with frames of 100 to 200 ms
 * (0.6.4), a quick tap fell between two reads and the key was lost. The
 * firmware polls the panel in a task of its own and puts every press and
 * release in this queue; LVGL takes them all, in order, at its own pace.
 *
 * The tracker picks the finger to follow on panels that report several
 * contacts in slots (ST7121/ST7123): the newest finger wins, so with two
 * thumbs the second key is not lost while the first one is still down, and
 * the finger it replaced is ignored until it lifts (no second press of it).
 *
 * Pure C99: no LVGL, no FreeRTOS. The caller locks the queue (the producer
 * and the consumer are different tasks). */
#include <stdbool.h>
#include <stdint.h>

#define MESHCORE_TOUCH_SLOTS 10
#define MESHCORE_TOUCH_QUEUE 32

typedef struct {
    uint16_t x, y;
    bool valid; /* the panel reports a contact in this slot */
    bool stale; /* the same bytes for too long: a frozen report, not a finger */
} meshcore_touch_slot_t;

typedef struct {
    bool seen[MESHCORE_TOUCH_SLOTS];    /* valid at the previous poll */
    bool ignored[MESHCORE_TOUCH_SLOTS]; /* replaced by a newer finger: ignored until it lifts */
    int current;                        /* slot followed, -1: none */
} meshcore_touch_tracker_t;

void meshcore_touch_tracker_init(meshcore_touch_tracker_t *tracker);
/* One poll of every slot; the slot to follow, or -1 (no finger). */
int meshcore_touch_tracker_pick(meshcore_touch_tracker_t *tracker, const meshcore_touch_slot_t slots[MESHCORE_TOUCH_SLOTS]);

typedef struct {
    uint16_t x, y;
    bool pressed;
    uint32_t gesture; /* the gesture it belongs to (meshcore_touch_fingers_t) */
} meshcore_touch_event_t;

/* Two fingers (0.9.5, pinch to zoom): the panel's first two contacts, and
 * the gesture they belong to. A gesture starts when a finger lands on an
 * empty panel and ends when the last one lifts; multi_gesture is the last
 * gesture that ever had two fingers at once. With it, a press handed over
 * from one finger to the next (the tracker follows the newest) is known to
 * be part of a pinch: no tap, no long press. */
typedef struct {
    unsigned int count;    /* valid, not frozen contacts now (2 at most counted in x, y) */
    uint16_t x[2], y[2];   /* panel coordinates of the first two */
    uint32_t gesture;      /* current gesture, 0: none yet */
    uint32_t multi_gesture; /* last gesture with two fingers, 0: none */
} meshcore_touch_fingers_t;

typedef struct {
    meshcore_touch_event_t events[MESHCORE_TOUCH_QUEUE];
    bool moves[MESHCORE_TOUCH_QUEUE]; /* a move of a finger already down (merged with the next one) */
    unsigned int head, count;
    meshcore_touch_event_t last; /* given to the reader last */
    bool down;                   /* producer side: a finger is down */
    int slot;
    uint16_t x, y;
    unsigned int dropped; /* events lost because the queue was full */
    meshcore_touch_fingers_t fingers; /* producer side, read with meshcore_touch_queue_fingers */
} meshcore_touch_queue_t;

void meshcore_touch_queue_init(meshcore_touch_queue_t *queue);
/* Producer, after each poll: the finger followed (slot -1: none). A finger
 * that replaces another gives a release of the old one, then a press. */
void meshcore_touch_queue_report(meshcore_touch_queue_t *queue, int slot, uint16_t x, uint16_t y);
/* Consumer: the next event, or the last one again when none waits; true if
 * more events wait after this one. */
bool meshcore_touch_queue_next(meshcore_touch_queue_t *queue, meshcore_touch_event_t *event);
/* Producer, after each poll and before meshcore_touch_queue_report: every
 * slot, for the two-finger state (NULL: no contact at all). */
void meshcore_touch_queue_slots(meshcore_touch_queue_t *queue, const meshcore_touch_slot_t slots[MESHCORE_TOUCH_SLOTS]);
/* Consumer: the two-finger state now. */
meshcore_touch_fingers_t meshcore_touch_queue_fingers(const meshcore_touch_queue_t *queue);
#endif
