#include "terminal_e22_to_gateway.h"

#include <Arduino.h>

#include "pins.h"

// 模块说明：终端侧通过 UART2 驱动 E22-400T22D，把温度和振动测量编码为以 CRLF 结束的 ASCII 透明传输帧。
// 数据流：接收上游提供的序号、终端运行时间和测量值，生成 TEMP 或 VIB 帧并写入 Serial2，同时向调试串口输出已写入的帧。
// 运行约束：已配置的 M0/M1 以低电平选择正常透明传输模式；AUX 仅用于就绪判断。Serial2 完整写入不代表空口传输或网关接收成功。
namespace
{
constexpr uint32_t E22_UART_BAUD = 9600;
constexpr size_t MESSAGE_BUFFER_SIZE = 64;

bool initialized = false;

// 功能：将已配置的 M0/M1 控制脚设为输出低电平，使 E22 进入正常透明传输模式；值为 -1 的引脚保持由外部接线决定。
void setNormalTransmissionMode()
{
    if (E22_M0_PIN >= 0)
    {
        pinMode(E22_M0_PIN, OUTPUT);
        digitalWrite(E22_M0_PIN, LOW);
    }

    if (E22_M1_PIN >= 0)
    {
        pinMode(E22_M1_PIN, OUTPUT);
        digitalWrite(E22_M1_PIN, LOW);
    }
}

// 功能：通过可选的 AUX 引脚判断 E22 当前是否空闲；未连接 AUX 时直接按空闲处理。
// 返回：true 仅表示模块允许尝试 UART 写入，不代表无线链路可用或网关能够收到数据。
bool e22IsIdle()
{
    return E22_AUX_PIN < 0 || digitalRead(E22_AUX_PIN) == HIGH;
}
} // namespace

// 模块接口：提供 E22 串口初始化、就绪状态查询以及温度帧和振动帧的格式化发送功能。
namespace TerminalE22ToGateway
{
// 功能：校验 UART 引脚，选择正常透明传输模式，配置可选 AUX 输入，并以 9600 baud、8-N-1 启动 UART2。
// 副作用：成功路径等待 100 ms 后设置内部初始化标志；UART 引脚未配置时仅输出禁用提示并返回。
void begin()
{
    if (E22_UART_RX_PIN < 0 || E22_UART_TX_PIN < 0)
    {
        Serial.println("E22-400T22D disabled: set UART RX/TX pins in pins.h.");
        return;
    }

    setNormalTransmissionMode();

    if (E22_AUX_PIN >= 0)
    {
        pinMode(E22_AUX_PIN, INPUT);
    }

    Serial2.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  E22_UART_RX_PIN,
                  E22_UART_TX_PIN);

    delay(100);
    initialized = true;
    Serial.println("E22-400T22D LoRa link initialized in transparent mode.");
}

// 功能：组合内部初始化状态与 AUX 空闲状态，判断当前是否可以尝试提交一帧。
// 返回：true 表示初始化已完成，且 AUX 未连接或当前为高电平；不表示数据已送达 E22、空口或网关。
bool isReady()
{
    return initialized && e22IsIdle();
}

// 功能：按 TEMP,<sequence>,<terminalUptimeMs>,<temperatureC>\r\n 格式生成温度帧，并在 64 字节缓冲区检查通过后写入 UART2。
// 参数：sequence 为上游分配的帧序号；sampleTimeMs 为基于终端运行时间的采样时间戳，单位毫秒；temperatureC 单位为摄氏度。
// 返回：仅当模块就绪、格式化结果有效且 Serial2.write 接受完整帧时返回 true；这不代表 E22 空口发送或网关接收成功。
// 副作用：成功时向调试串口打印帧；格式化失败、缓冲区不足或 UART 未完整接受数据时返回 false，函数内部不排队或重试。
bool sendTemperature(uint32_t sequence,
                     uint32_t sampleTimeMs,
                     float temperatureC)
{
    if (!isReady())
    {
        return false;
    }

    char message[MESSAGE_BUFFER_SIZE];
    const int messageLength = snprintf(
        message,
        sizeof(message),
        "TEMP,%lu,%lu,%.4f\r\n",
        static_cast<unsigned long>(sequence),
        static_cast<unsigned long>(sampleTimeMs),
        temperatureC);

    if (messageLength <= 0 ||
        static_cast<size_t>(messageLength) >= sizeof(message))
    {
        Serial.println("E22 message formatting failed.");
        return false;
    }

    const size_t bytesWritten = Serial2.write(
        reinterpret_cast<const uint8_t *>(message),
        static_cast<size_t>(messageLength));

    if (bytesWritten != static_cast<size_t>(messageLength))
    {
        Serial.println("E22 UART transmission failed.");
        return false;
    }

    Serial.print("E22 LoRa TX: ");
    Serial.print(message);
    return true;
}

// 功能：按 VIB,<sequence>,<terminalUptimeMs>,<rmsAmplitudeG>,<peakAmplitudeG>\r\n 格式生成振动帧，并在 64 字节缓冲区检查通过后写入 UART2。
// 参数：sequence 为上游分配的帧序号；sampleTimeMs 为基于终端运行时间的窗口时间戳，单位毫秒；RMS 和峰值幅度单位均为 g。
// 返回：仅当模块就绪、格式化结果有效且 Serial2.write 接受完整帧时返回 true；这不代表 E22 空口发送或网关接收成功。
// 副作用：成功时向调试串口打印帧；格式化失败、缓冲区不足或 UART 未完整接受数据时返回 false，函数内部不排队或重试。
bool sendVibration(uint32_t sequence,
                   uint32_t sampleTimeMs,
                   float rmsAmplitudeG,
                   float peakAmplitudeG)
{
    if (!isReady())
    {
        return false;
    }

    char message[MESSAGE_BUFFER_SIZE];
    const int messageLength = snprintf(
        message,
        sizeof(message),
        "VIB,%lu,%lu,%.4f,%.4f\r\n",
        static_cast<unsigned long>(sequence),
        static_cast<unsigned long>(sampleTimeMs),
        rmsAmplitudeG,
        peakAmplitudeG);

    if (messageLength <= 0 ||
        static_cast<size_t>(messageLength) >= sizeof(message))
    {
        Serial.println("E22 vibration message formatting failed.");
        return false;
    }

    const size_t bytesWritten = Serial2.write(
        reinterpret_cast<const uint8_t *>(message),
        static_cast<size_t>(messageLength));

    if (bytesWritten != static_cast<size_t>(messageLength))
    {
        Serial.println("E22 vibration UART transmission failed.");
        return false;
    }

    Serial.print("E22 LoRa TX: ");
    Serial.print(message);
    return true;
}
} // namespace TerminalE22ToGateway 
