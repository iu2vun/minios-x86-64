#!/usr/bin/env python3
import socket, subprocess, threading, time, sys

STX = b'\x02'; ETX = b'\x03'
CFG = (STX + b'CFG{"params":[' +
  b'{"name":"freq","label":"Frequenza","type":"int","value":1420,"min":1000,"max":2000,"unit":"MHz"},' +
  b'{"name":"mode","label":"Modo","type":"enum","value":"CW","options":["AM","FM","CW"]},' +
  b'{"name":"agc","label":"AGC","type":"bool","value":true},' +
  b'{"name":"gain","label":"Guadagno","type":"float","value":12.5,"min":0,"max":40,"step":0.5,"unit":"dB"},' +
  b'{"name":"channel","label":"Canale","type":"int","value":3,"min":1,"max":16},' +
  b'{"name":"rssi","label":"RSSI","type":"float","value":-72.0,"readonly":true,"unit":"dBm"},' +
  b'{"name":"temp","label":"Temp","type":"float","value":36.5,"readonly":true,"unit":"degC"}' +
  b']}' + ETX)

received = []          # bytes the device received (SET/GETCFG)

def device(sock):
    sock.sendall(b"\x1b[32m=== Dispositivo demo DE IU2VUN ===\x1b[0m\r\n")
    cmd = b""
    last_tel = 0; last_val = 0; rssi = -72.0
    sock.settimeout(0.15)
    while True:
        now = time.time()
        if now - last_tel > 0.5:
            sock.sendall(b"RX 12.3;45.6;%.1f\r\n" % rssi); last_tel = now
        if now - last_val > 0.7:
            rssi += 1.3
            sock.sendall(STX + b'VAL{"name":"rssi","value":%.1f}' % rssi + ETX); last_val = now
        try:
            data = sock.recv(256)
            if not data: break
            received.append(data)
            for byte in data:
                if byte in (13, 10):           # CR/LF -> command complete
                    line = cmd.strip(); cmd = b""
                    if not line: continue
                    print("DEVICE cmd:", line, flush=True)
                    if line == b"GETCFG":
                        sock.sendall(CFG); print("DEVICE: CFG inviata", flush=True)
                    elif line.startswith(b"SET "):
                        print("DEVICE: ricevuto", line, flush=True)
                else:
                    cmd += bytes([byte])
        except socket.timeout:
            pass
        except Exception as e:
            print("DEVICE EXC:", repr(e), flush=True); break

def serve_device():
    for _ in range(60):
        try:
            s = socket.create_connection(("127.0.0.1", 5555)); break
        except OSError:
            time.sleep(0.1)
    else:
        print("device: impossibile collegarsi a COM2"); return
    device(s)

class Mon:
    def __init__(self, host, port):
        for _ in range(50):
            try: self.s = socket.create_connection((host, port)); break
            except OSError: time.sleep(0.1)
        time.sleep(0.3); self.s.recv(4096)
    def cmd(self, c):
        self.s.sendall((c + "\n").encode()); time.sleep(0.12)
        try: self.s.recv(4096)
        except: pass
    def keys(self, seq, delay=0.16):
        for k in seq: self.cmd("sendkey " + k); time.sleep(delay)

def main():
    qemu = subprocess.Popen([
        "qemu-system-x86_64", "-kernel", "build/kernel32",
        "-serial", "file:/tmp/com1.log",
        "-serial", "tcp:127.0.0.1:5555,server,nowait",
        "-monitor", "tcp:127.0.0.1:4444,server,nowait",
        "-display", "none", "-m", "256M"],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    time.sleep(1.0)
    threading.Thread(target=serve_device, daemon=True).start()
    mon = Mon("127.0.0.1", 4444)
    time.sleep(1.0)

    # enter terminal mode: type "term" + Enter
    mon.keys(list("term")); mon.cmd("sendkey ret")
    time.sleep(1.5)
    mon.cmd("screendump /tmp/term1.ppm")

    # navigate down to "gain" (index 3) and edit -> 20.0
    mon.keys(["down", "down", "down"])
    mon.cmd("sendkey ret")             # start edit
    time.sleep(0.3)
    mon.keys(list("20"))               # type 20
    mon.cmd("sendkey kp_decimal") ; mon.cmd("sendkey 0")  # ".0"
    mon.cmd("sendkey ret")             # commit -> SET gain 20.0\r
    time.sleep(0.8)
    mon.cmd("screendump /tmp/term2.ppm")
    time.sleep(0.3)
    mon.cmd("quit")
    time.sleep(0.3)
    qemu.terminate()

    blob = b"".join(received)
    print("=== bytes ricevuti dal dispositivo ===")
    print(repr(blob))
    print("GETCFG ricevuto:", b"GETCFG" in blob)
    print("SET ricevuto:   ", b"SET gain" in blob)

if __name__ == "__main__":
    main()
