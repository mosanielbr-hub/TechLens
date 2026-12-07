#!/usr/bin/env python3
"""Upload the HackyLens vision models to its internal UserFS over HMPY."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys

from hmpy_client import HmpyClient, open_serial_transport


ROOT = Path(__file__).resolve().parents[1]
MODEL_ROOT = ROOT / "sdcard" / "hackylens.kmodels"
MODEL_FILES = (
    ("detect.kmodel", MODEL_ROOT / "detect.kmodel"),
    ("ld5.kmodel", MODEL_ROOT / "faces" / "ld5.kmodel"),
    ("feature_extraction.kmodel", MODEL_ROOT / "faces" / "feature_extraction.kmodel"),
    ("object20_model.kmodel", MODEL_ROOT / "object20" / "model.kmodel"),
    ("object20_manifest.hkai", MODEL_ROOT / "object20" / "manifest.hkai"),
    ("object20_labels.txt", MODEL_ROOT / "object20" / "labels.txt"),
)
USERFS_MOUNTED = 5


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM3", help="HUSKYLENS USB serial port")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args(argv)

    try:
        import serial
    except ImportError:
        print("pyserial is required; install it with: python -m pip install pyserial",
              file=sys.stderr)
        return 2

    missing = [str(path) for _, path in MODEL_FILES if not path.is_file()]
    if missing:
        print("model package is incomplete:", *missing, sep="\n  ", file=sys.stderr)
        return 2

    models = [(name, path.read_bytes()) for name, path in MODEL_FILES]
    required = sum(len(data) for _, data in models)
    transport = open_serial_transport(
        serial, args.port, args.baud, timeout=0.1, write_timeout=10.0,
    )
    client = HmpyClient(transport, timeout=10.0, connect_timeout=12.0)
    try:
        client.open()
        hello = client.hello()
        if hello.board != "huskylens-sen0305":
            raise RuntimeError(f"unexpected board: {hello.board}")
        if hello.file_max < max(len(data) for _, data in models):
            raise RuntimeError(
                f"firmware file limit is {hello.file_max} bytes; update firmware first"
            )
        if hello.filesystem_state != USERFS_MOUNTED:
            raise RuntimeError(
                f"internal UserFS is not mounted (state={hello.filesystem_state}); "
                "do not format it automatically"
            )
        available = hello.filesystem_total - hello.filesystem_used
        reserve = (required * 115 + 99) // 100
        if available < reserve:
            raise RuntimeError(
                f"UserFS has {available} bytes available; approximately "
                f"{reserve} bytes are needed for the model set"
            )
        print(f"Uploading {len(models)} model files ({required} bytes) to {args.port}.")
        for name, data in models:
            print(f"  {name}: {len(data)} bytes", flush=True)
            client.upload(name, data)
        print("Vision models uploaded to internal UserFS.")
        return 0
    except Exception as exc:
        print(f"model upload failed: {exc}", file=sys.stderr)
        return 1
    finally:
        client.close()
        transport.close()


if __name__ == "__main__":
    raise SystemExit(main())
