# Implantable Pacemaker Wireless Charging System with Anti-EMI Design


![Project Status](https://img.shields.io/badge/Status-Prototype-orange) ![Language](https://img.shields.io/badge/Language-C%2B%2B%2FEmbedded-blue) ![Focus](https://img.shields.io/badge/Focus-Medical%20Device%20Security-red)

## 项目简介 (Introduction)
本项目为**校级大创项目**成果。旨在解决传统植入式心脏起搏器电池更换需要二次手术的痛点，设计了一套基于无线充电技术的供电方案。

针对无线充电过程中可能引入的**射频干扰**及**外界强磁场（如MRI环境）风险**，本项目重点构建了“信号层”与“电路层”的双重抗干扰防御机制，确保起搏器在充电及复杂电磁环境下的生命维持功能安全性。

## 核心功能 (Key Features)

* **智能模式切换 (Smart Mode Switching):** 独特的 NFC 握手机制，实现充电状态与正常工作状态的无缝安全切换。
* **VOO 安全起搏 (VOO Pacing Mode):** 充电期间自动强制进入固定频率起搏模式，防止电磁干扰误触发或抑制起搏脉冲。
* **硬件级抗干扰 (Hardware Shielding):** 采用纳米晶磁导片包覆与常开式线圈设计，物理阻断强磁场下的热效应。

## 系统架构设计 (System Architecture)

### 1. 信号层：抗干扰控制逻辑 (Signal Layer Design)
本人负责核心的嵌入式控制逻辑设计，采用有限状态机 (FSM) 确保系统稳定性：

* **握手机制**: 只有收到特定的“询问帧”并校验通过后，才开启充电通路。
* **VOO 模式**: 充电开始时，系统无视感知信号，以固定频率（如 60-80 bpm）发放脉冲，避免充电噪声被误判为心电信号。
* **看门狗保护**: 监测通信状态，若信号中断超过 **1秒**，立即强制恢复自适应起搏模式。

```mermaid
stateDiagram-v2
    [*] --> Normal_Sensing_Mode
    
    Normal_Sensing_Mode --> Handshake_Check: 收到NFC询问帧
    Handshake_Check --> Normal_Sensing_Mode: 校验失败
    
    Handshake_Check --> VOO_Charging_Mode: 校验通过 & 确认充电
    
    state VOO_Charging_Mode {
        [*] --> Fixed_Pacing
        Fixed_Pacing --> Monitor_Interference
    }
    
    VOO_Charging_Mode --> Normal_Sensing_Mode: 充电结束 OR 通信中断>1s