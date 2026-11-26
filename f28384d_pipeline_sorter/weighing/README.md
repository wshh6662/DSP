# SLP333D 称重读取模块

此模块由 F28384D CPU1 通过两线 RS485 作为 Modbus RTU 主站轮询 SLP333D，不依赖 CJ1260、TCP 或 Qt。只发送功能码 `03` 读请求，不执行清零、去皮或写寄存器。相机、编码器及 TCP 的原有逻辑保持不变。

## 在 CCS Watch 中测试

1. 停机并断电接线。断开 HMI 的 RS485 A/B，将称重器 A/B 接到 DSP 板载 RS485 收发端子；传感器按厂家指南独立供电。不要把供电端接到 A/B 或 DSP GPIO。
2. 确认工程根目录 `app_config.h` 的 `APP_RS485_WEIGHING_TEST` 为 `1U`。在 CCS 刷新工程、重新构建，确认 `weighing/slp333d.c` 已参与编译，再加载测试程序。设为 `0U` 时运行原 HMI 从站。
3. 运行 CPU1，打开 **调试 → 监视（Watch）**，点 **+** 添加 `g_weight_watch` 并展开。观察时让程序继续运行，不要用断点反复暂停 CPU；暂停可能截断半双工通信。
4. 先看 `ok_count` 是否连续增加、`valid` 是否为 1，再依次测试空载和已知砝码。测试结束后，将开关恢复为 `0U`、重新构建并加载原 HMI 模式，再恢复 HMI 接线。

| Watch 字段 | 含义 |
| --- | --- |
| `valid` / `ok_count` | 最近完成的一轮是否收到校验通过的净重帧 / 累计成功次数 |
| `rx_length` / `rx_data` | 最近一轮保存的字节数和原始回包；建议用十六进制查看 |
| `raw` / `float_candidate` | 最近一次成功的四字节原始值 / 同一位模式按 IEEE 754 单精度解读的候选值 |
| `timeout_count` / `tx_timeout_count` | 等待回复超时 / 发送端未按时完成 |
| `crc_error_count` / `frame_error_count` | 校验错误 / 长度、站号或功能格式错误 |
| `exception_count` / `exception_code` | 传感器返回异常的次数 / 最近一轮异常码 |
| `uart_error_count` | SCI 接收错误或 FIFO 溢出 |

`valid=0` 时不要把保留的上次成功数值当作当前重量。快速指南未明确重量的数据类型和单位；`float_candidate` **不是已核实的重量**，须与厂商协议或实物砝码结果对照。

## 默认参数与移植

- 参数集中在 `slp333d_config.h`：9600、8N1、站号 15、保持寄存器零基地址 1002（文档编号 41003），连续读两项。默认请求为 `0F 03 03 EA 00 02 E4 95`。
- 模块使用板载 SCIB（GPIO54/55），GPIO133 高发送、低接收。移植时同步核对 PinMux、方向极性、LSPCLK 和实际波特率。
- 初始化后从主循环约每 1 ms 调用 `slp333d_poll(now_ms)`，并传入单调递增的毫秒时基。发送使用 SCI FIFO，不等待传感器应答；移位寄存器发完才释放总线。不要在轮询间执行长时间阻塞操作，以免错过回复起始字节。
- [厂商 SLP33xD-RTU 快速安装指南](https://www.mt.com/dam/product_organizations/industry/Load_Cells/Downloads/LoadCells/slp33xd/datasheets/30767520_C_MAN_QIG_SLP33xD%20RTU.pdf)
