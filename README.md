# CoRail Control Lab

**共轨机器人六组轮腿控制 · 离线实验版**　|　C99 · Apache-2.0 · v0.1.0

A portable six-pair control model for studying bilateral feedback, ordered motion
and fault handling. It runs on a computer, with no motor, bus or board access.

这个项目用六组左右轮腿演示一个问题：**左腿已经到位，右腿仍在运动，主控什么时候能推进到下一步？**
通过修改两侧的模拟速度、插入故障或中断反馈，可以观察控制器的判断过程。

## 直接查看

下载源码并解压，用浏览器打开 [docs/replay.html](docs/replay.html)。数据已经嵌入页面，离线即可播放。GitHub 文件预览只能显示源码，请在本地打开 HTML。

| 工况 | 观察位置 | 预期结果 |
| --- | --- | --- |
| 正向走行 | 看第 9 步的第 1 组 | 左侧已到 1000，右侧仍在收回。等待两侧都停止后才伸出 |
| 反向走行 | 从第 1 步开始 | 以第 6 组为起点，逐组推进到第 1 组 |
| 右腿故障 | 第 31 步 | 第 2 组报故障，其余组进入保持，走行指令归零 |
| 右侧反馈丢失 | 第 25 步起 | 第 2 组右侧停止更新。第 64 步触发阶段超时 |

第 0 步为初始记录。上方菜单切换仿真工况，下方箭头只调整播放方向。位置 0 表示完全伸出，1000 表示完全收回，所有刻度均为教学用的无量纲数值。

## 复现

需要 Python 3.9 或更高版本，以及 PATH 中的 GCC 或 Clang。只用标准库，无需安装 Python 包。也可以把环境变量 CC 指向编译器。

~~~sh
python3 tools/check.py
~~~

Windows 可以使用 `py -3 tools/check.py`。脚本在本地编译两个程序、运行单元测试与四个工况，并逐字核对网页内置数据。生成文件在 `build/` 中。

不用 Python 时，可以直接编译并运行 C 示例。

~~~sh
cc -std=c99 -Wall -Wextra -Iinclude src/mcb.c src/wlc.c examples/replay.c -o replay
./replay reverse > reverse.csv
cc -std=c99 -Wall -Wextra -Iinclude src/mcb.c src/wlc.c tests/test.c -o test_corail
./test_corail
~~~

在 Windows PowerShell 5.1 下导出 CSV 请用 `build\replay.exe reverse | Set-Content -Encoding Ascii reverse.csv`，以免写成 UTF-16。可用 Node.js 18+ 运行 `node tests/replay.mjs` 单独检查回放脚本和 CSV 解析器。

## 从哪读起

| 文件 | 作用 |
| --- | --- |
| [include/corail.h](include/corail.h) | 数据结构、范围和 API |
| [src/wlc.c](src/wlc.c) | 单侧轮腿的回零、定位、目标抢占、保持和故障锁存 |
| [src/mcb.c](src/mcb.c) | 六组轮腿的方向排序、两侧到位判断、停止与超时 |
| [examples/replay.c](examples/replay.c) | 生成反馈并输出四种可回放工况 |
| [tests/test.c](tests/test.c) | 双侧不同步、迟到反馈、边界值、计时回绕和故障恢复测试 |
| [控制流程与实验](docs/control.md) | 逐步执行示例、时序约束与模型边界 |

## 适用范围

这是独立编写的教学与测试模型。它没有真实通信协议、引脚定义、板级驱动、执行器参数、传感器数据或可烧录固件。模型没有模拟接触力、支撑稳定性、制动距离或实际避障条件。任何仿真结果都不能作为实机安全或性能的依据。

欢迎按 [贡献说明](CONTRIBUTING.md) 提交可复现实验。新代码与文档使用 [Apache License 2.0](LICENSE)。该许可只覆盖这个仓库中的内容。
