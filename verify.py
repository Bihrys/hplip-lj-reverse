#!/usr/bin/env python3
"""Differential test: HP official lj-x86_64.so vs our reconstruction."""
import ctypes, os, random, sys

REF = sys.argv[1] if len(sys.argv) > 1 else "/tmp/hp-plugin-extract/lj-x86_64.so"
NEW = sys.argv[2] if len(sys.argv) > 2 else "./lj-x86_64.so"


class Buff(ctypes.Structure):
    _fields_ = [("pszCompressedData", ctypes.POINTER(ctypes.c_ubyte)),
                ("dwTotalSize", ctypes.c_ulong)]


class State(ctypes.Structure):
    _fields_ = [("xd", ctypes.c_ulong), ("yd", ctypes.c_ulong),
                ("l0", ctypes.c_ulong), ("mx", ctypes.c_uint),
                ("my", ctypes.c_uint), ("order", ctypes.c_int),
                ("planes", ctypes.c_int), ("dl", ctypes.c_int),
                ("d", ctypes.c_int), ("options", ctypes.c_int)]


def load(path):
    lib = ctypes.CDLL(path)
    lib.HPJetReadyCompress.argtypes = [ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint32), ctypes.c_void_p,
        ctypes.c_uint32, ctypes.c_uint32]
    lib.HPJetReadyCompress.restype = ctypes.c_int
    lib.hp_encode_bits_to_jbig.argtypes = [ctypes.c_int, ctypes.c_int,
        ctypes.POINTER(ctypes.POINTER(ctypes.c_ubyte)),
        ctypes.POINTER(Buff), ctypes.POINTER(State)]
    lib.hp_encode_bits_to_jbig.restype = ctypes.c_int
    lib.hp_init_lib.argtypes = [ctypes.c_int]
    lib.hp_init_lib.restype = ctypes.c_int
    return lib


def jet(lib, img, w, h, cap=None):
    if cap is None:
        cap = w * h * 8 + 1024
    out = ctypes.create_string_buffer(cap)
    n = ctypes.c_uint32(cap)
    r = lib.HPJetReadyCompress(out, ctypes.byref(n), img, w, h)
    return r, n.value, out.raw


def jbig(lib, data, w, h):
    buf = (ctypes.c_ubyte * max(1, len(data))).from_buffer_copy(data or b"\0")
    ptr = ctypes.cast(buf, ctypes.POINTER(ctypes.c_ubyte))
    p = ctypes.pointer(ptr)
    out = (ctypes.c_ubyte * 400000)()
    ob = Buff(ctypes.cast(out, ctypes.POINTER(ctypes.c_ubyte)), 0)
    st = State()
    r = lib.hp_encode_bits_to_jbig(w, h, p, ctypes.byref(ob), ctypes.byref(st))
    fields = tuple(getattr(st, k) for k, _ in State._fields_)
    return r, ctypes.string_at(out, ob.dwTotalSize), fields


def main():
    A, B = load(REF), load(NEW)
    random.seed(2026)

    # HPJetReadyCompress: small + large widths, run-heavy and random images
    widths = [1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 63, 64, 127, 128,
              255, 256, 257, 262, 263, 264, 300, 400, 512, 600, 1000, 1024]
    for w in widths:
        for h in (1, 2, 3):
            for kind in range(4):
                if kind == 0:
                    img = bytes(w * h * 3)
                elif kind == 1:
                    img = b"\xff" * (w * h * 3)
                elif kind == 2:
                    img = bytes((i // 3) % 256 for i in range(w * h * 3))
                else:
                    img = bytes(random.randrange(256) for _ in range(w * h * 3))
                assert jet(A, img, w, h) == jet(B, img, w, h), (w, h, kind)

    # NULL input path
    for w, h in [(10, 3), (300, 2), (10, 0)]:
        assert jet(A, None, w, h) == jet(B, None, w, h), (w, h, "null")

    # JBIG encoder (hp_encode_bits_to_jbig)
    for _ in range(120):
        w = random.choice([1, 2, 3, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63,
                           64, 65, 100, 127, 128, 129, 255, 256, 257, 512,
                           1000, 2000])
        h = random.choice([1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 32, 33, 64, 100])
        n = ((w + 7) // 8) * h
        mode = random.randrange(4)
        if mode == 0:
            data = bytes(random.randrange(256) for _ in range(n))
        elif mode == 1:
            data = bytes(n)
        elif mode == 2:
            data = b"\xff" * n
        else:
            data = bytes(random.choice([0, 255, 0x55, 0xaa]) for _ in range(n))
        assert jbig(A, data, w, h) == jbig(B, data, w, h), (w, h, mode)

    # hp_init_lib DEVICE_URI gating
    for env in (None, "hp:/x", "ipp://x", ""):
        if env is None:
            os.environ.pop("DEVICE_URI", None)
        else:
            os.environ["DEVICE_URI"] = env
        assert A.hp_init_lib(0) == B.hp_init_lib(0), env

    # write_comp_byte bounds behaviour
    for lib in (A, B):
        lib.write_comp_byte.argtypes = [ctypes.c_uint8, ctypes.c_void_p,
                                        ctypes.c_void_p]
        lib.write_comp_byte.restype = ctypes.c_void_p
        lib.hpOutputBie.argtypes = [ctypes.c_void_p, ctypes.c_size_t,
                                    ctypes.c_void_p]
        lib.hpOutputBie.restype = None
    for off in range(4):
        for pos in range(5):
            bufs = []
            for lib in (A, B):
                b = ctypes.create_string_buffer(4)
                base = ctypes.addressof(b)
                r = lib.write_comp_byte(0x5A, base + pos, base + off)
                bufs.append((r is not None and r != 0, bytes(b)))
            assert bufs[0] == bufs[1], (off, pos)

    # hpOutputBie accumulation
    results = []
    for lib in (A, B):
        data = bytes(range(32))
        b = ctypes.create_string_buffer(64)
        ob = Buff(ctypes.cast(b, ctypes.POINTER(ctypes.c_ubyte)), 5)
        src = ctypes.create_string_buffer(data)
        lib.hpOutputBie(ctypes.addressof(src), 16, ctypes.byref(ob))
        lib.hpOutputBie(ctypes.addressof(src) + 16, 8, ctypes.byref(ob))
        results.append((bytes(b), ob.dwTotalSize))
        assert bytes(b)[:29] == b"\0" * 5 + data[:24], "hpOutputBie"
        assert ob.dwTotalSize == 29, ob.dwTotalSize
    assert results[0] == results[1], "hpOutputBie diff"

    print("OK: all differential tests match")


if __name__ == "__main__":
    main()
