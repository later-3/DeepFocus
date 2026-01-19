# Ye-qi-Car 架构重构与功能迭代任务清单

## 🎯 阶段目标
将当前“单文件测试代码”重构为**分层清晰、模块化、可扩展**的桌面宠物机器人软件架构，并在此基础上实现“宠物表情”与“系统设置”双模态交互。

---

## 📦 任务模块分解

### 🛠️ 任务组 1: 工程结构重构 (Refactor)
**目标**: 建立符合 ESP-IDF 组件化规范的目录结构，解耦硬件驱动与应用逻辑。

- [ ] **Task 1.1: 创建组件目录结构**
    - **描述**: 在项目根目录创建 `components/`，并建立 `robot_hal` (硬件抽象), `robot_face` (表情), `robot_settings` (设置), `robot_core` (核心逻辑) 等基础文件夹。
    - **产出**: 包含 `CMakeLists.txt` 和空头文件的组件骨架。
    - **依赖**: 无。

- [ ] **Task 1.2: 封装硬件抽象层 (HAL)**
    - **描述**: 将 `hello_world_main.c` 中的 SPI 初始化、LCD 驱动、背光控制代码迁移至 `components/robot_hal`。
    - **API 定义**: `hal_display_init()`, `hal_backlight_set()`, `hal_display_flush()`.
    - **依赖**: Task 1.1。

- [ ] **Task 1.3: 封装 LVGL 适配层**
    - **描述**: 将 LVGL 的初始化、Flush 回调、Tick 任务迁移至 `components/robot_hal` 或单独的 `lv_port` 模块。
    - **产出**: `lv_port_init()` 函数，应用层只需调用即可启动 UI。
    - **依赖**: Task 1.2。

### 🐱 任务组 2: 宠物表情系统 (Pet Face System)
**目标**: 利用 LVGL 实现类似 Mo-Chan 的拟人化表情，支持眨眼、注视等动画。

- [ ] **Task 2.1: 实现基础眼睛控件 (Eye Widget)**
    - **描述**: 创建 `robot_face` 组件，使用 LVGL `lv_obj` 绘制单个眼睛（支持圆角半径、宽高变化的矩形）。
    - **产出**: `face_create_eye(parent)` 函数。
    - **依赖**: Task 1.3。

- [ ] **Task 2.2: 实现表情状态机**
    - **描述**: 定义 `FaceState` (Normal, Happy, Angry, Sleep)，并实现各状态下的眼睛形状参数配置。
    - **产出**: `face_set_mood(mood_t)` 接口。
    - **依赖**: Task 2.1。

- [ ] **Task 2.3: 移植眨眼与自然动画**
    - **描述**: 使用 LVGL `lv_anim` 动画系统，实现自动眨眼（Height 变化）和眼球微动（Position 变化）。
    - **注意**: 替代 RoboEyes 的逐帧计算，改用 LVGL 的 Easing 函数。
    - **依赖**: Task 2.2。

### ⚙️ 任务组 3: 系统设置菜单 (Settings System)
**目标**: 构建类似智能手表的设置界面，管理设备参数。

- [ ] **Task 3.1: 构建菜单框架**
    - **描述**: 使用 `lv_menu` 或 `lv_list` 控件搭建设置主页面框架。
    - **产出**: 一个包含“WiFi”、“声音”、“关于”等选项的可滚动列表。
    - **依赖**: Task 1.3。

- [ ] **Task 3.2: 实现模态切换逻辑**
    - **描述**: 在 `main` 或 `app_ui` 中实现 Pet Mode 和 Settings Mode 的切换逻辑（如长按/双击切换）。
    - **产出**: 两个 LVGL Screen (`scr_face`, `scr_settings`) 的平滑切换。
    - **依赖**: Task 2.1, Task 3.1。

### 🧠 任务组 4: 行为与感知 (Behavior & Sensing)
**目标**: 让机器人对环境做出反应。

- [ ] **Task 4.1: 集成传感器驱动**
    - **描述**: 移植 ToF 或其他传感器驱动到 `robot_hal`。
    - **依赖**: Task 1.1。

- [ ] **Task 4.2: 实现行为映射**
    - **描述**: 在 `robot_core` 中创建任务，读取传感器数据 -> 触发 Task 2.2 的表情变化（如：遮挡传感器 -> 变 Angry）。
    - **依赖**: Task 2.2, Task 4.1。

---

## 📅 执行计划 (Milestones)

1.  **里程碑 1 (M1)**: 完成代码重构，工程结构清晰，LVGL 依然能正常跑通 (Task 1.1 - 1.3)。
2.  **里程碑 2 (M2)**: 屏幕上出现一双“活”的眼睛，会眨眼、变表情 (Task 2.1 - 2.3)。
3.  **里程碑 3 (M3)**: 加入设置菜单，并能自由切换“宠物”与“设置”模式 (Task 3.1 - 3.2)。
4.  **里程碑 4 (M4)**: 接入传感器，实现互动 (Task 4.1 - 4.2)。
