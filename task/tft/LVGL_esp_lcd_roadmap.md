# 任务说明书：基于 LVGL + esp_lcd 的 TFT 显示架构与实施计划

## 目标与范围
- 构建机器人“脸”显示系统：平滑的眼睛表情动画、配置界面与后续扩展
- 采用成熟栈：esp_lcd 负责面板 IO 与控制器适配，LVGL 负责图形/动画/UI
- 保持分层、便于迭代：逐步增加功能，不重写框架

## 依赖与版本
- ESP-IDF（当前工程版本 v5.5.x），启用 `spi_master` 与 `esp_lcd`
- LVGL（建议 v8/v9），以组件方式集成到工程
- ILI9341 控制器的 SPI 面板（分辨率 240x320）
- 可选：NVS 用于配置持久化，输入设备（按键/触摸）用于交互

## 架构分层
1. 硬件通信层
   - SPI 总线、GPIO 管脚、背光控制
   - 稳定性措施：禁用轻睡、关键引脚上拉、短线与良好接地
2. 面板驱动层（esp_lcd）
   - 建立 SPI 面板 IO，适配 ILI9341 控制器
   - 提供统一窗口设置与像素写入接口
3. 图形与显示层（LVGL）
   - LVGL 显示驱动：实现 flush 回调，将 LVGL 缓冲区数据写入面板
   - 可选输入驱动：按钮/触摸事件传递给 LVGL
4. 眼睛组件层
   - EyeModel：几何与状态（宽/高/圆角/间距、表情、开闭眼、视线方向、好奇、汗滴、抖动）
   - EyeAnimator：宏动画（自动眨眼、idle 随机视线）、一次性动画（困惑/笑）、非阻塞事件编排
   - EyeRenderer：在 LVGL 画布/对象上渲染当前帧
5. UI 层（配置界面）
   - 参数面板：滑块、开关、下拉选择；支持主题与亮度
   - 存储：参数读写到 NVS，启动恢复

## 分阶段实施计划
### 阶段 1：面板与 LVGL 联通（基础显示）
- 任务
  - 用 esp_lcd 初始化 SPI 面板 IO 与 ILI9341 控制器
  - 实现 LVGL `disp_drv.flush_cb`，将 LVGL 缓冲区刷到屏幕
  - 验证矩形填充与基本文本绘制，目标 30–60fps
- 依赖
  - `esp_lcd_panel_ops.h` 接口（面板 reset/init/draw_bitmap 等）
  - LVGL 配置与初始化
- 验证
  - 全屏/局部绘制、颜色块切换、长稳运行

### 阶段 2：最小眼睛组件（基础表情）
- 任务
  - 建立 EyeModel/EyeRenderer：支持开/闭眼、居中视线、基础表情（HAPPY/TIRED/ANGRY）
  - 实现 `update()` 固定帧率推进渲染（非阻塞）
  - 初步宏动画：自动眨眼（autoblink）
- 依赖
  - LVGL 画布/绘制原语（圆角矩形、三角形、填充）
- 验证
  - 30–60fps 下的流畅动画；心跳日志与循环日志

### 阶段 3：动画增强与交互
- 任务
  - idle 随机视线、一次性动画（困惑/笑）、水平/垂直抖动、汗滴动画
  - 按键/串口命令触发表情与动画序列
- 依赖
  - LVGL 定时器、事件系统；随机性（esp_random）
- 验证
  - 非阻塞事件序列，稳定迭代

### 阶段 4：配置 UI
- 任务
  - 在屏幕下方或切页提供参数调节界面（几何、表情、动画速度/随机性、亮度）
  - 主题与布局优化；参数持久化（NVS）
- 验证
  - 交互友好、配置生效与保存恢复

### 阶段 5：性能优化与工程化
- 任务
  - 提升 SPI 频率与 DMA 传输；增加队列深度与传输尺寸
  - 局部刷新与双缓冲，减少整屏重绘
  - 运行长稳与功耗评估

## 关键设计与对齐（借鉴 RoboEyes）
- API 对齐
  - `begin(width, height, fps)` 初始化尺寸与帧率
  - `update()` 非阻塞推进动画与渲染
  - 形状接口：`setWidth/Height/Borderradius/Spacebetween/Cyclops`
  - 状态接口：`setMood(DEFAULT/TIRED/ANGRY/HAPPY)`、`setPosition(N/NE/.../DEFAULT)`、`open/close`、`setCuriosity`、`setSweat`
  - 动画接口：`setAutoblinker(active, interval, variation)`、`setIdleMode(active, interval, variation)`、`anim_confused/anim_laugh/blink`
- 序列编排
  - 避免 `delay`：使用 LVGL 定时器或 FreeRTOS tick/millis 风格，时间窗 + 标志位触发事件
  - 保持“剧本式”动画与随机性混合

## 稳定性与运行策略
- 禁用轻睡：防止 GPIO 隔离与显示中断
- 引脚上拉：CS/DC/RST/BL 拉到稳定状态，抗噪声与漂移
- 重设显示模式：必要时在渲染周期前补发显示开/正常模式命令
- 心跳与日志：周期打印用于远程观察与定位问题

## 与现有代码的衔接
- 当前 TFT 驱动与颜色测试：[hello_world_main.c](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c)
- 参考文档与引脚说明：[tft_hello_world.md](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/docs/tft_hello_world.md)
- esp_lcd 接口参考：[esp_lcd_panel_ops.h](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/components/components/esp_lcd/include/esp_lcd_panel_ops.h)
- Mo-Chan 参考材料（RoboEyes）：[README](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/docs/Mo-Chan/RoboEyes-main/README.md)、[FluxGarage_RoboEyes.h](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/docs/Mo-Chan/RoboEyes-main/src/FluxGarage_RoboEyes.h)、[AnimationSequences 示例](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/docs/Mo-Chan/RoboEyes-main/examples/spi_SSD1306_AnimationSequences/spi_SSD1306_AnimationSequences.ino)

## 里程碑与交付
- M1：esp_lcd+LVGL 联通与基本绘制（矩形/文本），长稳运行
- M2：最小眼睛组件与基础表情/眨眼
- M3：动画增强与交互事件映射
- M4：配置 UI 与持久化
- M5：性能优化与工程化

## 风险与缓解
- 硬件噪声与连线问题：优先短线与良好接地，SPI 频率逐步提升；关键引脚外接上拉电阻
- 控制器兼容性：确认 ILI9341；若不同型号，替换面板初始化序列
- 帧率与刷新瓶颈：使用 DMA、局部刷新与双缓冲；减少整屏写入

## 开发备注
- 保持分层清晰，模块化 API，避免后续需求导致重写
- 所有动画与事件采用非阻塞方式，确保 UI 与系统响应

