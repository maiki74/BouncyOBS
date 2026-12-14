# SPDX-License-Identifier: GPL-2.0-or-later
import json, subprocess, sys, os
import pefile, ziglang
from pathlib import Path
os.chdir(Path(__file__).parent)
sdk = Path(sys.argv[1]).resolve() / "libobs"
dll = Path(os.environ["ProgramFiles"]) / "obs-studio/bin/64bit/obs.dll"
zig = Path(ziglang.__file__).parent / "zig.exe"
out = Path("build")
out.mkdir(exist_ok=True)
(out/"obsconfig.h").write_text("#pragma once\n")
pe = pefile.PE(str(dll),fast_load=True)
pe.parse_data_directories([0])
symbols = [e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name and e.name.replace(b"_",b"").isalnum()]
(out/"obs.def").write_text("LIBRARY obs.dll\nEXPORTS\n"+"\n".join(symbols)+"\n")
def run(*cmd):
    subprocess.run([zig,*cmd],check=True)
run("dlltool","-m","i386:x86-64","-d","build/obs.def","-l","build/obs.lib")
(out/"effect.h").write_text("static const char effect_source[]="+json.dumps(Path("avatar.effect").read_text())+";\n")
run("cc","-O2","-s","-shared","-Ibuild","-I"+str(sdk),"avatar.c","build/obs.lib","-o","build/bouncy-obs.dll")
if Path("setup.c").exists():
    (out/"binary.h").write_text("static const unsigned char plugin[]={"+",".join(map(str,(out/"bouncy-obs.dll").read_bytes()))+"};\n")
    run("cc","-Os","-s","-Ibuild","-Wl,--subsystem,windows","-municode","setup.c","-lshell32","-luser32","-o","build/BouncyOBS-Setup.exe")

