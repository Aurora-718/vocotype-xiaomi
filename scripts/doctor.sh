#!/usr/bin/env bash
set -euo pipefail

for unit in vocotype-fcitx5-backend.service atvvoice.service vocotype-xiaomi-bridge.service xiaomi-battery-indicator.service; do
  printf '%-40s %s\n' "$unit" "$(systemctl --user is-active "$unit")"
done
if systemctl --user cat app-org.fcitx.Fcitx5@autostart.service >/dev/null 2>&1; then
  printf '%-40s %s\n' "app-org.fcitx.Fcitx5@autostart.service" "$(systemctl --user is-active app-org.fcitx.Fcitx5@autostart.service)"
fi

busctl --user get-property org.atvvoice.xiaomi /org/atvvoice/Daemon org.atvvoice.Daemon State || true
ss -xlpn | grep -E 'vocotype-fcitx5.sock' || true
pactl list short sources

config="$HOME/.config/xiaomi-vocotype/devices.env"
if [[ -r "$config" ]]; then
  source "$config"
  for path in "$XIAOMI_REMOTE_BATTERY_CHARACTERISTIC" "$XIAOMI_MOUSE_BATTERY_CHARACTERISTIC"; do
    busctl --system call org.bluez "$path" org.bluez.GattCharacteristic1 ReadValue a{sv} 0 || true
  done
fi

if systemctl --user is-active --quiet xiaomi-system-microphone.service; then
  echo "警告：实验性系统虚拟麦克风已启用；若出现杂音，请通过电量菜单关闭。" >&2
fi
