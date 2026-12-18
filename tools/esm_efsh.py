"""Lists the effect shaders (EFSH records) of a Fallout 3 master file: editor id, form id, flags,
fill colour and edge colour. Used to pick a record to base the mod's outline shaders on.
usage: python esm_efsh.py "<game>/Data/Fallout3.esm" [editor id to dump as hex]
"""
import struct, sys, zlib

def records(path, want_group=b"EFSH"):
    with open(path, "rb") as f:
        while True:
            head = f.read(24)
            if len(head) < 24:
                return
            kind, size = head[:4], struct.unpack("<I", head[4:8])[0]
            if kind == b"GRUP":
                if head[8:12] == want_group:
                    end = f.tell() - 24 + size
                    while f.tell() < end:
                        rec = f.read(24)
                        rsize, flags, form = struct.unpack("<III", rec[4:16])
                        data = f.read(rsize)
                        if flags & 0x00040000:      # compressed
                            data = zlib.decompress(data[4:])
                        yield form, rec, data
                    return
                f.seek(size - 24, 1)
            else:
                f.seek(size, 1)                     # the TES4 header record

def subrecords(data):
    at = 0
    while at < len(data):
        kind, size = data[at:at + 4], struct.unpack("<H", data[at + 4:at + 6])[0]
        yield kind, data[at + 6:at + 6 + size]
        at += 6 + size

if __name__ == "__main__":
    want = sys.argv[2] if len(sys.argv) > 2 else None
    for form, rec, data in records(sys.argv[1]):
        subs = dict(subrecords(data))
        edid = subs.get(b"EDID", b"").rstrip(b"\0").decode()
        d = subs.get(b"DATA", b"")
        if want:
            if edid == want:
                print(len(d), d.hex(" "))
                print([(k.decode(), len(v)) for k, v in subrecords(data)])
            continue
        print(f"{form:08X} {edid:34s} data {len(d):3d} flags {d[0]:02X} fill {d[16:20].hex()} edge {d[56:60].hex()} "
              f"falloff {struct.unpack('<f', d[52:56])[0]:.2f}")
