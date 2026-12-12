#include "main.h"
#include "serial.h"
#include "motor.h"
#include "timer.h"
#include "stm32f4xx.h"
#include <string.h>

/* Using FMAX2 board designed by Dr.Hao */
#define FMAX2

#define SNAPSHOT_BUF_MAX ((MOTOR_RMS_POINTS > MOTOR_TUNING_POINTS) ? MOTOR_RMS_POINTS : MOTOR_TUNING_POINTS)

static CircularBuffer CBuffer;
static uint16_t g_txTunBuf[MOTOR_TUNING_POINTS];
static int16_t  g_txSampleBuf[SNAPSHOT_BUF_MAX];
static int16_t  g_txRefBuf[SNAPSHOT_BUF_MAX];

static float decode_kd_value(uint8_t intPart, uint8_t fracPart, uint8_t expByte)
{
    float scale = 1.0f;
    uint8_t maxExp = (expByte > 6U) ? 6U : expByte;
    for (uint8_t i = 0U; i < maxExp; i++) {
        scale *= 10.0f;
    }
    return (float)intPart + ((float)fracPart / scale);
}

static void handle_command(void)
{
    uint8_t motorId = Option[0];  // xu li 7 lenh giao thuc 18byte tung kenh motorID
    if ((motorId != MOTOR_1) && (motorId != MOTOR_2)) {  
        SerialSendNak(Command, Option);
        return; 
    }
		// cai dat thong so dong co
    if (memcmp(Command, "MSET", 4U) == 0) {
        uint16_t ppr          = (uint16_t)(((uint16_t)Data[0] << 8U) | Data[1]);
        uint16_t gearRatioX10 = (uint16_t)(((uint16_t)Data[2] << 8U) | Data[3]);
        uint16_t rpmMax       = (uint16_t)(((uint16_t)Data[4] << 8U) | Data[5]);
        if (Motor_SetSpecs(motorId, ppr, gearRatioX10, rpmMax, Option[1])) {
            SerialSendAck(Command, Option, Data);
        } else {
            SerialSendNak(Command, Option);
        }
    } else if (memcmp(Command, "SPID", 4U) == 0) {   // giai ma Kp,Ki,Kd
        float kp = (float)Data[0] + ((float)Data[1] / 10.0f);
        float ki = (float)Data[2] + ((float)Data[3] / 10.0f);
        float kd = decode_kd_value(Data[4], Data[5], Data[6]);
        Motor_SetPID(motorId, kp, ki, kd);
        SerialSendAck(Command, Option, Data);
    } else if (memcmp(Command, "CTUN", 4U) == 0) {   // Step Tuning van toc khong doi 
        uint16_t tunVel = (uint16_t)(((uint16_t)Data[4] << 8U) | Data[5]);
        Motor_StartTuningWithVel(motorId, Option[1], tunVel);
        SerialSendAck(Command, Option, Data);
    } else if (memcmp(Command, "GPID", 4U) == 0) {   // lay snapshot 100 diem step response 
        uint16_t tunRef  = 0U;
        uint16_t snapLen = Motor_GetTuningSnapshot(motorId, g_txTunBuf, MOTOR_TUNING_POINTS, &tunRef);
        if (snapLen == 0U) {
            SerialSendGraphPoint((const uint8_t *)"GPID", motorId, 1U, 0U, 0U, 0, (int16_t)tunRef);   // gui tung diem
        } else {
            for (uint16_t i = 0U; i < snapLen; i++) {
                SerialSendGraphPoint((const uint8_t *)"GPID", motorId, snapLen, i, 0U, (int16_t)g_txTunBuf[i], (int16_t)tunRef);
            }
        }
    } else if (memcmp(Command, "CSET", 4U) == 0) {   // cau hinh profile (const vel, trapezoid,sine wave)
        uint16_t param1   = (uint16_t)(((uint16_t)Data[2] << 8U) | Data[3]);
        uint16_t vMax     = (uint16_t)(((uint16_t)Data[4] << 8U) | Data[5]);
        uint16_t param2Ds = (uint16_t)(((uint16_t)Data[6] << 8U) | Data[7]);
        Motor_SetProfile(motorId, Option[1], Option[2], vMax, param1, param2Ds);
        SerialSendAck(Command, Option, Data);
    } else if (memcmp(Command, "CRUN", 4U) == 0) { // chay profile ghi nhan du lieu bam 
        Motor_StartRun(motorId);
        SerialSendAck(Command, Option, Data);
    } else if (memcmp(Command, "GRMS", 4U) == 0) {  // snapshot toi da 600 diem va sai so RMS stream ve PC 
        uint16_t rmsVal  = 0U;
        uint16_t snapLen = Motor_GetRunSnapshot(motorId, g_txSampleBuf, g_txRefBuf, MOTOR_RMS_POINTS, &rmsVal);
        if (snapLen == 0U) {
            SerialSendGraphPoint((const uint8_t *)"GRMS", motorId, 1U, 0U, 0U, 0, 0);
        } else {
            for (uint16_t i = 0U; i < snapLen; i++) {
                SerialSendGraphPoint((const uint8_t *)"GRMS", motorId, snapLen, i, rmsVal, g_txSampleBuf[i], g_txRefBuf[i]);
            }
        }
    } else {
        SerialSendNak(Command, Option);
    }
}

int main(void)
{
    SerialInit(&CBuffer);
    MotorInit();
    TIMER1_Init();

    {
        static const uint8_t bootCmd[4]  = {'B', 'O', 'O', 'T'};
        static const uint8_t bootOpt[3]  = {1U, 0U, 0U};
        static const uint8_t bootData[8] = {0};
        SerialSendAck(bootCmd, bootOpt, bootData);
    }

    while (1) {
        while (SerialParse(&CBuffer)) {
            handle_command();
        }
    }
}
