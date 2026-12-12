#ifndef _SERIAL_H
#define _SERIAL_H

#include "usart.h"
#include <stdint.h>
#include <stdbool.h>

#define SERIAL_STX           0x02U
#define SERIAL_ETX           0x03U
#define SERIAL_ACK           0x06U
#define SERIAL_NAK           0x15U
#define SERIAL_SYN           0x16U
#define SERIAL_PACKET_LENGTH 18U

extern uint8_t Command[4];
extern uint8_t Option[3];
extern uint8_t Data[8];

void SerialInit(CircularBuffer *pCBuffer);
bool SerialParse(CircularBuffer *pCBuffer);
bool SerialWrite(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData);
bool SerialWriteFrame(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData, uint8_t statusByte);
bool SerialSendAck(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData);
bool SerialSendNak(const uint8_t *pCommand, const uint8_t *pOption);
bool SerialSendGraphPoint(const uint8_t *pCommand, uint8_t motorId,
                          uint16_t total, uint16_t index,
                          uint16_t rmsOrZero, int16_t vel, int16_t refVel);

#endif
