"""Audit the error-reporting ordinal imports used by C++/WinRT against the linked WindowsApp.lib.

The Fusion audit already checks named imports in dumpbin output. Extend that
audit for Microsoft Store import-library records which specify an ordinal.
"""
from pathlib import Path
import argparse
import os
import re
import shutil
import struct

ERROR_APIS = {6: "SysFreeString", 7: "SysStringLen", 200: "GetErrorInfo", 201: "SetErrorInfo"}


def import_library_ordinals(path):
    data = Path(path).read_bytes()
    if not data.startswith(b"!<arch>\n"):
        raise ValueError("Invalid Microsoft Store import library")
    found = {}
    pos = 8
    while pos < len(data):
        size = int(data[pos + 48:pos + 58])
        member = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if member[:6] != b"\0\0\xff\xff\0\0" or len(member) < 20:
            continue
        machine = struct.unpack_from("<H", member, 6)[0]
        ordinal, flags = struct.unpack_from("<HH", member, 16)
        if machine != 0x8664 or (flags >> 2) & 7:
            continue
        name, module, _ = member[20:].split(b"\0", 2)
        if module.lower() == b"oleaut32.dll" and ordinal in ERROR_APIS:
            name = name.decode("ascii")
            if ordinal in found and found[ordinal] != name:
                raise ValueError("Conflicting COFF ordinal binding")
            found[ordinal] = name
    if found != ERROR_APIS:
        raise ValueError("WindowsApp.lib does not validate the expected C++/WinRT error APIs")
    return found


def pe_ordinal_imports(path):
    data = Path(path).read_bytes()
    def values(fmt, offset): return struct.unpack_from("<" + fmt, data, offset)
    pe, = values("I", 0x3c)
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("Invalid linked PE image")
    machine, count, _, _, _, optional_size, _ = values("HHIIIHH", pe + 4)
    optional = pe + 24
    if machine != 0x8664 or values("H", optional)[0] != 0x20b:
        raise ValueError("Expected an x64 PE32+ Store core")
    sections = []
    for index in range(count):
        section = optional + optional_size + 40 * index
        _, base, size, address = values("IIII", section + 8)
        sections.append((base, base + size, address))
    def offset(rva):
        for start, end, address in sections:
            if start <= rva < end:
                return address + rva - start
        raise ValueError("A PE import points outside section data")
    import_rva, size = values("II", optional + 120)
    pos = offset(import_rva)
    end = pos + size
    found = {}
    while pos + 20 <= end:
        lookup, timestamp, chains, name_rva, first = values("IIIII", pos)
        if not any((lookup,timestamp,chains,name_rva,first)):
            return found
        pos += 20
        start = offset(name_rva)
        module = data[start:data.index(b"\0", start)].decode("ascii").lower()
        cursor = offset(lookup or first)
        while True:
            entry, = values("Q", cursor)
            cursor += 8
            if not entry: break
            if entry & (1 << 63):
                ordinal = entry & 0xffff
                if module != "oleaut32.dll" or ordinal not in ERROR_APIS:
                    raise ValueError(f"Unreviewed linked ordinal import {module} #{ordinal}")
                found[ordinal] = ERROR_APIS[ordinal]
            elif module == "oleaut32.dll":
                raise ValueError("Unexpected named OLEAUT32 import")
    raise ValueError("Unterminated PE import descriptor table")


def resolve_winrt_ordinals(report):
    path = os.environ.get("ZELDA_CORE_AUDIT_PE")
    if not path:
        return report, set()
    found = pe_ordinal_imports(path)
    if not found:
        return report, set()
    sdk = import_library_ordinals(os.environ["ZELDA_CORE_AUDIT_WINDOWSAPP"])
    header = re.compile(r"^    oleaut32[.]dll[ \t]*$", re.MULTILINE | re.IGNORECASE)
    if len(header.findall(report)) != 1:
        raise ValueError("Binary and dumpbin OLEAUT32 import directories disagree")
    verified = [f"               0 {sdk[key]}" for key in sorted(found)]
    report = header.sub(lambda m: m[0] + "\n" + "\n".join(verified), report)
    print("WindowsApp.lib verified linked OLEAUT32 imports:", found)
    return report, {"oleaut32.dll"}


def install(tools):
    target = tools / "uwp_store_build.py"
    text = target.read_text(encoding="utf-8")
    before = '    regression = audit_imports(read("imports.txt"))\n    imports = parse_imports(read("imports.txt"))'
    after = '''    from ap_store_imports import resolve_winrt_ordinals
    report, ordinal_modules = resolve_winrt_ordinals(read("imports.txt"))
    regression = audit_imports(report)
    imports = parse_imports(report)'''
    allow = '        name in {"sdl2.dll", "opengl32.dll", "bcrypt.dll"})}'
    if text.count(before) != 1 or text.count(allow) != 1:
        raise ValueError("Unexpected revision of Fusion Store audit")
    text = text.replace(before,after).replace(allow, '        name in ordinal_modules or\n' + allow)
    target.write_text(text, encoding="utf-8")
    shutil.copyfile(__file__, tools / "ap_store_imports.py")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tools", type=Path)
    install(parser.parse_args().tools)
