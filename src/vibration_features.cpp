#include "vibration_features.h"

#include <math.h>

// 模块说明：在 200 ms 时间窗口内汇总三轴加速度幅值，并计算振动 RMS、峰值和窗口完成时的样本时间戳。
// 数据流：接收调用方提供的加速度样本，逐样本累计；窗口到期后通过 VibrationFeatureResult 输出特征。
// 运行约束：本模块不依赖 Arduino 硬件 API，窗口按传入的毫秒时间推进，输出结果后自动开始下一窗口。
namespace
{
constexpr uint32_t VIBRATION_WINDOW_MS = 200;

float sumSquares = 0.0f;
float peakG = 0.0f;
uint32_t sampleCount = 0;
uint32_t windowStartedAtMs = 0;
}

// 模块接口：提供窗口状态重置、单样本合成幅值计算和窗口特征累计功能。
namespace VibrationFeatures
{
// 功能：清空当前窗口的累计状态，并把新窗口的起点设置为指定时间。
// 参数：startedAtMs 是新窗口的起始时间，单位为毫秒。
void reset(uint32_t startedAtMs)
{
    sumSquares = 0.0f;
    peakG = 0.0f;
    sampleCount = 0;
    windowStartedAtMs = startedAtMs;
}

// 功能：计算一个样本的三轴加速度向量合成幅值，结果单位为 g。
// 返回：x、y、z 三个分量平方和的平方根。
float calculateAmplitudeG(const AccelerationSample &sample)
{
    return sqrtf(sample.xG * sample.xG +
                 sample.yG * sample.yG +
                 sample.zG * sample.zG);
}

// 功能：把一个样本加入当前窗口；窗口达到 200 ms 时计算 RMS 和峰值，并开始下一窗口。
// 参数：sampleTimeMs 为样本时间，单位毫秒；仅在窗口完成时才向 result 写入有效结果。
// 返回：true 表示本次已生成窗口结果，false 表示窗口仍在累计。
bool addSample(const AccelerationSample &sample,
               uint32_t sampleTimeMs,
               VibrationFeatureResult &result)
{
    const float amplitudeG = calculateAmplitudeG(sample);

    sumSquares += amplitudeG * amplitudeG;
    if (amplitudeG > peakG)
    {
        peakG = amplitudeG;
    }
    ++sampleCount;

    if (sampleTimeMs - windowStartedAtMs < VIBRATION_WINDOW_MS)
    {
        return false;
    }

    result.rmsAmplitudeG = sqrtf(sumSquares / static_cast<float>(sampleCount));
    result.peakAmplitudeG = peakG;
    result.sampleTimeMs = sampleTimeMs;

    reset(sampleTimeMs);
    return true;
}
} // namespace VibrationFeatures
