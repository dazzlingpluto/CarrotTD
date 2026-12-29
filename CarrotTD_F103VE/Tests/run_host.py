"""Compile and run the native C tests with GCC, Clang or Zig's C driver."""
import argparse
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", help="Path to gcc, clang or zig")
    parser.add_argument("--ubsan", action="store_true", help="Require a compiler supporting UBSan")
    parser.add_argument("--captures", type=Path, help="Optional directory for raw 320x240 RGB565 frames")
    parser.add_argument("--pack", type=Path, help="Test a specific UI Pack v2 image")
    args = parser.parse_args()
    compiler = args.cc or shutil.which("clang") or shutil.which("gcc") or shutil.which("zig")
    if not compiler:
        parser.error("Install a native C compiler or specify --cc")
    compiler = shutil.which(compiler) or str(Path(compiler).resolve())
    command = [compiler]
    if Path(compiler).stem.lower() == "zig":
        command.append("cc")
    command.extend(["-std=c89", "-O2", "-Wall", "-Wextra", "-Wno-unknown-pragmas",
                    "-include", "Tests/host_platform.h", "-IUser/APP"])
    if args.ubsan:
        command.extend(["-fsanitize=undefined", "-fno-sanitize-recover=all"])
    pack = args.pack.resolve() if args.pack else ROOT / "Tools/CarrotTD_UI.bin"
    if args.pack and not pack.is_file():
        parser.error(f"Missing pack: {pack}")
    if args.captures:
        if not pack.is_file():
            parser.error("--captures needs Tools/CarrotTD_UI.bin")
        args.captures.mkdir(parents=True, exist_ok=True)
    if not pack.is_file():
        print("Using a synthetic map pattern (UI Pack v2 missing).", flush=True)
    with tempfile.TemporaryDirectory(prefix="carrottd-test-") as tmp:
        for name in ("test_game", "test_render", "render_load"):
            exe = Path(tmp) / (name + (".exe" if os.name == "nt" else ""))
            subprocess.run(command + ["User/APP/game_core.c", "User/APP/game_render.c",
                                      "User/APP/game_assets.c", "Tests/board_stub.c",
                                      f"Tests/{name}.c", "-o", exe], cwd=ROOT, check=True)
            params = [exe]
            if name != "test_game" and pack.is_file():
                params.append(pack)
            if name == "test_render" and args.captures:
                params.append(args.captures.resolve())
            subprocess.run(params, cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
