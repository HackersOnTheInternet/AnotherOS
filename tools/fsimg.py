#!/usr/bin/env python3
import os
import posixpath
import struct
import sys
ROOT = 16
DATA = 4096
T_FILE, T_DIR = 1, 2
LAYOUTS = {1024: (0x3253464C41, 64),
           256:  (0x3153464C41, 16)}
NAME_CAP = 1024
FIELDS = 1032
NODE = 1064
MAGIC = LAYOUTS[1024][0]
MAX_DEPTH = 64
def set_layout(cap):
    global NAME_CAP, FIELDS, NODE, MAGIC, MAX_DEPTH
    NAME_CAP = cap
    FIELDS = (4 + cap + 7) & ~7
    NODE = FIELDS + 32
    MAGIC, MAX_DEPTH = LAYOUTS[cap]
class FsError(Exception):
    pass
class Node:
    def __init__(self, at, type=0, name="", start=0, end=0, a=0, b=0):
        self.at, self.type, self.name = at, type, name
        self.start, self.end, self.a, self.b = start, end, a, b
    @classmethod
    def unpack(cls, at, raw):
        type_, = struct.unpack_from("<I", raw, 0)
        name = raw[4:4 + NAME_CAP].split(b"\0", 1)[0].decode("utf-8", "replace")
        start, end, a, b = struct.unpack_from("<QQQQ", raw, FIELDS)
        return cls(at, type_, name, start, end, a, b)
    def pack(self):
        raw = bytearray(NODE)
        struct.pack_into("<I", raw, 0, self.type)
        raw[4:4 + len(self.name.encode())] = self.name.encode()
        struct.pack_into("<QQQQ", raw, FIELDS, self.start, self.end, self.a, self.b)
        return bytes(raw)
    @property
    def is_dir(self):
        return self.type == T_DIR
    @property
    def size(self):
        return self.a
class Image:
    def __init__(self, path):
        self.f = open(path, "r+b")
    def read(self, at, n):
        self.f.seek(at)
        data = self.f.read(n)
        if len(data) != n:
            raise FsError("read past the end of the image")
        return data
    def write(self, at, data):
        if at + len(data) > self.total:
            raise FsError("write past the end of the disk")
        self.f.seek(at)
        self.f.write(data)
    def load_node(self, at):
        return Node.unpack(at, self.read(at, NODE))
    def save_node(self, n):
        self.write(n.at, n.pack())
    def mount(self):
        head = self.read(0, 64)
        magic, total = struct.unpack_from("<QQ", head)
        for cap, (m, _) in LAYOUTS.items():
            if magic == m:
                set_layout(cap)
                self.total = total
                return
        known = ", ".join(f"0x{m:X}" for m, _ in LAYOUTS.values())
        what = "the start of the image is: " + head[:16].hex(" ")
        if not any(head):
            what = "the start of the image is all zeros: it was never formatted, or this is not the file QEMU uses"
        elif b"FAT" in head or b"MSDOS" in head:
            what = "this looks like a FAT disk, not this filesystem"
        raise FsError(f"not a formatted image: found magic 0x{magic:X}, expected one of {known}\n"
                      f"       {what}")
    def format(self, total, cap=1024):
        set_layout(cap)
        self.total = total
        root = Node(ROOT, T_DIR)
        self.f.seek(0)
        self.f.write(struct.pack("<QQ", MAGIC, total) + root.pack())
        self.f.flush()
    def entries(self, d):
        if d.b == 0:
            return []
        raw = self.read(d.start, d.b * NODE)
        return [Node.unpack(d.start + i * NODE, raw[i * NODE:(i + 1) * NODE])
                for i in range(d.b)]
    def find(self, d, name):
        for e in self.entries(d):
            if e.name == name:
                return e
        return None
    @staticmethod
    def parts(path):
        out = []
        for p in posixpath.normpath("/" + path).split("/"):
            if p:
                out.append(p)
        return out
    def lookup(self, path):
        n = self.load_node(ROOT)
        for p in self.parts(path):
            if not n.is_dir:
                raise FsError(f"not a directory: {path}")
            n = self.find(n, p)
            if n is None:
                raise FsError(f"no such file or directory: {path}")
        return n
    def split(self, path):
        parts = self.parts(path)
        if not parts:
            raise FsError("that path is the root")
        parent = self.lookup("/" + "/".join(parts[:-1]))
        if not parent.is_dir:
            raise FsError(f"not a directory: {'/'.join(parts[:-1])}")
        return parent, parts[-1]
    def extents(self):
        out, stack = [], [self.load_node(ROOT)]
        while stack:
            d = stack.pop()
            out.append((d.start, d.end))
            for e in self.entries(d):
                if e.is_dir:
                    stack.append(e)
                else:
                    out.append((e.start, e.end))
        return sorted(x for x in out if x[1] > x[0])
    def alloc(self, length):
        want, ext = DATA, self.extents()
        moved = True
        while moved:
            moved = False
            for s, e in ext:
                if s < want + length and want < e:
                    want, moved = e, True
        if want + length > self.total:
            return None
        return want
    def reserve(self, n, used, need):
        cap = n.end - n.start
        if need <= cap:
            return
        if need > self.total:
            raise FsError("disk full")
        length = max(cap * 2, need)
        length = (length + 4095) & ~4095
        to = self.alloc(length)
        if to is None:
            length = (need + 511) & ~511
            to = self.alloc(length)
            if to is None:
                raise FsError("disk full")
        pos = 0
        while pos < used:
            chunk = min(1 << 20, used - pos)
            self.write(to + pos, self.read(n.start + pos, chunk))
            pos += chunk
        n.start, n.end = to, to + length
    def add(self, path, type_, size_hint=0):
        parent, name = self.split(path)
        if not name or len(name.encode()) >= NAME_CAP:
            raise FsError("name is too long")
        if self.find(parent, name):
            raise FsError(f"already exists: {path}")
        if type_ == T_DIR and len(self.parts(path)) > MAX_DEPTH:
            raise FsError("directories are nested too deeply")
        used = parent.a
        self.reserve(parent, used, used + NODE)
        node = Node(parent.start + used, type_, name)
        self.save_node(node)
        parent.a += NODE
        parent.b += 1
        self.save_node(parent)
        return node
    def mkdir(self, path):
        return self.add(path, T_DIR)
    def create(self, path):
        return self.add(path, T_FILE)
    def write_file(self, path, off, data):
        n = self.lookup(path)
        if n.is_dir:
            raise FsError(f"is a directory: {path}")
        stop = off + len(data)
        self.reserve(n, n.a, stop)
        if off > n.a:
            self.write(n.start + n.a, bytes(off - n.a))
        self.write(n.start + off, data)
        n.a = max(n.a, stop)
        self.save_node(n)
    def read_file(self, path, off=0, count=None):
        n = self.lookup(path)
        if n.is_dir:
            raise FsError(f"is a directory: {path}")
        if off >= n.a:
            return b""
        count = n.a - off if count is None else min(count, n.a - off)
        return self.read(n.start + off, count)
    def remove(self, path):
        parent, name = self.split(path)
        n = self.find(parent, name)
        if n is None:
            raise FsError(f"no such file or directory: {path}")
        if n.is_dir and n.b:
            raise FsError(f"directory not empty: {path}")
        last = self.load_node(parent.start + (parent.b - 1) * NODE)
        last.at = n.at
        self.save_node(last)
        parent.a -= NODE
        parent.b -= 1
        self.save_node(parent)
    def remove_tree(self, path):
        n = self.lookup(path)
        if n.is_dir:
            for e in self.entries(n):
                self.remove_tree(posixpath.join("/" + "/".join(self.parts(path)), e.name))
        self.remove(path)
    def put(self, local, path):
        if os.path.isdir(local):
            try:
                self.mkdir(path)
            except FsError:
                if not self.lookup(path).is_dir:
                    raise
            for name in sorted(os.listdir(local)):
                self.put(os.path.join(local, name), posixpath.join(path, name))
            return
        size = os.path.getsize(local)
        try:
            n = self.lookup(path)
            if n.is_dir:
                raise FsError(f"is a directory: {path}")
            n.start = n.end = n.a = 0
            self.save_node(n)
        except FsError as e:
            if "no such file" not in str(e):
                raise
            self.create(path)
        n = self.lookup(path)
        self.reserve(n, 0, size)
        self.save_node(n)
        with open(local, "rb") as src:
            pos = 0
            while True:
                chunk = src.read(1 << 20)
                if not chunk:
                    break
                self.write(n.start + pos, chunk)
                pos += len(chunk)
        n.a = size
        self.save_node(n)
    def get(self, path, local):
        n = self.lookup(path)
        if n.is_dir:
            os.makedirs(local, exist_ok=True)
            for e in self.entries(n):
                self.get(posixpath.join("/" + "/".join(self.parts(path)), e.name),
                         os.path.join(local, e.name))
            return
        with open(local, "wb") as out:
            pos = 0
            while pos < n.a:
                chunk = min(1 << 20, n.a - pos)
                out.write(self.read(n.start + pos, chunk))
                pos += chunk
    def check(self):
        problems, seen = [], []
        stack = [(self.load_node(ROOT), "/")]
        while stack:
            d, where = stack.pop()
            if d.a != d.b * NODE:
                problems.append(f"{where}: table size does not match entry count")
            if d.b * NODE > d.end - d.start:
                problems.append(f"{where}: entries do not fit in the table")
            if d.end > d.start:
                seen.append((d.start, d.end, where))
            for e in self.entries(d):
                full = posixpath.join(where, e.name)
                if e.is_dir:
                    stack.append((e, full))
                elif e.type != T_FILE:
                    problems.append(f"{full}: unknown entry type {e.type}")
                else:
                    if e.a > e.end - e.start:
                        problems.append(f"{full}: file is bigger than its space")
                    if e.end > e.start:
                        seen.append((e.start, e.end, full))
        seen.sort()
        for (s1, e1, n1), (s2, e2, n2) in zip(seen, seen[1:]):
            if s2 < e1:
                problems.append(f"{n1} and {n2} overlap")
        for s, e, n in seen:
            if s < DATA or e > self.total:
                problems.append(f"{n}: outside the usable disk area")
        return problems
def human(n):
    for unit in ("B", "KiB", "MiB", "GiB", "TiB"):
        if n < 1024 or unit == "TiB":
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1024
def parse_size(s):
    s = s.strip().upper()
    mult = {"K": 1 << 10, "M": 1 << 20, "G": 1 << 30, "T": 1 << 40}
    return int(float(s[:-1]) * mult[s[-1]]) if s[-1] in mult else int(s)
def tree(img, path, prefix=""):
    items = sorted(img.entries(img.lookup(path)), key=lambda e: e.name)
    for i, e in enumerate(items):
        last = i == len(items) - 1
        label = e.name + ("/" if e.is_dir else f"  ({human(e.a)})")
        print(prefix + ("└── " if last else "├── ") + label)
        if e.is_dir:
            tree(img, posixpath.join(path, e.name), prefix + ("    " if last else "│   "))
def extract(img, folder):
    if os.path.isdir(folder) and os.listdir(folder):
        raise FsError(f"{folder} is not empty (use a new or empty folder)")
    img.get("/", folder)
def encode(image, img, folder, yes):
    if not os.path.isdir(folder):
        raise FsError(f"no such folder: {folder}")
    if not yes:
        reply = input(f"This REPLACES everything on {image} with the contents of {folder}. "
                      "Type yes to continue: ")
        if reply.strip().lower() != "yes":
            print("cancelled")
            return 1
    new = image + ".new"
    total = img.total
    img.f.close()
    try:
        with open(new, "wb") as f:
            f.truncate(total)
        out = Image(new)
        out.format(total, NAME_CAP)
        for name in sorted(os.listdir(folder)):
            out.put(os.path.join(folder, name), "/" + name)
        problems = out.check()
        out.f.close()
        if problems:
            raise FsError("internal check failed: " + "; ".join(problems))
        os.replace(new, image)
    except BaseException:
        if os.path.exists(new):
            os.remove(new)
        raise
    print(f"{folder} -> {image}")
    return 0
def main(argv):
    if len(argv) < 3 or argv[2] in ("-h", "--help", "help"):
        print(__doc__)
        return 0
    image, cmd, args = argv[1], argv[2], argv[3:]
    if cmd == "format":
        cap = 1024
        if "--names" in args:
            i = args.index("--names")
            cap = int(args[i + 1])
            if cap not in LAYOUTS:
                raise FsError("--names must be 256 or 1024")
            del args[i:i + 2]
        if args:
            size = parse_size(args[0])
            with open(image, "ab"):
                pass
            os.truncate(image, size)
        elif os.path.exists(image):
            size = os.path.getsize(image)
        else:
            raise FsError("give a size to create a new image, e.g. 64M")
        if "-y" in args:
            reply = "yes"
        else:
            reply = input(f"This ERASES {image} ({human(size)}). Type yes to continue: ")
        if reply.strip().lower() != "yes":
            print("cancelled")
            return 1
        img = Image(image)
        img.format(size, cap)
        print(f"formatted {image} ({human(size)})")
        return 0
    img = Image(image)
    img.mount()
    if cmd == "ls":
        n = img.lookup(args[0] if args else "/")
        if not n.is_dir:
            print(n.name, human(n.a))
        for e in sorted(img.entries(n), key=lambda e: e.name) if n.is_dir else []:
            print(f"{'d' if e.is_dir else '-'} {'' if e.is_dir else human(e.a):>10}  {e.name}")
    elif cmd == "tree":
        path = args[0] if args else "/"
        print(path)
        tree(img, path)
    elif cmd == "cat":
        sys.stdout.buffer.write(img.read_file(args[0]))
    elif cmd == "get":
        remote = args[0]
        local = args[1] if len(args) > 1 else (posixpath.basename(remote.rstrip("/")) or "root")
        img.get(remote, local)
        print(f"{remote} -> {local}")
    elif cmd == "put":
        local = args[0]
        remote = args[1] if len(args) > 1 else "/" + os.path.basename(local.rstrip("/\\"))
        img.put(local, remote)
        print(f"{local} -> {remote}")
    elif cmd == "mkdir":
        img.mkdir(args[0])
    elif cmd == "rm":
        recursive = "-r" in args
        paths = [a for a in args if a != "-r"]
        (img.remove_tree if recursive else img.remove)(paths[0])
    elif cmd == "extract":
        extract(img, args[0])
        print(f"{image} -> {args[0]}")
    elif cmd == "encode":
        return encode(image, img, [a for a in args if a != "-y"][0], "-y" in args)
    elif cmd == "info":
        print(f"layout    : names up to {NAME_CAP - 1} characters, nesting up to {MAX_DEPTH}")
        used = sum(e - s for s, e in img.extents())
        print(f"disk size : {human(img.total)}")
        print(f"reserved  : {human(used)}")
        print(f"free (max): {human(img.total - DATA - used)}")
    elif cmd == "check":
        problems = img.check()
        print("\n".join(problems) if problems else "no problems found")
        return 1 if problems else 0
    else:
        print(f"unknown command: {cmd}\n")
        print(__doc__)
        return 1
    img.f.flush()
    return 0
if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except FsError as e:
        print("error:", e, file=sys.stderr)
        sys.exit(1)
    except IndexError:
        print("error: missing argument (run without arguments for help)", file=sys.stderr)
        sys.exit(1)