# Builds dist/ViceKeys.dll from dll/ with the Rust compiler. RUST is the toolchain's folder (Rust 1.98.1, x86_64-pc-windows-msvc).
import os, pathlib, re, subprocess, sys
root = pathlib.Path(__file__).resolve().parent; dll = root / 'dll'; out = root / 'build' / 'rust'; out.mkdir(parents=True, exist_ok=True); (root / 'dist').mkdir(exist_ok=True)
rust = pathlib.Path(os.environ.get('RUST', 'D:/dev/rust-1.98.1/toolchain')); target = 'x86_64-pc-windows-msvc'
version = re.search(r"VERSION = '([^']+)'", (root / 'package/version.py').read_text()).group(1)
# the usual keys: one file for the window and the DLL
layout = (root / 'src/default_layout.inc').read_text(encoding='utf-8'); (dll / 'config').mkdir(exist_ok=True)
(dll / 'config/vicekeys.ini').write_text(layout[layout.index('(') + 1:layout.rindex(')INI"')], encoding='utf-8', newline='\n')
base = [rust / 'bin/rustc.exe', '--edition', '2021', '--target', target, '-C', 'opt-level=2', '-C', 'panic=abort', '-C', 'codegen-units=1',
        '-C', f'linker={rust / "lib/rustlib" / target / "bin/rust-lld.exe"}', '-C', 'linker-flavor=lld-link', '-L', out, '--out-dir', out, f'--remap-path-prefix={root}=.']
env = dict(os.environ, CARGO_PKG_VERSION=version)
def rustc(name, kind, src, *more):
    r = subprocess.run([str(a) for a in [*base, '--crate-name', name, '--crate-type', kind, *more, src]], env=env)
    if r.returncode: sys.exit(r.returncode)
lib = lambda n: ['--extern', f'{n}={out / f"lib{n}.rlib"}']
rustc('vicekeys_host', 'rlib', dll / 'host/src/lib.rs')
rustc('vicekeys_controls', 'rlib', dll / 'controls/src/lib.rs', *lib('vicekeys_host'))
link = [x for a in ('/NODEFAULTLIB', '/DYNAMICBASE', '/ENTRY:vicekeys_dll_main', '/Brepro') for x in ('-C', 'link-arg=' + a)]
rustc('vicekeys', 'cdylib', dll / 'runtime/src/lib.rs', *lib('vicekeys_host'), *lib('vicekeys_controls'), '-C', 'strip=symbols', *link)
(root / 'dist/ViceKeys.dll').write_bytes((out / 'vicekeys.dll').read_bytes()); print('dist/ViceKeys.dll', version)
