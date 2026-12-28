"""Python simulator RS-485 protokola mora davati iste bajtove kao C biblioteka (common/lib/rs485_frame.c)."""
import ctypes
import importlib.util
import random
import shutil
import subprocess

import pytest

from conftest import ROOT

spec = importlib.util.spec_from_file_location("rs485_sim", ROOT / "scripts" / "rs485_sim.py")
sim = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sim)


def feed(parser, data):
    frames = []
    for b in data:
        f = parser.push(b)
        if f:
            frames.append(f)
    return frames


def test_golden_vectors():
    # isti vektori kao u tests/c/test_rs485_frame.c
    assert sim.crc16(b"123456789") == 0x4B37
    assert sim.crc16(bytes([2, 2, 0])) == 0x60D1
    assert sim.build(2, sim.CMD_READ) == bytes([0xA5, 0x02, 0x02, 0x00, 0xD1, 0x60])
    assert sim.status_encode(1, 5, 0x1234, 0x01020304) == bytes([1, 5, 0x34, 0x12, 4, 3, 2, 1])


def test_parser_roundtrip_noise_and_errors():
    p = sim.Parser()
    for n in range(sim.DATA_MAX + 1):
        data = bytes((0xA5 + i * 7) & 0xFF for i in range(n))
        assert feed(p, sim.build(0x33, 0x42, data)) == [(0x33, 0x42, data)]
    frame = sim.build(7, sim.CMD_READ)
    assert feed(p, b"\x00\xff\x13" + frame + frame) == [(7, 2, b""), (7, 2, b"")]
    bad = bytearray(frame)
    bad[-1] ^= 1
    assert feed(p, bytes(bad)) == []
    assert p.errors == 1
    assert feed(p, bytes([sim.SOF, 1, 2, sim.DATA_MAX + 1]) + frame) == [(7, 2, b"")]
    assert p.errors == 2


def test_node_behaviour():
    n = sim.Node(3)
    n.events, n.uptime_s = 7, 100
    assert n.handle(3, sim.CMD_PING, b"") == (3, 0x81, bytes([sim.NODE_MOTION, sim.PROTO_VERSION]))
    addr, cmd, data = n.handle(3, sim.CMD_READ, b"")
    assert (addr, cmd) == (3, 0x82)
    assert sim.status_decode(data)["events"] == 7
    assert n.handle(3, sim.CMD_READ, b"\x01") == (3, sim.CMD_ERROR, bytes([sim.ERR_LEN]))
    assert n.handle(3, sim.CMD_SET, bytes([sim.OUT_LED, 1]))[1] == 0x83
    assert n.flags & sim.FLAG_LED
    n.handle(3, sim.CMD_SET, bytes([sim.OUT_LED, 0]))
    assert not n.flags & sim.FLAG_LED
    assert n.handle(3, sim.CMD_SET, bytes([9, 1])) == (3, sim.CMD_ERROR, bytes([sim.ERR_PARAM]))
    assert n.handle(3, sim.CMD_SET, bytes([sim.OUT_LED, 2])) == (3, sim.CMD_ERROR, bytes([sim.ERR_PARAM]))
    assert n.handle(4, sim.CMD_READ, b"") is None  # drugi cvor
    assert n.handle(3, sim.CMD_READ | sim.CMD_RESP, b"") is None  # odgovor drugog cvora
    assert n.handle(sim.ADDR_BROADCAST, sim.CMD_SET, bytes([sim.OUT_LED, 1])) is None
    assert n.flags & sim.FLAG_LED  # broadcast se izvrsava, ali bez odgovora
    assert n.handle(3, 0x55, b"") == (3, sim.CMD_ERROR, bytes([sim.ERR_CMD]))
    assert sim.events_delta(1, 65534) == 3


@pytest.fixture(scope="module")
def clib(tmp_path_factory):
    if not shutil.which("gcc"):
        pytest.skip("nema gcc")
    out = tmp_path_factory.mktemp("rs") / "librs.so"
    src = ROOT / "common" / "lib" / "rs485_frame.c"
    subprocess.run(["gcc", "-shared", "-fPIC", "-O1", "-I", str(src.parent), str(src), "-o", str(out)], check=True)
    lib = ctypes.CDLL(str(out))
    lib.rs_crc16.restype = ctypes.c_uint16
    lib.rs_crc16.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
    lib.rs_build.restype = ctypes.c_size_t
    lib.rs_build.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_uint8, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_uint8]
    return lib


def test_c_and_python_agree(clib):
    rnd = random.Random(485)
    for _ in range(300):
        n = rnd.randint(0, sim.DATA_MAX)
        data = bytes(rnd.getrandbits(8) for _ in range(n))
        addr, cmd = rnd.getrandbits(8), rnd.getrandbits(8)
        assert clib.rs_crc16(data, len(data)) == sim.crc16(data)
        buf = ctypes.create_string_buffer(64)
        total = clib.rs_build(buf, 64, addr, cmd, data, n)
        assert buf.raw[:total] == sim.build(addr, cmd, data)
