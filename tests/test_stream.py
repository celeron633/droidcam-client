"""Exercise CamView against a loopback DroidCam v5 sender."""
import socket
import struct
import subprocess
import time
from pathlib import Path

dist = Path(__file__).resolve().parents[1] / "dist"


def check(fmt, encoder, mux):
    frame = subprocess.check_output([
        dist / "ffmpeg.exe", "-v", "error", "-f", "lavfi", "-i",
        "testsrc2=size=640x480", "-frames:v", "1", "-c:v", encoder,
        "-f", mux, "pipe:1"], stderr=subprocess.DEVNULL)
    with socket.socket() as server:
        server.bind(("127.0.0.1", 0))
        server.listen()
        server.settimeout(6)
        with subprocess.Popen([dist / "CamView.exe", "--smoke",
                               str(server.getsockname()[1]), fmt]) as client:
            try:
                sock, _ = server.accept()
                with sock:
                    sock.settimeout(5)
                    req = b""
                    while not req.endswith(b"/5912/"):
                        part = sock.recv(512)
                        assert part
                        req += part
                    assert req.startswith(f"GET /v5/video/{fmt}/640x480/port/0/".encode())
                    for i in range(50):
                        if client.poll() is not None:
                            break
                        data = struct.pack(">QI", 2**64-1, 4) + frame[:4]
                        data += struct.pack(">QI", i*33333, len(frame)-4) + frame[4:]
                        try:
                            sock.sendall(data[:7])
                            time.sleep(.002)
                            sock.sendall(data[7:])
                        except ConnectionError:
                            break
                        time.sleep(.033)
                    assert client.wait(timeout=4) == 0, client.returncode
                    print(fmt, "OK")
            finally:
                if client.poll() is None:
                    client.kill()


if __name__ == "__main__":
    check("jpg", "mjpeg", "mjpeg")
    check("avc", "libx264", "h264")
    check("hevc", "libx265", "hevc")
