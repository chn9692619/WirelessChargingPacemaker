/**
 * @file main_simulation.cpp
 * @brief Wireless Charging Safety Protocol & State Machine for Pacemaker
 * @author [ZENG]
 * * @details
 * This simulation demonstrates the signal layer logic for an implantable pacemaker.
 * It implements:
 * 1. Custom NFC Communication Protocol (Frame validation)
 * 2. Finite State Machine (FSM) for mode switching
 * 3. Fail-safe mechanisms (Watchdog timer for interference protection)
 */

#include <iostream>
#include <vector>
#include <cstdint>
#include <chrono>
#include <thread>
#include <iomanip>

// ==========================================
// 1. Protocol Definitions (协议定义)
// ==========================================
const uint8_t FRAME_HEADER      = 0xA5; // 帧头魔数
const uint8_t CMD_QUERY         = 0x10; // 外部充电器发送：询问
const uint8_t CMD_START_CHARGE  = 0x11; // 外部充电器发送：确认开始
const uint8_t CMD_KEEP_ALIVE    = 0x12; // 心跳包
const uint8_t CMD_STOP          = 0x13; // 停止充电
const uint8_t CMD_ACK           = 0x06; // 起搏器回复：确认

// 模拟系统时间步进 (ms)
uint32_t sys_tick_ms = 0;

// ==========================================
// 2. Hardware Abstraction Layer (硬件抽象层模拟)
// ==========================================
class HardwareHAL {
public:
    static uint32_t get_tick_count() {
        return sys_tick_ms; // 返回模拟的系统时钟
    }

    static void set_pacing_mode_VOO(int frequency_bpm) {
        std::cout << "[HW_LOG] >> MODE SWITCH: VOO (Fixed Pacing). "
                  << "Sensing DISABLED. Rate: " << frequency_bpm << " bpm." << std::endl;
    }

    static void set_pacing_mode_Sensing() {
        std::cout << "[HW_LOG] >> MODE SWITCH: DDD/VVI (Sensing Mode). "
                  << "Sensing ENABLED. Detecting intrinsic rhythm." << std::endl;
    }

    static void set_charging_coil_circuit(bool closed) {
        if (closed) {
            std::cout << "[HW_LOG] >> GPIO: High. MOSFET ON. Charging circuit CLOSED." << std::endl;
        } else {
            std::cout << "[HW_LOG] >> GPIO: Low. MOSFET OFF. Charging circuit OPEN (Physical Isolation)." << std::endl;
        }
    }

    static void send_nfc_data(uint8_t cmd, uint8_t status) {
        std::cout << "[NFC_TX] Sending Frame: [CMD: 0x" << std::hex << (int)cmd 
                  << ", Status: 0x" << (int)status << "]" << std::dec << std::endl;
    }
};

// ==========================================
// 3. Core Logic Controller (核心逻辑)
// ==========================================
class PacemakerController {
private:
    enum State {
        MODE_SENSING,     // 正常自检模式
        MODE_HANDSHAKE,   // 握手确认中
        MODE_CHARGING     // 充电模式 (VOO)
    };

    State current_state;
    uint32_t last_comm_timestamp;
    const uint32_t TIMEOUT_THRESHOLD = 1000; // 1秒超时阈值

    // 简单的异或校验
    uint8_t calculate_checksum(const std::vector<uint8_t>& frame) {
        uint8_t sum = 0;
        for (size_t i = 0; i < frame.size() - 1; ++i) {
            sum ^= frame[i];
        }
        return sum;
    }

public:
    PacemakerController() : current_state(MODE_SENSING), last_comm_timestamp(0) {}

    // 初始化系统
    void init() {
        std::cout << "[SYS] System Initialized." << std::endl;
        HardwareHAL::set_pacing_mode_Sensing();
        HardwareHAL::set_charging_coil_circuit(false);
    }

    // 主循环逻辑 (模拟每100ms调用一次)
    void process_cycle() {
        uint32_t now = HardwareHAL::get_tick_count();

        if (current_state == MODE_CHARGING) {
            // 检查超时 (Watchdog logic)
            if (now - last_comm_timestamp > TIMEOUT_THRESHOLD) {
                std::cout << "[ALERT] Communication Timeout (>1s)! Potential interference or distance issue." << std::endl;
                force_stop_charging();
            }
        }
    }

    // 处理接收到的NFC数据帧
    // Frame format: [HEADER, CMD, DATA, CHECKSUM]
    void on_nfc_frame_received(const std::vector<uint8_t>& frame) {
        if (frame.size() < 4) return;
        
        // 1. 校验头码
        if (frame[0] != FRAME_HEADER) {
            std::cout << "[ERR] Invalid Header." << std::endl;
            return;
        }

        // 2. 校验Checksum
        if (calculate_checksum(frame) != frame.back()) {
            std::cout << "[ERR] Checksum Failed." << std::endl;
            return;
        }

        uint8_t cmd = frame[1];
        handle_command(cmd);
    }

private:
    void handle_command(uint8_t cmd) {
        uint32_t now = HardwareHAL::get_tick_count();

        switch (current_state) {
            case MODE_SENSING:
                if (cmd == CMD_QUERY) {
                    std::cout << "[NFC_RX] Query received. Entering Handshake..." << std::endl;
                    current_state = MODE_HANDSHAKE;
                    HardwareHAL::send_nfc_data(CMD_ACK, 0x01); // 回复准备就绪
                }
                break;

            case MODE_HANDSHAKE:
                if (cmd == CMD_START_CHARGE) {
                    std::cout << "[NFC_RX] Start Command received. Switching to VOO..." << std::endl;
                    start_charging_sequence(now);
                }
                break;

            case MODE_CHARGING:
                if (cmd == CMD_KEEP_ALIVE) {
                    // 喂狗
                    last_comm_timestamp = now;
                    // std::cout << "[NFC_RX] Keep-Alive." << std::endl; // 减少刷屏
                } else if (cmd == CMD_STOP) {
                    std::cout << "[NFC_RX] Stop Command received." << std::endl;
                    normal_stop_charging();
                }
                break;
        }
    }

    void start_charging_sequence(uint32_t timestamp) {
        HardwareHAL::set_pacing_mode_VOO(70); // 设定70bpm固定频率
        HardwareHAL::set_charging_coil_circuit(true); // 闭合充电回路
        last_comm_timestamp = timestamp;
        current_state = MODE_CHARGING;
    }

    void normal_stop_charging() {
        std::cout << "[SYS] Charging finished normally." << std::endl;
        restore_sensing_mode();
    }

    void force_stop_charging() {
        std::cout << "[SYS] EMERGENCY STOP TRIGGERED." << std::endl;
        restore_sensing_mode();
    }

    void restore_sensing_mode() {
        HardwareHAL::set_charging_coil_circuit(false); // 物理断开
        HardwareHAL::set_pacing_mode_Sensing();        // 恢复感知
        current_state = MODE_SENSING;
    }
};

// ==========================================
// 4. Test Scenario (测试场景模拟)
// ==========================================
int main() {
    PacemakerController pm;
    pm.init();

    std::cout << "\n--- Scenario 1: Normal Charging Process ---" << std::endl;
    
    // 1. 外部发送询问帧 [Header, Query, Data, Checksum]
    // Checksum = A5 ^ 10 ^ 00 = B5
    pm.on_nfc_frame_received({FRAME_HEADER, CMD_QUERY, 0x00, 0xB5});
    
    // 2. 外部发送开始充电指令
    // Checksum = A5 ^ 11 ^ 00 = B4
    pm.on_nfc_frame_received({FRAME_HEADER, CMD_START_CHARGE, 0x00, 0xB4});

    // 3. 模拟充电过程中的心跳包维持 (持续500ms)
    for (int i = 0; i < 5; i++) {
        sys_tick_ms += 100; // 时间流逝
        pm.process_cycle();
        // 发送心跳包
        pm.on_nfc_frame_received({FRAME_HEADER, CMD_KEEP_ALIVE, 0x00, 0xB7});
    }

    // 4. 正常结束
    sys_tick_ms += 100;
    pm.on_nfc_frame_received({FRAME_HEADER, CMD_STOP, 0x00, 0xB6});


    std::cout << "\n--- Scenario 2: Interference/Timeout Simulation ---" << std::endl;
    
    // 重新进入充电模式
    pm.on_nfc_frame_received({FRAME_HEADER, CMD_QUERY, 0x00, 0xB5});
    pm.on_nfc_frame_received({FRAME_HEADER, CMD_START_CHARGE, 0x00, 0xB4});

    std::cout << "[TEST] Simulating signal loss (User walks away or MRI interference)..." << std::endl;
    
    // 模拟时间流逝，但不发送任何数据包
    for (int i = 0; i < 15; i++) { // 1.5秒过去
        sys_tick_ms += 100;
        pm.process_cycle(); // 这里的逻辑应该会触发超时
    }

    return 0;
}