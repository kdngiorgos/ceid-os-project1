CC = gcc
CFLAGS = -Wall -Wextra
LDFLAGS = -lm

all: scheduler_v0 scheduler_v1 scheduler_v2

scheduler_v0: scheduler_v0.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

scheduler_v1: scheduler_v1.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

scheduler_v2: scheduler_v2.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f scheduler_v0 scheduler_v1 scheduler_v2
