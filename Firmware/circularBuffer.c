#include "circularBuffer.h"
#include "stm32f4xx.h"

static uint32_t cb_enter_critical(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void cb_exit_critical(uint32_t primask)
{
    __set_PRIMASK(primask);
}

void init_buffer(CircularBuffer *cb)
{
    if (!cb) {
        return;
    }
    uint32_t primask = cb_enter_critical();
    cb->count = 0U;
    cb->head  = 0U;
    cb->tail  = 0U;
    cb_exit_critical(primask);
}

bool bufferPush(CircularBuffer *cb, uint8_t data)
{
    if (!cb) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if (cb->count >= CBUFFER_SIZE) {
        cb_exit_critical(primask);
        return false;
    }
    cb->buffer[cb->head] = data;
    cb->head = (uint16_t)((cb->head + 1U) % CBUFFER_SIZE);
    cb->count++;
    cb_exit_critical(primask);
    return true;
}

bool bufferPushArray(CircularBuffer *cb, const uint8_t *data, uint16_t length)
{
    if (!cb || !data) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if ((cb->count >= CBUFFER_SIZE) || ((uint32_t)length + cb->count > CBUFFER_SIZE)) {
        cb_exit_critical(primask);
        return false;
    }
    for (uint16_t i = 0U; i < length; i++) {
        cb->buffer[cb->head] = data[i];
        cb->head = (uint16_t)((cb->head + 1U) % CBUFFER_SIZE);
        cb->count++;
    }
    cb_exit_critical(primask);
    return true;
}

bool bufferPop(CircularBuffer *cb, uint8_t *data)
{
    if (!cb || !data) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if (cb->count == 0U) {
        cb_exit_critical(primask);
        return false;
    }
    *data = cb->buffer[cb->tail];
    cb->tail = (uint16_t)((cb->tail + 1U) % CBUFFER_SIZE);
    cb->count--;
    cb_exit_critical(primask);
    return true;
}

bool bufferPopArray(CircularBuffer *cb, uint8_t *data, uint16_t length)
{
    if (!cb || !data) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if ((cb->count == 0U) || (length > cb->count)) {
        cb_exit_critical(primask);
        return false;
    }
    for (uint16_t i = 0U; i < length; i++) {
        data[i] = cb->buffer[cb->tail];
        cb->tail = (uint16_t)((cb->tail + 1U) % CBUFFER_SIZE);
        cb->count--;
    }
    cb_exit_critical(primask);
    return true;
}

bool bufferPeek(CircularBuffer *cb, uint8_t *data)
{
    if (!cb || !data) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if (cb->count == 0U) {
        cb_exit_critical(primask);
        return false;
    }
    *data = cb->buffer[cb->tail];
    cb_exit_critical(primask);
    return true;
}

bool bufferPeekArray(CircularBuffer *cb, uint8_t *data, uint16_t length)
{
    if (!cb || !data) {
        return false;
    }
    uint32_t primask = cb_enter_critical();
    if ((cb->count == 0U) || (cb->count < length)) {
        cb_exit_critical(primask);
        return false;
    }
    for (uint16_t i = 0U; i < length; i++) {
        uint16_t index = (uint16_t)((cb->tail + i) % CBUFFER_SIZE);
        data[i] = cb->buffer[index];
    }
    cb_exit_critical(primask);
    return true;
}
