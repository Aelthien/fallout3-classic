"""Extracts files from a Fallout 3 .bsa archive (format version 104).
usage: python bsa_extract.py <archive.bsa> <output folder> [path prefix, e.g. menus\\]
Used to read the game's own menu XML; the output is reference material and stays out of git.
"""
import os, struct, sys, zlib

def extract(archive, out, prefix=""):
    with open(archive, "rb") as f:
        magic, version, _, flags, folders, files, _, names_len, _ = struct.unpack("<4s8I", f.read(36))
        assert magic == b"BSA\0" and version == 104, "not a Fallout 3 archive"
        folder_recs = [struct.unpack("<QII", f.read(16)) for _ in range(folders)]
        entries = []                       # (folder name, size field, offset)
        for _, count, _ in folder_recs:
            name = f.read(f.read(1)[0])[:-1].decode("cp1252")
            for _ in range(count):
                _, size, offset = struct.unpack("<QII", f.read(16))
                entries.append((name, size, offset))
        names = f.read(names_len).split(b"\0")
        done = 0
        for (folder, size, offset), name in zip(entries, names):
            path = folder + "\\" + name.decode("cp1252")
            if not path.lower().startswith(prefix.lower()):
                continue
            compressed = bool(flags & 4) != bool(size & 0x40000000)
            size &= 0x3FFFFFFF
            f.seek(offset)
            if flags & 0x100:              # the file's own name is stored in front of its data
                skip = f.read(1)[0]
                f.seek(skip, 1)
                size -= skip + 1
            data = f.read(size)
            if compressed:
                data = zlib.decompressobj().decompress(data[4:])   # some entries end without a zlib trailer
            target = os.path.join(out, path.replace("\\", os.sep))
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, "wb") as o:
                o.write(data)
            done += 1
        print(f"{done} file(s) extracted to {out}")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    extract(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else "")
