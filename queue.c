#include "queue.h"

/**
 * Initializes queue used for port/id tracking (Intended for uint16_t's from 49152-65535)
 */
void init_queue(queue_t *queue) {
    memset(queue, 0, sizeof(queue_t));
    queue->head = 0;
    queue->tail = 0;
    queue->size = 0;
}

/**
 * Pushes a value onto the tail of queue and returns value pushed or -1 if queue is full
 */
int queue_push(queue_t *queue, uint16_t val) {
    if (queue->size == MAX_QUEUE) {
        return -1;
    }

    queue->size++;
    queue->tail = queue->tail % MAX_QUEUE;
    queue->arr[queue->tail++] = val;
    return val;
}

/**
 * Removes value at head of queue and returns it, or returns 0 when empty
 */
uint16_t queue_pop(queue_t *queue) {
    if (queue->size == 0) {
        return 0;
    }

    queue->size--;
    queue->head = queue->head % MAX_QUEUE;
    return queue->arr[queue->head++];
}

/**
 * Returns value at head of queue, or 0 when empty
 */
uint16_t queue_show(queue_t *queue) {
    if (queue->size == 0) {
        return 0;
    }

    queue->head = queue->head % MAX_QUEUE;
    return queue->arr[queue->head];
}

void queue_test() {
    queue_t udp_ports;
    init_queue(&udp_ports);

    for (int i = 1; i <= MAX_QUEUE / 2; i++) {
        printf("pushing %d\n", queue_push(&udp_ports, i));
    }

    while (udp_ports.size > 0) {
        printf("popping %d\n", queue_pop(&udp_ports));
    }

    for (int i = 1; i <= MAX_QUEUE; i++) {
        printf("pushing %d\n", queue_push(&udp_ports, i + MAX_QUEUE / 2));
    }

    while (udp_ports.size > 0) {
        printf("popping %d\n", queue_pop(&udp_ports));
    }
}
