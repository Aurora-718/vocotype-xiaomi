# VoCoType 本体部署与故障修复

本文先介绍官方 VoCoType 的安装，再记录本项目在 Ubuntu 22.04 上实际遇到的故障和修复过程。小米遥控器桥接的安装见 `AI_DEPLOYMENT.md`。

## 1. 安装官方 VoCoType

1. 打开 [VoCoType-linux Releases](https://github.com/LeonardNJU/VocoType-linux/releases)，根据输入框架选择软件包：
   - IBus-only：当前已验证的本项目路径；
   - Fcitx 5-only：使用 Fcitx 5 的路径；
   - Universal：同时包含两种集成。
2. 不要混装多个 flavor。安装 Debian/Ubuntu 包：

   ```bash
   sudo apt install ./vocotype-linux_*.deb
   ```

3. 从应用菜单打开“VoCoType 设置”，安装或修复对应的 IBus/Fcitx 5 集成，校验模型，并在 Playground 完成麦克风测试。
4. 首次使用保持默认 `F9` 普通听写。按住说话、松开上屏，不要只短按；本机配置的 `min_recording_ms` 为 1000。

## 2. IBus 与 Fcitx 5 的选择

### IBus

VoCoType 是独立的 IBus 引擎，不是普通 Rime 的全局插件。需要在系统输入源中选择 VoCoType，或执行：

```bash
ibus engine vocotype
```

继续使用系统其它 Rime 引擎时，F9 不一定进入 VoCoType。VoCoType 自带独立 Rime 工作区，配置目录为 `~/.config/vocotype/rime`。

### Fcitx 5

VoCoType 是全局 Module，可以继续使用现有 Rime、拼音等输入法，不需要切换成 VoCoType 引擎。本项目安装器支持：

```bash
scripts/install.sh --framework fcitx5
scripts/install.sh --framework ibus
scripts/install.sh --framework auto
```

`auto` 优先使用正在运行的 Fcitx 5，其次检测 IBus。Fcitx 5 的 `PULSE_SOURCE` 写入 `app-org.fcitx.Fcitx5@autostart.service.d/vocotype-xiaomi.conf`；IBus 写入 `org.freedesktop.IBus.session.GNOME.service.d/vocotype-xiaomi.conf`。

**Fcitx 5 配置生成已适配，但尚未在本机完成运行时验证；IBus 已完成真机验证。**

## 3. 安装后的必要验收

在 VoCoType 设置中运行 Doctor，并额外检查：

```bash
ps -eo pid,args | grep -E '[v]ocotype-core|[v]ocotype-ibus-engine'
ss -xlpn | grep vocotype-fcitx5.sock
systemctl --user status vocotype-fcitx5-backend.service
journalctl --user -u vocotype-fcitx5-backend.service --since '15 minutes ago'
```

预期 native socket 位于 `/run/user/$UID/vocotype-fcitx5.sock`。模型加载成功、Rime 可打字和 socket 可用是三件不同的事，不能用其中一项代替其余验收。

## 4. 实际踩坑：Rime 部署失败，但 F9 仍不能用

### 现象

Doctor 中只有 native core socket 失败：

```text
[FAIL] native core socket — /run/user/1000/vocotype-fcitx5.sock
```

同时出现：

```text
IBus 内置 Rime 初始化失败：librime failed to deploy the workspace
```

手动执行过：

```bash
rime_deployer --build ~/.config/vocotype/rime /usr/share/rime-data
```

之后 Rime 能打字，但 F9 仍然失败。

### 原因

手动 Rime 构建只解决了词典部署，不会启动 native core。日志中的：

```text
unknown deployment task: installation_update
```

来自旧版系统 `librime` 与 VoCoType 部署任务不兼容，和 native socket 是两条独立链路。不要为了修 socket 反复重新部署 Rime。

## 5. 实际根因：engine 在 2.500 秒终止 core

本机安装的 VoCoType 5.0.9 中，通过 `strace` 观察到：

- engine 自动 fork core；
- core 加载模型、创建 socket 需要约 2.3–2.7 秒；
- engine 在约 **2.500 秒**时向 core 发送 `SIGTERM`；
- 随后不断重试，socket 始终无法稳定出现。

手动运行 core 可以成功，因为没有 engine 的短超时看门狗：

```bash
timeout 15s /usr/libexec/vocotype-core
```

这条命令只用于诊断，会在 15 秒后结束。不要让它与常驻服务同时长期运行，以免产生 core 单例冲突。

这是“程序启动等待时间过短 + 本机模型加载时间处于边界”共同触发的问题，不是模型 checksum、Python 进程或 Rime 导致的。其他机器若加载更快，可能永远不会遇到；更慢的机器也可能复现。不同 VoCoType 版本的等待时间可能不同，不要把 2.5 秒当成所有版本的固定值。

## 6. 有效修复：core 独立常驻

本项目安装 `vocotype-fcitx5-backend.service`，在登录时独立启动 core。IBus 和 Fcitx 5 都可以连接同一 native socket，因此不再经过 engine 的短超时启动路径。

检查：

```bash
systemctl --user enable --now vocotype-fcitx5-backend.service
systemctl --user status vocotype-fcitx5-backend.service
ss -xlpn | grep vocotype-fcitx5.sock
```

服务通过 `~/.local/bin/vocotype-fcitx5-backend` 查找用户或系统 native core，不需要修改 `/usr/libexec` 中的官方二进制。

## 7. 其它容易误判的地方

- `PATH` 中含中文弯引号看起来异常，但本机复现证明 core 仍能启动，不能据此认定它是 native socket 故障根因。
- `native payload 完整性` 和 `零 Python 运行时` 通过，并不能证明 engine 的启动时序正常。
- 同时存在多个手动 core、Doctor 探测和 engine 自动拉起时，可能出现单例锁竞争。先停止多余实例，再保留一个常驻服务。
- 配置中的 ALSA/PortAudio 设备索引会随设备增删变化，优先核对设备名称和实际录音，不要只修指数值。
- 修改 `config.json` 前先备份；不要把本机音频配置直接覆盖到另一台机器。

## 8. 最终验收

1. Doctor 的 native core socket 变为 PASS；
2. 本地普通文本编辑器中选择正确的 IBus 引擎，或保持 Fcitx 5 现有输入法；
3. 按住 F9 超过 1 秒，能看到原生录音器；
4. 松开后出现识别文字；
5. `ps` 中 core 保持同一 PID，不再反复重启；
6. Rime 是否可打字单独验证，不作为 native socket 的判断依据。

如果 `vocotype-ibus-engine --deploy-rime` 仍提示 `installation_update`，但 Rime 已可使用，可把它作为单独的版本兼容问题处理，不要因此回滚已经恢复的 native core。

## 9. 后续踩坑：系统升级后 F9 正常但无法识别

另一次 apt 系统升级后，遥控器仍能触发 F9，core 也能应答并打印重采样日志，但没有识别文字。这说明按键和 core 都正常，问题仍在音频内容。

实际检查顺序和结论：

1. 用 `pacat` 录制 `xiaomi_vocotype.monitor`，发现全零；
2. `pactl list sink-inputs` 发现 ATVVoice 的 `pacat` 被 `module-stream-restore` 按通用应用名恢复到了 HDMI，而不是 `xiaomi_vocotype`；
3. 给该流设置独立的 `application.name=VoCoTypeATVVoice` 和 `module-stream-restore.id=xiaomi-vocotype`，防止其它回放改变它的路由；
4. 又发现转成 16 kHz 单声道时全零，而原生 48 kHz 双声道采集正常；当次升级包含 Speex 库，但这只是相关性，不能直接断言具体包有 bug；
5. 将空输出、ATVVoice PCM 和 VoCoType 配置统一为 16 kHz 单声道，绕过异常重采样；
6. 无重采样自检恢复非零波形，随后真实遥控器语音上屏恢复正常。

这不是 native core 或 Rime 故障。排查时先录当前输入源，再检查实际 sink，不要重装模型或反复部署 Rime。
