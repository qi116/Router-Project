#ifndef QUEUE_H
#define QUEUE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

// queue for dhcp stuff

typedef struct Node {
    int data; 
    struct Node* next;
} Node;

typedef struct {
    Node* front;
    Node* rear; 
    int size;
} Queue;

Queue* createQueue();
bool isEmpty(Queue* queue);
void enqueue(Queue* queue, int value);
int dequeue(Queue* queue);
int peek(Queue* queue);
void destroyQueue(Queue* queue);

// queue for nat_table stuff

#define MAX_QUEUE 16384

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
bool queue_remove(queue_t *, uint16_t);
void queue_test();

#endif
