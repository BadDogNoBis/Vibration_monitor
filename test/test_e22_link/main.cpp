#include <Arduino.h>
#include <string.h>

namespace
{
constexpr uint32_t USB_SERIAL_BAUD = 115200;
constexpr uint32_t E22_UART_BAUD = 9600;

// ESP32 UART2 -> terminal E22-400T22D.
constexpr int TERMINAL_E22_RX_PIN = 16;
constexpr int TERMINAL_E22_TX_PIN = 17;

// Gateway E22 TXD -> ESP32 GPIO34 (receive-only test connection).
constexpr int GATEWAY_E22_RX_PIN = 34;

constexpr uint32_t RECEIVE_TIMEOUT_MS = 3000;
constexpr size_t RECEIVE_BUFFER_SIZE = 64;

void clearGatewayReceiveBuffer()
{
    while (Serial1.available() > 0)
    {
        Serial1.read();
    }
}

bool receiveGatewayLine(char *buffer, size_t bufferSize)
{
    size_t position = 0;
    const uint32_t startedAtMs = millis();

    while (millis() - startedAtMs < RECEIVE_TIMEOUT_MS)
    {
        while (Serial1.available() > 0)
        {
            const char received = static_cast<char>(Serial1.read());

            if (received == '\n')
            {
                if (position > 0 && buffer[position - 1] == '\r')
                {
                    --position;
                }

                buffer[position] = '\0';
                return true;
            }

            if (position + 1 < bufferSize)
            {
                buffer[position++] = received;
            }
        }

        delay(1);
    }

    buffer[position] = '\0';
    return false;
}

bool sendAndVerify(const char *payload)
{
    clearGatewayReceiveBuffer();

    Serial.print("[TX] ");
    Serial.println(payload);

    Serial2.print(payload);
    Serial2.print("\r\n");
    Serial2.flush();

    char received[RECEIVE_BUFFER_SIZE];
    if (!receiveGatewayLine(received, sizeof(received)))
    {
        Serial.println("[FAIL] Gateway E22 receive timeout");
        return false;
    }

    Serial.print("[RX] ");
    Serial.println(received);

    if (strcmp(payload, received) != 0)
    {
        Serial.println("[FAIL] Received payload does not match transmitted payload");
        return false;
    }

    Serial.println("[PASS] LoRa payload matched");
    return true;
}

void runLinkTest()
{
    clearGatewayReceiveBuffer();

    Serial.println();
    Serial.println("=== E22-400T22D LoRa link test ===");

    int passed = 0;
    passed += sendAndVerify("E22_LINK_TEST,1") ? 1 : 0;
    delay(200);
    passed += sendAndVerify("E22_LINK_TEST,2") ? 1 : 0;
    delay(200);
    passed += sendAndVerify("E22_LINK_TEST,3") ? 1 : 0;

    Serial.printf("=== RESULT: %d/3 packets passed ===\n", passed);
    Serial.println(passed == 3 ? "E22 LORA LINK PASSED" : "E22 LORA LINK FAILED");
}
} // namespace

void setup()
{
    Serial.begin(USB_SERIAL_BAUD);

    Serial2.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  TERMINAL_E22_RX_PIN,
                  TERMINAL_E22_TX_PIN);

    Serial1.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  GATEWAY_E22_RX_PIN,
                  -1);

    delay(1000);
    runLinkTest();
}

void loop()
{
    delay(5000);
    runLinkTest();
}
