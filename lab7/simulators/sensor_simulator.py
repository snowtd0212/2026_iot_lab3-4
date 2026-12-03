"""
Lab 7 - Python Sensor Data Simulator (Blynk Cloud & Local Dashboard compatible)
- Pushes V0 (Temperature), V1 (Humidity), V2 (Light), V5 (Status) every 2 seconds (< 5s latency).
- Reads V3 (Switch) & V4 (Dimmer/Fan) back from platform.
- Supports --spike to simulate > 35°C alert condition (BTVN 2).
"""

import argparse
import os
import random
import time
from datetime import datetime

import requests


def main() -> None:
    parser = argparse.ArgumentParser(description="Lab 7 IoT Sensor Simulator")
    parser.add_argument(
        "--server",
        default=os.environ.get("IOT_SERVER_URL", "http://127.0.0.1:8000"),
        help="Base server URL (local: http://127.0.0.1:8000 or Blynk: https://blynk.cloud)",
    )
    parser.add_argument(
        "--token",
        default=os.environ.get("BLYNK_AUTH_TOKEN", "SMART_ENV_TOKEN_2026"),
        help="Auth Token",
    )
    parser.add_argument("--interval", type=float, default=2.0, help="Send interval in seconds (<= 5s)")
    parser.add_argument("--spike", action="store_true", help="Simulate high temperature (> 35°C) to trigger alert")
    parser.add_argument("--once", action="store_true", help="Send one packet and exit")
    args = parser.parse_args()

    base = args.server.rstrip("/")
    update_url = f"{base}/external/api/update"
    get_url = f"{base}/external/api/get"

    print("=" * 60)
    print("LAB 7 - SMART ENVIRONMENT SENSOR SIMULATOR")
    print("=" * 60)
    print(f"Server   : {base}")
    print(f"Interval : {args.interval}s")
    print(f"Spike    : {'ENABLED (>35C)' if args.spike else 'OFF'}")
    print("Press Ctrl+C to stop.\n")

    step = 0
    try:
        while True:
            step += 1
            if args.spike or (step % 10 == 0):
                temp = round(random.uniform(35.5, 40.2), 1)
            else:
                temp = round(random.uniform(25.0, 32.5), 1)

            hum = round(random.uniform(52.0, 82.0), 1)
            light = random.randint(250, 850)

            params = {
                "token": args.token,
                "V0": temp,
                "V1": hum,
                "V2": light,
                "V5": "ONLINE",
            }

            try:
                t0 = time.perf_counter()
                res = requests.get(update_url, params=params, timeout=4)
                latency_ms = (time.perf_counter() - t0) * 1000

                # Read back control pins (V3 Switch, V4 Slider)
                r_v3 = requests.get(get_url, params={"token": args.token, "V3": ""}, timeout=3)
                r_v4 = requests.get(get_url, params={"token": args.token, "V4": ""}, timeout=3)

                ts = datetime.now().strftime("%H:%M:%S")
                alert_flag = " [ALERT >35C!]" if temp > 35.0 else ""
                print(
                    f"[{ts}] #{step:03d} | V0={temp:4.1f} C{alert_flag} | V1={hum:4.1f}% | "
                    f"V2={light:3d} lux | V3(LED)={r_v3.text} | V4(Fan)={r_v4.text}% | "
                    f"HTTP {res.status_code} ({latency_ms:.0f} ms)"
                )
            except requests.RequestException as exc:
                print(f"[ERR] Connection failed: {exc}")

            if args.once:
                break
            time.sleep(args.interval)

    except KeyboardInterrupt:
        print("\nSimulator stopped by user.")


if __name__ == "__main__":
    main()
