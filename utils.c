// utils.c
#include "globals.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include <arpa/inet.h>
#include <netinet/ip.h> // For struct iphdr

/**
 * Exits the program and closes the router
 */

void exit_router(int sig) {
    printf("\nCaught SIGINT (Ctrl+C), exiting cleanly!\n");
    // disable the firewall
    system("ufw disable");
    // free the socket descriptors
    close(insocket);
    close(outsocket);
    // exit the program
    exit(0);
}

void convert_id_to_ip(unsigned short id, struct iphdr *ip_hdr, bool src) {
    /* 
    function to convert an id to an IP address. Assumes we store address in last octet. May need to modify 
    */

    char* ip_str = (char*)malloc(16);
    if (!ip_str) {
        perror("Memory allocation failed");
        exit(1);
    }

    snprintf(ip_str, 16, "10.0.0.%hu", id);

    if (src) {
    // converts character to src address 
        if (inet_pton(AF_INET, ip_str, &(ip_hdr->saddr)) != 1) {
            perror("inet_pton failed");
            free(ip_str);  // Clean up memory on failure
            exit(1);
        }
        // Make sure to convert back to to network byte order 
        ip_hdr->saddr = htonl(ip_hdr->saddr);
    }
    else {
        if (inet_pton(AF_INET, ip_str, &(ip_hdr->daddr)) != 1) {
            perror("inet_pton failed");
            free(ip_str);
            exit(1);
        }
        ip_hdr->daddr = htonl(ip_hdr->daddr);
    }
    free(ip_str); // Clean up memory
}


uint16_t ones_complement_checksum(const void *data, int data_len) {
    uint32_t checksum = 0;
    const uint8_t *byte_ptr = (const uint8_t *)data;
    int i;

    // Process 16-bit words in big-endian order
    for (i = 0; i + 1 < data_len; i += 2) {

        // The array is a single byte array so we on access we get a single byte
        // This basically adds padding appends it to the next element element
        // Need to do this since we have uneven array
        uint16_t word = ((uint16_t)byte_ptr[i] << 8) | byte_ptr[i + 1];
        checksum += word;
    }

    // odd byte (if present)
    if (i < data_len) {
        uint16_t last_byte = (uint16_t)byte_ptr[i] << 8;  // zero-padding
        checksum += last_byte;
    }

    // Fold 32-bit sum to 16-bit by continuously adding carry bit 
    while (checksum >> 16) {
        checksum = (checksum & 0xFFFF) + (checksum >> 16);
    }

    uint16_t result = (uint16_t)~checksum; // ones complement

    // If result is 0, return all-ones form of zero
    if (result == 0) {
        return 0xFFFF;
    }
    return result;
}


 
/*

This is an implmementation of a hash table:
 https://www.geeksforgeeks.org/implementation-of-hash-table-in-c-using-separate-chaining/
I would rather use this for NAT translation because if I implement my own 
I'm literally just going to end up copying and pasting this anyways

*/

// Linked List node
struct node {
 
    // key is string
    char* key;
 
    // value is also string
    char* value;
    struct node* next;
};
 
// like constructor
void setNode(struct node* node, char* key, char* value)
{
    node->key = key;
    node->value = value;
    node->next = NULL;
    return;
};
 
struct hashMap {
 
    // Current number of elements in hashMap
    // and capacity of hashMap
    int numOfElements, capacity;
 
    // hold base address array of linked list
    struct node** arr;
};
 
// like constructor
void initializeHashMap(struct hashMap* mp)
{
 
    // Default capacity in this case
    mp->capacity = 100;
    mp->numOfElements = 0;
 
    // array of size = 1
    mp->arr = (struct node**)malloc(sizeof(struct node*)
                                    * mp->capacity);
    return;
}
 
int hashFunction(struct hashMap* mp, char* key)
{
    int bucketIndex;
    int sum = 0, factor = 31;
    for (unsigned long i = 0; i < strlen(key); i++) {
 
        // sum = sum + (ascii value of
        // char * (primeNumber ^ x))...
        // where x = 1, 2, 3....n
        sum = ((sum % mp->capacity)
               + (((int)key[i]) * factor) % mp->capacity)
              % mp->capacity;
 
        // factor = factor * prime
        // number....(prime
        // number) ^ x
        factor = ((factor % __INT16_MAX__)
                  * (31 % __INT16_MAX__))
                 % __INT16_MAX__;
    }
 
    bucketIndex = sum;
    return bucketIndex;
}
 
void insert(struct hashMap* mp, char* key, char* value)
{
 
    // Getting bucket index for the given
    // key - value pair
    int bucketIndex = hashFunction(mp, key);
    struct node* newNode = (struct node*)malloc(
 
        // Creating a new node
        sizeof(struct node));
 
    // Setting value of node
    setNode(newNode, key, value);
 
    // Bucket index is empty....no collision
    if (mp->arr[bucketIndex] == NULL) {
        mp->arr[bucketIndex] = newNode;
    }
 
    // Collision
    else {
 
        // Adding newNode at the head of
        // linked list which is present
        // at bucket index....insertion at
        // head in linked list
        newNode->next = mp->arr[bucketIndex];
        mp->arr[bucketIndex] = newNode;
    }
    return;
}
 
void delete (struct hashMap* mp, char* key)
{
 
    // Getting bucket index for the
    // given key
    int bucketIndex = hashFunction(mp, key);
 
    struct node* prevNode = NULL;
 
    // Points to the head of
    // linked list present at
    // bucket index
    struct node* currNode = mp->arr[bucketIndex];
 
    while (currNode != NULL) {
 
        // Key is matched at delete this
        // node from linked list
        if (strcmp(key, currNode->key) == 0) {
 
            // Head node
            // deletion
            if (currNode == mp->arr[bucketIndex]) {
                mp->arr[bucketIndex] = currNode->next;
            }
 
            // Last node or middle node
            else {
                prevNode->next = currNode->next;
            }
            free(currNode);
            break;
        }
        prevNode = currNode;
        currNode = currNode->next;
    }
    return;
}
 
char* search(struct hashMap* mp, char* key)
{
 
    // Getting the bucket index
    // for the given key
    int bucketIndex = hashFunction(mp, key);
 
    // Head of the linked list
    // present at bucket index
    struct node* bucketHead = mp->arr[bucketIndex];
    while (bucketHead != NULL) {
 
        // Key is found in the hashMap
        if (bucketHead->key == key) {
            return bucketHead->value;
        }
        bucketHead = bucketHead->next;
    }
 
    // If no key found in the hashMap
    // equal to the given key
    char* errorMssg = (char*)malloc(sizeof(char) * 25);
    errorMssg = "Oops! No data found.\n";
    return errorMssg;
}