"""Show who signed a Windows file (.exe, .dll, .vst3, .clap), from a Mac or Linux.

Windows checks the signature itself in the release workflow. This script is the second
look on the Mac mini, after the installer is downloaded: it reads the certificates
inside the file and prints their names. The signer line must say `Bensolutions LLC`.

  python3 packaging/windows/show-signer.py dist/Split-Mix-1.0.0-Windows-x64-Setup.exe

It needs `openssl`, which macOS and Linux have. It does not prove the signature is valid
(Windows does that); it shows that a signature is there and whose name is on it.
The signing certificate from Azure Artifact Signing lasts 3 days. That is normal: the
timestamp keeps the signature good after the certificate ends.
"""
import struct, subprocess, sys

if len(sys.argv) != 2:
    sys.exit(__doc__)

data = open(sys.argv[1], "rb").read()
pe = struct.unpack_from("<I", data, 0x3C)[0]
if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
    sys.exit("Not a Windows program file.")
opt = pe + 24
magic = struct.unpack_from("<H", data, opt)[0]
dirs = opt + (112 if magic == 0x20B else 96)
offset, size = struct.unpack_from("<II", data, dirs + 8 * 4)  # entry 4: the certificate table
if size == 0:
    sys.exit("NOT SIGNED: the file has no certificate table.")
length = struct.unpack_from("<I", data, offset)[0]
pkcs7 = data[offset + 8:offset + length]

out = subprocess.run(["openssl", "pkcs7", "-inform", "DER", "-print_certs", "-noout"],
                     input=pkcs7, capture_output=True, check=True).stdout.decode()
names = [line.split("=", 1)[1].strip() for line in out.splitlines() if line.startswith("subject=")]
for name in dict.fromkeys(names):
    print(name)
if not any("Microsoft" not in n for n in names):
    sys.exit("No signer certificate found beside Microsoft's own.")
