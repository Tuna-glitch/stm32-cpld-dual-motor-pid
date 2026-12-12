#ifndef _CB_H
#define _CB_H

#include <stdint.h>
#include <stdbool.h>

#define CBUFFER_SIZE 1024U

typedef struct {
    volatile uint8_t buffer[CBUFFER_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
    volatile uint16_t count;
} CircularBuffer;

void init_buffer(CircularBuffer *cb);
bool bufferPush(CircularBuffer *cb, uint8_t data);
bool bufferPushArray(CircularBuffer *cb, const uint8_t *data, uint16_t length);
bool bufferPop(CircularBuffer *cb, uint8_t *data);
bool bufferPopArray(CircularBuffer *cb, uint8_t *data, uint16_t length);
bool bufferPeek(CircularBuffer *cb, uint8_t *data);
bool bufferPeekArray(CircularBuffer *cb, uint8_t *data, uint16_t length);

#endif
