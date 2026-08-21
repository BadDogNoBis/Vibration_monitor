# Sensor Node 物理引脚连接

[打开浏览器版接线图](WIRING.html)

本文仅记录当前工程中的非电源引脚连接。VCC、3.3V、5V 和常规 GND 供电连接不在本文范围内；E22 的 M0/M1 接地属于工作模式配置，因此单独列出。

方向标记：`--->` 表示信号向右，`<---` 表示信号向左，`<--->` 表示双向，`NC` 表示不连接。

## 终端传感器节点（ESP32 DevKit）

### DS18B20

```text
ESP32 DevKit                         DS18B20
GPIO4 / OneWire DQ  <-------------> DQ
```

### LIS3DH

```text
ESP32 DevKit                         LIS3DH
GPIO21 / SDA        <-------------> SDA
GPIO22 / SCL        --------------> SCL
3.3V                --------------- CS
```

### E22-400T22D

```text
ESP32 DevKit                         E22-400T22D
GPIO16 / RX2        <-------------- TXD
GPIO17 / TX2        --------------> RXD
GND                 --------------- M0   （透明传输模式）
GND                 --------------- M1   （透明传输模式）
NC                  - - - - - - -  AUX  （当前配置为 -1）
```

## 网关（WT32-ETH01）

### 烧录与串口调试接口

WT32-ETH01 的六针烧录接口定义如下：

```text
烧录接口针号       引脚
Pin 1              EN
Pin 2              GND
Pin 3              3V3
Pin 4              TXD / GPIO1 / U0TXD
Pin 5              RXD / GPIO3 / U0RXD
Pin 6              IO0 / BOOT
```

使用 3.3 V TTL USB 转串口模块时，串口信号需要交叉连接：

```text
WT32-ETH01                           USB 转串口模块
TXD / GPIO1 / U0TXD  -------------> RXD
RXD / GPIO3 / U0RXD  <------------- TXD
GND                  --------------- GND  （必须共地）
```

这里的烧录 `TXD/RXD` 是 UART0 的 GPIO1/GPIO3，不是连接 E22 所使用的 GPIO17/GPIO5。

### EN、IO0 与运行/烧录模式

```text
正常运行模式
IO0 / BOOT          NC 或保持高电平
EN                   保持高电平

进入烧录模式
IO0 / BOOT          --------------- GND
EN                   先拉低再释放为高电平（或在 IO0 接地时重新上电）

烧录完成后运行程序
IO0 / BOOT          断开与 GND 的连接
EN                   再拉低并释放一次，使板卡复位进入正常运行模式
```

`EN` 为高电平有效：保持高电平时芯片运行，短暂拉低会复位。`IO0` 的电平在复位时决定启动模式；低电平进入串口烧录，高电平或悬空进入已烧录程序。

### E22-400T22D

```text
WT32-ETH01                           E22-400T22D
GPIO5 / RXD2        <-------------- TXD
GPIO17 / TXD2       --------------> RXD
GPIO35              <-------------- AUX  （GPIO35 仅作输入）
GND                 --------------- M0   （透明传输模式）
GND                 --------------- M1   （透明传输模式）
```
