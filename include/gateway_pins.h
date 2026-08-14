#pragma once

// Gateway E22-400T22D connection to the WT32-ETH01 business UART:
// WT32 GPIO5/RXD2  <- gateway E22 TXD
// WT32 GPIO17/TXD2 -> gateway E22 RXD
constexpr int GATEWAY_E22_UART_RX_PIN = 5;
constexpr int GATEWAY_E22_UART_TX_PIN = 17;

// WT32 GPIO35 <- gateway E22 AUX.
// GPIO35 is input-only, which is suitable because AUX is an E22 output.
constexpr int GATEWAY_E22_AUX_PIN = 35;
