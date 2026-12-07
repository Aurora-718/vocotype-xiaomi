# VoCoType Xiaomi

把小米蓝牙遥控器 2 Pro 接入 VoCoType 和 Ubuntu：

- 按住遥控器语音键，松开后由 VoCoType 识别并上屏；
- 顶栏显示遥控器与小米鼠标的电量；
- 仅屏蔽遥控器语音键附带的 F5，避免浏览器刷新，不影响其它按键或物理键盘；
- 可选创建系统虚拟麦克风，供其他录音应用使用；
- 登录后通过 systemd 用户服务自动恢复。

## 验证范围

- 已在 Ubuntu 22.04 + IBus 的真实硬件上验证 ATVV v1.0、16 kHz ADPCM、VoCoType 上屏、电量读取及遥控器 F5 过滤。
- 已适配 Fcitx 5 的安装和服务配置，**尚未完成 Fcitx 5 运行时验证**。
- 部署脚本目标为 Ubuntu 24.04 和 26.04，**这两个版本尚未实机验证**，请在部署后按文档验收，不要把兼容设计视为已验证结果。

## 前置条件

1. 先安装官方 [VoCoType-linux](https://github.com/LeonardNJU/VocoType-linux)，确认模型和 native core 可用。
2. 配对“小米蓝牙语音遥控器”和 `Mi Mouse3C`。
3. 支持 IBus + X11，并已加入 Fcitx 5 + X11 适配；F9 桥接使用 XTest，Wayland 和 Fcitx 5 运行时均未验证。
4. 系统具有 PulseAudio 兼容接口（PulseAudio 或 PipeWire-Pulse）。

## 安装

```bash
git clone https://github.com/Aurora-718/vocotype-xiaomi.git
cd vocotype-xiaomi
scripts/install.sh --install-deps
```

如果依赖已经安装，直接运行 `scripts/install.sh`。安装脚本会构建 Rust/C 程序、自动发现设备及电量 GATT 路径，并安装用户级服务。输入框架可用 `--framework ibus`、`--framework fcitx5` 或 `--framework auto` 指定；Fcitx 5 下可保留现有 Rime 输入法。

可指定设备：

```bash
scripts/install.sh --remote AA:BB:CC:DD:EE:FF --mouse 11:22:33:44:55:66
```

## 使用

- 在文本框中按住遥控器语音键说话，松开后等待识别。少于 1 秒会按 VoCoType 配置判定为录音过短。
- 顶栏右键电量指示器，可刷新电量或切换“系统麦克风”。
- 若遥控器输入权限不足，运行 `scripts/install-input-permissions.sh`；它通过 pkexec 安装仅匹配遥控器的 udev 规则。
- **系统虚拟麦克风为实验功能，默认关闭。** 已观察到虚拟源杂音和原始 monitor 受干扰的情况，重要工作前请先录音验证。
- 卸载运行 `scripts/uninstall.sh`，保留设备和 VoCoType 配置。

## 检查

```bash
scripts/doctor.sh
systemctl --user status atvvoice vocotype-xiaomi-bridge xiaomi-battery-indicator
```

详细部署和排错见：

- `docs/VOCOTYPE_SETUP.md`：VoCoType 本体安装、IBus/Fcitx 5 选择及 native core 故障修复实录；
- `docs/AI_DEPLOYMENT.md`：供 AI 或自动化部署使用的完整操作合同；
- `docs/TROUBLESHOOTING.md`：Ubuntu 版本差异及实际踩坑记录；
- `NOTICE.md`、`THIRD_PARTY_NOTICES.md`：修改说明与开源许可证。

## 许可证

整合代码使用 GPL-3.0-only。`vendor/ATVVoice` 保留 MIT 许可证。其他引用项目及使用边界见 `THIRD_PARTY_NOTICES.md`。
