# Puts dist/ViceKeys.zip together. The same files always give the same ZIP, so its checksum can be compared.
import hashlib, pathlib, zipfile
root = pathlib.Path(__file__).resolve().parent.parent
dll = (root / 'dist/ViceKeys.dll').read_bytes()
exe = (root / 'dist/ViceKeys.exe').read_bytes()
text = lambda p: p.read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
files = {'Install.bat': text(root / 'package/Install.bat'), 'READ ME.txt': text(root / 'package/INSTALL.txt'), 'files/ViceKeys.dll': dll, 'files/ViceKeys.exe': exe,
         'files/installer.ps1': text(root / 'installer/installer.ps1'),
         'files/SHA256SUMS.txt': ((hashlib.sha256(dll).hexdigest() + ' *ViceKeys.dll\r\n') + (hashlib.sha256(exe).hexdigest() + ' *ViceKeys.exe\r\n')).encode(),
         'files/LICENSE.txt': text(root / 'LICENSE'), 'files/NOTICE.txt': text(root / 'NOTICE.txt')}
with zipfile.ZipFile(root / 'dist/ViceKeys.zip', 'w') as z:
    for name in sorted(files):
        info = zipfile.ZipInfo('ViceKeys/' + name, (2026, 1, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED; info.create_system = 0
        z.writestr(info, files[name])
