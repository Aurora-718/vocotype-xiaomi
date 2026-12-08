# Ubuntu 部署踩坑记录

## 特别重要的已知问题

### 系统虚拟麦克风有杂音

当前 `module-virtual-source` 方案在开发机上出现过明显杂音、削波，并曾导致原始 monitor 的对比录音为静音。因此它默认关闭且标为实验功能。不要把 `pactl` 中存在 source 等同于音质可用；必须录音回放验证。VoCoType 独立输入链不依赖该虚拟源。

### 24.04/26.04 尚未实机验证

安装脚本针对新版本系统依赖编写，但当前只完成 Ubuntu 22.04 真机验证。部署到 24.04/26.04 后必须重新执行构建、协议、F9、音频和电量验收。

## 版本与构建

### 官方 ATVVoice 二进制要求较新的 glibc

官方独立二进制曾要求 `GLIBC_2.39`。不要直接把它复制到 glibc 更旧的系统。使用仓库内源码在目标系统构建，避免跨版本 glibc 问题。

### PipeWire 头文件与 crate 不匹配

`pipewire-rs` 的部分绑定需要较新的 SPA 定义。Ubuntu 22.04 自带的 0.3.48 头文件会导致 `spa_video_info_raw` 字段错误。目标版本 24.04/26.04 应使用各自官方 `libpipewire-0.3-dev` 和 `libspa-0.2-dev`，不要复制其他发行版的系统库。

如发行版 cargo/rustc 过旧，使用官方 rustup stable 工具链后重新构建；不要通过降低 VoCoType 模型或修改系统 glibc 绕过。

## 蓝牙与 GNOME

### `AcquireNotify: Not connected`

先检查是否已有其他 ATVV 客户端占用，再重连。若 HID/GATT 反复出现 `Request attribute has encountered an unlikely error`，让用户重新进入配对模式并完整重配。不要仅依赖 `Connected: yes`，还要检查 `ServicesResolved: yes`。

### 配对成功但 GNOME 不显示名称

小米遥控器可能向 BlueZ 返回空 `Name`，GNOME 因而不显示列表项，但 `bluetoothctl devices` 仍可见且语音正常。修改别名或缓存可能在重连后被覆盖；这不等于配对失败，也不是本项目能可靠修复的问题。

### 电量路径不能写死

不同固件或重配后，`serviceXXXX/charXXXX` 路径可能变化。安装器按标准 Battery Service `2A19` 重新发现路径。若显示 `--`，先重跑 `scripts/configure.py` 并重启 `xiaomi-battery-indicator.service`。

## ATVV 与音频

### 按下后立即“录音过短”

上游 v0.2.0 的 HTT 路径没有在 `AUDIO_START` 时复位无音频定时器，可能立即触发 `MicClose`。本仓库已修复并加入回归测试，不要直接用未修改的上游二进制替换本构建。

### 断流后 CPU 占用高

空 RX 帧可能形成忙循环。本仓库在空帧时结束会话并重连。检查日志是否大量出现 `frame_len=0`。

### VoCoType core socket 缺失

部分 VoCoType 版本在 core 尚未完成模型加载时，约 2.5 秒即被 engine 终止。`vocotype-fcitx5-backend.service` 让 core 独立常驻，IBus 和 Fcitx 5 可复用同一 socket。不要再为 native core 重复部署 Rime；Rime 部署与 native socket 是不同问题。完整现象、证据和修复过程见 `docs/VOCOTYPE_SETUP.md`。

### Fcitx 5 安装后没有使用遥控器麦克风

确认安装的是官方 Fcitx 5 或 Universal flavor，并检查 `PULSE_SOURCE` 是否写入 `app-org.fcitx.Fcitx5@autostart.service.d/vocotype-xiaomi.conf`。IBus 的 drop-in 不会被 Fcitx 5 读取。Fcitx 5 可保留现有 Rime，不需要执行 `ibus engine vocotype`。若主机没有该 systemd 自启动单元，需要额外配置持久化环境；目前 Fcitx 5 运行时仍待实机验收。

### GNOME 有 monitor，但设置里没有输入设备

`Monitor of ...` 不一定被 GNOME 当作独立麦克风。系统共享功能使用 `module-virtual-source`，其 source 名称为 `xiaomi_system_microphone`，而不是 `xiaomi_system_microphone.monitor`。

### PCM16 与 float32

虚拟源可能是 `float32le`，VoCoType 原生录音器只接受 PCM16。比较音频时可用 `pacat` 统一转换成 16-bit PCM，不要据此判定原始麦克风损坏。

### PulseAudio 与 PipeWire 并存

本项目实际 VoCoType 链路通过 PulseAudio 兼容接口输出，不能只检查 PipeWire 节点。用 `pactl list short sources` 验证。系统共享功能可能影响默认输入设备，VoCoType 的独立 `PULSE_SOURCE` 保持不变。

### 升级后 F9 正常，但识别不到内容

本机曾同时出现两层音频问题：

1. `module-stream-restore` 按通用应用名 `pacat`，把 ATVVoice 的输出恢复到了 HDMI。可用 `pactl list sink-inputs` 检查流实际落在哪个 sink。ATVVoice 现在设置独立的 `application.name=VoCoTypeATVVoice` 和 `module-stream-restore.id=xiaomi-vocotype`，避免普通回放覆盖其路由。
2. 从 48 kHz 双声道转成 16 kHz 单声道时录音全零，而原生 48 kHz 采集正常。该次 apt 升级包含 Speex 库更新，但只能确认重采样路径异常，不能仅凭时间关系断言是某个包回归。现在空输出和录音链统一为原生 16 kHz 单声道，VoCoType 的 `audio.sample_rate` 也设为 16000，绕过该重采样。

检查原生格式：

```bash
pactl list short sinks
pactl list short sources
pactl list sink-inputs
```

`xiaomi_vocotype` 应显示为 `s16le 1ch 16000Hz`，ATVVoice 流应落在该 sink。修改后需同时做真实语音上屏，不能只验证进程存在。

## 顶栏与快捷键

### 不使用 GNOME 扩展热加载

GNOME 42 的扩展缓存及崩溃后的 `disable-user-extensions=true` 曾造成额外故障。电量显示使用 Ayatana AppIndicator，不需要重启 GNOME Shell。

### F9 注入

桥接使用 XTest，已验证 IBus + X11。Wayland、NoMachine 内层远程桌面或未聚焦的本地文本输入框不保证接收 F9。排错时先打开本地普通文本编辑器，不要只在远程窗口测试。

### 浏览器按下语音键时刷新

`xev` 实测小米遥控器在语音键按住期间还会持续发送 F5，而 F5 会刷新浏览器。桥接器通过 evdev 独占该遥控器，并用 uinput 转发其它按键，只丢弃遥控器的 F5；不要全局禁用键盘 F5。

该过滤需要读取遥控器输入设备和写入 `/dev/uinput`。若权限不足，运行 `scripts/install-input-permissions.sh`，通过 pkexec 安装只匹配该遥控器的 udev 规则。无需把用户加入全局 `input` 组。规则只授予当前用户，设备断开或服务退出后过滤自动释放。

## 卸载

`scripts/uninstall.sh` 只移除本项目的程序和服务，保留 VoCoType、模型、配对和 `devices.env`。若系统虚拟源仍存在，先停止 `xiaomi-system-microphone.service`。
