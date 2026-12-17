#include "queue.h"
#include "segel.h"

struct Node {
    int reqNum ;
    timeval ArrivalTime;
    timeval DispatchTime;
    Node* next;
};

struct Queue {
    Node* headNode;
    Node* rearNode;
    int size;
};

Node* createNode(int data) {
    Node* newNode = (Node*)malloc(sizeof(Node));
    if (newNode != NULL) {
        newNode->reqNum = data;
        newNode->next = NULL;
    }
    return newNode;
}

Queue* initQueue() {
    Queue* newQueue = (Queue*)malloc(sizeof(Queue));
    if (newQueue != NULL) {
		newQueue->size = 0;
        newQueue->headNode = NULL;
        newQueue->rearNode = NULL;
    }
    return newQueue;
} 

void enqueue(Queue* queue, int data, timeval* arrivalTime, timeval* dispatchTime){
    Node* newNode = createNode(data);
    
    if (dispatchTime){
        newNode->DispatchTime = *dispatchTime;
    }
    if (arrivalTime){
        newNode->ArrivalTime = *arrivalTime;
    }
    
    if (newNode != NULL) {
        if (isEmpty(queue)) {
			queue->rearNode = newNode;
            queue->headNode = newNode;
        } 
        else {
            queue->rearNode->next = newNode;
            queue->rearNode = newNode;
        }
        queue->size++;
        return;
    }
}

int dequeue(Queue* queue,timeval* arrivalTime, timeval* dispatchTime){
    if (isEmpty(queue)) {
        return -1;
    } 
    else {
        Node* tempQueue = queue->headNode;
        int data = tempQueue->reqNum;
        *dispatchTime = tempQueue->DispatchTime;
        *arrivalTime = tempQueue->ArrivalTime;
       
        queue->headNode = queue->headNode->next;
        if (queue->size == 1) {
            queue->rearNode = NULL;
        }
        free(tempQueue);
        queue->size--;
        return data;
    }
}

int isEmpty(Queue* queue) {
    return queue->size == 0;
}

int getQueueSize(Queue* queue) {
    return queue->size;
}

void removeByFd(Queue* queue, int fd) {
    if (isEmpty(queue)) {
        return;
    }

    Node* currentNode = queue->headNode;
    Node* previousNode = NULL;

    while (currentNode != NULL && currentNode->reqNum != fd) {
        previousNode = currentNode;
        currentNode = currentNode->next;
    }

    if (currentNode == NULL) {
        return;
    }

    if (previousNode == NULL) {
        queue->headNode = currentNode->next;
    } 
    else {
        previousNode->next = currentNode->next;
    }

    if (currentNode == queue->rearNode) {
        queue->rearNode = previousNode;
    }
    
    queue->size--;
    free(currentNode);
}

int dequeueByIndex(Queue* queue, int nodeIndex) {
    if (isEmpty(queue) || nodeIndex < 0 || nodeIndex >= queue->size) {
        return -1;
    }

    Node* currentNode = queue->headNode;
    Node* previousNode = NULL;

    for (int i = 0; i < nodeIndex; i++) {
        previousNode = currentNode;
        currentNode = currentNode->next;
    }

    if (currentNode == NULL) {
        return -1;
    }
    
    int connectFd = currentNode->reqNum;
    
    if (previousNode == NULL) {
        queue->headNode = currentNode->next;
    } else {
        previousNode->next = currentNode->next;
    }

    if (currentNode == queue->rearNode) {
        queue->rearNode = previousNode;
    }

    free(currentNode);
    queue->size--;
    return connectFd;
}


 
