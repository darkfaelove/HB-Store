#!/usr/bin/env python3
"""Check real ARM ELFs and statically linked transport; not a runtime test."""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys


def main(build):
    nm = str(Path(os.environ["VITASDK"]) / "bin/arm-vita-eabi-nm")
    for name in ("hbstore", "hbstore_shell"):
        path = Path(build) / name
        with path.open("rb") as f:
            header = f.read(52)
        assert header[:7] == b"\x7fELF\x01\x01\x01", f"{name}: not ELF32 LE"
        assert struct.unpack_from("<H", header, 18)[0] == 40, "not ARM"
        symbols = subprocess.check_output([nm, str(path)], text=True)
        names = set()
        for line in symbols.splitlines():
            fields = line.split()
            assert not (len(fields) == 2 and fields[0] == "U"), line
            if len(fields) == 3:
                names.add(fields[2])
        forbidden = [s for s in names if re.match(r"^sce(Http|Ssl|Paf)", s) or s.startswith("_ZN3paf")]
        assert not forbidden, f"{name}: unexpected shared TLS/PAF: {forbidden}"
        assert "mbedtls_ssl_handshake" in names and "curl_easy_perform" in names
        if name == "hbstore_shell":
            assert {"module_start", "module_stop", "__wrap__exit",
                    "__wrap_sceKernelExitProcess"}.issubset(names)
            assert "sceKernelExitProcess" not in names, "helper can exit Shell"
        print(f"{name}: ARM ELF, no unresolved symbols, static Mbed TLS, no Sony HTTP/SSL/PAF.")
    print("Import checks passed. This does not establish safe execution in SceShell.")


if __name__ == "__main__":
    main(sys.argv[1])
