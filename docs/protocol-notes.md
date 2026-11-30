# 中置电机 CAN 协议摘录（以用户提供文档为准）

## 文档标识

用户上传文件名：`中置电机通讯协议V5.2_20220630(2).docx`。正文第一页标题为“通讯控制协议 V5.1”，日期 2022.05.31。文件名与正文封面标识不一致，软件保留该事实，不推断未提供的版本差异。

## 通讯约定

- CAN 速率：250/500 kbit/s，由用户确认。
- 多字节数据：Intel 格式，低字节在前。
- 故障信息位：0 正常，1 故障。
- 无效/预留字节填 00H，无效/预留位为 0。

## 报文定义（NodeId=1）

| 报文 | ID 基址 | 实际 ID | 方向 | 周期 |
|---|---:|---:|---|---:|
| VCU1_Command | 0x200 | 0x201 | VCU→MCU | 20 ms |
| MCU_Status1 | 0x180 | 0x181 | MCU→VCU | 20 ms |
| MCU_Status2 | 0x280 | 0x281 | MCU→VCU | 100 ms |
| MCU_Status3 | 0x380 | 0x381 | MCU→VCU | 10 ms |

## VCU1_Command（8 Bytes）

- Byte0 Bit0：0 不使能，1 使能。
- Byte0 Bit1~2：DriveMode，0 扭矩控制，1 速度控制，2 位置控制。
- Byte0 Bit3：LocateCmd，0 不需要定位，1 开始定位。
- Byte1~2：TorqueCmd，16bit unsigned，0.1 Nm/bit，偏移 -1000 Nm，范围 -1000～1000 Nm；正扭矩前进，负扭矩后退。
- Byte3~4：SpeedCmd，16bit unsigned，1 rpm/bit，偏移 -30000，范围 -30000～30000 rpm；正前进、负后退。
- Byte5~6：PosCmd，16bit unsigned，偏移 -32768，范围 -32768～32768；方向轮机械周精度 1000，正前方 0，左转 90°=-250，右转 90°=250。
- Byte7：预留，填 00H。

## MCU_Status1（8 Bytes）

- Byte0 Bit0：MCU_Enable_State，0 不使能，1 使能。
- Byte0 Bit1：DriveMode_State，0 扭矩，1 速度。
- Byte0 Bit2：电磁刹状态，0 抱死，1 松闸。
- Byte0 Bit3~4：MCU 系统状态，0 自检（无法接收指令），1 待机（可以接收指令），2 故障。
- Byte1~2：TorqueFdk，16bit unsigned，0.1 Nm/bit，偏移 -1000 Nm。
- Byte3~4：SpeedFdk，16bit unsigned，1 rpm/bit，偏移 -30000 rpm。
- Byte5：MotorTemp，1 °C/bit，偏移 -40 °C。
- Byte6：ControlTemp，1 °C/bit，偏移 -40 °C。
- Byte7：ErrorCode，见下方故障代码表。

## MCU_Status2（8 Bytes）

- Byte0~1：Udc，16bit unsigned，0.1 V/bit，0～200 V。
- Byte2~3：Idc，16bit unsigned，0.1 A/bit，偏移 -1000 A，范围 -1000～1000 A。
- Byte4~5：Iphase，16bit unsigned，0.1 A/bit，0～1000 A。
- Byte6~7：限功率标志，协议称 Bit48～Bit60（共 13 项），按此 16bit 字段的低 13 位顺序显示：
  - Bit48 电机过温限功率
  - Bit49 控制器过温限功率
  - Bit50 过压限功率
  - Bit51 欠压限功率
  - Bit52 相电流限功率
  - Bit53 母线电流限功率
  - Bit54 超速限速
  - Bit55 过载限幅
  - Bit56 功率超限限功率
  - Bit57 控制器温度传感器损坏限功率
  - Bit58 电机温度传感器损坏限功率
  - Bit59 母线电流传感器故障
  - Bit60 通讯故障

## MCU_Status3（8 Bytes）

原文第 3.4 节标题写作“驱动电机状态 2”，但 ID 和报文名称为 0x380+NodeId（MCU_Status3），周期 10ms。Byte0~1：PosFdk，16bit unsigned，偏移 -32768，范围 -32768～32767；机械周精度 1000，正前方 0，左转 90°=-250，右转 90°=250。

## 故障代码

0 无故障；1 U相软件过流；2 V相软件过流；3 W相软件过流；4 硬件过流；5 功率模块故障；6 母线过流；7 母线过压；8 母线欠压；9 电机超速；10 电机过载；11 控制器过载；12 电机过热；13 控制器过热；14 电机温度传感器故障；15 控制器温度传感器故障；16 电机编码器故障；17 电机堵转故障；20 实时故障1；21 相电流传感器故障；22 母线电流传感器故障；23 电机失控故障；27 预充电故障；29 通讯故障；35 缺相故障；37 上电故障；40 实时故障2；41 实时故障3。

## 软件实现注意事项

1. 所有 16bit 字段按 Intel 小端读取。
2. 对 unsigned+offset 字段，工程值 = 原始无符号值 × 比例 + 偏移量。
3. Byte6~7 限功率字段目前按 16bit 小端取低 13 位，依据原文 Bit48～Bit60 逐项映射；实际设备应核对。
4. 发送命令按协议反算原始值。初版仅单次手动发送，不启用自动周期发送。
5. 原文 PosCmd 范围写 -32768～32768，而 16bit unsigned + 偏移 -32768 实际可表示到 32767；代码按 16bit 可表示范围限制为 -32768～32767。
