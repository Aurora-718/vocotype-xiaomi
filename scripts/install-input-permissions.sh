#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
source "$HOME/.config/xiaomi-vocotype/devices.env"
if [[ -z "${XIAOMI_REMOTE_ADDRESS:-}" ]]; then
  echo "请先运行 scripts/configure.py 生成设备配置。" >&2
  exit 1
fi

pkexec /usr/bin/python3 "$ROOT/scripts/write-input-rule.py" "$(id -un)" "$XIAOMI_REMOTE_ADDRESS"
echo "已安装遥控器专用输入权限规则。"
