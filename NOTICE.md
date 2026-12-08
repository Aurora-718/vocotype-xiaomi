# Notice

本项目的整合脚本、F9 桥接器和电量指示器采用 GPL-3.0-only 发布。

## 对上游的修改

`vendor/ATVVoice` 来源于 b0o/ATVVoice v0.2.0（MIT）。本项目于 2026-11-30 做了以下本地适配：

- 修复 HTT `AUDIO_START` 后无音频定时器未复位的问题；
- 空 RX 帧时结束会话，避免断流忙循环；
- 为旧 PipeWire 会话补充 `NODE_DRIVER` 兼容属性；
- 增加直接向 PulseAudio 空输出写入低延迟 PCM 的适配；
- 为 PulseAudio 流设置独立应用身份，避免 `module-stream-restore` 将其恢复到其它输出设备；
- 增加调试跟踪及相关回归测试。

桥接器另外增加遥控器 evdev/uinput 转发，仅过滤遥控器的 F5，防止浏览器在语音输入时刷新。

上述修改不代表上游作者对本整合提供背书。

## 本机信息

部署时生成的蓝牙地址和 GATT 路径只保存在用户本机的 `~/.config/xiaomi-vocotype/devices.env`，不纳入版本控制。
