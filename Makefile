CC     = gcc
CFLAGS = -g -Wall -Iinclude
LIBS   = -lpthread

SERVER_OBJS = build/server.o build/request.o build/queue.o build/segel.o
CLIENT_OBJS = build/client.o build/segel.o

.PHONY: all test clean

all: build/server build/client public/output.cgi

build/server: $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

build/client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

public/output.cgi: src/output.c
	$(CC) $(CFLAGS) -o $@ $<

build/%.o: src/%.c $(wildcard include/*.h) | build
	$(CC) $(CFLAGS) -c -o $@ $<

build:
	mkdir -p build

test: all
	python3 tests/server_test.py

clean:
	rm -rf build public/output.cgi
