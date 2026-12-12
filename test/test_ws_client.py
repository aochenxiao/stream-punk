"""Simple WebSocket client to test the whiteboard server."""
import socket
import struct
import hashlib
import base64
import time
import sys

def ws_handshake(sock, host="localhost", port=9998):
    """Perform WebSocket handshake."""
    key = base64.b64encode(b"0123456789abcdef").decode()
    request = (
        f"GET / HTTP/1.1\r\n"
        f"Host: {host}:{port}\r\n"
        f"Upgrade: websocket\r\n"
        f"Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        f"Sec-WebSocket-Version: 13\r\n"
        f"\r\n"
    )
    sock.sendall(request.encode())
    response = sock.recv(4096)
    print(f"[CLIENT] Handshake response: {len(response)} bytes")
    if b"101" in response:
        print("[CLIENT] Handshake OK")
        return True
    print("[CLIENT] Handshake FAILED")
    return False

def ws_send_binary(sock, data):
    """Send a WebSocket binary frame."""
    frame = bytearray()
    frame.append(0x82)  # FIN + Binary opcode
    length = len(data)
    if length <= 125:
        frame.append(length)
    elif length <= 65535:
        frame.append(126)
        frame.extend(struct.pack(">H", length))
    else:
        frame.append(127)
        frame.extend(struct.pack(">Q", length))
    frame.extend(data)
    sock.sendall(bytes(frame))
    print(f"[CLIENT] Sent binary frame: {len(frame)} bytes (payload: {length} bytes)")

def ws_recv(sock, timeout=5):
    """Receive a WebSocket frame."""
    sock.settimeout(timeout)
    try:
        header = sock.recv(2)
        if not header:
            return None
        opcode = header[0] & 0x0F
        masked = header[1] & 0x80
        length = header[1] & 0x7F
        
        if length == 126:
            length = struct.unpack(">H", sock.recv(2))[0]
        elif length == 127:
            length = struct.unpack(">Q", sock.recv(8))[0]
        
        payload = bytearray()
        while len(payload) < length:
            chunk = sock.recv(length - len(payload))
            if not chunk:
                break
            payload.extend(chunk)
        
        print(f"[CLIENT] Received: opcode={opcode}, len={len(payload)}")
        return bytes(payload)
    except socket.timeout:
        print("[CLIENT] Receive timeout")
        return None

def build_join_packet(room_id="default", user_name="TestUser"):
    """Build a join message with the custom protocol framing."""
    import json
    json_str = json.dumps({"type": "join", "roomId": room_id, "userName": user_name})
    json_bytes = json_str.encode()
    total_len = 1 + len(json_bytes)
    packet = bytearray()
    packet.extend(struct.pack("<I", total_len))  # 4 bytes little-endian totalLen
    packet.append(0x04)  # SystemMsg type
    packet.extend(json_bytes)
    return bytes(packet)

# Test 1: Connect, handshake, disconnect
print("=== Test 1: Connect and disconnect ===")
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("localhost", 9998))
if ws_handshake(sock):
    time.sleep(0.5)
    # Receive welcome message
    ws_recv(sock, timeout=2)
sock.close()
print("[CLIENT] Disconnected\n")

time.sleep(1)

# Test 2: Connect, handshake, join room, disconnect
print("=== Test 2: Connect, join room, disconnect ===")
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("localhost", 9998))
if ws_handshake(sock):
    time.sleep(0.5)
    # Receive welcome message
    welcome = ws_recv(sock, timeout=2)
    if welcome:
        print(f"[CLIENT] Welcome: {welcome}")
    
    time.sleep(0.3)
    # Send join message
    join_packet = build_join_packet()
    ws_send_binary(sock, join_packet)
    
    time.sleep(0.5)
    # Receive response
    for _ in range(5):
        resp = ws_recv(sock, timeout=2)
        if resp is None:
            break
        print(f"[CLIENT] Response: {resp[:200]}...")
sock.close()
print("[CLIENT] Disconnected\n")

print("=== Tests complete ===")