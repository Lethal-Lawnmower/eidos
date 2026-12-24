#!/usr/bin/env python3
"""ios/fetch_prism.py FOLDER -- Prism's libraries for iOS, from its official release, checked by SHA-256.

FOLDER/device and FOLDER/simulator each get libprism.dylib and Prism's licences, for ios/build.py --prism.
"""
import hashlib
import io
import os
import sys
import urllib.request
import zipfile

URL = "https://github.com/ethindp/prism/releases/download/v0.18.4/"
FILES = {
    "device": ("prism-ios-arm64.zip", "e6ef8c56abfe00974d4bd102737d6fecd0e2cfedd198a686a5f53a7fe1f6d50b"),
    "simulator": ("prism-ios-simulator-arm64.zip", "4fb643790dbaea41ee9d35b8befd9db56750d4580a57c34e96af4af3f3b8199d"),
}


def main():
    for name, (file, want) in FILES.items():
        data = urllib.request.urlopen(URL + file).read()
        got = hashlib.sha256(data).hexdigest()
        if got != want:
            raise SystemExit("%s: SHA-256 %s, not %s" % (file, got, want))
        out = os.path.join(sys.argv[1], name)
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                if n == "dynamic/release/lib/libprism.dylib":
                    to = os.path.join(out, "libprism.dylib")
                elif (n.startswith("LICENSES/") or n == "NOTICE") and not n.endswith("/") and ".." not in n:
                    to = os.path.join(out, "licenses", n)
                else:
                    continue
                os.makedirs(os.path.dirname(to), exist_ok=True)
                with open(to, "wb") as f:
                    f.write(z.read(n))
        print("%s: %s" % (name, out))


if __name__ == "__main__":
    main()
