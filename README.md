# Dual-Motor PID Velocity Control (STM32F407 + MAX II CPLD + C# WinForms GUI)

Closed-loop dual DC motor velocity control system integrating an **STM32F407** microcontroller, an **Altera MAX II EPM240T100C5 CPLD** (memory-mapped over **FSMC 16-bit**), and a standalone **C# WinForms GUI** communicating via a custom **18-byte UART/DMA protocol (`115200 8-N-1`)**.

## System Architecture

```mermaid
flowchart LR
    PC["C# WinForms GUI<br/>Dual_Motor_Control_App.exe"] <-->|"USART1 + DMA2 (115200 8-N-1)<br/>18-byte framed protocol"| MCU["STM32F407<br/>100 Hz TIM1 PID Loop<br/>(pid.c / motor.c)"]
    MCU <-->|"FSMC Bank 1 (16-bit Mux)<br/>ENC1/2 & PWM1/2 regs"| CPLD["MAX II CPLD<br/>Quadrature Decoder & PWM<br/>(encoder_1ch.v / pwm_generator.v)"]
    CPLD -->|"PWM + DIR"| M1["Motor 1: GA25-370 (1:103)<br/>11 PPR, 60 RPM max"]
    CPLD -->|"PWM + DIR"| M2["Motor 2: GA25-370 (No Gearbox)<br/>11 PPR, 6000 RPM max"]
    M1 -->|"A/B Encoder"| CPLD
    M2 -->|"A/B Encoder"| CPLD
```

## Key Features

- **Hardware-Offloaded Quadrature & PWM (CPLD)**: Offloads high-frequency A/B quadrature decoding and PWM generation to the MAX II CPLD over FSMC Bank 1 (`ENC1=0x0000`, `ENC2=0x0002`, `PWM1_DUTY=0x0010`, `PWM1_DIR=0x0011`, `PWM2_DUTY=0x0012`, `PWM2_DIR=0x0013`).
- **100 Hz Closed-Loop PID (`TIM1`, 10 ms tick)**:
  - Derivative-on-measurement with 1st-order low-pass filter (`dFilterTau = 0.05 s`) to avoid setpoint kick and smooth coarse encoder quantization.
  - Conditional integration anti-windup (clamping) and PWM slew-rate limiting (`35` counts / `10 ms` on a `0..1000` scale).
- **Adaptive Multi-Tick Velocity Estimator**: Dynamically expands the encoder delta window from `50 ms` (high speed) up to `200 ms` (low speed, target `8` counts) with EMA filtering (`alpha = 0.20`).
- **Three Velocity Reference Profiles**:
  - **Constant Velocity (`Const Vel`)**: Hold target RPM.
  - **Bipolar Trapezoid (`Trapezoid`)**: Symmetric forward (`45%`), zero-dwell (`10%`, PID reset + PWM `0`), and reverse (`45%`) segments with signed `int16_t` telemetry.
  - **Sine Wave (`Sine Wave`)**: Smooth sinusoidal speed tracking between `Vmin` and `Vmax` with period up to `60.0 s`.
- **Runtime Motor Configuration (`MSET`)**: Independently configure encoder PPR, gear ratio, and max RPM per channel without reflashing.
- **Standalone C# WinForms GUI**: Real-time signed RPM vs. Time graphing (auto-scaling Y-axis with zero baseline and X-axis up to `60 s`), step tuning viewer (`100` pts), RMS tracking (`600` pts at `50 ms` or `100 ms` decimation), and raw 18-byte hex communication monitor.

## 18-Byte UART Protocol (`115200 8-N-1`)

Frame format: `[STX 0x02][CMD 4B][OPT 3B][DATA 8B][STATUS 1B (SYN 0x16 / ACK 0x06 / NAK 0x15)][ETX 0x03]`

| Command | Direction | Description |
| :--- | :---: | :--- |
| `MSET` | PC -> MCU | Configure motor specs (`PPR`, `GearRatio x 10`, `RPM Max`, `quadMul`). |
| `SPID` | PC -> MCU | Set PID gains (`Kp`, `Ki` with 0.1 resolution, `Kd` with `10^exp` scaling). |
| `CTUN` | PC -> MCU | Start 5 s constant-velocity step tuning (`Step Vel`, `Dir`). |
| `GPID` | MCU -> PC | Stream `100` Step Response samples (`50 ms/sample`). |
| `CSET` | PC -> MCU | Configure run profile (`Const Vel` / `Trapezoid` / `Sine Wave`, `Vmax`, `Acc`/`Vmin`, `Time`/`Period`). |
| `CRUN` | PC -> MCU | Start profile tracking run. |
| `GRMS` | MCU -> PC | Stream up to `600` signed `(vel, refVel)` samples plus computed `RMS` error. |

## Default Tuned Parameters (GUI)

| Channel | Motor | PPR | Gear | RPM Max | `Kp` | `Ki` | `Kd` | Step Vel |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Motor 1** | GA25-370 (Geared) | `11` | `1:103` | `60` | `48` | `65` | `1.2` | `50` |
| **Motor 2** | GA25-370 (No Gearbox) | `11` | `1:1` | `6000` | `0.25` | `1.2` | `0.01` | `2000` |

## Repository Structure

```text
.
├── Firmware/                 # STM32F407 Keil uVision project
│   ├── main.c                # Boot, UART command parser (MSET/SPID/CTUN/GPID/CSET/CRUN/GRMS)
│   ├── motor.c / motor.h     # FSMC CPLD access, velocity estimator, profiles, 10 ms control tick
│   ├── pid.c / pid.h         # Filtered-D PID controller with conditional anti-windup
│   ├── timer.c / timer.h     # TIM1 100 Hz interrupt setup
│   ├── fsmc.c / fsmc.h       # FSMC Bank 1 16-bit multiplexed bus initialization
│   ├── usart.c / usart.h     # USART1 + DMA2 RX/TX circular buffer driver
│   ├── serial.c / serial.h   # 18-byte frame builder/parser
│   └── MotorVelControl.uvprojx
├── MAX II/                   # Altera Quartus II CPLD project
│   ├── encoder_1ch.v         # Quadrature encoder decoder
│   ├── pwm_generator.v       # PWM + direction generator
│   └── MAXII.qpf / MAXII.bdf
└── GUI/
    ├── AppSource/
    │   └── DualMotorControlApp.cs  # Standalone WinForms C# source
    └── Dual_Motor_Control_App.exe  # Compiled x64 executable
```

## Build & Run

### 1. Firmware (STM32F407)
Open `Firmware/MotorVelControl.uvprojx` in **Keil µVision 5** (ARMCC V5.06) and rebuild target to generate `Objects/MotorVelControl.hex`, then flash via ST-Link.

### 2. GUI (Windows C#)
Run `GUI/Dual_Motor_Control_App.exe` directly, or recompile from source with .NET Framework 4.x `csc.exe`:
```powershell
& "C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /warn:4 `
  /r:System.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.Management.dll `
  /out:GUI\Dual_Motor_Control_App.exe GUI\AppSource\DualMotorControlApp.cs
```
Verify encoding and profile math self-test:
```powershell
.\GUI\Dual_Motor_Control_App.exe --self-test
```

