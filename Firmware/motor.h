#ifndef _MOTOR_H
#define _MOTOR_H

#include "fsmc.h"
#include "pid.h"
#include <stdint.h>
#include <stdbool.h>

/* FSMC CPLD Register offsets (16-bit word addresses) */
#define ENC1_ADDR       0x0000U
#define ENC2_ADDR       0x0002U
#define PWM1_DUTY_ADDR  0x0010U
#define PWM1_DIR_ADDR   0x0011U
#define PWM2_DUTY_ADDR  0x0012U
#define PWM2_DIR_ADDR   0x0013U

/* Memory-mapped FSMC access */
#define encoder1        (*((volatile uint16_t *)getBank1Adress_16(ENC1_ADDR)))
#define encoder2        (*((volatile uint16_t *)getBank1Adress_16(ENC2_ADDR)))
#define pwm1_dutyCycle  (*((volatile uint16_t *)getBank1Adress_16(PWM1_DUTY_ADDR)))
#define pwm1_set_dir    (*((volatile uint16_t *)getBank1Adress_16(PWM1_DIR_ADDR)))
#define pwm2_dutyCycle  (*((volatile uint16_t *)getBank1Adress_16(PWM2_DUTY_ADDR)))
#define pwm2_set_dir    (*((volatile uint16_t *)getBank1Adress_16(PWM2_DIR_ADDR)))

/* Motor identifiers */
#define MOTOR_1                 1U
#define MOTOR_2                 2U
#define NUM_MOTORS              2U

/* CPLD PWM & Encoder configuration (see MAX II/pwm_generator.v & encoder_1ch.v) */
#define MOTOR_PWM_MAX           1000U
#define MOTOR_DIR_CW            0U
#define MOTOR_DIR_CCW           1U
#define MOTOR_ENC_RESET_CENTER  32768U

/* Control loop & telemetry rates */
#define MOTOR_SAMPLE_DT_S            0.01f   /* 10 ms PID control loop (100 Hz) */
#define MOTOR_GRAPH_DECIMATION       5U      /* 5 * 10 ms = 50 ms (<= 30 s runs) */
#define MOTOR_GRAPH_DECIMATION_100MS 10U     /* 10 * 10 ms = 100 ms (30..60 s runs) */
#define MOTOR_TUNING_POINTS          100U    /* 5.0 s constant-velocity PID step tuning */
#define MOTOR_RMS_POINTS             600U    /* Up to 30 s @ 50 ms or 60 s @ 100 ms */

/* Default encoder & motor specs (runtime-configurable per motor via MSET):
 * Default: 15 PPR * 4 (quadrature) * 103.0 (gearbox) = 6180 counts/rev, RPM max = 60. */
#define MOTOR_ENC_PPR               15U
#define MOTOR_ENC_QUAD              4U
#define MOTOR_GEAR_RATIO_X10        1030U   /* 103.0 * 10 */
#define MOTOR_DEFAULT_RPM_MAX       60U
#define MOTOR_DEFAULT_ENC_CPR       ((float)MOTOR_ENC_PPR * (float)MOTOR_ENC_QUAD * ((float)MOTOR_GEAR_RATIO_X10 * 0.1f))

/* Default tuned PID & velocity parameters for 1:103 geared motors */
#define MOTOR_DEFAULT_KP            48.0f
#define MOTOR_DEFAULT_KI            65.0f
#define MOTOR_DEFAULT_KD            1.2f
#define MOTOR_DEFAULT_TARGET_VEL    50U
#define MOTOR_DEFAULT_TRAP_ACC      50U     /* 50 RPM/s ramp */
#define MOTOR_DEFAULT_TRAP_DUR_DS   120U    /* 12.0 s total bipolar trapezoid duration */
#define MOTOR_DEFAULT_SINE_VMIN     15U     /* 15 RPM lower peak */
#define MOTOR_DEFAULT_SINE_PER_DS   40U     /* 4.0 s sine period */

/* Adaptive multi-tick velocity estimation (50 ms at high speed .. 200 ms at low speed) */
#define MOTOR_VEL_MIN_TICKS     5U
#define MOTOR_VEL_MAX_TICKS     20U
#define MOTOR_VEL_TARGET_COUNTS 8
#define MOTOR_VEL_EMA_ALPHA     0.20f
#define MOTOR_DUTY_SLEW_STEP    35      /* Max PWM duty change per 10 ms tick (0..1000) */

typedef enum {
    MOTOR_MODE_IDLE   = 0,
    MOTOR_MODE_TUNING = 1,
    MOTOR_MODE_RUN    = 2
} MotorMode_t;

typedef enum {
    MOTOR_PROFILE_CONST     = 0,
    MOTOR_PROFILE_TRAPEZOID = 1,
    MOTOR_PROFILE_SINE      = 2
} MotorProfileType_t;

typedef struct {
    PID_Controller_t pid;
    volatile MotorMode_t mode;
    volatile MotorProfileType_t profileType;
    volatile uint8_t  targetDir;
    volatile uint16_t encPpr;
    volatile uint16_t gearRatioX10;
    volatile uint8_t  encQuadMul;
    volatile uint16_t rpmMax;
    volatile float    encCpr;
    volatile uint16_t targetVel;
    volatile uint16_t profileParam1;    /* Trapezoid: Acc (RPM/s); Sine: Vmin (RPM) */
    volatile uint16_t profileParam2Ds;  /* Trapezoid: Duration (0.1s); Sine: Period (0.1s) */
    volatile uint16_t tunTargetVel;
    volatile uint16_t currentVel;
    volatile uint16_t currentDuty;
    float    profileTimeS;
    uint16_t prevEncCount;
    int16_t  encDeltaHist[MOTOR_VEL_MAX_TICKS];
    uint8_t  encHistIdx;
    uint8_t  encHistCount;
    float    filteredVelRpm;
    uint8_t  decimationCnt;
    uint8_t  runDecimation;
    int8_t   fwdEncSign;
    int8_t   prevCmdSign;

    /* Constant-velocity PID tuning buffer (CTUN / GPID) */
    uint16_t tunBuf[MOTOR_TUNING_POINTS];
    volatile uint16_t tunCount;

    /* Profile run signed velocity & reference ring buffers + RMS tracking (CRUN / GRMS) */
    int16_t  runBuf[MOTOR_RMS_POINTS];
    int16_t  runRefBuf[MOTOR_RMS_POINTS];
    volatile uint16_t runHead;
    volatile uint16_t runCount;
    float    sumSqErr;
    uint32_t rmsSamples;
} MotorControl_t;

void     MotorInit(void);
void     Motor_ResetHardware(void);
void     Motor_Stop(uint8_t motorId);
void     Motor_SetCommand(uint8_t motorId, int16_t signedDuty);
void     Motor_SetPID(uint8_t motorId, float kp, float ki, float kd);
void     Motor_SetDirection(uint8_t motorId, uint8_t dir);
void     Motor_SetTargetVel(uint8_t motorId, uint16_t velRef);
bool     Motor_SetSpecs(uint8_t motorId, uint16_t ppr, uint16_t gearRatioX10, uint16_t rpmMax, uint8_t quadMul);
void     Motor_SetProfile(uint8_t motorId, uint8_t dir, uint8_t profileType,
                          uint16_t vMax, uint16_t param1, uint16_t param2Ds);
void     Motor_StartTuningWithVel(uint8_t motorId, uint8_t dir, uint16_t velRef);
void     Motor_StartRun(uint8_t motorId);
void     Motor_ControlTick10ms(void);
uint16_t Motor_GetTuningSnapshot(uint8_t motorId, uint16_t *outBuf, uint16_t maxLen, uint16_t *outRefVel);
uint16_t Motor_GetRunSnapshot(uint8_t motorId, int16_t *outVelBuf, int16_t *outRefBuf,
                              uint16_t maxLen, uint16_t *outRms);

#endif
