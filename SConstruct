"""Build the Cardputer Zero executable for AppBuilder."""
import os
from pathlib import Path
import shutil
import subprocess

from SCons.Script import GetOption

build = Path("build/appbuilder")
configure = [
    "cmake", "-S", ".", "-B", str(build),
    "-DUSE_DESKTOP=OFF", "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cp0-aarch64-linux-gnu.cmake",
]
if os.environ.get("CM0_SDK_ROOT"):
    configure.append("-DCM0_SDK_ROOT=" + os.environ["CM0_SDK_ROOT"])
subprocess.run(configure, check=True)
subprocess.run(["cmake", "--build", str(build), "--parallel", str(GetOption("num_jobs"))], check=True)
dist = Path("dist")
dist.mkdir(exist_ok=True)
shutil.copy2(build / "hamexamuszero", dist)
subprocess.run(["aarch64-linux-gnu-strip", str(dist / "hamexamuszero")], check=True)
shutil.copy2("packaging/hamexamuszero.png", dist)
