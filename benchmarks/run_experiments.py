#!/usr/bin/env python3
"""Run the benchmark matrix against a fresh local server for each configuration."""
import argparse
import os
import platform
import signal
import subprocess
import time

parser = argparse.ArgumentParser()
parser.add_argument("--server", required=True)
parser.add_argument("--benchmark", required=True)
parser.add_argument("--output", required=True)
parser.add_argument("--messages", type=int, default=100)
parser.add_argument("--repeats", type=int, default=3)
args = parser.parse_args()
if os.path.exists(args.output):
    raise SystemExit("Output already exists; choose a new file")
print("Environment:", platform.platform(), platform.processor(), flush=True)
endpoint = "tcp://127.0.0.1:49126"
try:
    for workers in (1, 2, 4, 8):
        for clients in (10, 50, 100):
            for size, members in ((64, 5), (1024, 5), (64, 10)):
                server = subprocess.Popen([args.server, endpoint, str(workers)])
                try:
                    time.sleep(0.3)
                    if server.poll() is not None:
                        raise RuntimeError("server failed to start")
                    subprocess.run([args.benchmark, endpoint, str(workers), str(clients), str(size), str(members),
                                    str(args.messages), str(args.repeats), args.output], check=True)
                finally:
                    if server.poll() is None:
                        server.send_signal(signal.SIGTERM)
                    server.wait(timeout=10)
                if server.returncode:
                    raise RuntimeError("server exited with error")
except KeyboardInterrupt:
    raise SystemExit(130)
