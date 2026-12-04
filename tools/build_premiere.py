"""Build the Windows Premiere effect from Ubuntu WSL."""
import os
import re
from pathlib import Path
import subprocess
import shutil
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
output = root / "build-premiere"
sdk = Path(os.environ.get("FILMAX_AE_SDK", root / "sdk/AfterEffectsSDK")) / "Examples"
premiere_sdk = Path(os.environ.get("FILMAX_PREMIERE_SDK", root / "sdk/PremiereProSDK"))
mingw_bin = os.environ.get("FILMAX_MINGW_BIN")
compiler = Path(mingw_bin) / "g++.exe" if mingw_bin else shutil.which("g++.exe")
if not compiler or not Path(compiler).is_file():
    sys.exit("Set FILMAX_MINGW_BIN to the Windows MinGW-w64 bin directory or add it to PATH.")
mingw = Path(compiler).resolve().parent
compiler = mingw / "g++.exe"
cmd = shutil.which("cmd.exe")
if not cmd:
    sys.exit("Add cmd.exe to your WSL PATH and enable Windows interoperability.")
output.mkdir(exist_ok=True)


def win(path):
    return subprocess.check_output(["wslpath", "-w", str(path)], text=True).strip()


def run(program, *args, **kwargs):
    subprocess.run([str(program), *args], check=True, **kwargs)


headers = ["-I" + win(sdk / directory) for directory in ("Headers", "Headers/SP", "Util", "Resources")]
headers.append("-I" + win(premiere_sdk / "Examples/Headers"))
headers.append("-I" + win(root / "src/film"))
preprocessed = output / "filmax.rr"
with preprocessed.open("wb") as stream:
    run(compiler, "-E", "-P", "-x", "c++", "-DPRWIN_ENV", *headers,
        win(root / "src/premiere/filmax.r"), stdout=stream)
resource = output / "filmax.rc"
run(sdk / "Resources/PiPLtool.exe", win(preprocessed), win(resource))
# GNU windres requires commas between numeric values. Adobe's generator
# also emits a hex byte next to the name, which GNU treats as one escape.
rc = resource.read_text(encoding="ascii")
rc = re.sub(r"(\dL)(\n\s+\d+L,)", r"\1,\2", rc)
rc = re.sub(r"\\x([0-9a-fA-F]{2})(?=[0-9a-fA-F])",
            lambda match: "\\" + format(int(match[1], 16), "03o"), rc)
resource.write_text(rc, encoding="ascii")
windows_temp = subprocess.check_output(
    [cmd, "/d", "/c", "echo", "%TEMP%"],
    cwd=Path(cmd).parent, text=True).strip()
temp_root = subprocess.check_output(["wslpath", "-u", windows_temp], text=True).strip()
with tempfile.TemporaryDirectory(prefix="filmax-", dir=temp_root) as staging:
    stage = Path(staging)
    obj = stage / "filmax-res.o"
    run(mingw / "windres.exe", "-i", win(resource), "-O", "coff", "-o", win(obj))
    plugin = stage / "Filmax.aex"
    run(compiler, "-std=c++17", "-O2", "-pthread", "-shared", "-static", "-DWIN32", "-D_WINDOWS",
        *headers, win(root / "src/premiere/premiere.cpp"), win(root / "src/film/film.cpp"),
        win(root / "src/film/stock_model.cpp"), win(root / "src/film/camera_profile.cpp"),
        win(root / "src/film/print_model.cpp"), win(root / "src/film/defringe.cpp"),
        win(root / "src/film/color_head.cpp"), win(root / "src/film/light_spread.cpp"),
        win(root / "src/film/halation.cpp"), win(root / "src/film/grain.cpp"),
        win(root / "src/film/bloom.cpp"), win(root / "src/film/vignette.cpp"), win(obj),
        "-o", win(plugin))
    if "--smoke-test" in sys.argv:
        test = stage / "check_premiere_halation.exe"
        run(compiler, "-std=c++17", "-O2", "-static", "-DWIN32", "-D_WINDOWS",
            *headers, win(root / "tests/windows/check_premiere_halation.cpp"), "-o", win(test))
        run(test, win(plugin))
    shutil.copyfile(plugin, output / plugin.name)
print(output / "Filmax.aex")
