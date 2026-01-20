明白：**ESP-IDF + LVGL 8.3**。下面我直接把前面那份“项目文档”落到你这套栈的可执行形态：包括推荐的工程目录、FreeRTOS 任务划分与优先级、关键模块接口、V0/V1/V2 的 Backlog（带验收标准），以及硬件/软件分别要做哪些事情与注意事项。你可以把这份当成你们原型机的“主文档”。

---

# Ye-qi-Car 原型机项目文档（ESP-IDF + LVGL 8.3）

## 1) 项目目标与范围（对齐用）

### 目标

* **桌面专注助手**：番茄闭环 + 分神（先离席）提醒 + 记录统计
* **陪伴桌宠**：表情、音效、（可选）动作增强陪伴感

### 原型期反目标

* 不做复杂待办/日程体系
* 不做上传云的视频/音频
* 不把语音识别/大模型对话作为主线（可后置）

### MVP 成功指标（V0/V1）

* V0：番茄流程可每日使用，UI 流畅稳定，日志可追溯
* V1：离席提醒闭环成立，误报可调且“打扰感”可控

---

## 2) 硬件清单（原型期）

### 必选（V0）

* ESP32-S3 N16R8 CAM
* TFT 2.8 + 触控（已具备）
* OV5640（已具备）
* 音频输出（蜂鸣器或功放+喇叭）
* 稳定供电与滤波（USB 5V，电机/逻辑尽量分离）
  -（建议）1 个物理键：返回/静音/紧急退出（触控再好也需要兜底）

### 视目标可选（V0/V1）

* 电机底盘 + 驱动（TB6612FNG/DRV8833）
* 旋钮编码器 EC11（体验提升很大，但不是必须）

### 延后（V2+）

* 麦克风（语音输入）
* 电池与充电管理
* PCB 集成与结构量产

---

## 3) 软件系统架构（ESP-IDF + FreeRTOS）

### 3.1 总体原则

* **事件驱动解耦**：模块间只通过 EventBus 协作
* **UI 优先**：LVGL 渲染/触控响应不得被摄像头/电机任务拖慢
* **能力抽象**：外设替换只影响 driver/hal，不影响业务层
* **日志先行**：没有事件日志就无法调策略、无法迭代

---

## 4) 工程目录建议（ESP-IDF 组件化）

推荐用 `components/` 拆分，便于并行开发与后续复用：

```
/main
  app_main.c
/components
  /bsp
    display/         // LCD + backlight + lvgl port glue
    touch/           // touch controller driver
    camera/          // ov5640 init + capture
    audio/           // buzzer or i2s amp
    motor/           // optional
    storage/         // littlefs/nvs init
  /hal
    display_hal.h/.c
    touch_hal.h/.c
    camera_hal.h/.c
    audio_hal.h/.c
    motion_hal.h/.c
    storage_hal.h/.c
    capability.h
  /services
    event_bus/       // your own event bus wrapper
    logger/          // event log
    config_store/    // nvs-based config
    comm_service/    // stub now, for future phone
    time_service/    // time sync / monotonic ts
  /app
    system_fsm/
    focus_engine/
    attention_detector/
    intervention_policy/
    pet_state/
  /ui
    screens/
    widgets/
    assets/
```

> 关键点：**业务只依赖 app/services/hal**，不直接 include bsp 驱动头文件。

---

## 5) FreeRTOS 任务划分与优先级（IDF + LVGL 8.3 最关键）

你们的系统会同时跑 UI、触控、摄像头、电机、日志。建议明确任务与频率：

### 必选任务（V0）

1. **lvgl_task（高优先级）**

* 频率：5–10ms tick + 20–30ms handler（视你 port）
* 责任：lv_timer_handler、UI 更新
* 要求：绝不被长计算阻塞

2. **input_task（中高优先级）**

* 频率：10–20ms
* 责任：触控采样 → 统一输入事件 → EventBus

3. **app_task（中优先级）**

* 频率：事件驱动（阻塞等待队列）
* 责任：SystemFSM、FocusEngine、Policy 的事件处理与状态推进

4. **logger_task（中低优先级）**

* 责任：异步写日志（串口/flash），避免阻塞 app_task

### V1 增加任务

5. **camera_task（低优先级，严格限频）**

* 频率：2–5 FPS（原型足够）
* 责任：采集帧 → 做轻量检测（ABSENT）→ 发事件
* 要求：不得占满 PSRAM/CPU；必要时丢帧

### 可选任务

6. **motion_task（中低优先级）**

* 责任：执行动作宏（非连续控制）
* 要求：动作与 UI/音效由 SystemFSM 编排

> 经验结论：**把摄像头放低优先级 + 严格限帧**，UI 才会稳定。

---

## 6) 核心模块设计（你要给软件开发“做什么”的清单）

### 6.1 EventBus（项目核心资产）

* 输入：模块发布事件
* 输出：订阅者收到事件
* 技术：`QueueHandle_t` + 统一事件结构
* 事件结构（建议）：

  * `uint32_t ts_ms`
  * `event_type_t type`
  * `payload`（union 或 key-value 简化结构）

**V0 必须事件**

* FOCUS_START(duration)
* FOCUS_PAUSE / RESUME
* FOCUS_END(result)
* BREAK_START / END
* UI_ACTION(action_id)（触控触发）
* CONFIG_CHANGED(key,value)

**V1 增加**

* DISTRACT_START(kind=ABSENT, level)
* DISTRACT_END(kind, duration)

---

### 6.2 FocusEngine（番茄流程引擎）

* 状态：IDLE / FOCUS / PAUSED / BREAK
* 计时：基于 `esp_timer` 或系统 tick
* 输出：每秒 tick（可选）、状态变更事件
* 逻辑：开始、暂停、结束、跳过休息、长休息（V2+）

**验收要点**

* 所有边界操作可预测：暂停后再开始、结束时处于提醒状态等

---

### 6.3 SystemFSM（整机仲裁）

SystemFSM 只做两件事：

1. 依据 FocusEngine 与 Detector 事件切换“整机模式”
2. 下发“表达指令”给 UI/Audio/Motion（通过事件）

模式建议：

* IDLE / FOCUS / BREAK / ALERT / SETTINGS / SLEEP

**验收要点**

* 任何时候都能回到主屏（触控返回或物理键兜底）
* 模块不会抢控制权（例如 detector 不直接改 UI）

---

### 6.4 UI（LVGL 8.3）

建议 UI 结构固定为：

* `screen_face`：脸为主
* `overlay_timer`：时间+进度条（常驻）
* `modal_alert`：提醒弹层（短暂）
* `screen_settings`：触控设置（全屏）

触控交互建议：

* 主脸点击：开始/暂停
* overlay 时间区域点击：快速设置（时长/音量/敏感度）
* 摄像头图标点击：隐私开关
* Settings 里：滑条/按钮调整参数，立即写 ConfigStore 并发 CONFIG_CHANGED

**验收要点**

* UI 操作在摄像头开启时仍丝滑
* 长时间运行不内存泄露（LVGL 对象管理严格）

---

### 6.5 AttentionDetector（V1：ABSENT）

* 输入：低频帧或轻量特征
* 输出：DISTRACT_START/END

实现策略（原型友好）：

* “检测不到人脸/人体持续 N 秒” → ABSENT
* “连续检测到 M 秒” → 结束 ABSENT

> 原型阶段你不必追求复杂模型；可解释、可调阈值更重要。

---

### 6.6 InterventionPolicy（提醒策略）

* 输入：DISTRACT_START/END + 当前模式
* 输出：ALERT 指令（UI 弹层 + 音效 + 动作）

策略原则（必须实现）：

* **节流**：同类提醒 30–60 秒内不重复升级
* **默认轻提醒**：表情变化 + 轻音效，不要吓用户
* **允许一键静音/关闭摄像头**

---

### 6.7 Logger + ConfigStore

* ConfigStore：NVS 存储，所有配置收口到这里
* Logger：事件级日志（串口 + LittleFS 可选）
* 重要：Logger 必须异步，不能阻塞业务与 UI

---

## 7) 迭代演进规划（MVP → V1 → V2 → 加手机增量）

### V0（1–2 周）：番茄桌宠可日用

**目标**：不依赖摄像头也能每天用。

交付与验收（必须达标）：

* 番茄流程完整（Start/Pause/Resume/End/Break）
* LVGL UI：脸 + overlay + settings
* 触控交互全通 + 物理键兜底
* 音效可用
* 事件日志可导出
* 2 小时稳定运行无卡死/明显掉帧

软件任务（给软件开发）：

* 建立组件化工程骨架
* 实现 EventBus/Logger/ConfigStore
* FocusEngine + SystemFSM
* UI 4 层结构（face/overlay/modal/settings）
* 输入适配（touch + optional key/encoder）
* 音频输出驱动与表达层

硬件任务（给硬件）：

* 供电稳定、去耦、电机干扰隔离预案
* 触控校准与抗干扰测试
* 音频电路（蜂鸣器或功放）可用
* 线束固定（避免接触不良）

---

### V1（2–4 周）：离席检测 + 温和提醒闭环

**目标**：具备“拉回注意力”的差异化能力，不烦人。

交付与验收：

* ABSENT 稳定触发，阈值可调
* 提醒策略节流有效
* 摄像头隐私开关有效（关闭即停）
* 统计：每番茄离席次数/时长

软件任务：

* camera_task（限帧、低优先级）
* AttentionDetector(ABSENT)
* InterventionPolicy（分级+节流）
* UI 增加隐私开关与提醒弹层
* Logger 增加离席统计字段或由离席事件计算

硬件任务：

* 摄像头角度固定（哪怕手搓支架）
* 电机/屏幕/摄像头并发时的电源抗干扰验证

---

### V2（4–8 周）：粗朝向 + 个性化阈值 + 简易复盘

**目标**：更细的分神识别与更低误报。

交付：

* LOOK_AWAY（粗头姿偏离）
* 敏感度档位（低/中/高）
* 每日复盘一句话（规则模板）

---

### V2+（增强）：方案 1 + 方案 2（ESP32 + 手机）

**目标**：手机做配置/统计/更强推理，但 ESP32 单机仍可用。

你们 V0 就要预埋的东西：

* CommService（空实现）+ State/Event/Command 数据模型固定
* 以后接 BLE 或 Web 配置，只是补通信层，不动核心业务

---

## 8) 关键注意事项（按 ESP-IDF + LVGL8.3 + Camera 的行业经验）

1. **UI 优先级必须最高**：任何图像处理都要限帧、低优先级、可丢帧
2. **LVGL 对象生命周期严格管理**：弹层/页面切换避免泄露
3. **PSRAM 使用策略**：帧缓冲、LVGL 缓冲、摄像头缓冲要规划，否则随机崩
4. **电机干扰**：原型阶段就要处理，否则你会误以为是软件 bug
5. **提醒策略默认保守**：轻提醒 + 节流 + 一键静音/关摄像头是必需
6. **日志必须先做**：没有日志，后续调阈值与体验全靠猜

---

# 9) 你下一步“怎么一步一步完成”（最短路径执行指令）

你现在就按这个顺序推进，最稳最快：

1. **搭骨架**：components 目录 + EventBus/ConfigStore/Logger
2. **做 V0 主线**：FocusEngine + SystemFSM + UI（face+overlay+settings）
3. **把触控交互打磨到顺手**：开始/暂停/设置/返回一致
4. **加音效**：开始/提醒/结束三种
5. **跑 2 小时稳定性**：看堆栈、内存、水位、UI 是否掉帧
6. **进入 V1**：camera_task 限帧 → ABSENT → Policy → 统计
7. **再考虑运动/动作**（如果你们确实要小车表达）

---

