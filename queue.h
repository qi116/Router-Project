#ifndef QUEUE_H
#define QUEUE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_QUEUE 1024

typedef struct {
    int head;
    int tail;
    int size;
    uint16_t arr[MAX_QUEUE];
} queue_t;

void init_queue(queue_t *);
int queue_push(queue_t *, uint16_t);
uint16_t queue_pop(queue_t *);
uint16_t queue_show(queue_t *);
void queue_test();

#endif