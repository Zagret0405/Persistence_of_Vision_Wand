from flask import Flask, request, send_from_directory
import subprocess
import tempfile
import os
from pathlib import Path


import socket   # <<< 新增

import logging

import traceback

logging.basicConfig(level=logging.DEBUG)

BASE_DIR = Path(__file__).resolve().parent


PICO_HOST = "172.20.10.4"   
PICO_PORT = 9000              

app = Flask(__name__)


def send_image_to_pico(bin_path: Path):
    if not bin_path.exists():
        raise FileNotFoundError(f"{bin_path} does not exist")

    data = bin_path.read_bytes()


    with socket.create_connection((PICO_HOST, PICO_PORT), timeout=5) as s:
        s.sendall(data)


@app.route("/", methods=["GET"])
def index():
    return send_from_directory(BASE_DIR, "index.html")


@app.route("/upload", methods=["POST"])
def upload():
    file = request.files.get("image")
    if file is None:
        return "No file uploaded", 400


    suffix = os.path.splitext(file.filename)[1] or ".png"
    tmp = tempfile.NamedTemporaryFile(delete=False, suffix=suffix, dir=BASE_DIR)
    tmp_path = tmp.name
    file.save(tmp_path)
    tmp.close()

   
    output_path = BASE_DIR / "image_data.h"
    cmd = [str(BASE_DIR / "img2h"), tmp_path, str(output_path)]

    try:
        result = subprocess.run(
            cmd,
            capture_output=True,
            text=True
        )
    finally:
     
        if os.path.exists(tmp_path):
            os.remove(tmp_path)

    if result.returncode != 0:
        msg = (
            "Converter failed.\n\n"
            f"CMD: {' '.join(cmd)}\n\n"
            f"STDOUT:\n{result.stdout}\n\n"
            f"STDERR:\n{result.stderr}\n"
        )
        return msg, 500


    bin_path = BASE_DIR / "rgb_planes.bin"

    try:
        send_image_to_pico(bin_path)
    except Exception as e:
    
        return (
            f"image_data.h generated, but failed to send image.bin to PicoW:\n{e}",
            500
        )


    return "OK: image_data.h generated and image.bin sent to PicoW."

@app.errorhandler(Exception)
def handle_exception(e):
    print("\n=== SERVER ERROR TRACEBACK ===")
    traceback.print_exc()       
    print("=== END TRACEBACK ===\n")
    return "Internal Server Error", 500

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5050, debug=True)


