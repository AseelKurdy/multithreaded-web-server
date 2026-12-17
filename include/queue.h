#ifndef __QUEUE_H__
#define __QUEUE_H__
#include <stdlib.h>
#include <sys/time.h>

typedef struct Node Node;
typedef struct timeval timeval;
typedef struct Queue Queue;

Node* createNode(int data);

Queue* initQueue(); 

void enqueue(Queue* queue, int data, timeval* arrivalTime, timeval* dispatchTime);

int dequeue(Queue* queue, timeval* arrivalTime, timeval* dispatchTime);

int isEmpty(Queue* queue);

int getQueueSize(Queue* queue);

void removeByFd(Queue* queue, int fd);

int dequeueByIndex(Queue* queue, int nodeIndex);

#endif
