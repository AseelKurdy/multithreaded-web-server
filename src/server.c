#include "segel.h"
#include "request.h"
#include "queue.h"
#include <pthread.h>

// 
// server.c: A very, very simple web server
//
// To run:
//  ./server <portnum (above 2000)>
//
// Repeatedly handles HTTP requests sent to this port number.
// Most of the work is done within routines written in request.c
//

pthread_mutex_t QueueLock;
pthread_cond_t noRegWaitingRequests;
pthread_cond_t noVipWaitingRequests;
pthread_cond_t noAvilableBuffers;
pthread_cond_t queueNotEmpty;
pthread_cond_t vipRequestRunning;
pthread_cond_t skippedRequestIsWaiting;

Queue* regWaitQueue;
Queue* regRunningQueue;
Queue* vipWaitQueue;
Queue* vipRunningQueue;

int reqQueueMaxSize;
int realReqNum = 0;
int skippedWait = 0;
int skippedRun = 0;

typedef enum policy{
    block,
    drop_tail,
    drop_head,
    block_flush,
    drop_random
} policy;

void BHandler(int newConnectFd, timeval newArrival){
	while (getQueueSize(regWaitQueue) + getQueueSize(regRunningQueue) 
				+ getQueueSize(vipWaitQueue) + getQueueSize(vipRunningQueue) >= reqQueueMaxSize){
		pthread_cond_wait(&noAvilableBuffers, &QueueLock);
	}
		
	if(getRequestMetaData(newConnectFd)){
		realReqNum++;
		enqueue(vipWaitQueue, newConnectFd, &newArrival, NULL);
		pthread_cond_signal(&noVipWaitingRequests);
	}
	else{
		enqueue(regWaitQueue, newConnectFd, &newArrival, NULL);
		pthread_cond_signal(&noRegWaitingRequests);
	}
}

void DtHandler(int newConnectFd, timeval newArrival){
	if(getRequestMetaData(newConnectFd)){
		if(getQueueSize(regWaitQueue) == 0){
			BHandler(newConnectFd, newArrival);
		}
		else{
			int oldConnectFd = dequeueByIndex(regWaitQueue, getQueueSize(regWaitQueue) - 1);
			Close(oldConnectFd);
			gettimeofday(&newArrival, NULL);
			realReqNum++;
			enqueue(vipWaitQueue, newConnectFd, &newArrival, NULL);
			pthread_cond_signal(&noVipWaitingRequests);
		}
	}
    else{
		Close(newConnectFd);
	}
}

void DhHandler(int newConnectFd, timeval newArrival){
	if(getQueueSize(regWaitQueue) == 0){
		BHandler(newConnectFd, newArrival);
	}
	else{
		timeval oldArrival;
		timeval oldDispatch;
		int oldConnectFd = dequeue(regWaitQueue, &oldArrival, &oldDispatch);
		Close(oldConnectFd);
		if(getRequestMetaData(newConnectFd)){
			gettimeofday(&newArrival, NULL);
			realReqNum++;
			enqueue(vipWaitQueue, newConnectFd, &newArrival, NULL);
			pthread_cond_signal(&noVipWaitingRequests);
		}
		else{
			gettimeofday(&newArrival, NULL);
			enqueue(regWaitQueue, newConnectFd, &newArrival, NULL);
			pthread_cond_signal(&noRegWaitingRequests);
		}
	}
}

void BfHandler(int newConnectFd, timeval newArrival){
    while (getQueueSize(regWaitQueue) + getQueueSize(regRunningQueue) 
				+ getQueueSize(vipWaitQueue) + getQueueSize(vipRunningQueue) != 0){
        pthread_cond_wait(&queueNotEmpty, &QueueLock);
    }
    if(getRequestMetaData(newConnectFd)){
		gettimeofday(&newArrival, NULL);
		realReqNum++;
		enqueue(vipWaitQueue, newConnectFd, &newArrival, NULL);
		pthread_cond_signal(&noVipWaitingRequests);
	}
	else{
		Close(newConnectFd);
	}
   
}

void DrHandler(int newConnectFd, timeval newArrival){
    if (getQueueSize(regWaitQueue) == 0){
		BHandler(newConnectFd, newArrival);
    }
    else{
		int oldConnectFd;
		int numReqToDrop = ceil(getQueueSize(regWaitQueue) / 2);
		for (int i = 0; i < numReqToDrop; i++){
			int randIdx = rand() % getQueueSize(regWaitQueue);
			oldConnectFd = dequeueByIndex(regWaitQueue, randIdx);
			Close(oldConnectFd);
		}
		if(getRequestMetaData(newConnectFd)){
			gettimeofday(&newArrival,NULL);
			realReqNum++;
			enqueue(vipWaitQueue, newConnectFd, &newArrival, NULL);
			pthread_cond_signal(&noVipWaitingRequests);
		}
		else{
			gettimeofday(&newArrival,NULL);
			enqueue(regWaitQueue, newConnectFd, &newArrival, NULL);
			pthread_cond_signal(&noRegWaitingRequests);
		}
	}
}

void* runVipThread(void* ptr){
	threads_stats t = malloc(sizeof(threads_stats));
	t->id = *((int*)ptr);
	t->stat_req = 0;
	t->dynm_req = 0;
	t->total_req = 0;
	
	while(1){
		pthread_mutex_lock(&QueueLock);
		while (getQueueSize(vipWaitQueue) == 0){
            pthread_cond_wait(&noVipWaitingRequests, &QueueLock);
        }
        while(skippedWait > 0){
			pthread_cond_wait(&skippedRequestIsWaiting, &QueueLock);
		}
		
		struct timeval arrival, dispatch, tempTime;
		dispatch.tv_sec = 0; dispatch.tv_usec = 0;
		arrival.tv_sec = 0; arrival.tv_usec = 0;
		tempTime.tv_sec = 0; tempTime.tv_usec = 0;
		
		int connectFd = dequeue(vipWaitQueue, &arrival, &dispatch);
		enqueue(vipRunningQueue, connectFd, &arrival, &dispatch);
		pthread_mutex_unlock(&QueueLock);
		t->total_req++;
		gettimeofday(&tempTime, NULL);
		timersub(&tempTime, &arrival, &dispatch);
		// only for demostration purpuse
		int stam = 0;
		requestHandle(connectFd, arrival, dispatch, t, &stam);
		pthread_mutex_lock(&QueueLock);
		pthread_cond_signal(&noAvilableBuffers);
		
        removeByFd(vipRunningQueue, connectFd);
        if (getQueueSize(regWaitQueue) + getQueueSize(regRunningQueue)
            + getQueueSize(vipWaitQueue) + getQueueSize(vipRunningQueue) == 0){
            pthread_cond_signal(&queueNotEmpty);
        }
        
        realReqNum--;
        pthread_cond_signal(&vipRequestRunning);
        pthread_mutex_unlock(&QueueLock);
		
		Close(connectFd);
	}
	free(t);
	return NULL;
}

void* runRegThread(void* ptr){
	threads_stats t = malloc(sizeof(threads_stats));
	t->id = *((int*)ptr);
	t->stat_req = 0;
	t->dynm_req = 0;
	t->total_req = 0;
	
	while(1){
		pthread_mutex_lock(&QueueLock);
		while (getQueueSize(regWaitQueue) == 0){
            pthread_cond_wait(&noRegWaitingRequests, &QueueLock);
        }
        while (realReqNum > 0){
			pthread_cond_wait(&vipRequestRunning, &QueueLock);
		}
		
		struct timeval arrival, dispatch, tempTime;
		dispatch.tv_sec = 0; dispatch.tv_usec = 0;
		arrival.tv_sec = 0; arrival.tv_usec = 0;
		tempTime.tv_sec = 0; tempTime.tv_usec = 0;
		
		int connectFd;
		int skipped = 0;
		if(skippedWait > 0){
			connectFd = dequeueByIndex(regWaitQueue, getQueueSize(regWaitQueue) - 1);
			skippedWait--;
			skipped = 1;
		}
		else{
			connectFd = dequeue(regWaitQueue, &arrival, &dispatch);
		}
		enqueue(regRunningQueue, connectFd, &arrival, &dispatch);
		pthread_mutex_unlock(&QueueLock);
		t->total_req++;
		gettimeofday(&tempTime, NULL);
		timersub(&tempTime, &arrival, &dispatch);
		// only for demostration purpuse
		requestHandle(connectFd, arrival, dispatch, t, &skippedWait);
		pthread_mutex_lock(&QueueLock);
		if(skipped){
			pthread_cond_signal(&skippedRequestIsWaiting);
		}
		pthread_cond_signal(&noAvilableBuffers);
		
        removeByFd(regRunningQueue, connectFd);
        if (getQueueSize(regWaitQueue) + getQueueSize(regRunningQueue)
            + getQueueSize(vipWaitQueue) + getQueueSize(vipRunningQueue) == 0){
            pthread_cond_signal(&queueNotEmpty);
        }
        
        pthread_mutex_unlock(&QueueLock);
		
		Close(connectFd);
	}
	free(t);
	return NULL;
}

policy retPolicy(char* str){
	if (strcmp(str, "block") == 0){
        return block;
    }
    if (strcmp(str, "dt") == 0){
        return drop_tail;
    }
    if (strcmp(str, "dh") == 0){
        return drop_head;
    }
    if (strcmp(str, "bf") == 0){
        return block_flush;
    }
    if (strcmp(str, "random") == 0){
		return drop_random;
	}
    fprintf(stderr, "Usage: invalid policy\n");
	exit(1);	
}

void checkValidity(int *port, int *threadsNum, int *sizeQueue){
	if(*port <= 1024){
		fprintf(stderr, "Usage: invalid port\n");
		exit(1);
	}
	if(*threadsNum <= 0){
		fprintf(stderr, "Usage: invalid threads number\n");
		exit(1);
	}
	if(*sizeQueue <= 0){
		fprintf(stderr, "Usage: invalid queue size\n");
		exit(1);
	}
}

// HW3: Parse the new arguments too
void getargs(int *port, int argc, char *argv[], int *threadsNum, int *sizeQueue, policy *schedalg)
{
    if (argc < 5) {
		fprintf(stderr, "Usage: %s <port> <threads> <queue_size> <schedalg>\n", argv[0]);
		exit(1);
    }
    
    *port = atoi(argv[1]);
    *threadsNum = atoi(argv[2]);
    *sizeQueue = atoi(argv[3]);
    *schedalg = retPolicy(argv[4]);
    
    checkValidity(port, threadsNum, sizeQueue);
}

int main(int argc, char *argv[])
{

    int listenfd, connfd, port, clientlen, threadsNum;
    struct sockaddr_in clientaddr;
    policy schedalg;

    getargs(&port, argc, argv, &threadsNum, &reqQueueMaxSize, &schedalg);
    pthread_mutex_init(&QueueLock, NULL);
    pthread_cond_init(&noRegWaitingRequests, NULL);
    pthread_cond_init(&noVipWaitingRequests, NULL);
    pthread_cond_init(&noAvilableBuffers, NULL);
    pthread_cond_init(&queueNotEmpty, NULL);
    pthread_cond_init(&skippedRequestIsWaiting, NULL);

	pthread_t* arrayOfThreads = (pthread_t*)malloc(sizeof(pthread_t)*(threadsNum + 1));
    int* indexesOfThreads = (int*)malloc(sizeof(int)*(threadsNum + 1));
    
    regRunningQueue = initQueue();
    regWaitQueue = initQueue();
    vipRunningQueue = initQueue();
    vipWaitQueue = initQueue();
    
    indexesOfThreads[0] = 0;
    pthread_create(arrayOfThreads, NULL, runVipThread, indexesOfThreads);
    
    for (int i = 1; i <= threadsNum; i++){
        indexesOfThreads[i] = i;
        pthread_create(arrayOfThreads + i, NULL, runRegThread, indexesOfThreads + i);
    }
    
    //
    // HW3: Create some threads...
    //

	timeval reqArrivalTime;
    listenfd = Open_listenfd(port);
    
    while (1) {
		clientlen = sizeof(clientaddr);
		connfd = Accept(listenfd, (SA *)&clientaddr, (socklen_t *) &clientlen);
	
		pthread_mutex_lock(&QueueLock);
		
        if(getQueueSize(regWaitQueue) + getQueueSize(regRunningQueue) + 
			getQueueSize(vipWaitQueue) + getQueueSize(vipRunningQueue) < reqQueueMaxSize){
            gettimeofday(&reqArrivalTime, NULL);
            if(getRequestMetaData(connfd)){ //vip request	
				realReqNum++;
				enqueue(vipWaitQueue,connfd,&reqArrivalTime, NULL);
				pthread_cond_signal(&noVipWaitingRequests);
			}
			else{ // regular request
				enqueue(regWaitQueue,connfd,&reqArrivalTime, NULL);
				pthread_cond_signal(&noRegWaitingRequests);
			}       
        }
        else{
			gettimeofday(&reqArrivalTime, NULL);
            switch (schedalg){
            case block:
                BHandler(connfd, reqArrivalTime);
                break;
            case drop_tail:
                DtHandler(connfd, reqArrivalTime);
                break;
            case drop_head:
                DhHandler(connfd, reqArrivalTime);
                break;
            case block_flush:
                BfHandler(connfd, reqArrivalTime);
                break;
            default:
                DrHandler(connfd, reqArrivalTime);
                break;
            }
        }
        
        pthread_mutex_unlock(&QueueLock);
		
		// 
		// HW3: In general, don't handle the request in the main thread.
		// Save the relevant info in a buffer and have one lof the worker threads 
		// do the work. 
		// 
		// only for demostration purpuse:
		
    }
    return 0;
}



    


 
