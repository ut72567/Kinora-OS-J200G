#!/usr/bin/env python3
"""Live UNIX-socket IPC & battery safety gate tests for kinora-powerd and kinora-netd."""

import os
import socket
import subprocess
import sys
import tempfile
import time


def send_cmd(sock_path: str, cmd: str) -> str:
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.settimeout(2.0)
        s.connect(sock_path)
        s.sendall((cmd + "\n").encode("ascii"))
        chunks = []
        while True:
            data = s.recv(4096)
            if not data:
                break
            chunks.append(data)
        return b"".join(chunks).decode("utf-8", errors="replace")


def wait_sock(sock_path: str, proc: subprocess.Popen) -> None:
    for _ in range(50):
        if os.path.exists(sock_path):
            return
        if proc.poll() is not None:
            raise RuntimeError(f"daemon exited early with {proc.returncode}")
        time.sleep(0.05)
    raise TimeoutError(f"socket {sock_path} did not appear")


def run_ipc_suite(bin_dir: str, runner: str = "") -> None:
    prefix = [runner] if runner else []

    with tempfile.TemporaryDirectory(prefix="kinora-ipc-") as tmp:
        ps = os.path.join(tmp, "sys/class/power_supply/sm5703-fuelgauge")
        bl = os.path.join(tmp, "sys/devices/14800000.dsim/backlight/panel")
        net_usb = os.path.join(tmp, "sys/class/net/usb0")
        net_wifi = os.path.join(tmp, "sys/class/net/wlan0/phy80211")
        run_dir = os.path.join(tmp, "run")
        os.makedirs(ps, exist_ok=True)
        os.makedirs(bl, exist_ok=True)
        os.makedirs(net_usb, exist_ok=True)
        os.makedirs(net_wifi, exist_ok=True)
        os.makedirs(run_dir, exist_ok=True)

        def wf(p: str, v: str) -> None:
            with open(p, "w") as f:
                f.write(v)

        wf(os.path.join(ps, "type"), "Battery\n")
        wf(os.path.join(ps, "status"), "Discharging\n")
        wf(os.path.join(ps, "capacity"), "64\n")
        wf(os.path.join(ps, "voltage_now"), "3950000\n")
        wf(os.path.join(ps, "temp"), "305\n")
        wf(os.path.join(bl, "max_brightness"), "255\n")
        wf(os.path.join(bl, "brightness"), "160\n")
        wf(os.path.join(net_usb, "operstate"), "up\n")
        wf(os.path.join(tmp, "sys/class/net/wlan0/operstate"), "up\n")

        env = os.environ.copy()
        env["KINORA_SYSFS_ROOT"] = tmp
        env["KINORA_RUN_DIR"] = run_dir

        powerd = subprocess.Popen(prefix + [os.path.join(bin_dir, "kinora-powerd"), "--daemon"], env=env)
        netd = subprocess.Popen(prefix + [os.path.join(bin_dir, "kinora-netd"), "--daemon"], env=env)
        try:
            psock = os.path.join(run_dir, "powerd.sock")
            nsock = os.path.join(run_dir, "netd.sock")
            wait_sock(psock, powerd)
            wait_sock(nsock, netd)

            assert send_cmd(psock, "PING").strip() == "PONG"
            assert send_cmd(nsock, "PING").strip() == "PONG"

            pst = send_cmd(psock, "STATUS")
            assert "safety=OK" in pst and "battery_pct=64" in pst, pst

            assert "OK brightness=80" in send_cmd(psock, "SET_BRIGHTNESS 80")
            with open(os.path.join(bl, "brightness")) as f:
                assert int(f.read().strip()) == 204

            assert "OK screen_on=0" in send_cmd(psock, "SCREEN_OFF")
            with open(os.path.join(bl, "brightness")) as f:
                assert int(f.read().strip()) == 0
            assert "OK screen_on=1" in send_cmd(psock, "SCREEN_ON")
            with open(os.path.join(bl, "brightness")) as f:
                assert int(f.read().strip()) == 204

            assert "OK profile=performance" in send_cmd(psock, "SET_PROFILE performance")

            nst = send_cmd(nsock, "STATUS")
            assert "usb_gadget_present=1" in nst and "wifi_present=1" in nst, nst
        finally:
            powerd.terminate()
            netd.terminate()
            powerd.wait(timeout=3)
            netd.wait(timeout=3)

        # Safety Gate check: simulate missing SM5703 telemetry (mainline 6.x gap)
        os.remove(os.path.join(ps, "type"))
        if os.path.exists(psock):
            os.remove(psock)
        powerd2 = subprocess.Popen(prefix + [os.path.join(bin_dir, "kinora-powerd"), "--daemon"], env=env)
        try:
            psock = os.path.join(run_dir, "powerd.sock")
            wait_sock(psock, powerd2)
            resp = send_cmd(psock, "SET_PROFILE performance")
            assert "OK profile=balanced" in resp, f"Safety gate failed: {resp}"
            st2 = send_cmd(psock, "STATUS")
            assert "safety=UNVERIFIED_TELEMETRY" in st2, st2
        finally:
            powerd2.terminate()
            powerd2.wait(timeout=3)

    print(f"[PASS] IPC & battery safety gate tests passed ({runner or 'native'})")


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: test_ipc.py <bin_dir> [qemu_runner]", file=sys.stderr)
        return 1
    run_ipc_suite(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "")
    return 0


if __name__ == "__main__":
    sys.exit(main())
