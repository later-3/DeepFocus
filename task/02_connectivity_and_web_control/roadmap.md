# Milestone 5: Connectivity & Web Control Center

## 1. 愿景 (Vision)
构建一个基于 Wi-Fi 的 Web 控制中心，使用户能够通过手机或电脑浏览器：
1.  实时查看机器人的摄像头画面 (FPV Mode)。
2.  远程控制机器人的表情和工作模式（Pet/Settings/Pomodoro）。
3.  进行系统配置（Wi-Fi 配网、音量等）。
4.  (未来) 远程遥控机器人运动。

## 2. 架构设计 (Architecture)

### 2.1 硬件架构重构 (Hardware Refactor)
由于 Camera 占用了大量 GPIO，导致与原 LCD 引脚冲突。我们需要引入 IO 扩展芯片并重新规划引脚。

*   **Core Unit**: ESP32-S3-N16R8 (Octal PSRAM enabled)
*   **Camera**: OV5640 (DVP Interface) -> 占用 GPIO 4-18 区域
*   **Display**: ILI9341 (SPI Interface) -> **迁移至右侧 GPIO (35-48)**
*   **IO Expander**: PCA9555 (I2C) -> 接管所有低速信号 (LCD_RST, BLK, Motor_DIR, LEDs)
*   **Audio**: I2S Mic & Speaker -> 预留 GPIO 41, 42, 43, 44

### 2.2 软件组件架构 (Software Components)
新增以下组件以支持连接性：

```mermaid
graph TD
    User[User Phone/PC] <-->|HTTP/WebSocket| WebServer[robot_web]
    
    subgraph ESP32 Firmware
        WebServer <-->|Control| RobotCore[robot_core]
        WebServer <-->|Get Frame| RobotCamera[robot_camera]
        
        RobotCore -->|Init| WifiMgr[robot_wifi]
        RobotCore -->|Switch| RobotFace[robot_face]
        RobotCore -->|Config| RobotSettings[robot_settings]
    end
```

*   **robot_wifi**: 负责 Wi-Fi 连接管理（Station 模式连接路由，或 AP 模式作为热点）。
*   **robot_web**: 嵌入式 HTTP 服务器，提供静态页面和 REST API，以及 MJPEG 视频流。

## 3. 任务迭代计划 (Iterative Tasks)

### Phase 1: 硬件基石 (Hardware Foundation)
*   **Task 5.1: 硬件引脚终极规划 (Pin Map Finalization)**
    *   [ ] 编写 `docs/pin_map_v2.md`，确立 Camera 与 LCD 共存的引脚分配。
    *   [ ] 引入 PCA9555 驱动组件 (`components/pca9555`)。
    *   [ ] 重写 `robot_hal`，将 LCD 控制信号迁移至新引脚/PCA9555。
    *   [ ] **验证**：同时点亮 LCD 和 初始化 Camera，确保无冲突。

### Phase 2: 连接网络 (Connectivity)
*   **Task 5.2: Wi-Fi 连接管理器 (Robot WiFi)**
    *   [ ] 创建 `robot_wifi` 组件。
    *   [ ] 实现 Station 模式（硬编码 SSID/Password 先行测试）。
    *   [ ] **验证**：串口打印分配到的 IP 地址，电脑能 Ping 通。

### Phase 3: 视频流 (Video Streaming)
*   **Task 5.3: 搭建 HTTP Server 与 MJPEG 流**
    *   [ ] 创建 `robot_web` 组件。
    *   [ ] 实现 `/camera` 端点，将 Camera 的 JPEG 数据流式传输给浏览器。
    *   [ ] **验证**：浏览器访问 `http://<ip>/camera` 能看到实时画面。

### Phase 4: 远程控制 (Remote Control)
*   **Task 5.4: Web 控制面板 UI**
    *   [ ] 编写简单的 HTML/JS 前端页面 (嵌入在 C 代码中)。
    *   [ ] 实现控制 API (`/api/mode/switch`)。
    *   [ ] 联调：网页点击按钮 -> 机器人切换 LCD 显示内容。

### Phase 5: 番茄时钟与扩展 (Features)
*   **Task 5.5: 番茄时钟功能 (Pomodoro)**
    *   [ ] 在 `robot_face` 中添加番茄时钟 UI。
    *   [ ] 在 Web 端添加倒计时显示和控制。

## 4. 下一步行动 (Next Actions)
从 **Task 5.1: 硬件引脚终极规划** 开始。我们需要先解决“拔掉线”的问题，才能放心地写代码。
