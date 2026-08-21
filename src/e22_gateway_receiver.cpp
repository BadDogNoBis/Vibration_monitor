#include "e22_gateway_receiver.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gateway_pins.h"

// 模块说明：网关侧通过 E22 的 UART2 接收终端发送的 TEMP/VIB 文本帧，完成分帧、解析、范围校验和接收统计。
// 数据流：从串口逐字节读取以 LF 结尾、可带 CR 的 ASCII 数据，将有效温度或振动帧保存到各自的最新数据单槽，供网关其他模块取走。
// 运行约束：update() 采用轮询方式处理当前可读字节；忽略 CR、以 LF 结帧，超长行仅报告溢出且不计入 malformed 统计。
namespace
{
constexpr uint32_t E22_UART_BAUD = 9600;
constexpr uint32_t E22_STARTUP_TIMEOUT_MS = 3000;
constexpr size_t LINE_BUFFER_SIZE = 80;

char lineBuffer[LINE_BUFFER_SIZE];
size_t lineLength = 0;
bool lineOverflowed = false;

TemperaturePacket latestPacket{};
bool packetAvailable = false;
VibrationPacket latestVibrationPacket{};
bool vibrationPacketAvailable = false;
uint32_t temperaturePacketCount = 0;
uint32_t vibrationPacketCount = 0;
uint32_t invalidPacketCount = 0;

// 功能：启动时轮询 E22 的 AUX 引脚，等待模块进入 HIGH 就绪状态，最长阻塞 3000 ms。
// 返回：AUX 在超时前变为 HIGH 时返回 true；持续为 LOW 达到超时时间时返回 false。
bool waitForE22Ready()
{
    const uint32_t startedAtMs = millis();

    while (digitalRead(GATEWAY_E22_AUX_PIN) == LOW)
    {
        if (millis() - startedAtMs >= E22_STARTUP_TIMEOUT_MS)
        {
            return false;
        }

        delay(1);
    }

    return true;
}

// 功能：解析并校验 TEMP 文本帧，要求恰好包含类型、序号、终端运行毫秒数和温度四个字段，且不得带有多余字符。
// 参数：line 是以空字符结尾的完整行；仅当类型为 TEMP 且温度为有限的 -55～125 摄氏度数值时才写入 packet。
// 返回：帧结构、TEMP 类型和温度范围校验通过时返回 true，否则返回 false 且不提交解析结果。
// 边界：序号和终端运行时间使用 %lu 解析后转为 uint32_t，未额外检查符号文本、数值溢出、递增关系或业务范围。
bool parseTemperaturePacket(const char *line, TemperaturePacket &packet)
{
    char messageType[8] = {};
    unsigned long sequence = 0;
    unsigned long terminalUptimeMs = 0;
    float temperatureC = 0.0f;
    char trailingCharacter = '\0';

    const int fieldsParsed = sscanf(
        line,
        "%7[^,],%lu,%lu,%f%c",
        messageType,
        &sequence,
        &terminalUptimeMs,
        &temperatureC,
        &trailingCharacter);

    if (fieldsParsed != 4 || strcmp(messageType, "TEMP") != 0)
    {
        return false;
    }

    if (!isfinite(temperatureC) || temperatureC < -55.0f || temperatureC > 125.0f)
    {
        return false;
    }

    packet.sequence = static_cast<uint32_t>(sequence);
    packet.terminalUptimeMs = static_cast<uint32_t>(terminalUptimeMs);
    packet.temperatureC = temperatureC;
    return true;
}

// 功能：解析并校验 VIB 文本帧，要求恰好包含类型、序号、终端运行毫秒数、RMS 幅值和峰值五个字段，且不得带有多余字符。
// 参数：line 是以空字符结尾的完整行；仅当类型为 VIB 且两个幅值均为有限的 0～4 g 数值时才写入 packet。
// 返回：帧结构、VIB 类型和两个幅值范围校验通过时返回 true，否则返回 false 且不提交解析结果。
// 边界：序号和终端运行时间使用 %lu 解析后转为 uint32_t，未额外检查符号文本、数值溢出、递增关系或业务范围。
bool parseVibrationPacket(const char *line, VibrationPacket &packet)
{
    char messageType[8] = {};
    unsigned long sequence = 0;
    unsigned long terminalUptimeMs = 0;
    float rmsAmplitudeG = 0.0f;
    float peakAmplitudeG = 0.0f;
    char trailingCharacter = '\0';

    const int fieldsParsed = sscanf(
        line,
        "%7[^,],%lu,%lu,%f,%f%c",
        messageType,
        &sequence,
        &terminalUptimeMs,
        &rmsAmplitudeG,
        &peakAmplitudeG,
        &trailingCharacter);

    if (fieldsParsed != 5 || strcmp(messageType, "VIB") != 0)
    {
        return false;
    }

    if (!isfinite(rmsAmplitudeG) || !isfinite(peakAmplitudeG) ||
        rmsAmplitudeG < 0.0f || peakAmplitudeG < 0.0f ||
        rmsAmplitudeG > 4.0f || peakAmplitudeG > 4.0f)
    {
        return false;
    }

    packet.sequence = static_cast<uint32_t>(sequence);
    packet.terminalUptimeMs = static_cast<uint32_t>(terminalUptimeMs);
    packet.rmsAmplitudeG = rmsAmplitudeG;
    packet.peakAmplitudeG = peakAmplitudeG;
    return true;
}

// 功能：处理 LF 结束的一行数据；有效帧覆盖对应类型的最新单槽并累计有效计数，无法解析的非空行累计 malformed 计数。
// 边界：缓冲区溢出的整行只输出错误信息且不增加 malformed 计数，空行直接忽略；处理完成后始终复位行缓冲状态。
void processCompletedLine()
{
    lineBuffer[lineLength] = '\0';

    if (lineOverflowed)
    {
        Serial.println("E22 RX error: line exceeded receive buffer.");
    }
    else if (lineLength > 0)
    {
        Serial.print("[LORA RX RAW] ");
        Serial.println(lineBuffer);

        TemperaturePacket parsedPacket{};
        if (parseTemperaturePacket(lineBuffer, parsedPacket))
        {
            latestPacket = parsedPacket;
            packetAvailable = true;
            ++temperaturePacketCount;
        }
        else
        {
            VibrationPacket parsedVibrationPacket{};
            if (parseVibrationPacket(lineBuffer, parsedVibrationPacket))
            {
                latestVibrationPacket = parsedVibrationPacket;
                vibrationPacketAvailable = true;
                ++vibrationPacketCount;
            }
            else
            {
                ++invalidPacketCount;
                Serial.print("E22 RX rejected malformed packet: ");
                Serial.println(lineBuffer);
            }
        }
    }

    lineLength = 0;
    lineOverflowed = false;
}
} // namespace

// 模块接口：提供 E22 接收端初始化与轮询、温度和振动最新单槽数据消费、分类计数及 AUX 即时状态查询。
namespace E22GatewayReceiver
{
// 功能：配置网关 E22 的 AUX 输入和 9600 baud、8-N-1 的 UART2，清空接收状态与计数，并等待 AUX 启动就绪。
// 副作用：AUX 等待超时后仅输出警告，接收器仍会继续运行。
void begin()
{
    pinMode(GATEWAY_E22_AUX_PIN, INPUT);

    Serial2.begin(E22_UART_BAUD,
                  SERIAL_8N1,
                  GATEWAY_E22_UART_RX_PIN,
                  GATEWAY_E22_UART_TX_PIN);

    lineLength = 0;
    lineOverflowed = false;
    packetAvailable = false;
    vibrationPacketAvailable = false;
    temperaturePacketCount = 0;
    vibrationPacketCount = 0;
    invalidPacketCount = 0;

    Serial.println("Gateway E22 UART initialized: RXD2=GPIO5, TXD2=GPIO17, 9600 8-N-1.");
    Serial.println("Gateway E22 AUX input: GPIO35.");

    if (waitForE22Ready())
    {
        Serial.println("Gateway E22 AUX is HIGH: module is ready.");
    }
    else
    {
        Serial.println("Gateway E22 AUX warning: stayed LOW for 3 seconds; receiver will continue.");
    }
}

// 功能：取尽 UART2 当前已有字节；忽略 CR，以 LF 触发行处理，并把普通字符追加到固定大小行缓冲区。
// 边界：缓冲区保留一个空字符终止位置；容量耗尽后的字符被丢弃并标记整行溢出，直到收到 LF 后统一处理和复位。
void update()
{
    while (Serial2.available() > 0)
    {
        const char received = static_cast<char>(Serial2.read());

        if (received == '\r')
        {
            continue;
        }

        if (received == '\n')
        {
            processCompletedLine();
            continue;
        }

        if (lineLength + 1 < sizeof(lineBuffer))
        {
            lineBuffer[lineLength++] = received;
        }
        else
        {
            lineOverflowed = true;
        }
    }
}

// 功能：消费当前最新的有效温度包。
// 返回：有数据时复制到 packet、清除可用标志并返回 true；无数据时返回 false 且不修改输出参数。
bool takeLatestPacket(TemperaturePacket &packet)
{
    if (!packetAvailable)
    {
        return false;
    }

    packet = latestPacket;
    packetAvailable = false;
    return true;
}

// 功能：消费当前最新的有效振动包。
// 返回：有数据时复制到 packet、清除可用标志并返回 true；无数据时返回 false 且不修改输出参数。
bool takeLatestVibrationPacket(VibrationPacket &packet)
{
    if (!vibrationPacketAvailable)
    {
        return false;
    }

    packet = latestVibrationPacket;
    vibrationPacketAvailable = false;
    return true;
}

// 功能：查询自 begin() 初始化以来通过校验的 TEMP 帧累计数量。
uint32_t validTemperaturePacketCount()
{
    return temperaturePacketCount;
}

// 功能：查询自 begin() 初始化以来通过校验的 VIB 帧累计数量。
uint32_t validVibrationPacketCount()
{
    return vibrationPacketCount;
}

// 功能：查询自 begin() 初始化以来无法解析为 TEMP 或 VIB 的非空、未溢出行累计数量；缓冲区溢出不计入此值。
uint32_t malformedPacketCount()
{
    return invalidPacketCount;
}

// 功能：直接读取 AUX 引脚的当前电平，判断 E22 此刻是否处于 HIGH 就绪状态。
bool auxIsReady()
{
    return digitalRead(GATEWAY_E22_AUX_PIN) == HIGH;
}
} // namespace E22GatewayReceiver
