# MotorDebuggingSoftware

新能源汽車驱动电机调试软件，基于 Qt 6 / C++17 / Qt Widgets，面向 PMN072200 电机控制器及《中置电机通讯协议 V5.2》所描述的 CAN 通讯。

## 当前基线

- Qt 6.7.3 + C++17，Qt Widgets。
- USBCAN-II：参考 PowerBatteryManagementSystem 的 ControlCAN.dll + QLibrary 动态加载方案。
- CAN 协议解析独立于 UI，按 Intel 小端格式解码。
- 深色工业风格主界面，包含实时监控、实时波形、CAN 报文/指令、故障诊断、协议对照。
- 首次启动默认仅接收，不自动发送任何电机控制指令。指令发送需用户明确操作。

## 协议依据

以项目资料《中置电机通讯协议V5.2_20220630》为准。该文件正文首页标注“通讯控制协议 V5.1 / 2022.05.31”，文件名标注 V5.2 / 2022.06.30；软件不自行推断版本差异，后续以用户确认的协议文件原始字段为依据。

NodeId 默认 1：
| 报文 | CAN ID | 方向 | 周期 |
|---|---:|---|---:|
| VCU1_Command | 0x200 + NodeId | VCU → MCU | 20 ms |
| MCU_Status1 | 0x180 + NodeId | MCU → VCU | 20 ms |
| MCU_Status2 | 0x280 + NodeId | MCU → VCU | 100 ms |
| MCU_Status3 | 0x380 + NodeId | MCU → VCU | 10 ms |

协议定义 Intel 小端；控制器指令及反馈转矩为 0.1 Nm/bit、偏移 -1000 Nm；转速为 1 rpm/bit、偏移 -30000 rpm；位置为 1 count/bit、偏移 -32768；温度为 1 °C/bit、偏移 -40 °C；母线电压为 0.1 V/bit；母线电流为 0.1 A/bit、偏移 -1000 A；相电流为 0.1 A/bit。

## 构建

使用 Qt Creator 打开 `MotorDebuggingSoftware.pro`，选择 Qt 6.7.3 / MSVC 2022 64-bit Kit，运行 qmake 并构建。

Windows 实机连接需要将与设备驱动匹配、具备合法授权的 `ControlCAN.dll` 放到 exe 同目录。仓库不附带厂商驱动 DLL。设备类型默认沿用参考项目的 USBCAN-II 类型值 4；请根据实际适配器驱动版本核对。

## 安全提示

电机控制指令可能导致电机转动。初始版本不自动使能、不自动周期发送；发送前需确认电机机械固定、驱动轮/负载安全、急停可用、NodeId 与波特率正确。CAN 波特率由协议文档规定为 250/500 kbit/s、由用户确认，软件默认 250 kbit/s，不代表已确认现场控制器设置。

## 当前状态

第一阶段：工程骨架、协议解析、USBCAN-II 适配层与主要页面框架。真实硬件联调和 Windows MSVC 编译需在本地完成。


## 运行配置

程序启动时会读取 EXE 同级目录下的 `config/config.ini`。当前可配置功能：

```ini
[Features]
# 是否显示顶部的“启动模拟”按钮：true 显示，false 隐藏
ShowSimulationButton=true
```

修改该值后重新启动软件即可生效，无需重新编译。配置文件缺失或值无法识别时，默认显示模拟按钮。qmake 和 CMake 构建均会将该文件复制到各自 Debug/Release 的 `output/config/config.ini`。
