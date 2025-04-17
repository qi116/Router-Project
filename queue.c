#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

/*
Taken from here:
https://www.geeksforgeeks.org/queue-linked-list-implementation/ 
*/

// Define a node in the linked list
typedef struct Node {
    int data;
    struct Node* next;
} Node;

 // Define the queue structure
typedef struct {
    Node* front; // Points to the front of the queue
    Node* rear;  // Points to the rear of the queue
    int size; // Current size of the queue
} Queue;

// Initialize an empty queue
 Queue* createQueue() {
     Queue* queue = (Queue*)malloc(sizeof(Queue));
     if (queue == NULL) {
         fprintf(stderr, "Memory allocation failed\n");
         return NULL;
     }
     queue->front = NULL;
     queue->rear = NULL;
     queue->size = 0;
     return queue;
 }

// Check if the queue is empty
bool isEmpty(Queue* queue) {
    return queue->front == NULL;
}

// Enqueue an element into the queue
void enqueue(Queue* queue, int value) {
    Node* newNode = (Node*) malloc(sizeof(Node));
    if (newNode == NULL) {
         fprintf(stderr, "Memory allocation failed\n");
         return;
     }
    newNode->data = value;
    newNode->next = NULL;

    if (isEmpty(queue)) {
        queue->front = newNode;
        queue->rear = newNode;
    } else {
        queue->rear->next = newNode;
        queue->rear = newNode;
    }
     queue->size++;
}

// Dequeue an element from the queue
int dequeue(Queue* queue) {
    if (isEmpty(queue)) {
        return -1; // Queue is empty
    }
    Node* temp = queue->front;
    int value = temp->data;

    queue->front = queue->front->next;
     queue->size--;

    if (queue->front == NULL) { // If queue becomes empty, update rear
        queue->rear = NULL;
    }

    free(temp);
    return value;
}


// Peek at the front element of the queue
int peek(Queue* queue) {
     if (isEmpty(queue)) {
         return -1; // Queue is empty
     }
    return queue->front->data;
}

// Destroy the queue and free allocated memory
void destroyQueue(Queue* queue) {
    Node* current = queue->front;
    Node* next;
    while (current != NULL) {
        next = current->next;
        free(current);
        current = next;
    }
    free(queue);
}