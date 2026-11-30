#!/usr/bin/env bash
set -euo pipefail

systemctl --user disable --now xiaomi-system-microphone.service 2>/dev/null || true
systemctl --user disable --now atvvoice.service vocotype-xiaomi-bridge.service \
  xiaomi-battery-indicator.service vocotype-fcitx5-backend.service 2>/dev/null || true

rm -f "$HOME/.config/systemd/user/atvvoice.service" \
  "$HOME/.config/systemd/user/vocotype-xiaomi-bridge.service" \
  "$HOME/.config/systemd/user/vocotype-fcitx5-backend.service" \
  "$HOME/.config/systemd/user/xiaomi-battery-indicator.service" \
  "$HOME/.config/systemd/user/xiaomi-system-microphone.service" \
  "$HOME/.config/systemd/user/org.freedesktop.IBus.session.GNOME.service.d/vocotype-xiaomi.conf" \
  "$HOME/.config/systemd/user/app-org.fcitx.Fcitx5@autostart.service.d/vocotype-xiaomi.conf"
rm -f "$HOME/.local/bin/atvvoice" \
  "$HOME/.local/bin/vocotype-xiaomi-bridge" \
  "$HOME/.local/bin/xiaomi-battery-indicator" \
  "$HOME/.local/bin/xiaomi-system-microphone" \
  "$HOME/.local/bin/vocotype-fcitx5-backend"

systemctl --user daemon-reload
systemctl --user restart org.freedesktop.IBus.session.GNOME.service 2>/dev/null || true
systemctl --user restart app-org.fcitx.Fcitx5@autostart.service 2>/dev/null || true

echo "已移除程序和服务。保留设备配置、VoCoType 配置及模型缓存。"
