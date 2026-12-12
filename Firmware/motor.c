#include "motor.h"
#include "stm32f4xx.h"
#include <math.h>
#include <stdlib.h>

#define CPLD_RESET_PINS_MASK ((1U << 13) | (1U << 12) | (1U << 3) | (1U << 2))
#define MOTOR_TWO_PI         6.28318530718f

static MotorControl_t g_motors[NUM_MOTORS];

static uint32_t motor_enter_critical(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void motor_exit_critical(uint32_t primask)
{
    __set_PRIMASK(primask);
}

static MotorControl_t *motor_get_ctx(uint8_t motorId)
{
    if (motorId == MOTOR_1) {
        return &g_motors[0];
    }
    if (motorId == MOTOR_2) {
        return &g_motors[1];
    }
    return NULL;
}
 // Giao tiep CPLD qua FSMC
static uint16_t motor_read_raw_encoder(uint8_t motorId)
{
    if (motorId == MOTOR_1) {
        return encoder1;
    }
    return encoder2;
}

static void motor_write_pwm_hw(uint8_t motorId, uint16_t duty, uint16_t dir)
{
    if (duty > MOTOR_PWM_MAX) {
        duty = MOTOR_PWM_MAX;
    }
    if (motorId == MOTOR_1) {
        pwm1_set_dir   = dir & 0x0001U;
        pwm1_dutyCycle = duty;
    } else if (motorId == MOTOR_2) {
        pwm2_set_dir   = dir & 0x0001U;
        pwm2_dutyCycle = duty;
    }
}

void Motor_ResetHardware(void)
{
    /* Pulse active-low CPLD reset pins (PD2, PD3, PD12, PD13) */
    GPIOD->BSRRH = CPLD_RESET_PINS_MASK;
    for (volatile uint32_t i = 0U; i < 2000U; i++) {
    }
    GPIOD->BSRRL = CPLD_RESET_PINS_MASK;
    for (volatile uint32_t i = 0U; i < 2000U; i++) {
    }

    motor_write_pwm_hw(MOTOR_1, 0U, MOTOR_DIR_CW);
    motor_write_pwm_hw(MOTOR_2, 0U, MOTOR_DIR_CW);
}

static void motor_reset_vel_history(MotorControl_t *ctx, uint8_t motorId)
{
    ctx->prevEncCount   = motor_read_raw_encoder(motorId);
    ctx->encHistIdx     = 0U;
    ctx->encHistCount   = 0U;
    ctx->filteredVelRpm = 0.0f;
    for (uint8_t i = 0U; i < MOTOR_VEL_MAX_TICKS; i++) {
        ctx->encDeltaHist[i] = 0;
    }
}

static void motor_init_single(MotorControl_t *ctx, uint8_t motorId)
{
    PID_Init(&ctx->pid, MOTOR_DEFAULT_KP, MOTOR_DEFAULT_KI, MOTOR_DEFAULT_KD, 0.0f, (float)MOTOR_PWM_MAX);
    ctx->mode            = MOTOR_MODE_IDLE;
    ctx->profileType     = MOTOR_PROFILE_CONST;
    ctx->targetDir       = MOTOR_DIR_CW;
    ctx->encPpr          = MOTOR_ENC_PPR;
    ctx->gearRatioX10    = MOTOR_GEAR_RATIO_X10;
    ctx->encQuadMul      = MOTOR_ENC_QUAD;
    ctx->rpmMax          = MOTOR_DEFAULT_RPM_MAX;
    ctx->encCpr          = MOTOR_DEFAULT_ENC_CPR;
    ctx->targetVel       = MOTOR_DEFAULT_TARGET_VEL;
    ctx->profileParam1   = MOTOR_DEFAULT_TRAP_ACC;
    ctx->profileParam2Ds = MOTOR_DEFAULT_TRAP_DUR_DS;
    ctx->tunTargetVel    = MOTOR_DEFAULT_TARGET_VEL;
    ctx->currentVel      = 0U;
    ctx->currentDuty     = 0U;
    ctx->profileTimeS    = 0.0f;
    motor_reset_vel_history(ctx, motorId);
    ctx->decimationCnt   = 0U;
    ctx->runDecimation   = MOTOR_GRAPH_DECIMATION;
    ctx->fwdEncSign      = 0;
    ctx->prevCmdSign     = 1;
    ctx->tunCount        = 0U;
    ctx->runHead         = 0U;
    ctx->runCount        = 0U;
    ctx->sumSqErr        = 0.0f;
    ctx->rmsSamples      = 0U;
}

void MotorInit(void)
{
    FSMC_Init();

    /* Configure PD2, PD3, PD12, PD13 as push-pull outputs (High speed) for CPLD reset lines */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;

    GPIOD->MODER &= ~((3U << (13U * 2U)) | (3U << (12U * 2U)) |
                      (3U << (3U * 2U))  | (3U << (2U * 2U)));
    GPIOD->MODER |=  ((1U << (13U * 2U)) | (1U << (12U * 2U)) |
                      (1U << (3U * 2U))  | (1U << (2U * 2U)));

    GPIOD->OTYPER &= ~CPLD_RESET_PINS_MASK;

    GPIOD->OSPEEDR &= ~((3U << (13U * 2U)) | (3U << (12U * 2U)) |
                        (3U << (3U * 2U))  | (3U << (2U * 2U)));
    GPIOD->OSPEEDR |=  ((2U << (13U * 2U)) | (2U << (12U * 2U)) |
                        (2U << (3U * 2U))  | (2U << (2U * 2U)));

    GPIOD->PUPDR &= ~((3U << (13U * 2U)) | (3U << (12U * 2U)) |
                      (3U << (3U * 2U))  | (3U << (2U * 2U)));

    Motor_ResetHardware();

    motor_init_single(&g_motors[0], MOTOR_1);
    motor_init_single(&g_motors[1], MOTOR_2);
}

void Motor_SetCommand(uint8_t motorId, int16_t signedDuty)
{
    uint16_t dir = (signedDuty >= 0) ? MOTOR_DIR_CW : MOTOR_DIR_CCW;
    int32_t  mag = (signedDuty >= 0) ? (int32_t)signedDuty : -(int32_t)signedDuty;
    if (mag > (int32_t)MOTOR_PWM_MAX) {
        mag = (int32_t)MOTOR_PWM_MAX;
    }
    motor_write_pwm_hw(motorId, (uint16_t)mag, dir);

    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (ctx) {
        ctx->currentDuty = (uint16_t)mag;
    }
}

void Motor_Stop(uint8_t motorId)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    ctx->mode        = MOTOR_MODE_IDLE;
    ctx->currentDuty = 0U;
    PID_Reset(&ctx->pid);
    motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
    motor_exit_critical(primask);
}

void Motor_SetPID(uint8_t motorId, float kp, float ki, float kd)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    PID_SetGains(&ctx->pid, kp, ki, kd);
    motor_exit_critical(primask);
}

void Motor_SetDirection(uint8_t motorId, uint8_t dir)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    ctx->targetDir = (dir != 0U) ? MOTOR_DIR_CCW : MOTOR_DIR_CW;
    motor_exit_critical(primask);
}

void Motor_SetTargetVel(uint8_t motorId, uint16_t velRef)
{
    Motor_SetProfile(motorId, MOTOR_DIR_CW, (uint8_t)MOTOR_PROFILE_CONST, velRef, 0U, 0U);
}

bool Motor_SetSpecs(uint8_t motorId, uint16_t ppr, uint16_t gearRatioX10, uint16_t rpmMax, uint8_t quadMul)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx || ppr == 0U || gearRatioX10 == 0U || rpmMax == 0U) {
        return false;
    }

    uint8_t quad = (quadMul == 1U || quadMul == 2U || quadMul == 4U) ? quadMul : MOTOR_ENC_QUAD;
    float cpr = (float)ppr * (float)quad * ((float)gearRatioX10 * 0.1f);
    if (cpr < 1.0f) {
        return false;
    }

    uint32_t primask = motor_enter_critical();
    ctx->encPpr       = ppr;
    ctx->gearRatioX10 = gearRatioX10;
    ctx->encQuadMul   = quad;
    ctx->rpmMax       = rpmMax;
    ctx->encCpr       = cpr;

    if (ctx->targetVel > rpmMax) {
        ctx->targetVel = rpmMax;
    }
    if (ctx->tunTargetVel > rpmMax) {
        ctx->tunTargetVel = rpmMax;
    }
    motor_reset_vel_history(ctx, motorId);
    motor_exit_critical(primask);
    return true;
}

void Motor_SetProfile(uint8_t motorId, uint8_t dir, uint8_t profileType,
                      uint16_t vMax, uint16_t param1, uint16_t param2Ds)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    if (vMax > ctx->rpmMax) {
        vMax = ctx->rpmMax;
    }
    ctx->targetDir = (dir != 0U) ? MOTOR_DIR_CCW : MOTOR_DIR_CW;
    ctx->targetVel = vMax;

    if (profileType == (uint8_t)MOTOR_PROFILE_TRAPEZOID) {
        ctx->profileType     = MOTOR_PROFILE_TRAPEZOID;
        ctx->profileParam1   = (param1 > 0U) ? param1 : ((vMax > 0U) ? vMax : MOTOR_DEFAULT_TRAP_ACC);
        ctx->profileParam2Ds = (param2Ds >= 5U) ? param2Ds : MOTOR_DEFAULT_TRAP_DUR_DS;
    } else if (profileType == (uint8_t)MOTOR_PROFILE_SINE) {
        ctx->profileType     = MOTOR_PROFILE_SINE;
        ctx->profileParam1   = (param1 <= vMax) ? param1 : 0U;
        ctx->profileParam2Ds = (param2Ds >= 5U) ? param2Ds : MOTOR_DEFAULT_SINE_PER_DS;
    } else {
        ctx->profileType     = MOTOR_PROFILE_CONST;
        ctx->profileParam1   = 0U;
        ctx->profileParam2Ds = 0U;
    }

    if (vMax == 0U && ctx->mode == MOTOR_MODE_RUN) {
        ctx->mode        = MOTOR_MODE_IDLE;
        ctx->currentDuty = 0U;
        PID_Reset(&ctx->pid);
        motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
    }
    motor_exit_critical(primask);
}

void Motor_StartTuningWithVel(uint8_t motorId, uint8_t dir, uint16_t velRef) 
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    PID_Reset(&ctx->pid);
    if (velRef > 0U) {
        ctx->tunTargetVel = (velRef <= ctx->rpmMax) ? velRef : ctx->rpmMax;
        ctx->targetDir    = (dir != 0U) ? MOTOR_DIR_CCW : MOTOR_DIR_CW;
    } else {
        uint16_t fallback = (ctx->targetVel > 0U) ? ctx->targetVel : MOTOR_DEFAULT_TARGET_VEL;
        ctx->tunTargetVel = (fallback <= ctx->rpmMax) ? fallback : ctx->rpmMax;
    }
    ctx->tunCount      = 0U;
    ctx->decimationCnt = 0U;
    ctx->currentDuty   = 0U;
    motor_reset_vel_history(ctx, motorId);
    ctx->mode          = MOTOR_MODE_TUNING;
    motor_exit_critical(primask);
}

void Motor_StartRun(uint8_t motorId)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx) {
        return;
    }
    uint32_t primask = motor_enter_critical();
    PID_Reset(&ctx->pid);
    ctx->runHead       = 0U;
    ctx->runCount      = 0U;
    ctx->sumSqErr      = 0.0f;
    ctx->rmsSamples    = 0U;
    ctx->decimationCnt = 0U;
    ctx->runDecimation = (ctx->profileType != MOTOR_PROFILE_CONST && ctx->profileParam2Ds > 300U)
        ? MOTOR_GRAPH_DECIMATION_100MS
        : MOTOR_GRAPH_DECIMATION;
    ctx->fwdEncSign    = 0;
    ctx->prevCmdSign   = 1;
    ctx->currentDuty   = 0U;
    ctx->profileTimeS  = 0.0f;
    motor_reset_vel_history(ctx, motorId);
    ctx->mode          = (ctx->targetVel > 0U) ? MOTOR_MODE_RUN : MOTOR_MODE_IDLE;
    if (ctx->mode == MOTOR_MODE_IDLE) {
        motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
    }
    motor_exit_critical(primask);
}

static float motor_eval_trapezoid_half(float localT, float halfDur, float vMax, float acc)
{
    if (acc <= 0.0f || vMax <= 0.0f || halfDur <= 0.0f) {
        return vMax;
    }
    float tAccel = vMax / acc;
    float vPeak  = vMax;
    if ((2.0f * tAccel) > halfDur) {
        tAccel = 0.5f * halfDur;
        vPeak  = acc * tAccel;
    }
    float tDecelStart = halfDur - tAccel;

    if (localT < tAccel) {
        return acc * localT;
    }
    if (localT < tDecelStart) {
        return vPeak;
    }
    float rem = halfDur - localT;
    return (rem > 0.0f) ? (acc * rem) : 0.0f;
}

/* Evaluate signed velocity reference v_ref(t) for Constant / Bipolar Trapezoid / Sine profile */
static float motor_eval_profile_ref(const MotorControl_t *ctx, float tSec, int8_t *outCmdSign, bool *outFinished)
{
    *outFinished = false;

    if (ctx->profileType == MOTOR_PROFILE_TRAPEZOID) {
        float vMax   = (float)ctx->targetVel;
        float acc    = (ctx->profileParam1 > 0U) ? (float)ctx->profileParam1 : vMax;
        float tTotal = (ctx->profileParam2Ds >= 5U) ? ((float)ctx->profileParam2Ds * 0.1f) : 12.0f;

        if (tSec >= tTotal) {
            *outFinished = true;
            if (outCmdSign) {
                *outCmdSign = 0;
            }
            return 0.0f;
        }

        /* 45% Forward (+), 10% Zero Dwell, 45% Backward (-) */
        float tHalf     = 0.45f * tTotal;
        float tDwellEnd = 0.55f * tTotal;
        if (tSec < tHalf) {
            if (outCmdSign) {
                *outCmdSign = 1;
            }
            return motor_eval_trapezoid_half(tSec, tHalf, vMax, acc);
        }
        if (tSec < tDwellEnd) {
            if (outCmdSign) {
                *outCmdSign = 0;
            }
            return 0.0f;
        }
        if (outCmdSign) {
            *outCmdSign = -1;
        }
        return -motor_eval_trapezoid_half(tSec - tDwellEnd, tTotal - tDwellEnd, vMax, acc);
    }

    if (ctx->profileType == MOTOR_PROFILE_SINE) {
        float vMax    = (float)ctx->targetVel;
        float vMin    = (ctx->profileParam1 <= ctx->targetVel) ? (float)ctx->profileParam1 : 0.0f;
        float period  = (ctx->profileParam2Ds >= 5U) ? ((float)ctx->profileParam2Ds * 0.1f) : 4.0f;
        float vCenter = 0.5f * (vMax + vMin);
        float vAmp    = 0.5f * (vMax - vMin);
        float phase   = fmodf(tSec, period) / period;
        if (outCmdSign) {
            *outCmdSign = (vMax > 0.0f) ? (int8_t)1 : (int8_t)0;
        }
        /* Starts smoothly at vMin when t = 0 and oscillates sinusoidally up to vMax */
        return vCenter - (vAmp * cosf(MOTOR_TWO_PI * phase));
    }

    if (outCmdSign) {
        *outCmdSign = (ctx->targetVel > 0U) ? (int8_t)1 : (int8_t)0;
    }
    return (float)ctx->targetVel;
}

/* Adaptive multi-tick window velocity estimator (50 ms at high speed, up to 200 ms at low speed) */
static float motor_update_velocity_rpm(uint8_t motorId, MotorControl_t *ctx, int32_t *outSumTicks)
{  
    uint16_t currEnc = motor_read_raw_encoder(motorId);
    int16_t  delta   = (int16_t)(currEnc - ctx->prevEncCount);
    ctx->prevEncCount = currEnc;

    ctx->encDeltaHist[ctx->encHistIdx] = delta;
    ctx->encHistIdx = (uint8_t)((ctx->encHistIdx + 1U) % MOTOR_VEL_MAX_TICKS);
    if (ctx->encHistCount < MOTOR_VEL_MAX_TICKS) {
        ctx->encHistCount++;
    }

    int32_t sumTicks  = 0;
    uint8_t usedTicks = 0U;
    uint8_t pos       = ctx->encHistIdx;
    for (uint8_t i = 0U; i < ctx->encHistCount; i++) {
        pos = (pos == 0U) ? (uint8_t)(MOTOR_VEL_MAX_TICKS - 1U) : (uint8_t)(pos - 1U);
        sumTicks += ctx->encDeltaHist[pos];
        usedTicks++;

        int32_t absSum = (sumTicks >= 0) ? sumTicks : -sumTicks;
        if ((usedTicks >= MOTOR_VEL_MIN_TICKS) && (absSum >= MOTOR_VEL_TARGET_COUNTS)) {
            break;
        }
    }

    if (outSumTicks) {
        *outSumTicks = sumTicks;
    }

    float absTicks = (sumTicks >= 0) ? (float)sumTicks : (float)(-sumTicks);
    float windowDt = (float)usedTicks * MOTOR_SAMPLE_DT_S;
    float cpr      = (ctx->encCpr >= 1.0f) ? ctx->encCpr : MOTOR_DEFAULT_ENC_CPR;
    float rawRpm   = (windowDt > 0.0f) ? ((absTicks * 60.0f) / (cpr * windowDt)) : 0.0f;

    ctx->filteredVelRpm += MOTOR_VEL_EMA_ALPHA * (rawRpm - ctx->filteredVelRpm);
    if ((sumTicks == 0) && (ctx->filteredVelRpm < 0.5f)) {
        ctx->filteredVelRpm = 0.0f;
    }

    return ctx->filteredVelRpm;
}

static void motor_step_10ms(uint8_t motorId, MotorControl_t *ctx)
{
    int32_t  sumTicks = 0;
    float    velRpm   = motor_update_velocity_rpm(motorId, ctx, &sumTicks);
    uint16_t measVel  = (uint16_t)(velRpm + 0.5f);
    ctx->currentVel   = measVel;

    if (ctx->mode == MOTOR_MODE_IDLE) {
        motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
        ctx->currentDuty = 0U;
        return;
    }

    int8_t cmdSign         = 1;
    bool   profileFinished = false;
    float  setpointF       = (ctx->mode == MOTOR_MODE_TUNING)
        ? (float)ctx->tunTargetVel
        : motor_eval_profile_ref(ctx, ctx->profileTimeS, &cmdSign, &profileFinished);

    if (profileFinished) {
        ctx->mode        = MOTOR_MODE_IDLE;
        ctx->currentDuty = 0U;
        PID_Reset(&ctx->pid);
        motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
        return;
    }

    /* Learn physical encoder polarity from initial forward acceleration */
    if ((ctx->fwdEncSign == 0) && (cmdSign > 0) && (ctx->currentDuty > 0U)) {
        int32_t absTicks = (sumTicks >= 0) ? sumTicks : -sumTicks;
        if (absTicks >= 4) {
            ctx->fwdEncSign = (sumTicks > 0) ? (int8_t)1 : (int8_t)(-1);
        }
    }

    int8_t measSign = (cmdSign >= 0) ? (int8_t)1 : (int8_t)(-1);
    if (sumTicks == 0) {
        measSign = 0;
    } else if (ctx->fwdEncSign != 0) {
        int32_t prod = sumTicks * (int32_t)ctx->fwdEncSign;
        measSign = (prod > 0) ? (int8_t)1 : (int8_t)(-1);
    }
    float signedVelRpm = velRpm * (float)measSign;

    if (cmdSign != ctx->prevCmdSign) {
        PID_Reset(&ctx->pid);
        ctx->currentDuty = 0U;
        ctx->prevCmdSign = cmdSign;
    }

    if (cmdSign == 0) {
        ctx->currentDuty = 0U;
        motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
    } else {
        uint8_t activeDir = (cmdSign >= 0)
            ? ctx->targetDir
            : ((ctx->targetDir == MOTOR_DIR_CW) ? MOTOR_DIR_CCW : MOTOR_DIR_CW);
        float   magRef     = (setpointF >= 0.0f) ? setpointF : -setpointF;
        float   outDuty    = PID_Compute(&ctx->pid, magRef, velRpm, MOTOR_SAMPLE_DT_S);
        int16_t targetDuty = (int16_t)(outDuty + 0.5f);
        if (targetDuty < 0) {
            targetDuty = 0;
        }
        if (targetDuty > (int16_t)MOTOR_PWM_MAX) {
            targetDuty = (int16_t)MOTOR_PWM_MAX;
        }

        /* Slew-rate limit PWM transitions to eliminate mechanical jerking */
        int16_t prevDuty = (int16_t)ctx->currentDuty;
        int16_t diffDuty = targetDuty - prevDuty;
        if (diffDuty > (int16_t)MOTOR_DUTY_SLEW_STEP) {
            targetDuty = prevDuty + (int16_t)MOTOR_DUTY_SLEW_STEP;
        } else if (diffDuty < -(int16_t)MOTOR_DUTY_SLEW_STEP) {
            targetDuty = prevDuty - (int16_t)MOTOR_DUTY_SLEW_STEP;
        }

        ctx->currentDuty = (uint16_t)targetDuty;
        motor_write_pwm_hw(motorId, (uint16_t)targetDuty, activeDir);
    }

    if (ctx->mode == MOTOR_MODE_RUN) {
        ctx->profileTimeS += MOTOR_SAMPLE_DT_S;
    }

    /* Decimate 5 * 10 ms (50 ms) or 10 * 10 ms (100 ms when > 30 s) for GUI telemetry graph */
    uint8_t decLim = (ctx->mode == MOTOR_MODE_RUN && ctx->runDecimation > 0U)
        ? ctx->runDecimation
        : MOTOR_GRAPH_DECIMATION;
    ctx->decimationCnt++;
    if (ctx->decimationCnt >= decLim) {
        ctx->decimationCnt = 0U;

        if (ctx->mode == MOTOR_MODE_TUNING) {
            if (ctx->tunCount < MOTOR_TUNING_POINTS) {
                ctx->tunBuf[ctx->tunCount] = measVel;
                ctx->tunCount++;
            }
            if (ctx->tunCount >= MOTOR_TUNING_POINTS) {
                /* Constant-velocity PID step tuning finished: safely stop motor */
                ctx->mode        = MOTOR_MODE_IDLE;
                ctx->currentDuty = 0U;
                PID_Reset(&ctx->pid);
                motor_write_pwm_hw(motorId, 0U, ctx->targetDir);
            }
        } else if (ctx->mode == MOTOR_MODE_RUN) {
            int16_t measSigned = (int16_t)((signedVelRpm >= 0.0f) ? (signedVelRpm + 0.5f) : (signedVelRpm - 0.5f));
            int16_t refSigned  = (int16_t)((setpointF >= 0.0f) ? (setpointF + 0.5f) : (setpointF - 0.5f));
            ctx->runBuf[ctx->runHead]    = measSigned;
            ctx->runRefBuf[ctx->runHead] = refSigned;
            ctx->runHead = (uint16_t)((ctx->runHead + 1U) % MOTOR_RMS_POINTS);
            if (ctx->runCount < MOTOR_RMS_POINTS) {
                ctx->runCount++;
            }

            float err = setpointF - signedVelRpm;
            ctx->sumSqErr += err * err;
            ctx->rmsSamples++;
        }
    }
}

void Motor_ControlTick10ms(void)
{
    motor_step_10ms(MOTOR_1, &g_motors[0]);
    motor_step_10ms(MOTOR_2, &g_motors[1]);
}

uint16_t Motor_GetTuningSnapshot(uint8_t motorId, uint16_t *outBuf, uint16_t maxLen, uint16_t *outRefVel)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx || !outBuf || maxLen == 0U) {
        if (outRefVel) {
            *outRefVel = 0U;
        }
        return 0U;
    }

    uint32_t primask = motor_enter_critical();
    uint16_t count   = ctx->tunCount;
    uint16_t refVel  = ctx->tunTargetVel;
    if (count > maxLen) {
        count = maxLen;
    }
    for (uint16_t i = 0U; i < count; i++) {
        outBuf[i] = ctx->tunBuf[i];
    }
    motor_exit_critical(primask);

    if (outRefVel) {
        *outRefVel = refVel;
    }
    return count;
}

uint16_t Motor_GetRunSnapshot(uint8_t motorId, int16_t *outVelBuf, int16_t *outRefBuf,
                              uint16_t maxLen, uint16_t *outRms)
{
    MotorControl_t *ctx = motor_get_ctx(motorId);
    if (!ctx || !outVelBuf || maxLen == 0U) {
        if (outRms) {
            *outRms = 0U;
        }
        return 0U;
    }

    uint32_t primask = motor_enter_critical();
    uint16_t count   = ctx->runCount;
    uint16_t head    = ctx->runHead;
    float    sumSq   = ctx->sumSqErr;
    uint32_t nSamp   = ctx->rmsSamples;

    uint16_t startIdx = (count < MOTOR_RMS_POINTS) ? 0U : head;
    uint16_t copyLen  = (count > maxLen) ? maxLen : count;
    for (uint16_t i = 0U; i < copyLen; i++) {
        uint16_t idx = (uint16_t)((startIdx + i) % MOTOR_RMS_POINTS);
        outVelBuf[i] = ctx->runBuf[idx];
        if (outRefBuf) {
            outRefBuf[i] = ctx->runRefBuf[idx];
        }
    }
    motor_exit_critical(primask);

    if (outRms) {
        if (nSamp > 0U) {
            float rms = sqrtf(sumSq / (float)nSamp);
            *outRms = (uint16_t)(rms + 0.5f);
        } else {
            *outRms = 0U;
        }
    }
    return copyLen;
}
