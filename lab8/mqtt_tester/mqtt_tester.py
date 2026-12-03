"""
Lab 8 - Zero-dependency MQTT 3.1.1 Test Utility
Allows testing two-way control, Sync-on-Boot retained state, and Feedback Loop RTT latency
against broker.hivemq.com without external MQTT packages.
Usage:
  python lab8/mqtt_tester/mqtt_tester.py --cmd 1
  python lab8/mqtt_tester/mqtt_tester.py --cmd 0
  python lab8/mqtt_tester/mqtt_tester.py --listen 15
"""

import argparse
import random
import socket
import struct
import time


def _encode_str(s: str) -> bytes:
    b = s.encode("utf-8")
    return struct.pack("!H", len(b)) + b


def _encode_remaining_length(length: int) -> bytes:
    out = bytearray()
    while True:
        byte = length % 128
        length //= 128
        if length > 0:
            byte |= 0x80
        out.append(byte)
        if length == 0:
            break
    return bytes(out)


def _read_remaining_length(sock: socket.socket) -> int:
    multiplier = 1
    value = 0
    while True:
        b = sock.recv(1)
        if not b:
            raise ConnectionError("Socket closed")
        encoded = b[0]
        value += (encoded & 127) * multiplier
        multiplier *= 128
        if (encoded & 128) == 0:
            return value


def mqtt_connect(host: str, port: int, client_id: str) -> socket.socket:
    sock = socket.create_connection((host, port), timeout=6)
    var_header = _encode_str("MQTT") + b"\x04\x02" + struct.pack("!H", 30)
    payload = _encode_str(client_id)
    body = var_header + payload
    pkt = b"\x10" + _encode_remaining_length(len(body)) + body
    sock.sendall(pkt)

    hdr = sock.recv(4)
    if len(hdr) < 4 or hdr[0] != 0x20 or hdr[3] != 0:
        raise RuntimeError(f"MQTT CONNACK failed: {hdr!r}")
    return sock


def mqtt_publish(sock: socket.socket, topic: str, message: str, retain: bool = False) -> None:
    flags = 0x31 if retain else 0x30
    body = _encode_str(topic) + message.encode("utf-8")
    pkt = bytes([flags]) + _encode_remaining_length(len(body)) + body
    sock.sendall(pkt)


def mqtt_subscribe(sock: socket.socket, topic: str, packet_id: int = 1) -> None:
    body = struct.pack("!H", packet_id) + _encode_str(topic) + b"\x00"
    pkt = b"\x82" + _encode_remaining_length(len(body)) + body
    sock.sendall(pkt)


def mqtt_listen(sock: socket.socket, duration_sec: float) -> list[tuple[str, str]]:
    received = []
    sock.settimeout(1.0)
    deadline = time.time() + duration_sec
    while time.time() < deadline:
        try:
            first = sock.recv(1)
        except socket.timeout:
            continue
        if not first:
            break
        rem_len = _read_remaining_length(sock)
        data = b""
        while len(data) < rem_len:
            chunk = sock.recv(rem_len - len(data))
            if not chunk:
                break
            data += chunk

        pkt_type = first[0] & 0xF0
        if pkt_type == 0x30 and len(data) >= 2:
            t_len = struct.unpack("!H", data[:2])[0]
            topic = data[2 : 2 + t_len].decode("utf-8", errors="replace")
            msg = data[2 + t_len :].decode("utf-8", errors="replace")
            print(f"[RX] {topic} -> {msg}")
            received.append((topic, msg))
    return received


def main() -> None:
    parser = argparse.ArgumentParser(description="Lab 8 MQTT Feedback & Sync Tester")
    parser.add_argument("--broker", default="broker.hivemq.com")
    parser.add_argument("--port", type=int, default=1883)
    parser.add_argument("--cmd", choices=["0", "1"], help="Send relay command (0 or 1) and measure ACK latency")
    parser.add_argument("--listen", type=float, default=5.0, help="Listen seconds on smart_env/esp32_01/#")
    args = parser.parse_args()

    cid = f"lab8_tester_{random.randint(1000, 9999)}"
    sock = mqtt_connect(args.broker, args.port, cid)
    print(f"Connected to {args.broker}:{args.port} as {cid}")

    mqtt_subscribe(sock, "smart_env/esp32_01/#")
    if args.cmd is not None:
        cmd_id = f"cmd_{int(time.time() * 1000) % 100000}"
        t0 = time.perf_counter()
        mqtt_publish(sock, "smart_env/esp32_01/relay/cmd", f"{cmd_id}:{args.cmd}")
        print(f"[TX] Sent {cmd_id}:{args.cmd} -> waiting for ACK/State...")
        msgs = mqtt_listen(sock, args.listen)
        for topic, msg in msgs:
            if topic.endswith("/relay/ack") and msg.startswith(cmd_id):
                rtt = (time.perf_counter() - t0) * 1000
                print(f"[Latency] Feedback Loop RTT = {rtt:.1f} ms")
    else:
        mqtt_listen(sock, args.listen)

    sock.sendall(b"\xe0\x00")
    sock.close()


if __name__ == "__main__":
    main()
