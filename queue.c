#include "queue.h"

/*
Taken from here:
https://www.geeksforgeeks.org/queue-linked-list-implementation/ 
*/

// // Define a node in the linked list
// typedef struct Node {
//     int data;
//     struct Node* next;
// } Node;

//  // Define the queue structure
// typedef struct {
//     Node* front; // Points to the front of the queue
//     Node* rear;  // Points to the rear of the queue
//     int size; // Current size of the queue
// } Queue;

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
 * Removes specific entry in the queue if it exists
 */

bool queue_remove(queue_t *queue, uint16_t port) {
    if (queue->size == 0) return 0;

    queue->head %= MAX_QUEUE;
    queue->tail %= MAX_QUEUE;

    // int i = queue->head;
    int found = -1;

    // Search for the element
    for (int count = 0; count < queue->size; count++) {
        int index = (queue->head + count) % MAX_QUEUE;
        if (queue->arr[index] == port) {
            found = index;
            break;
        }
    }

    if (found == -1) {
        return false; // Not found
    }

    // Shift elements left from found to tail
    int next;
    for (int count = 0; count < queue->size - 1; count++) {
        int curr = (found + count) % MAX_QUEUE;
        next = (curr + 1) % MAX_QUEUE;
        if (next == queue->tail) break;
        queue->arr[curr] = queue->arr[next];
    }

    // Update tail and size
    queue->tail = (queue->tail - 1 + MAX_QUEUE) % MAX_QUEUE;
    queue->size--;

    return true;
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
