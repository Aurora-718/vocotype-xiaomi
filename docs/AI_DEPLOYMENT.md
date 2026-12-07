# AI 部署操作合同

本文供 AI 助手或自动化部署人员使用。目标是可复现地完成部署，而不是仅让进程“看起来启动”。

## 1. 不得省略的安全检查

1. 不要提交或上传蓝牙地址、录音、完整系统日志和 `~/.config/xiaomi-vocotype/devices.env`。
2. 未经用户同意，不执行 sudo、删除配对、卸载软件、修改默认音频设备、重启 GNOME Shell 或推送 GitHub。
3. 不关闭正在工作的 VoCoType、IBus 或桌面音频服务。安装脚本只重启文档列出的用户服务。
4. 保留用户已有配置。若目标文件已存在，先确认差异再覆盖。
5. 不把 Ubuntu 22.04 的验证结果外推为 24.04/26.04 已验证。

## 2. 环境确认

```bash
source /etc/os-release
printf '%s %s\n' "$NAME" "$VERSION_ID"
echo "$XDG_SESSION_TYPE"
bluetoothctl devices
pactl info
/usr/libexec/vocotype-core --help 2>&1 | head
```

要求：

- 目标为 Ubuntu 24.04 或 26.04；当前开发机只实测过 22.04。
- VoCoType 官方包和模型已安装；缺模型时先使用官方设置中心处理。
- 遥控器和鼠标已配对。需要重新配对时，让用户同时长按“主页 + 菜单”，不要静默删除旧配对。
- IBus 或 Fcitx 5 + X11。Wayland 的 XTest/F9 注入不在已验证范围内；Fcitx 5 目前只完成配置适配，尚未完成运行时验证。

## 3. 构建与安装

已有依赖时：

```bash
scripts/install.sh
```

允许使用 apt 时：

```bash
scripts/install.sh --install-deps
```

只构建、不写用户配置或启动服务：

```bash
scripts/install.sh --build-only
```

指定输入框架：

```bash
scripts/install.sh --framework ibus
scripts/install.sh --framework fcitx5
scripts/install.sh --framework auto
```

IBus 会安装 GNOME IBus 的麦克风 drop-in 并选择 `vocotype` 引擎；Fcitx 5 会安装 `app-org.fcitx.Fcitx5@autostart.service` 的 drop-in，可保留现有 Rime。若系统没有该 Fcitx 5 自启动单元，安装器只提供当前会话重载，持久化方式需要单独验收。VoCoType 本体安装和故障处理见 `docs/VOCOTYPE_SETUP.md`。

设备识别不正确时，明确指定地址，不要把示例地址原样执行：

```bash
scripts/install.sh --remote AA:BB:CC:DD:EE:FF --mouse 11:22:33:44:55:66
```

安装器生成 `~/.config/xiaomi-vocotype/devices.env`，权限为 0600。不要把它加入 Git。

若浏览器按语音键时刷新，先确认遥控器 F5 过滤已启用。权限不足时，征得用户同意后运行 `scripts/install-input-permissions.sh`，使用 pkexec 安装遥控器专用规则；不要全局禁用 F5，也不要把用户加入 input 组作为首选方案。

## 4. 必做验收

```bash
scripts/doctor.sh
systemctl --user is-active vocotype-fcitx5-backend atvvoice vocotype-xiaomi-bridge xiaomi-battery-indicator
busctl --user get-property org.atvvoice.xiaomi /org/atvvoice/Daemon org.atvvoice.Daemon State
pactl list short sources
ss -xlpn | grep vocotype-fcitx5.sock
```

期望：

- 上述服务为 `active`，ATVVoice 为 `connected`；
- 存在 `xiaomi_vocotype.monitor` 和 native core socket；
- 顶栏显示两个电量值；断连显示 `--`，不得伪造百分比；
- 在本地文本输入框中按住语音键超过 1 秒，松开后能正确上屏。

音频验收至少保存一次录音并回放，不能只看 `AUDIO_START`。没有实测语音识别时，应明确报告“协议和服务已验证，实际上屏未验证”。

## 5. 系统虚拟麦克风

默认关闭，由顶栏电量菜单手动开启。它使用 `module-virtual-source`，不是普通 null-sink monitor，因此能出现在 GNOME 输入设备列表。

**该功能是实验性的：已出现杂音、削波和原始 monitor 受干扰的报告。**

- 开启后先录 30 秒并回放，不要直接用于会议或正式录音。
- 对比时分别使用 `xiaomi_system_microphone` 与 `xiaomi_vocotype.monitor`。
- 出现杂音时关闭 `xiaomi-system-microphone.service`，VoCoType 可继续独立使用。
- GNOME 可能把新虚拟源设为默认输入；不要未经用户允许强制改回，先展示当前设置。

## 6. 完成报告必须包含

- 实际 OS 版本、会话类型和硬件型号；
- 构建和测试命令及结果；
- ATVV 协商版本、codec、采样率；
- F9 实际上屏是否由用户验证；
- 电量是否显示；
- 哪些目标版本仍未验证；
- 系统虚拟麦克风是否启用及杂音状态。

## 7. Git 与发布

- 不自动提交、不自动推送，除非用户明确要求。
- 提交前运行 `git status`，检查没有 `.build/`、`target/`、WAV、日志或 `devices.env`。
- 保留 `LICENSE`、`NOTICE.md`、`THIRD_PARTY_NOTICES.md` 和上游 MIT 许可证。
- 不把仓库里的 `<repository-url>` 当作真实 URL；创建仓库后再替换。
