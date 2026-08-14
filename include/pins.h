#pragma once

// DS18B20 one-wire data pin.
constexpr int DS18B20_DQ_PIN = 4;

// LIS3DH I2C connection: ESP32 GPIO21/SDA, GPIO22/SCL.
constexpr int LIS3DH_SDA_PIN = 21;
constexpr int LIS3DH_SCL_PIN = 22;

// ESP32 GPIO16/RX2 <- E22 TXD; ESP32 GPIO17/TX2 -> E22 RXD.
constexpr int E22_UART_RX_PIN = 16;
constexpr int E22_UART_TX_PIN = 17;

// Keep -1 when M0/M1 are wired directly to GND for transparent mode.
constexpr int E22_M0_PIN = -1;
constexpr int E22_M1_PIN = -1;

// Keep -1 when AUX is not connected.
constexpr int E22_AUX_PIN = -1;
