"""irodori-cpu's worker driven from Python, and 16-bit mono WAVE files: what read-aloud.py and candidates.py share."""
import base64
import json
import os
import shutil
import subprocess
import sys
import wave


def command_path(given=None):
    """irodori-cpu: the one given, the one on PATH, or the installer's."""
    path = given or shutil.which("irodori-cpu") or os.path.expanduser("~/.local/bin/irodori-cpu")
    if not os.access(path, os.X_OK):
        sys.exit(f"there is no irodori-cpu at {path}; install it or give --bin")
    return path


class Worker:
    def __init__(self, command):
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8", bufsize=1)
        ready = json.loads(self.process.stdout.readline() or '{"type":"fatal","error":{"message":"the worker exited"}}')
        if ready["type"] != "ready":
            sys.exit(f"the worker did not start: {ready.get('error', ready)}")
        self.rate = ready["model"]["sample_rate"]
        self.count = 0

    def speak(self, text, voice, **options):
        """The 16-bit samples of text, or the worker's error; options are the request's (seed, voice_caption, ...)."""
        self.count += 1
        request = {"type": "synthesize", "id": str(self.count), "text": text, "voice": voice, **options}
        self.process.stdin.write(json.dumps(request, ensure_ascii=False) + "\n")
        self.process.stdin.flush()
        pcm = bytearray()
        while True:
            line = self.process.stdout.readline()
            if not line:
                sys.exit("read-aloud: the worker exited in the middle of a sentence (out of memory?)")
            answer = json.loads(line)
            if answer.get("id") != str(self.count):
                continue
            if answer["type"] == "chunk":
                pcm += base64.b64decode(answer["pcm"])
            elif answer["type"] == "end":
                return bytes(pcm), None
            elif answer["type"] == "error":
                return None, answer["error"]

    def close(self):
        self.process.stdin.close()
        self.process.wait()


def write_wav(path, rate, pcm):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm)


def read_wav(path):
    with wave.open(path, "rb") as w:
        return w.getframerate(), w.readframes(w.getnframes())
