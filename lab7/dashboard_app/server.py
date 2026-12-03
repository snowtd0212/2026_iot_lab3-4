"""
Smart Environment IoT Cloud & No-Code Dashboard Server (Lab 7)
Supports:
- Blynk-compatible Virtual Pin REST API (/external/api/update, /external/api/get)
- Real-time Sensor Gauges (V0 Temp, V1 Hum), Value Display (V2 Light, V5 Status)
- History Chart endpoints with timeframe filtering (live, 1h, 1d)
- Two-way Control Widgets (V3 Switch, V4 Slider 0-100)
- Automation Rule: Temperature > 35°C triggers Push Alert & Event Log
- Multi-user Role-Based Access Control (Admin vs Viewer Read-Only)
"""

from __future__ import annotations

import json
import os
import time
from collections import deque
from datetime import datetime
from pathlib import Path
from typing import Any

from starlette.applications import Starlette
from starlette.middleware.cors import CORSMiddleware
from starlette.requests import Request
from starlette.responses import FileResponse, JSONResponse
from starlette.routing import Route

BASE_DIR = Path(__file__).resolve().parent
STATIC_DIR = BASE_DIR / "static"

DEFAULT_TOKEN = os.environ.get("BLYNK_AUTH_TOKEN", "SMART_ENV_TOKEN_2026")
TEMP_ALERT_THRESHOLD = float(os.environ.get("TEMP_ALERT_THRESHOLD", "35.0"))

# In-memory datastore for Virtual Pins (V0..V6)
STATE: dict[str, Any] = {
    "template_name": "Smart Environment",
    "device_id": "ESP32_ENV_01",
    "auth_token": DEFAULT_TOKEN,
    "pins": {
        "V0": 27.5,       # Temperature (°C)
        "V1": 64.0,       # Humidity (%)
        "V2": 480,        # Light Intensity (lux)
        "V3": 0,          # LED / Relay Switch (0 or 1)
        "V4": 50,         # Dimmer / Fan Speed (0..100)
        "V5": "ONLINE",   # Connection Status
    },
    "last_seen": time.time(),
    "alert_active": False,
    "alert_threshold": TEMP_ALERT_THRESHOLD,
}

# Store up to 24h of samples (at 1 sample/2s -> ~43,200 points; keep 5000 for memory efficiency)
HISTORY: deque[dict[str, Any]] = deque(maxlen=5000)
EVENT_LOG: deque[dict[str, Any]] = deque(maxlen=100)


def _seed_initial_history() -> None:
    """Seed realistic 24h background samples so 1h and 1d charts look informative immediately."""
    now = time.time()
    # Seed 48 points spanning the last 24 hours (every 30 minutes)
    for i in range(48, 0, -1):
        ts = now - i * 1800
        temp = round(26.0 + 4.5 * ((i % 12) / 11.0), 1)
        hum = round(70.0 - 12.0 * ((i % 10) / 9.0), 1)
        light = int(200 + 450 * ((i % 8) / 7.0))
        HISTORY.append(
            {
                "ts": ts,
                "time_str": datetime.fromtimestamp(ts).strftime("%H:%M:%S"),
                "V0": temp,
                "V1": hum,
                "V2": light,
            }
        )
    EVENT_LOG.appendleft(
        {
            "id": 1,
            "ts": now,
            "time_str": datetime.fromtimestamp(now).strftime("%Y-%m-%d %H:%M:%S"),
            "level": "INFO",
            "event": "SYSTEM_READY",
            "message": "Smart Environment Dashboard initialized (Threshold > 35.0°C)",
        }
    )


_seed_initial_history()


def _append_event(level: str, event: str, message: str) -> None:
    now = time.time()
    next_id = (EVENT_LOG[0]["id"] + 1) if EVENT_LOG else 1
    EVENT_LOG.appendleft(
        {
            "id": next_id,
            "ts": now,
            "time_str": datetime.fromtimestamp(now).strftime("%Y-%m-%d %H:%M:%S"),
            "level": level,
            "event": event,
            "message": message,
        }
    )


def _check_automation_rules() -> None:
    temp = float(STATE["pins"].get("V0", 0.0))
    threshold = float(STATE["alert_threshold"])
    if temp > threshold:
        if not STATE["alert_active"]:
            _append_event(
                "CRITICAL",
                "HIGH_TEMPERATURE",
                f"Canh bao nhiet do vuot nguong: {temp:.1f}°C > {threshold:.1f}°C! Push Notification da duoc kich hoat.",
            )
        STATE["alert_active"] = True
    else:
        if STATE["alert_active"]:
            _append_event(
                "INFO",
                "TEMP_NORMALIZED",
                f"Nhiet do da tro ve muc an toan: {temp:.1f}°C <= {threshold:.1f}°C.",
            )
        STATE["alert_active"] = False


def _record_history_point() -> None:
    now = time.time()
    HISTORY.append(
        {
            "ts": now,
            "time_str": datetime.fromtimestamp(now).strftime("%H:%M:%S"),
            "V0": float(STATE["pins"]["V0"]),
            "V1": float(STATE["pins"]["V1"]),
            "V2": int(float(STATE["pins"]["V2"])),
        }
    )


def _parse_pin_value(pin: str, raw: str) -> Any:
    if pin in ("V0", "V1"):
        return round(float(raw), 2)
    if pin in ("V2", "V3", "V4"):
        val = int(float(raw))
        if pin == "V3":
            return 1 if val != 0 else 0
        if pin == "V4":
            return max(0, min(100, val))
        return val
    return raw


def _validate_token(request: Request) -> bool:
    token = request.query_params.get("token") or request.headers.get("X-Auth-Token")
    return token == STATE["auth_token"]


def _get_role(request: Request) -> str:
    role = (
        request.headers.get("X-User-Role")
        or request.query_params.get("role")
        or "admin"
    ).lower()
    return "viewer" if role == "viewer" else "admin"


async def home(request: Request) -> FileResponse:
    return FileResponse(STATIC_DIR / "index.html")


async def api_state(request: Request) -> JSONResponse:
    range_param = request.query_params.get("range", "live").lower()
    now = time.time()

    if range_param == "1h":
        cutoff = now - 3600
    elif range_param == "1d":
        cutoff = now - 86400
    else:
        cutoff = now - 300  # Live: last 5 minutes

    filtered_history = [pt for pt in HISTORY if pt["ts"] >= cutoff]
    # Downsample slightly if too many points for smooth rendering
    if len(filtered_history) > 120:
        step = max(1, len(filtered_history) // 120)
        filtered_history = filtered_history[::step]

    # Mark OFFLINE if no update within 15 seconds (only if previously updated by external device)
    online_age = now - STATE["last_seen"]
    conn_status = STATE["pins"].get("V5", "ONLINE")
    if online_age > 15 and conn_status == "ONLINE":
        conn_status = "STANDBY"

    return JSONResponse(
        {
            "template_name": STATE["template_name"],
            "device_id": STATE["device_id"],
            "role": _get_role(request),
            "pins": {**STATE["pins"], "V5": conn_status},
            "alert_active": STATE["alert_active"],
            "alert_threshold": STATE["alert_threshold"],
            "last_seen_sec_ago": round(online_age, 1),
            "history": filtered_history,
            "events": list(EVENT_LOG)[:20],
        }
    )


async def api_update_external(request: Request) -> JSONResponse:
    """Blynk-compatible external update API: /external/api/update?token=...&V0=29.5&V1=65"""
    if not _validate_token(request):
        return JSONResponse({"error": "Invalid Auth Token"}, status_code=401)

    updated: dict[str, Any] = {}
    sensor_updated = False
    for key, raw_val in request.query_params.items():
        if key.upper().startswith("V") and key.upper() in STATE["pins"]:
            pin = key.upper()
            try:
                val = _parse_pin_value(pin, raw_val)
            except ValueError:
                return JSONResponse({"error": f"Invalid value for {pin}: {raw_val}"}, status_code=400)
            STATE["pins"][pin] = val
            updated[pin] = val
            if pin in ("V0", "V1", "V2"):
                sensor_updated = True

    STATE["pins"]["V5"] = "ONLINE"
    STATE["last_seen"] = time.time()

    if sensor_updated:
        _record_history_point()
        _check_automation_rules()

    return JSONResponse({"status": "ok", "updated": updated, "alert_active": STATE["alert_active"]})


async def api_get_external(request: Request) -> JSONResponse:
    """Blynk-compatible external get API: /external/api/get?token=...&V3"""
    if not _validate_token(request):
        return JSONResponse({"error": "Invalid Auth Token"}, status_code=401)

    result: dict[str, Any] = {}
    for key in request.query_params:
        pin = key.upper()
        if pin in STATE["pins"]:
            result[pin] = STATE["pins"][pin]

    if len(result) == 1:
        only_val = next(iter(result.values()))
        return JSONResponse(only_val)
    return JSONResponse(result)


async def api_control_pins(request: Request) -> JSONResponse:
    """Dashboard control endpoint (Switch V3, Slider V4, or Sensor simulation). Blocked for Viewer role."""
    role = _get_role(request)
    if role == "viewer":
        _append_event(
            "WARNING",
            "UNAUTHORIZED_CONTROL",
            "Tai khoan Read-only (Viewer) da co thao tac dieu khien va bi he thong tu choi (HTTP 403).",
        )
        return JSONResponse(
            {"error": "Read-only role (Viewer) cannot modify device controls."},
            status_code=403,
        )

    try:
        body = await request.json()
    except json.JSONDecodeError:
        return JSONResponse({"error": "Invalid JSON body"}, status_code=400)

    updated: dict[str, Any] = {}
    sensor_updated = False
    for key, raw_val in body.items():
        pin = key.upper()
        if pin in STATE["pins"]:
            try:
                val = _parse_pin_value(pin, str(raw_val))
            except ValueError:
                return JSONResponse({"error": f"Invalid value for {pin}"}, status_code=400)
            STATE["pins"][pin] = val
            updated[pin] = val
            if pin in ("V0", "V1", "V2"):
                sensor_updated = True
            elif pin == "V3":
                _append_event("INFO", "SWITCH_V3", f"Den/Relay (V3) chuyen sang {'BAT (1)' if val else 'TAT (0)'}")
            elif pin == "V4":
                _append_event("INFO", "SLIDER_V4", f"Dimmer/Quat (V4) dat muc {val}%")

    STATE["last_seen"] = time.time()
    if sensor_updated:
        STATE["pins"]["V5"] = "ONLINE"
        _record_history_point()
        _check_automation_rules()

    return JSONResponse({"status": "ok", "updated": updated, "pins": STATE["pins"], "alert_active": STATE["alert_active"]})


routes = [
    Route("/", home, methods=["GET"]),
    Route("/api/state", api_state, methods=["GET"]),
    Route("/api/pins", api_control_pins, methods=["POST"]),
    Route("/external/api/update", api_update_external, methods=["GET", "POST"]),
    Route("/external/api/get", api_get_external, methods=["GET"]),
]

app = Starlette(routes=routes)
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)

if __name__ == "__main__":
    import uvicorn

    port = int(os.environ.get("PORT", "8000"))
    print(f"Smart Environment IoT Dashboard running at http://127.0.0.1:{port}")
    print(f"Auth Token : {DEFAULT_TOKEN}")
    print(f"Admin View : http://127.0.0.1:{port}/?role=admin")
    print(f"Viewer View: http://127.0.0.1:{port}/?role=viewer")
    uvicorn.run(app, host="0.0.0.0", port=port)
