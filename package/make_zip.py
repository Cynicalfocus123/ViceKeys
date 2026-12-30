# Puts dist/ViceKeys.zip together. The same files always give the same ZIP, so its checksum can be compared.
import hashlib, pathlib, zipfile
root = pathlib.Path(__file__).resolve().parent.parent
dll = (root / 'dist/ViceKeys.dll').read_bytes()
text = lambda p: p.read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
files = {'ViceKeys.dll': dll, 'SHA256SUMS.txt': (hashlib.sha256(dll).hexdigest() + ' *ViceKeys.dll\r\n').encode(), 'LICENSE.txt': text(root / 'LICENSE'), 'INSTALL.txt': text(root / 'package/INSTALL.txt')}
files.update({p.name: text(p) for p in (root / 'package').glob('*.bat')})
files.update({'scripts/' + p.name: text(p) for p in (root / 'scripts').glob('*.ps1')})
with zipfile.ZipFile(root / 'dist/ViceKeys.zip', 'w') as z:
    for name in sorted(files):
        info = zipfile.ZipInfo('ViceKeys/' + name, (2026, 1, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED; info.create_system = 0
        z.writestr(info, files[name])
