// Verified against xiaozhi-esp32 main @ 2aadcead (ESP-IDF v6.1 / MCP ToolResult API).
// motor_controller.h
// 给小智（xiaozhi-esp32）加两轮直流电机控制，注册 5 个 MCP 工具供云端模型调用。
// 适配硬件：mini L298N（无 ENA/ENB，只能正反转）+ 两个 N20 电机。
// 用法：放到 main/boards/bread-compact-wifi/ 目录下，在 compact_wifi_board.cc 里 include 并实例化。
// 头文件实现，不需要改 CMakeLists。

#pragma once

#include <driver/gpio.h>
#include <esp_timer.h>
#include <esp_log.h>

#include "mcp_server.h"

class MotorController {
public:
    MotorController(gpio_num_t in1, gpio_num_t in2, gpio_num_t in3, gpio_num_t in4)
        : pins_{in1, in2, in3, in4} {
        for (auto pin : pins_) {
            gpio_reset_pin(pin);
            gpio_set_direction(pin, GPIO_MODE_OUTPUT);
            gpio_set_level(pin, 0);
        }

        esp_timer_create_args_t args = {};
        args.callback = &MotorController::OnAutoStop;
        args.arg = this;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "motor_auto_stop";
        ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));

        RegisterTools();
        ESP_LOGI(TAG, "Motor ready: IN1=%d IN2=%d IN3=%d IN4=%d",
                 static_cast<int>(in1), static_cast<int>(in2),
                 static_cast<int>(in3), static_cast<int>(in4));
    }

    ~MotorController() {
        Stop();
        if (timer_ != nullptr) {
            esp_timer_delete(timer_);
            timer_ = nullptr;
        }
    }

    void Stop() {
        if (timer_ != nullptr) {
            esp_timer_stop(timer_);
        }
        SetPins(0, 0, 0, 0);
    }

    // 左右电机镜像安装，所以“前进”时两侧电平是相反的
    void Forward(int ms)   { SetPins(1, 0, 0, 1); StartTimer(ms); }
    void Back(int ms)      { SetPins(0, 1, 1, 0); StartTimer(ms); }
    void TurnLeft(int ms)  { SetPins(0, 1, 0, 1); StartTimer(ms); }
    void TurnRight(int ms) { SetPins(1, 0, 1, 0); StartTimer(ms); }

private:
    static constexpr const char* TAG = "Motor";

    gpio_num_t pins_[4];
    esp_timer_handle_t timer_ = nullptr;

    void SetPins(int a, int b, int c, int d) {
        gpio_set_level(pins_[0], a);
        gpio_set_level(pins_[1], b);
        gpio_set_level(pins_[2], c);
        gpio_set_level(pins_[3], d);
    }

    void StartTimer(int ms) {
        esp_timer_stop(timer_);
        esp_timer_start_once(timer_, static_cast<uint64_t>(ms) * 1000);
    }

    static void OnAutoStop(void* arg) {
        static_cast<MotorController*>(arg)->Stop();
    }

    void RegisterTools() {
        auto& server = McpServer::GetInstance();

        server.AddTool("self.car.forward",
            "让小车向前直行。到时间会自动停车，不需要再调用 stop。",
            PropertyList({Property("duration_ms", kPropertyTypeInteger, 1000, 100, 5000)}),
            [this](const PropertyList& p) -> ReturnValue {
                Forward(p["duration_ms"].value<int>());
                return true;
            });

        server.AddTool("self.car.back",
            "让小车向后退。到时间会自动停车。",
            PropertyList({Property("duration_ms", kPropertyTypeInteger, 1000, 100, 5000)}),
            [this](const PropertyList& p) -> ReturnValue {
                Back(p["duration_ms"].value<int>());
                return true;
            });

        server.AddTool("self.car.turn_left",
            "让小车原地向左转。到时间会自动停车。",
            PropertyList({Property("duration_ms", kPropertyTypeInteger, 800, 100, 5000)}),
            [this](const PropertyList& p) -> ReturnValue {
                TurnLeft(p["duration_ms"].value<int>());
                return true;
            });

        server.AddTool("self.car.turn_right",
            "让小车原地向右转。到时间会自动停车。",
            PropertyList({Property("duration_ms", kPropertyTypeInteger, 800, 100, 5000)}),
            [this](const PropertyList& p) -> ReturnValue {
                TurnRight(p["duration_ms"].value<int>());
                return true;
            });

        server.AddTool("self.car.stop",
            "立刻停车。用户说停、停下、别动时调用。",
            PropertyList(),
            [this](const PropertyList& p) -> ReturnValue {
                Stop();
                return true;
            });
    }
};
