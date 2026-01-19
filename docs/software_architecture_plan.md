# Ye-qi-Car 软件架构规划书：桌面宠物机器人

## 1. 产品定位与需求分析

**Ye-qi-Car** 定位为一款**具有实用功能的桌面宠物机器人**。它兼具“情感陪伴”与“工具属性”。

-   **桌面宠物 (Pet Mode)**:
    -   **核心交互**: 拟人化的表情（眼睛）、生动的动画（眨眼、张望、开心、困惑）。
    -   **行为逻辑**: 具有一定的自主性（Idle 模式下随机动作），能对传感器（抚摸、光线、距离）做出反应。
    -   **视觉风格**: 类似 Mo-Chan/RoboEyes，强调几何图形的动态变化。
-   **配置工具 (Utility Mode)**:
    -   **核心交互**: 类似智能手表或手环的菜单系统。
    -   **功能集合**: 配网 (WiFi)、电机参数校准、系统信息查看、OTA 升级、传感器数据监控。
    -   **视觉风格**: 现代 UI，列表、开关、滑块、图表。

## 2. 总体软件架构：基于 FreeRTOS + LVGL 的分层设计

为了同时满足“高帧率动画”和“复杂菜单交互”的需求，我们采用**分层架构 (Layered Architecture)**，并利用 ESP32-S3 的双核优势进行任务解耦。

### 架构图示

```mermaid
graph TD
    User[用户/环境] --> Input[输入层: 触摸/按键/传感器]
    
    subgraph "Application Layer (应用层)"
        PetApp[宠物表情 App] <--> StateM[状态管理器] <--> MenuApp[系统设置 App]
        Behavior[行为决策引擎] -.-> PetApp
    end

    subgraph "UI Framework (界面层)"
        LVGL_Core[LVGL 核心]
        LVGL_Face[Face Widget (自定义控件)]
        LVGL_Widgets[标准控件 (List, Btn, Label)]
    end

    subgraph "System Service Layer (服务层)"
        AnimMgr[动画管理器]
        ConfigMgr[配置存储 (NVS)]
        SensorHub[传感器数据融合]
        PowerMgr[电源管理]
    end

    subgraph "HAL (硬件抽象层)"
        DispDr[屏幕驱动 (SPI/DMA)]
        MotorDr[电机驱动 (MCPWM)]
        IMU_Dr[陀螺仪驱动]
        WiFi_BT[无线通信]
    end

    Input --> SensorHub
    SensorHub --> Behavior
    MenuApp --> ConfigMgr
    Behavior --> MotorDr
    LVGL_Core --> DispDr
```

---

## 3. 关键模块设计方案

### 3.1 界面层 (UI Layer) - "双模态"设计

利用 LVGL 的 `Screen` (屏幕) 概念来实现模式切换。

#### A. 宠物模式 (Pet Screen)
这是默认的主界面。
-   **实现方案**: 不要使用低效的像素绘制（如 `drawPixel`）。利用 **LVGL 对象**来构建眼睛。
    -   **眼睛**: 使用 `lv_obj` (矩形)，通过 `lv_obj_set_style_radius` 设置圆角，实现方眼/圆眼的变换。
    -   **眼睑/表情**: 使用 `lv_obj` 作为遮罩 (Mask) 或容器，通过 `lv_obj_set_style_clip_corner` 实现“切割”效果（如半闭眼、生气的斜眼）。
    -   **动画**: 使用 LVGL 自带的 `lv_anim_t` 动画引擎。相比 RoboEyes 的逐帧计算，LVGL 动画支持贝塞尔曲线（Ease-in/out），效果更丝滑且占用 CPU 更少。
-   **优势**: 硬件加速渲染，帧率高，且容易扩展（如添加眉毛、嘴巴）。

#### B. 设置模式 (Settings Screen)
这是工具界面。
-   **实现方案**: 使用 LVGL 标准控件。
    -   **Tileview / Tabview**: 实现类似 Apple Watch 的页面滑动切换。
    -   **List**: 滚动菜单。
    -   **Arc/Slider**: 调节亮度、音量、速度。
-   **进入方式**: 在宠物模式下“双击屏幕”或“长按按键”触发 `lv_scr_load_anim` 切换到设置屏。

### 3.2 行为决策层 (Behavior Engine)
这是机器人的“大脑”，独立于 UI 存在。

-   **输入**: 距离传感器数据、触摸信号、电量、当前时间。
-   **状态机 (FSM)**:
    -   `IDLE`: 空闲，偶尔眨眼，四处张望。
    -   `ACTIVE`: 检测到人或物体，眼神跟随，准备互动。
    -   `SLEEP`: 长期无操作或低电量，闭眼，关闭电机。
    -   `MENU`: 用户正在配置，暂停行为决策。
-   **输出**:
    -   **Mood**: 告诉 UI 层当前是 Happy, Angry 还是 Tired。
    -   **Action**: 告诉电机层执行“后退”、“转圈”。

### 3.3 硬件抽象层 (HAL)
为了后续迭代（如更换电机驱动、更换屏幕），必须封装 HAL。

-   `hal_motor_set_speed(left, right)`
-   `hal_display_backlight(percent)`
-   `hal_battery_get_voltage()`

---

## 4. 目录结构建议

建议按照 ESP-IDF 组件化规范重构项目：

```text
Ye-qi-Car/
├── main/
│   ├── main.c              # 程序入口，启动任务
│   ├── app_ui.c            # UI 状态机，负责 Screen 切换
│   └── ...
├── components/
│   ├── robot_hal/          # 硬件抽象 (SPI, GPIO, Motor)
│   │   ├── include/
│   │   └── src/
│   ├── robot_face/         # [核心] 宠物表情库 (封装 LVGL 眼睛控件)
│   │   ├── robot_face.h
│   │   ├── robot_face.c
│   │   └── face_anim.c     # 眨眼、注视等动画逻辑
│   ├── robot_settings/     # 设置菜单逻辑
│   │   └── ui_settings.c   # 设置页面布局
│   ├── robot_core/         # 行为决策、数据中心
│   │   └── behavior.c
│   └── lvgl/               # 图形库 (已存在)
└── docs/                   # 文档
```

---

## 5. 迭代路线图 (Roadmap)

### 阶段一：骨架搭建 (Current)
- [x] 屏幕驱动点亮 (ILI9341)。
- [x] LVGL 基础集成。
- [ ] **构建 Face 对象**: 用 LVGL 绘制一双可以改变大小、位置的“眼睛”。
- [ ] **构建 Menu 原型**: 一个简单的列表页。
- [ ] **实现切换逻辑**: 按键/命令切换 Face 和 Menu。

### 阶段二：赋予生命 (Animation)
- [ ] **移植动画逻辑**: 参考 RoboEyes，用 `lv_anim` 实现眨眼、眼球转动。
- [ ] **引入状态机**: 定义 IDLE 状态下的随机动作序列。

### 阶段三：感知与控制 (Sensor & Motor)
- [ ] **电机 PID**: 接入编码器电机。
- [ ] **传感器融合**: 接入 ToF 或超声波，让眼睛盯着最近的物体看。

### 阶段四：工具完善 (Utility)
- [ ] **NVS 存储**: 保存 WiFi 密码、音量设置。
- [ ] **Web 配网**: 在设置菜单中开启配网模式。

---

## 6. 参考资源

1.  **M5Stack Avatar**: 一个非常成熟的 ESP32 表情库（基于 LovyanGFX），逻辑可借鉴。
2.  **LVGL Demos**: `lv_demo_smartwatch` 提供了很好的 OS 级别 UI 架构参考。
3.  **SquareLine Studio**: 可以用它快速拖拽出设置菜单的布局，生成代码。

## 7. 结论

我们不应该直接照搬 Mo-Chan 的代码，因为它的绘图方式（直接画像素）与我们（LVGL 对象树）不同。我们应该**借鉴 Mo-Chan 的“设计理念”（如何用简单的几何图形表达情绪）**，但**使用 LVGL 的技术栈（对象、样式、动画）**来实现。

这种架构不仅能实现 Mo-Chan 的所有效果，还能获得更流畅的帧率（利用 ESP32-S3 的 DMA），并且无缝集成强大的系统设置菜单。
