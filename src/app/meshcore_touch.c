#include "meshcore_touch.h"
#include <string.h>

void meshcore_touch_tracker_init(meshcore_touch_tracker_t *tracker)
{
    memset(tracker, 0, sizeof(*tracker));
    tracker->current = -1;
}

int meshcore_touch_tracker_pick(meshcore_touch_tracker_t *tracker, const meshcore_touch_slot_t slots[MESHCORE_TOUCH_SLOTS])
{
    int newest = -1, first = -1;
    for (int i = 0; i < MESHCORE_TOUCH_SLOTS; ++i) {
        if (!slots[i].valid) {
            tracker->seen[i] = false;
            tracker->ignored[i] = false; /* lifted: a later contact here is a new finger */
            continue;
        }
        bool usable = !slots[i].stale && !tracker->ignored[i];
        if (usable && !tracker->seen[i] && newest < 0)
            newest = i;
        if (usable && first < 0)
            first = i;
        tracker->seen[i] = true;
    }
    int c = tracker->current;
    bool keep = c >= 0 && slots[c].valid && !slots[c].stale && !tracker->ignored[c];
    if (newest >= 0 && newest != c) {
        if (keep)
            tracker->ignored[c] = true;
        tracker->current = newest;
    } else if (!keep) {
        tracker->current = first;
    }
    return tracker->current;
}

void meshcore_touch_queue_init(meshcore_touch_queue_t *queue)
{
    memset(queue, 0, sizeof(*queue));
    queue->slot = -1;
}

static void push(meshcore_touch_queue_t *q, uint16_t x, uint16_t y, bool pressed, bool move)
{
    if (move && q->count > 0) {
        unsigned int tail = (q->head + q->count - 1) % MESHCORE_TOUCH_QUEUE;
        if (q->moves[tail]) { /* the reader has not seen the last move yet: this one replaces it */
            q->events[tail].x = x;
            q->events[tail].y = y;
            return;
        }
    }
    if (q->count == MESHCORE_TOUCH_QUEUE) { /* full: the oldest goes */
        q->head = (q->head + 1) % MESHCORE_TOUCH_QUEUE;
        --q->count;
        ++q->dropped;
    }
    unsigned int at = (q->head + q->count) % MESHCORE_TOUCH_QUEUE;
    q->events[at] = (meshcore_touch_event_t){.x = x, .y = y, .pressed = pressed, .gesture = q->fingers.gesture};
    q->moves[at] = move;
    ++q->count;
}

void meshcore_touch_queue_report(meshcore_touch_queue_t *queue, int slot, uint16_t x, uint16_t y)
{
    if (slot < 0) {
        if (queue->down)
            push(queue, queue->x, queue->y, false, false);
        queue->down = false;
        queue->slot = -1;
        return;
    }
    if (!queue->down) {
        push(queue, x, y, true, false);
    } else if (slot != queue->slot) {
        push(queue, queue->x, queue->y, false, false); /* the replaced finger lifts here */
        push(queue, x, y, true, false);
    } else if (x != queue->x || y != queue->y) {
        push(queue, x, y, true, true);
    }
    queue->down = true;
    queue->slot = slot;
    queue->x = x;
    queue->y = y;
}

bool meshcore_touch_queue_next(meshcore_touch_queue_t *queue, meshcore_touch_event_t *event)
{
    if (queue->count > 0) {
        queue->last = queue->events[queue->head];
        queue->head = (queue->head + 1) % MESHCORE_TOUCH_QUEUE;
        --queue->count;
    }
    *event = queue->last;
    return queue->count > 0;
}

void meshcore_touch_queue_slots(meshcore_touch_queue_t *q, const meshcore_touch_slot_t slots[MESHCORE_TOUCH_SLOTS])
{
    meshcore_touch_fingers_t *f = &q->fingers;
    unsigned int count = 0;
    for (int i = 0; slots != NULL && i < MESHCORE_TOUCH_SLOTS; ++i) {
        if (!slots[i].valid || slots[i].stale)
            continue;
        if (count < 2) {
            f->x[count] = slots[i].x;
            f->y[count] = slots[i].y;
        }
        ++count;
    }
    if (count > 0 && f->count == 0)
        ++f->gesture; /* a finger on an empty panel: a new gesture */
    if (count >= 2)
        f->multi_gesture = f->gesture;
    f->count = count;
}

meshcore_touch_fingers_t meshcore_touch_queue_fingers(const meshcore_touch_queue_t *q) { return q->fingers; }
