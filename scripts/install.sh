#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
INSTALL_DEPS=false
BUILD_ONLY=false
ENABLE=true
FRAMEWORK=auto
REMOTE=""
MOUSE=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --install-deps) INSTALL_DEPS=true; shift ;;
    --build-only) BUILD_ONLY=true; shift ;;
    --no-enable) ENABLE=false; shift ;;
    --framework) FRAMEWORK=${2:?missing framework}; shift 2 ;;
    --remote) REMOTE=${2:?missing remote address}; shift 2 ;;
    --mouse) MOUSE=${2:?missing mouse address}; shift 2 ;;
    -h|--help)
      echo "Usage: scripts/install.sh [--install-deps] [--build-only] [--no-enable] [--framework ibus|fcitx5|auto] [--remote MAC] [--mouse MAC]"
      exit 0
      ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

PACKAGES=(
  build-essential cargo rustc pkg-config python3 bluez dbus
  libpipewire-0.3-dev libspa-0.2-dev libclang-dev libdbus-1-dev
  libgtk-3-dev libayatana-appindicator3-dev pulseaudio-utils
)

if [[ "$INSTALL_DEPS" == true ]]; then
  sudo apt update
  sudo apt install -y "${PACKAGES[@]}"
fi

missing=()
for command in gcc cargo python3 busctl bluetoothctl pactl pkg-config; do
  command -v "$command" >/dev/null || missing+=("$command")
done
for module in libpipewire-0.3 libspa-0.2 dbus-1 gtk+-3.0 ayatana-appindicator3-0.1; do
  pkg-config --exists "$module" || missing+=("pkg-config:$module")
done
if ((${#missing[@]})); then
  printf '缺少依赖: %s\n' "${missing[*]}" >&2
  printf '安装命令: sudo apt install -y %s\n' "${PACKAGES[*]}" >&2
  exit 1
fi

if [[ ! -x /usr/libexec/vocotype-core && ! -x "$HOME/.local/lib/vocotype-streaming/bin/vocotype-core" ]]; then
  echo "未找到 VoCoType native core。请先安装官方 VoCoType-linux。" >&2
  exit 1
fi
if ! pactl info >/dev/null 2>&1; then
  echo "未找到 PulseAudio 兼容服务（PulseAudio 或 PipeWire-Pulse）。" >&2
  exit 1
fi

cargo build --release --locked --manifest-path "$ROOT/vendor/ATVVoice/Cargo.toml"
mkdir -p "$ROOT/.build"
gcc -O2 -Wall -Wextra -Werror "$ROOT/src/bridge.c" -o "$ROOT/.build/vocotype-xiaomi-bridge" \
  $(pkg-config --cflags --libs dbus-1 xtst x11)
gcc -O2 -Wall -Wextra -Werror "$ROOT/src/indicator.c" -o "$ROOT/.build/xiaomi-battery-indicator" \
  $(pkg-config --cflags --libs ayatana-appindicator3-0.1 gtk+-3.0 dbus-1)

if [[ "$BUILD_ONLY" == true ]]; then
  echo "构建完成：$ROOT/.build 和 vendor/ATVVoice/target/release/atvvoice"
  exit 0
fi

install -Dm755 "$ROOT/vendor/ATVVoice/target/release/atvvoice" "$HOME/.local/bin/atvvoice"
install -Dm755 "$ROOT/.build/vocotype-xiaomi-bridge" "$HOME/.local/bin/vocotype-xiaomi-bridge"
install -Dm755 "$ROOT/.build/xiaomi-battery-indicator" "$HOME/.local/bin/xiaomi-battery-indicator"
install -Dm755 "$ROOT/scripts/xiaomi-system-microphone" "$HOME/.local/bin/xiaomi-system-microphone"
install -Dm755 "$ROOT/packaging/vocotype-fcitx5-backend" "$HOME/.local/bin/vocotype-fcitx5-backend"

if [[ "$FRAMEWORK" == auto ]]; then
  if pgrep -x fcitx5 >/dev/null 2>&1; then
    FRAMEWORK=fcitx5
  elif command -v ibus >/dev/null 2>&1 && ibus engine >/dev/null 2>&1; then
    FRAMEWORK=ibus
  elif command -v fcitx5 >/dev/null 2>&1; then
    FRAMEWORK=fcitx5
  else
    FRAMEWORK=ibus
  fi
fi
if [[ "$FRAMEWORK" != ibus && "$FRAMEWORK" != fcitx5 ]]; then
  echo "--framework 仅支持 ibus、fcitx5 或 auto" >&2
  exit 2
fi
if [[ "$FRAMEWORK" == fcitx5 && ! -e /usr/lib/fcitx5/vocotype.so && ! -e /usr/lib/x86_64-linux-gnu/fcitx5/vocotype.so && ! -e "$HOME/.local/lib/fcitx5/vocotype.so" ]]; then
  echo "未找到 VoCoType Fcitx 5 模块。请安装官方 Fcitx 5 或 Universal 版本。" >&2
  exit 1
fi

configure_args=()
[[ -n "$REMOTE" ]] && configure_args+=(--remote "$REMOTE")
[[ -n "$MOUSE" ]] && configure_args+=(--mouse "$MOUSE")
python3 "$ROOT/scripts/configure.py" "${configure_args[@]}"

for unit in atvvoice.service vocotype-xiaomi-bridge.service vocotype-fcitx5-backend.service xiaomi-battery-indicator.service xiaomi-system-microphone.service; do
  install -Dm644 "$ROOT/packaging/systemd/$unit" "$HOME/.config/systemd/user/$unit"
done
if [[ "$FRAMEWORK" == ibus ]]; then
  install -Dm644 "$ROOT/packaging/systemd/vocotype-xiaomi.conf" \
    "$HOME/.config/systemd/user/org.freedesktop.IBus.session.GNOME.service.d/vocotype-xiaomi.conf"
else
  install -Dm644 "$ROOT/packaging/systemd/vocotype-xiaomi.conf" \
    "$HOME/.config/systemd/user/app-org.fcitx.Fcitx5@autostart.service.d/vocotype-xiaomi.conf"
fi

systemctl --user daemon-reload
if [[ "$ENABLE" == true ]]; then
  systemctl --user enable --now vocotype-fcitx5-backend.service atvvoice.service \
    vocotype-xiaomi-bridge.service xiaomi-battery-indicator.service
  if [[ "$FRAMEWORK" == ibus ]]; then
    systemctl --user restart org.freedesktop.IBus.session.GNOME.service
    sleep 2
    ibus engine vocotype >/dev/null 2>&1 || true
  else
    if command -v vocotype-settings >/dev/null 2>&1; then
      vocotype-settings --enable-fcitx-addon vocotype >/dev/null 2>&1 || true
    fi
    if systemctl --user cat app-org.fcitx.Fcitx5@autostart.service >/dev/null 2>&1; then
      systemctl --user restart app-org.fcitx.Fcitx5@autostart.service
    else
      echo "未找到 Fcitx 5 systemd 自启动单元，直接重启 fcitx5。" >&2
      PULSE_SOURCE=xiaomi_vocotype.monitor fcitx5 -r -d >/dev/null 2>&1 || true
    fi
  fi
fi

echo "安装完成（输入框架：$FRAMEWORK）。运行 scripts/doctor.sh 检查状态。"
