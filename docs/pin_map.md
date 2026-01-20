# Ye-qi-Car Pin Map & Hardware Config

## 1. System Architecture
- **MCU**: ESP32-S3
- **IO Expander**: PCA9555 (I2C Address: 0x20 by default)
- **Power**: 5V (USB/Battery) -> 3.3V LDO

## 2. High-Speed Signals (Direct ESP32-S3)
| Peripheral | Signal | GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **I2C Bus** | SDA | 1 | Shared: PCA9555, Touch, ToF, Camera Config |
| | SCL | 2 | |
| **LCD (SPI)** | SCLK | 12 | SPI Clock |
| | MOSI | 11 | SPI Data |
| | CS | 10 | Chip Select |
| | DC | 9 | Data/Command |
| **Camera (DVP)** | XCLK | 15 | |
| | PCLK | 13 | |
| | VSYNC | 14 | |
| | HREF | 21 | |
| | D0 | 4 | |
| | D1 | 5 | |
| | D2 | 6 | |
| | D3 | 7 | |
| | D4 | 16 | |
| | D5 | 17 | |
| | D6 | 18 | |
| | D7 | 8 | |
| **Motor (PWM)** | PWMA | 39 | Left Speed (LEDC) |
| | PWMB | 40 | Right Speed (LEDC) |
| **Audio (I2S)** | BCLK | 41 | |
| | LRC | 42 | WS |
| | DOUT | 43 | Speaker |
| | DIN | 44 | Mic |

## 3. Low-Speed Signals (PCA9555 Expander)
| Peripheral | Signal | Pin | Mode |
| :--- | :--- | :--- | :--- |
| **Motor Dir** | AIN1 | P0_0 | Output |
| | AIN2 | P0_1 | Output |
| | BIN1 | P0_2 | Output |
| | BIN2 | P0_3 | Output |
| | STBY | P0_4 | Output |
| **LCD** | RST | P0_5 | Output |
| | BLK | P0_6 | Output (On/Off) |
| **Camera** | PWDN | P0_7 | Output |
| | RST | P1_0 | Output |
| **Status** | LED_R | P1_1 | Output |
| | LED_G | P1_2 | Output |
| | LED_B | P1_3 | Output |
| **Sensors** | IR_L | P1_4 | Input |
| | IR_R | P1_5 | Input |
| **User** | BTN1 | P1_6 | Input |
| | AUX | P1_7 | - |

## 4. Power & Logic
- **TB6612FNG**: VM -> Battery (5V+), VCC -> 3.3V
- **PCA9555**: VCC -> 3.3V
- **LCD**: VCC -> 3.3V, LED -> 3.3V (via Transistor controlled by PCA_P0_6)
