# Sensor Node 项目协作说明

本文件适用于整个 `sensor_node` 项目。开始工作前，先阅读本文件、`platformio.ini`，以及与任务直接相关的源码和头文件。

## 最高优先级：不确定时先询问

- 遇到任何无法从用户说明、现有代码、配置或文档中确认的内容，先向用户提问，得到答复后再继续；不要自行假设。
- 尤其不得猜测硬件接线、引脚分配、设备型号、通信参数、数据协议、兼容性要求、期望行为和故障现象。
- 发现用户要求与现有实现冲突，或不同文件之间的信息不一致时，先说明已确认的信息、冲突点及其影响，再询问用户。
- 不要为了推进任务而静默采用“常见默认值”、虚构项目背景或替用户做具有实质影响的选择。
- 对可通过仓库内容直接核实的问题，应先检查相关文件；检查后仍不确定，再询问用户。

## 项目背景

- 这是一个基于 PlatformIO、Arduino framework 和 ESP32 平台的传感器节点与 LoRa 网关工程。
- 工程通过编译宏在同一套 `src/` 中构建两种设备角色：
  - `esp32`：终端传感器节点，开发板为 `esp32dev`，也是当前默认构建环境，使用 `DEVICE_ROLE_TERMINAL`。
  - `gateway_wt32`：网关，开发板为 `wt32-eth01`，使用 `DEVICE_ROLE_GATEWAY`。
- 终端当前采集两类数据：
  - DS18B20 温度，OneWire 数据脚为 GPIO4，约每 1 秒产生一次读数。
  - LIS3DH 三轴加速度，I2C 使用 GPIO21/SDA、GPIO22/SCL；当前按 400 Hz 采样，并以 200 ms 窗口计算振动 RMS 和峰值。
- 终端通过 E22-400T22D 模块以 UART2、9600 baud、8-N-1、透明传输模式发送数据；当前终端 UART 引脚为 GPIO16/RX2 和 GPIO17/TX2。
- 网关使用 WT32-ETH01 的 GPIO5/RXD2、GPIO17/TXD2 连接 E22，GPIO35 读取 AUX；当前功能是接收、校验并通过 115200 baud 调试串口输出诊断信息，HTTP 诊断目前处于禁用状态。
- 当前空口数据是以 CRLF 结束的 ASCII 文本帧：
  - 温度：`TEMP,<sequence>,<terminalUptimeMs>,<temperatureC>`
  - 振动：`VIB,<sequence>,<terminalUptimeMs>,<rmsAmplitudeG>,<peakAmplitudeG>`
- `test/test_e22_link/` 配合 `platformio-e22-test.ini` 提供 E22 链路硬件收发测试。它依赖实际接线，不应当作无需硬件的普通单元测试。

## 代码结构

- `src/main.cpp`：根据设备角色调用各模块的 `begin()` 和 `update()`。
- `src/accelerometer.cpp`：LIS3DH 初始化与采样，并协调振动滤波和特征计算。
- `src/vibration_filter.cpp`：独立于 Arduino 硬件 API 的振动滤波与样本剔除边界；实际软件滤波参数确认前保持直通。
- `src/vibration_features.cpp`：独立于 Arduino 硬件 API 的振动窗口与 RMS、峰值特征计算。
- `src/temperature_sensor.cpp`：DS18B20 温度采集。
- `src/temperature_to_terminal_e22.cpp`、`src/vibration_to_terminal_e22.cpp`：把最新测量值提交给终端 E22 发送模块。
- `src/terminal_e22_to_gateway.cpp`：终端侧 E22 文本帧发送。
- `src/e22_gateway_receiver.cpp`：网关侧串口接收、分帧、解析和范围校验。
- `src/gateway_diagnostics.cpp`：网关串口诊断与 Teleplot 格式输出。
- `include/pins.h`、`include/gateway_pins.h`：硬件引脚定义。
- `include/temperature_packet.h`、`include/vibration_packet.h`：网关内部数据结构。

## 修改原则

- 修改范围保持最小，只处理用户当前要求；不要顺手重构或修改无关代码。
- 修改前检查相关调用链、配置和现有未提交改动，保留用户已有工作。
- 未经用户明确同意，不得更改引脚、开发板型号、E22 工作模式、UART 参数、传感器采样策略或空口协议。
- `TEMP`/`VIB` 帧格式属于终端与网关之间的兼容边界。若确需修改，必须同步检查发送端、接收端、缓冲区大小、字段校验和硬件测试，并先向用户确认兼容性要求。
- 未经用户确认，不新增生产依赖，不升级 PlatformIO 平台或库版本。
- 不执行固件上传、设备擦除、串口监视或其他会占用/改变真实硬件状态的操作，除非用户明确要求。
- 不创建提交、不推送远端，也不改写 Git 历史，除非用户明确要求。

## 编码约定

- 延续现有 Arduino C++ 风格：模块使用命名空间组织，通过 `begin()` 初始化、`update()` 轮询。
- 保持主循环可响应；新增周期任务优先使用基于 `millis()`/`micros()` 的非阻塞状态机，不在 `loop()` 路径加入长时间 `delay()` 或阻塞等待。
- 时间差计算需保持对计数器回绕安全，例如使用无符号减法或现有的有符号差值方式。
- 嵌入式热路径优先使用固定大小缓冲区和栈/静态存储；避免不必要的动态内存分配和 `String` 拼接。
- 所有来自串口或无线链路的数据都视为不可信输入：检查长度、字段数量、数值范围、溢出和终止符。
- 保留并沿用现有边界检查。调整消息内容时同时核对 `snprintf` 返回值与发送/接收缓冲区容量。
- 硬件相关注释应说明接线、限制或选择原因；不要添加只复述代码的注释。
- 新增公开接口时同步更新对应头文件，命名和目录布局保持与现有模块一致。

## 构建与验证

- 默认终端构建：`pio run` 或 `pio run -e esp32`。
- 网关构建：`pio run -e gateway_wt32`。
- E22 链路测试固件构建：`pio run -c platformio-e22-test.ini`。
- 仅修改某一角色的专用代码时，至少构建对应环境；修改 `main.cpp`、共享头文件、数据协议或公共配置时，应构建终端和网关两个环境。
- 涉及 E22 硬件链路时，编译成功不等于硬件验证成功。需要上传或实机测试时先向用户确认设备、端口、接线与操作授权。
- 如果本机缺少 PlatformIO、依赖下载失败或没有连接硬件，应明确报告已完成的检查、未验证内容和原因，不得声称验证通过。

## 交付要求

- 完成后简要说明修改了什么、影响哪些设备角色、执行了哪些验证及其结果。
- 明确列出尚未验证的硬件行为、风险或需要用户确认的事项。
- 不隐藏警告、构建失败或与需求不一致的发现。
