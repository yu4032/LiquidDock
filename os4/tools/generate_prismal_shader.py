#!/usr/bin/env python3
"""Generate the checked-in Prismal Vulkan fragment SPIR-V header.

The source and binary digests let ordinary host tests detect stale generated
code without requiring a compiler. --check additionally reproduces the
binary with the installed shaderc version.
"""
import argparse
import ctypes as ct
import ctypes.util
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
SOURCE = Path("os4/native/prismal_os4.frag")
HEADER = ROOT / "os4/native/prismal_os4_spv.h"


def compile_library(source: bytes) -> bytes:
    try:
        detected = ctypes.util.find_library("shaderc_shared") or ctypes.util.find_library("shaderc")
    except OSError:
        detected = None
    names = (os.environ.get("SHADERC_LIBRARY"), detected, "libshaderc_shared.so",
             "libshaderc.so.1", "libshaderc.so", "shaderc_shared.dll", "libshaderc_shared.dylib")
    lib = None
    for name in filter(None, names):
        try:
            lib = ct.CDLL(name)
            break
        except OSError:
            continue
    if lib is None:
        raise RuntimeError("Install glslc or a loadable shaderc shared library")
    ptr, size, uint, string = ct.c_void_p, ct.c_size_t, ct.c_uint, ct.c_char_p

    def api(name, args, result):
        fn = getattr(lib, "shaderc_" + name)
        fn.argtypes, fn.restype = args, result
        return fn

    init = api("compiler_initialize", [], ptr)
    free_compiler = api("compiler_release", [ptr], None)
    init_options = api("compile_options_initialize", [], ptr)
    free_options = api("compile_options_release", [ptr], None)
    free_result = api("result_release", [ptr], None)
    compiler, options, result = None, None, None
    try:
        compiler, options = init(), init_options()
        if not compiler or not options:
            raise RuntimeError("shaderc initialization failed")
        # shaderc_target_env_vulkan=0, shaderc_env_version_vulkan_1_1=0x401000.
        api("compile_options_set_target_env", [ptr, uint, uint], None)(options, 0, 0x401000)
        # shaderc_optimization_level_performance=2; shaderc_fragment_shader=1.
        api("compile_options_set_optimization_level", [ptr, uint], None)(options, 2)
        result = api("compile_into_spv", [ptr, string, size, uint, string, string, ptr], ptr)(
            compiler, source, len(source), 1, SOURCE.as_posix().encode(), b"main", options)
        if not result:
            raise RuntimeError("shaderc returned no result")
        if api("result_get_compilation_status", [ptr], uint)(result):
            msg = api("result_get_error_message", [ptr], string)(result)
            raise RuntimeError(msg.decode(errors="replace"))
        length = api("result_get_length", [ptr], size)(result)
        address = api("result_get_bytes", [ptr], ptr)(result)
        return ct.string_at(address, length)
    finally:
        if result:
            free_result(result)
        if options:
            free_options(options)
        if compiler:
            free_compiler(compiler)


def compile_shader(source: bytes) -> bytes:
    glslc = os.environ.get("GLSLC") or shutil.which("glslc")
    if glslc:
        return subprocess.run(
            [glslc, "-O", "--target-env=vulkan1.1", SOURCE.as_posix(), "-o", "-"],
            cwd=ROOT, check=True, stdout=subprocess.PIPE).stdout
    return compile_library(source)


def make_header(source: bytes, spirv: bytes) -> str:
    if len(spirv) < 20 or len(spirv) % 4:
        raise RuntimeError("Invalid SPIR-V byte count")
    words = struct.unpack(f"<{len(spirv) // 4}I", spirv)
    if words[:2] != (0x07230203, 0x00010300):
        raise RuntimeError("Expected SPIR-V 1.3 (Vulkan 1.1)")
    lines = ["/* Generated from os4/native/prismal_os4.frag via glslc -O --target-env=vulkan1.1",
             f" * Source SHA-256: {hashlib.sha256(source).hexdigest()}",
             f" * SPIR-V SHA-256: {hashlib.sha256(spirv).hexdigest()}", " */",
             "#ifndef LD_PRISMAL_OS4_SPV_H", "#define LD_PRISMAL_OS4_SPV_H", "#include <stdint.h>",
             f"static const uint32_t g_prismal_os4_spv[{len(words)}] = {{"]
    lines.extend("    " + ", ".join(f"0x{word:08x}u" for word in words[i:i + 8]) + ","
                 for i in range(0, len(words), 8))
    return "\n".join([*lines, "};", "#endif", ""])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Recompile and compare the checked-in header")
    args = parser.parse_args()
    source = (ROOT / SOURCE).read_bytes()
    header = make_header(source, compile_shader(source))
    if args.check:
        if HEADER.read_bytes() != header.encode():
            print("Prismal SPIR-V header differs. Regenerate with the approved compiler version.", file=sys.stderr)
            return 1
    else:
        HEADER.write_bytes(header.encode())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
