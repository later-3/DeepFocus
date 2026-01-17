# TFT 白屏问题记录与修复笔记（ILI9341，横屏 320×240）

## 问题现象
- 重烧固件后出现全屏白屏，偶尔断电几分钟再上电可恢复正常
- 运行过程中偶发白屏或显示异常（例如右侧出现灰条）
- 三色条、纯色填充在不同版本代码或不同上电序列下表现不一致

## 主要原因
- 残留供电与未完全复位：面板的电荷泵/VCOM/GRAM 在未彻底掉电时可能保留异常状态，常规初始化难以覆盖
- 复位与上电时序边界：Sleep Out/Display ON 延时不足，初始化过程落在临界窗口导致显示空白
- 片选/数据线问题：CS/DC 接错、悬空或在线路上挂 LED 等重负载使边沿钝化，命令/数据未被正确采样
- SPI 时序不匹配：模式/频率组合在当前连线质量下导致错误采样
- 绘制覆盖不足：横屏下仍按竖屏尺寸（240×320）填充，未覆盖到最右侧区域，显示残留像素（看似灰条）

## 修复策略（稳定组合）
- 初始化序列回退并加长延时（软复位→Sleep Out→配置寄存器→Display ON）
  - 参考：初始化序列与延时 [init_ili9341_magic](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L110-L148)
  - 关键延时：Sleep Out 与 Display ON 后均 ≥150ms
- SPI 回退到模式3、10MHz，稳定后再逐步提升
  - 参考：SPI 配置 [hello_world_main.c:L168-L173](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L168-L173)
- 背光控制：初始化期间关闭背光，首帧完成后开启，降低残留供电影响
  - 参考：初始化置低 [hello_world_main.c:L218-L220](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L218-L220)；首帧后置高 [hello_world_main.c:L197-L197](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L197-L197)
- 横屏与覆盖：固定横屏 320×240，三色条按 x 分块自适应宽度，确保完全覆盖
  - 参考：三色条绘制 [draw_tricolor](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L80-L87)
- 保活与恢复：定期重绘三色条，必要时执行恢复序列（软复位→Sleep Out→Display ON→黑→蓝）
  - 参考：保活任务 [hello_world_main.c:L98-L108](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L98-L108)；恢复函数 [hello_world_main.c:L89-L96](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L89-L96)
- 硬复位与延时：RST 低≥200ms，高≥500ms，确保面板确实经历一次完整硬复位
  - 参考：硬复位 [hello_world_main.c:L176-L180](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L176-L180)
- 依赖配置：启用 esp_timer 以记录重绘耗时，已加入组件依赖，确保编译通过
  - 参考：组件注册 [CMakeLists.txt:L1-L3](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/CMakeLists.txt#L1-L3)

## 诊断与排查步骤
- 电源与背光
  - 3.3V 与 GND 共地牢靠；初始化期间 BL 关闭，首帧后开启
  - 如怀疑残留供电，尝试彻底断电 1–2 分钟；或加入一次“恢复序列”
- 复位与日志
  - 观察串口是否依次打印硬复位、初始化、蓝屏完成、三色条阶段；有助定位卡在哪个阶段
- 片选与数据线
  - 空闲时 CS 高，事务期间拉低；命令阶段 DC=0，数据阶段 DC=1
  - 移除挂在 CS/DC/MOSI/CLK 上的 LED/重负载，避免信号边沿被钝化
- SPI 与时序
  - 先用模式3/10MHz 验证，稳定后再升频或切模式0
  - 延时从 120ms 提至 150–200ms 观察是否改善
- 覆盖与方向
  - 横屏下使用 320×240，三色条按 x 分块自适应宽度；避免“右侧灰条”这类未覆盖

## 验证用例
- 纯色填充：全屏蓝色；参考 [hello_world_main.c:L187-L191](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L187-L191)
- 三色条：横屏左红/中绿/右蓝；参考 [draw_tricolor](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L80-L87)
- 保活刷新耗时：使用 esp_timer 记录每次重绘耗时；参考 [hello_world_main.c:L102-L105](file:///Users/xulater/Code/esp32/Yeqi_Toy_Car/Ye-qi-Car/main/hello_world_main.c#L102-L105)

## 建议的硬件改进
- 加入面板电源控制开关（高侧开关或 P-MOS），在启动前拉低面板电源 1–2 秒，模拟彻底断电
- 关键引脚（CS/DC/RST/BL）外接上拉电阻，保证上电默认稳定状态
- 使用短线与良好接地；避免在高速 SPI 线上挂指示器件

## 与后续 LVGL 接入的衔接
- 保留当前稳定性策略与方向配置；LVGL 的 hor_res=320、ver_res=240、RGB565
- flush_cb 调用 esp_lcd_panel_draw_bitmap，颜色与方向一致性由 esp_lcd 配置保证
- 先同步刷屏保稳，再评估 DMA 队列与局部刷新优化

## 结论
- 白屏问题与“面板状态残留/时序边界/信号质量”三者相关
- 使用“保守初始化 + 背光管控 + 横屏自适应覆盖 + 保活与恢复”组合后，显示已达到可用且长稳的状态，为后续 LVGL 集成奠定基础
