"""Offline regression checks using both supplied archives. No USB access."""
from pathlib import Path
import struct
import subprocess
import zipfile

def read(platform):
    with zipfile.ZipFile(next(Path('.').glob(f'*Firmware*1.0.5_{platform}.zip'))) as z:
        member, = [p for p in z.namelist() if p.endswith('.bin')]
        return z.read(member)

image = read('MacOS')
assert image == read('Windows')
tag, size, offset = struct.unpack_from('<4sII', image, 0x230)
assert tag == b'BINA' and size % 540 == 0
reports = subprocess.run(['./mg30', 'reports'], input=image,
                         stdout=subprocess.PIPE, check=True).stdout
assert len(reports) == size // 60 * 64
for i in range(size // 60):
    p = i * 64
    q = offset + i * 60
    assert reports[p:p+4] == bytes((1, i % 9, 0, 0))
    assert reports[p+4:p+64] == image[q:q+60]
for bad in (image[:-1], image + b'x', b'X' + image[1:]):
    result = subprocess.run(['./mg30', 'reports'], input=bad, capture_output=True)
    assert result.returncode == 1 and not result.stdout
print(f'Passed: {size // 60} reports and three invalid images')
