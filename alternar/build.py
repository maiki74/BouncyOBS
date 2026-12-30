# SPDX-License-Identifier: GPL-2.0-or-later
"""Build for OBS Studio on Windows x64. Pass the OBS source tree as argv[1]."""
import json, os, subprocess, sys
from pathlib import Path
import pefile, ziglang

sdk = Path(sys.argv[1]).resolve()
os.chdir(Path(__file__).parent)
out = Path('../build/alternar')
out.mkdir(parents=True, exist_ok=True)
(out / 'obsconfig.h').write_text('#pragma once\n')
zig = Path(ziglang.__file__).parent / 'zig.exe'
libs = []
for name in ['obs', 'obs-frontend-api']:
    dll = Path(os.environ['ProgramFiles']) / 'obs-studio/bin/64bit' / (name + '.dll')
    pe = pefile.PE(str(dll), fast_load=True)
    pe.parse_data_directories([0])
    exports = [e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols
               if e.name and e.name.replace(b'_', b'').isalnum()]
    spec = out / (name + '.def')
    spec.write_text('LIBRARY ' + dll.name + '\nEXPORTS\n' + '\n'.join(exports) + '\n')
    libs.append(spec.with_suffix('.lib'))
    subprocess.run([zig, 'dlltool', '-m', 'i386:x86-64', '-d', spec, '-l', libs[-1]], check=True)

(out / 'elastic.h').write_text('static const char effect_source[]=' +
    json.dumps(Path('elastic.effect').read_text(encoding='utf-8')) + ';\n')
subprocess.run([zig, 'cc', '-O2', '-s', '-shared', '-I'+str(out),
    '-I'+str(sdk/'libobs'), '-I'+str(sdk/'frontend/api'), 'alternar.c', *libs,
    '-o', out/'bouncy-elastico.dll'], check=True)
