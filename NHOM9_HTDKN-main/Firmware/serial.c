#include "serial.h"
#include <string.h>

static uint8_t txPacket[SERIAL_PACKET_LENGTH];
static uint8_t rxPacket[SERIAL_PACKET_LENGTH];

uint8_t Command[4];
uint8_t Option[3];
uint8_t Data[8];

void SerialInit(CircularBuffer *pCBuffer)
{
    init_buffer(pCBuffer);
    USART_Init();
    USART_DMA_RX_Init(pCBuffer);
    USART_DMA_TX_Init();
}

bool SerialWriteFrame(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData, uint8_t statusByte)
{
    if (!pCommand || !pOption || !pData) {
        return false;
    }

    /* Wait for any previous DMA TX transfer to finish (bounded timeout) */
    uint32_t timeout = 2000000U;
    while (USART_DMA_TX_IsBusy() && (timeout > 0U)) {
        timeout--;
    }
    if (USART_DMA_TX_IsBusy()) {
        return false;
    }

    txPacket[0] = SERIAL_STX;
    memcpy(&txPacket[1], pCommand, 4U);
    memcpy(&txPacket[5], pOption, 3U);
    memcpy(&txPacket[8], pData, 8U);
    txPacket[16] = statusByte;
    txPacket[17] = SERIAL_ETX;

    return USART_DMA_Transmit(txPacket, SERIAL_PACKET_LENGTH);
}

bool SerialWrite(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData)
{
    return SerialWriteFrame(pCommand, pOption, pData, SERIAL_SYN);
}

bool SerialSendAck(const uint8_t *pCommand, const uint8_t *pOption, const uint8_t *pData)
{
    return SerialWriteFrame(pCommand, pOption, pData, SERIAL_ACK);
}

bool SerialSendNak(const uint8_t *pCommand, const uint8_t *pOption)
{
    uint8_t zeroData[8] = {0};
    return SerialWriteFrame(pCommand, pOption, zeroData, SERIAL_NAK);
}

bool SerialSendGraphPoint(const uint8_t *pCommand, uint8_t motorId,
                          uint16_t total, uint16_t index,
                          uint16_t rmsOrZero, int16_t vel, int16_t refVel)
{
    uint8_t opt[3];
    uint8_t payload[8];
    uint16_t uRef = (uint16_t)refVel;
    uint16_t uVel = (uint16_t)vel;

    opt[0] = motorId;
    opt[1] = (uint8_t)((uRef >> 8U) & 0xFFU);
    opt[2] = (uint8_t)(uRef & 0xFFU);

    payload[0] = (uint8_t)((total >> 8U) & 0xFFU);
    payload[1] = (uint8_t)(total & 0xFFU);
    payload[2] = (uint8_t)((index >> 8U) & 0xFFU);
    payload[3] = (uint8_t)(index & 0xFFU);
    payload[4] = (uint8_t)((rmsOrZero >> 8U) & 0xFFU);
    payload[5] = (uint8_t)(rmsOrZero & 0xFFU);
    payload[6] = (uint8_t)((uVel >> 8U) & 0xFFU);
    payload[7] = (uint8_t)(uVel & 0xFFU);

    if (!SerialWriteFrame(pCommand, opt, payload, SERIAL_ACK)) {
        return false;
    }

    /* Wait for DMA TX completion + ~1 ms inter-frame gap (prevents USB-UART burst loss) */
    uint32_t timeout = 2000000U;
    while (USART_DMA_TX_IsBusy() && (timeout > 0U)) {
        timeout--;
    }
    for (volatile uint32_t gap = 0U; gap < 15000U; gap++) {
    }
    return true;
}

bool SerialParse(CircularBuffer *pCBuffer)
{
    uint8_t discard[SERIAL_PACKET_LENGTH];

    if (!pCBuffer) {
        return false;
    }

    while (pCBuffer->count >= SERIAL_PACKET_LENGTH) {
        /* Advance until STX */
        while (pCBuffer->count > 0U) {
            uint8_t headByte = 0U;
            if (!bufferPeek(pCBuffer, &headByte)) {
                return false;
            }
            if (headByte == SERIAL_STX) {
                break;
            }
            bufferPop(pCBuffer, &discard[0]);
        }

        if (pCBuffer->count < SERIAL_PACKET_LENGTH) {
            return false;
        }

        if (!bufferPeekArray(pCBuffer, rxPacket, SERIAL_PACKET_LENGTH)) {
            return false;
        }

        if ((rxPacket[0] == SERIAL_STX) &&
            (rxPacket[17] == SERIAL_ETX) &&
            ((rxPacket[16] == SERIAL_SYN) || (rxPacket[16] == SERIAL_ACK))) {
            memcpy(Command, &rxPacket[1], 4U);
            memcpy(Option,  &rxPacket[5], 3U);
            memcpy(Data,    &rxPacket[8], 8U);
            return bufferPopArray(pCBuffer, discard, SERIAL_PACKET_LENGTH);
        }

        /* Invalid frame: discard false STX byte and resync */
        bufferPop(pCBuffer, &discard[0]);
    }

    return false;
}
