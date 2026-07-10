<div align="center">

# 📡 STM32L152RC — Modbus RTU FC03 over RS485

<p align="center">
  <img src="https://img.shields.io/badge/MCU-STM32L152RC-03234B?style=for-the-badge&logo=stmicroelectronics&logoColor=white"/>
  <img src="https://img.shields.io/badge/Protocol-Modbus_RTU-0078D4?style=for-the-badge"/>
  <img src="https://img.shields.io/badge/Interface-RS485-00897B?style=for-the-badge"/>
  <img src="https://img.shields.io/badge/IDE-Keil_MDK_V5-FF6B00?style=for-the-badge"/>
  <img src="https://img.shields.io/badge/License-BSL_1.0-8A2BE2?style=for-the-badge"/>
</p>

<p align="center">
  <i>Startup firmware that sends a verified Modbus RTU FC03 frame over RS485<br/>
  Developed during internship at <b>gFlow Lanka (Pvt) Ltd.</b> — NL3 Data Logger Project</i>
</p>

---

</div>

## 🗺️ Table of Contents

- [Background](#-background)
- [Hardware](#-hardware)
- [What This Project Does](#-what-this-project-does)
- [Project Structure](#-project-structure)
- [Keil Project Setup](#-keil-project-setup)
- [How to Use](#-how-to-use)
- [Key Technical Notes](#-key-technical-notes)
- [License](#-license)
- [Author](#-author)

---

## 📖 Background

In **May 2026**, I wrote my first UART Echo program on the STM32L152RC using Keil MDK. Seeing characters echo back over the serial terminal was my first real step into embedded firmware.

A few months later, during my internship at **gFlow Lanka (Pvt) Ltd.**, I implemented and verified **Modbus RTU FC03 (Read Holding Registers)** over RS485 on the NL3 Data Logger — real industrial hardware running a real protocol.

This repository documents that complete journey: from a simple `"Hello"` hardware verification test, through schematic tracing and RDP debugging, all the way to a confirmed Modbus RTU frame captured on a serial terminal.

---

## 🔧 Hardware

| Component | Details |
|:---|:---|
| **MCU** | STM32L152RC (Cortex-M3, 32MHz HSI) |
| **Board** | NL3 Data Logger — gFlow Lanka |
| **RS485 Transceiver** | SN65HVD72 |
| **Debugger / Flasher** | SEGGER J-Link V9 |
| **IDE** | Keil MDK-ARM V5 (ARMCLANG V6.19) |
| **Library** | STM32L1xx Standard Peripheral Library (SPL) |

### Pin Assignment

| Signal | STM32 Pin | Direction | Description |
|:---|:---:|:---:|:---|
| UART3 TX → RS485 DI | `PB10` | Output | Serial data to RS485 driver input |
| UART3 RX ← RS485 RO | `PB11` | Input | Serial data from RS485 driver output |
| DE / RE control | `PA8` | Output | HIGH = Transmit mode, LOW = Receive mode |
| RS485 A / B | Bus | Differential | Half-duplex differential pair |

> **⚠️ Note:** The NL3 board routes RS485 to **UART3** (PB10/PB11), not UART1. Always verify peripheral routing from the PCB schematic before writing pin definitions.

---

## 📦 What This Project Does

The firmware sends a **Modbus RTU FC03 request frame every 1 second** through the RS485 bus:

```
Byte:  [ 01 ] [ 03 ] [ 00  00 ] [ 00  01 ] [ 84  0A ]
         │      │       │           │          │
         │      │     Start Reg   Reg Count   CRC16
         │    FC03    (0x0000)    (1 reg)   (Lo : Hi)
       Slave
      (0x01)
```

### Frame Breakdown

| Byte(s) | Hex Value | Meaning |
|:---:|:---:|:---|
| `[0]` | `01` | Slave address — target device #1 |
| `[1]` | `03` | Function code — Read Holding Registers |
| `[2:3]` | `00 00` | Starting register address (0x0000) |
| `[4:5]` | `00 01` | Number of registers to read (1 register) |
| `[6:7]` | `84 0A` | CRC16 checksum (low byte first) |

### Expected Serial Terminal Output

```
01 03 00 00 00 01 84 0A   ← every 1 second
01 03 00 00 00 01 84 0A
01 03 00 00 00 01 84 0A
...
```

---

## 📁 Project Structure

```
010_MODBUS_FC03/
│
├── 📄 modbus_test.c               # Main source — UART3 init, CRC16, FC03 send/receive
├── 📄 stm32l1xx_conf.h            # SPL peripheral includes configuration
├── 📄 system_stm32l1xx.c          # System clock initialization
├── 📄 startup_stm32l1xx_mdp.s     # Startup assembly for STM32L1xx medium+ density
│
├── 📁 Libraries/
│   └── 📁 STM32L1xx_StdPeriph_Driver/
│       ├── 📁 inc/                # SPL header files
│       └── 📁 src/                # SPL source files
│           ├── stm32l1xx_gpio.c
│           ├── stm32l1xx_usart.c
│           ├── stm32l1xx_rcc.c
│           └── misc.c
│
└── 📄 README.md
```

---

## ⚙️ Keil Project Setup

### 1. Preprocessor Defines

Go to **Options for Target → C/C++ → Define** and add:

```
STM32L1XX_MD,USE_STDPERIPH_DRIVER
```

### 2. Include Paths

Go to **Options for Target → C/C++ → Include Paths** and add:

```
Libraries\STM32L1xx_StdPeriph_Driver\inc
Libraries\CMSIS\Include
.\
```

### 3. Source Files

Add these files to your Keil project source group:

```
Libraries\STM32L1xx_StdPeriph_Driver\src\stm32l1xx_gpio.c
Libraries\STM32L1xx_StdPeriph_Driver\src\stm32l1xx_usart.c
Libraries\STM32L1xx_StdPeriph_Driver\src\stm32l1xx_rcc.c
Libraries\STM32L1xx_StdPeriph_Driver\src\misc.c
system_stm32l1xx.c
startup_stm32l1xx_mdp.s
```

---

## 🚀 How to Use

### Step 1 — Build and Flash

Open the `.uvprojx` file in Keil MDK, build the project, and flash via J-Link.

> **⚠️ Important:** Unplug the J-Link **after** flashing before testing RS485 output. Leaving J-Link connected can interfere with standalone board operation.

### Step 2 — Wire the USB-RS485 Converter

Connect the USB-RS485 converter in **parallel** on the same A/B lines:

```
NL3 Board                    USB-RS485 Converter
─────────────────────────────────────────────────
RS485  A  ──────────────────  A
RS485  B  ──────────────────  B
GND       ──────────────────  GND
```

### Step 3 — Configure Serial Terminal

Open **Serial Debug Assistant**, **RealTerm**, or **Hercules** with these settings:

```
Port     :  (your USB-RS485 COM port from Device Manager)
Baud     :  9600
Data     :  8 bits
Parity   :  None
Stop     :  1 bit
Display  :  Hex
```

### Step 4 — Verify Output

After powering the NL3 board you should immediately see this frame repeating every second:

```
01 03 00 00 00 01 84 0A
```

✅ If this matches the expected frame — the RS485 hardware path is verified and working.

---

## 📝 Key Technical Notes

<details>
<summary><b>Why UART3 and not UART1?</b></summary>

The NL3 board PCB routes the RS485 transceiver to **UART3 (PB10/PB11)**, not UART1 (PA9/PA10). Using UART1 means the data never reaches the RS485 driver chip. Always trace the schematic before writing pin definitions.

</details>

<details>
<summary><b>Why APB1 and not APB2 for the UART clock?</b></summary>

UART1 sits on the **APB2** bus. UART3 sits on the **APB1** bus. Using the wrong `RCC_APBxPeriphClockCmd()` call silently prevents the UART from initializing — no build error, no warning, just no output.

```c
/* WRONG for UART3 */
RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

/* CORRECT for UART3 */
RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
```

</details>

<details>
<summary><b>Why wait for the TC flag before releasing DE?</b></summary>

The `TXE` (TX Register Empty) flag means the shift register has accepted the byte — but the last bits may still be on the wire. The `TC` (Transmission Complete) flag confirms the last bit has **physically left the line**. Releasing DE/RE before TC silently truncates the last byte.

```c
/* Wait for TC, not just TXE */
while (USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET);
RS485_RX_ENABLE();   /* safe to release now */
```

</details>

<details>
<summary><b>Why a 5ms inter-frame guard time?</b></summary>

Modbus RTU requires at least **3.5 character times** of silence between frames. At 9600 baud one character takes ~1.04ms, so 3.5 characters = ~3.65ms. Using 5ms provides a safe margin above the minimum.

</details>

<details>
<summary><b>Output appearing every 15 seconds instead of 1 second?</b></summary>

This happens when no Modbus slave is connected. The `Modbus_ReceiveFC03()` function waits up to `MODBUS_RESPONSE_TIMEOUT_MS` (default 500ms) for a response that never arrives. To fix this for TX-only testing:

```c
// Option A — Reduce timeout
#define MODBUS_RESPONSE_TIMEOUT_MS   50   // was 500

// Option B — Skip receive entirely for TX-only test
// result = Modbus_ReceiveFC03(response, &resp_len);
```

</details>

---

## 📄 License

This project is licensed under the **Business Source License 1.0 (BSL 1.0)**.

See the [LICENSE](LICENSE) file for full terms.

---

## 👤 Author

<div align="center">

**Shadhurshan**
<br/>
*Firmware Engineering Intern — gFlow Lanka (Pvt) Ltd.*
<br/><br/>

![STM32](https://img.shields.io/badge/STM32-Embedded_C-03234B?style=flat-square&logo=stmicroelectronics)
![Modbus](https://img.shields.io/badge/Modbus_RTU-RS485-0078D4?style=flat-square)
![Keil](https://img.shields.io/badge/Keil_MDK-ARM-FF6B00?style=flat-square)

<br/>

> *"From a simple UART Echo to working with industrial communication protocols —*
> *every project has been another step forward in my embedded systems journey."*

</div>

---

<div align="center">
<sub>Built with ❤️ during internship at gFlow Lanka (Pvt) Ltd. | NL3 Data Logger Project | 2026</sub>
</div>
