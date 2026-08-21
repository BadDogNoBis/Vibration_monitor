#include "gateway_diagnostics.h"

#include <Arduino.h>

#include "e22_gateway_receiver.h"

// 模块说明：负责网关侧串口诊断，把 E22 接收统计和已解析测量值输出为可读日志及 Teleplot 数据。
// 数据流：周期性查询 E22GatewayReceiver 的计数与 AUX 状态，并接收主循环转交的温度、振动数据包。
// 运行约束：update() 以 5 秒间隔非阻塞输出摘要；本模块只写调试串口，不提供 HTTP 或其他网络上报。
namespace
{
constexpr uint32_t SUMMARY_INTERVAL_MS = 5000;
uint32_t lastSummaryAtMs = 0;
}

// 模块接口：提供诊断初始化、周期摘要，以及温度和振动数据包的即时记录功能。
namespace GatewayDiagnostics
{
// 功能：建立周期摘要的初始时间基准，并在调试串口说明当前诊断输出方式。
// 副作用：更新模块计时状态并向 Serial 输出启动信息。
void begin()
{
    lastSummaryAtMs = millis();
    Serial.println("Gateway diagnostics mode: COM4 LoRa receiver output.");
    Serial.println("HTTP port 80 diagnostics disabled.");
    Serial.println("Raw frames use [LORA RX RAW]; parsed values use Teleplot format.");
}

// 功能：非阻塞检查 5 秒摘要周期，到期后输出各类接收计数和当前 E22 AUX 状态。
// 运行约束：周期未到时直接返回；计数值由 E22GatewayReceiver 维护。
void update()
{
    const uint32_t nowMs = millis();
    if (nowMs - lastSummaryAtMs < SUMMARY_INTERVAL_MS)
    {
        return;
    }

    lastSummaryAtMs = nowMs;
    Serial.printf(
        "[LORA RX SUMMARY] TEMP=%lu, VIB=%lu, MALFORMED=%lu, AUX=%s\n",
        static_cast<unsigned long>(E22GatewayReceiver::validTemperaturePacketCount()),
        static_cast<unsigned long>(E22GatewayReceiver::validVibrationPacketCount()),
        static_cast<unsigned long>(E22GatewayReceiver::malformedPacketCount()),
        E22GatewayReceiver::auxIsReady() ? "HIGH/READY" : "LOW/BUSY");
}

// 功能：把一个已解析的温度包输出为详细接收日志和 Teleplot 温度变量。
// 参数：packet 包含消息序列号、终端运行时间和摄氏温度；本函数不修改该数据包。
void recordTemperature(const TemperaturePacket &packet)
{
    Serial.printf(
        "[LORA RX OK] TEMP sequence=%lu, terminal_ms=%lu, temperature=%.4f C\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.temperatureC);
    Serial.printf(">gateway_temperature_c:%.4f\n", packet.temperatureC);
}

// 功能：把一个已解析的振动包输出为详细接收日志，以及 Teleplot 的 RMS 和峰值变量。
// 参数：packet 包含消息序列号、终端运行时间及单位为 g 的振动特征；本函数不修改该数据包。
void recordVibration(const VibrationPacket &packet)
{
    Serial.printf(
        "[LORA RX OK] VIB sequence=%lu, terminal_ms=%lu, rms=%.4f g, peak=%.4f g\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned long>(packet.terminalUptimeMs),
        packet.rmsAmplitudeG,
        packet.peakAmplitudeG);
    Serial.printf(">gateway_vibration_rms_g:%.4f\n", packet.rmsAmplitudeG);
    Serial.printf(">gateway_vibration_peak_g:%.4f\n", packet.peakAmplitudeG);
}
} // namespace GatewayDiagnostics
