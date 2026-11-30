#!/usr/bin/env python3
import argparse
import os
import re
import subprocess
from pathlib import Path

BATTERY_UUID = "00002a19-0000-1000-8000-00805f9b34fb"
REMOTE_NAMES = ("小米蓝牙语音遥控器", "mi rc", "xiaomi bluetooth remote 2 pro", "xiaomi bluetooth remote 2")
MOUSE_NAMES = ("mi mouse3c",)


def run(*args):
    return subprocess.run(args, check=True, text=True, stdout=subprocess.PIPE).stdout


def find_device(names):
    matches = []
    for line in run("bluetoothctl", "devices").splitlines():
        parts = line.strip().split(" ", 2)
        if len(parts) == 3 and parts[0] == "Device" and any(name in parts[2].lower() for name in names):
            matches.append((parts[1], parts[2]))
    if not matches:
        raise SystemExit(f"未找到已配对设备（{', '.join(names)}）。请先完成蓝牙配对。")
    if len(matches) > 1:
        raise SystemExit(f"找到多个候选设备，请用 --remote 或 --mouse 指定地址：{matches}")
    return matches[0]


def characteristic_paths(mac):
    device_path = "/org/bluez/hci0/dev_" + mac.replace(":", "_")
    pattern = re.compile(re.escape(device_path) + r"/service[0-9a-f]+/char[0-9a-f]+")
    return sorted(set(pattern.findall(run("busctl", "--system", "tree", "org.bluez"))))


def find_battery_characteristic(mac):
    for path in characteristic_paths(mac):
        uuid = run("busctl", "--system", "get-property", "org.bluez", path,
                   "org.bluez.GattCharacteristic1", "UUID").strip()
        if BATTERY_UUID in uuid:
            return path
    raise SystemExit(f"设备 {mac} 没有标准 2A19 电量特征；请检查连接和 GATT 服务。")


def main():
    parser = argparse.ArgumentParser(description="发现小米遥控器与鼠标，并生成本机配置")
    parser.add_argument("--remote")
    parser.add_argument("--mouse")
    parser.add_argument("--remote-battery-characteristic")
    parser.add_argument("--mouse-battery-characteristic")
    args = parser.parse_args()

    remote_mac, remote_name = find_device(REMOTE_NAMES) if not args.remote else (args.remote, "手动指定")
    mouse_mac, mouse_name = find_device(MOUSE_NAMES) if not args.mouse else (args.mouse, "手动指定")
    remote_battery = args.remote_battery_characteristic or find_battery_characteristic(remote_mac)
    mouse_battery = args.mouse_battery_characteristic or find_battery_characteristic(mouse_mac)

    config_dir = Path(os.environ.get("XDG_CONFIG_HOME", str(Path.home() / ".config"))) / "xiaomi-vocotype"
    config_dir.mkdir(parents=True, exist_ok=True)
    config = config_dir / "devices.env"
    content = (
        f"XIAOMI_REMOTE_ADDRESS={remote_mac}\n"
        f"XIAOMI_MOUSE_ADDRESS={mouse_mac}\n"
        f"XIAOMI_REMOTE_BATTERY_CHARACTERISTIC={remote_battery}\n"
        f"XIAOMI_MOUSE_BATTERY_CHARACTERISTIC={mouse_battery}\n"
    )
    config.write_text(content)
    config.chmod(0o600)

    subprocess.run([
        "busctl", "--system", "set-property", "org.bluez",
        "/org/bluez/hci0/dev_" + remote_mac.replace(":", "_"),
        "org.bluez.Device1", "Alias", "s", "小米蓝牙语音遥控器",
    ], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    print(f"遥控器: {remote_name}")
    print(f"鼠标: {mouse_name}")
    print(f"配置已写入: {config}")


if __name__ == "__main__":
    main()
