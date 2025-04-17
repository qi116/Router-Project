#ifndef QUEUE_H
#define QUEUE_H

#include <stdbool.h>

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

#endif
