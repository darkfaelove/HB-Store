#!/usr/bin/env python3
"""Structural packaging checks only: does not simulate a Vita installation."""
from pathlib import Path
import struct
import sys
import zipfile
import xml.etree.ElementTree as ET


def main(path):
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None, "VPK CRC failure"
        for name in z.namelist():
            assert not name.startswith("/") and ".." not in Path(name).parts
        for name in ("eboot.bin", "module/hbstore_shell.suprx"):
            assert z.read(name)[:4] == b"SCE\0", f"{name}: not a SELF"
            assert len(z.read(name)) > 128 * 1024
        data = z.read("sce_sys/param.sfo")
        magic, version, keys, values, count = struct.unpack_from("<5I", data)
        assert magic == 0x46535000 and version == 0x101
        params = {}
        for i in range(count):
            key, fmt, length, capacity, offset = struct.unpack_from("<HHIII", data, 20 + i * 16)
            assert length <= capacity and values + offset + length <= len(data)
            end = data.index(b"\0", keys + key)
            name = data[keys + key:end].decode("utf-8")
            raw = data[values + offset:values + offset + length]
            params[name] = raw.rstrip(b"\0").decode("utf-8") if fmt == 0x204 else raw
        assert params["TITLE_ID"] == "HBST00001"
        assert params["TITLE"] == "HB Store (Homebrew Store)"
        assert params["APP_VER"] == "00.20"
        assert z.read("sce_sys/icon0.png").startswith(b"\x89PNG\r\n\x1a\n")
        area = ET.fromstring(z.read("sce_sys/livearea/contents/template.xml"))
        for node in area.findall(".//image") + area.findall(".//startup-image"):
            assert f"sce_sys/livearea/contents/{node.text.strip()}" in z.namelist()
        assert b"GNU GENERAL PUBLIC LICENSE" in z.read("LICENSE")
        assert len([n for n in z.namelist() if n.startswith("licenses/")]) >= 15
    print("VPK passed: CRCs, both SELF headers, title/version, assets and license notices.")
    print("This does not verify launch, installation, Shell injection or Vita TLS.")


if __name__ == "__main__":
    main(sys.argv[1])
