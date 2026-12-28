#!/usr/bin/env python3
"""RS-485 protokol (docs/rs485-protokol.md): simulator cvora i probni master za racunar.

Isti okviri kao common/lib/rs485_frame.c. Za rad na stvarnoj sabirnici treba USB-RS485 adapter i pyserial
(`pip install pyserial`); biblioteka (crc16, build, Parser, Node) radi i bez njega, pa je koriste testovi.

  scripts/rs485_sim.py node   --port /dev/ttyUSB0 --addr 2 --motion-every 10   # glumi cvor sa Motion clickom
  scripts/rs485_sim.py master --port /dev/ttyUSB0 --addr 2                     # pita cvor (PIC) svake sekunde
"""
import argparse
import struct
import sys
import time

SOF = 0xA5
DATA_MAX = 32
ADDR_BROADCAST = 0
PROTO_VERSION = 1

CMD_PING, CMD_READ, CMD_SET = 0x01, 0x02, 0x03
CMD_RESP, CMD_ERROR = 0x80, 0xFF
ERR_CMD, ERR_LEN, ERR_PARAM = 1, 2, 3
NODE_MOTION = 0x01
FLAG_MOTION, FLAG_LED, FLAG_ENABLED = 0x01, 0x02, 0x04
OUT_LED, OUT_ENABLE = 0, 1


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def build(addr: int, cmd: int, data: bytes = b"") -> bytes:
    if len(data) > DATA_MAX:
        raise ValueError("previse podataka")
    body = bytes([addr, cmd, len(data)]) + data
    return bytes([SOF]) + body + struct.pack("<H", crc16(body))


class Parser:
    """Sastavlja okvire iz bajtova (isti automat kao rs_parser_push u C-u)."""

    def __init__(self):
        self.errors = 0
        self.reset()

    def reset(self):
        self.buf = None  # None = trazi A5

    def push(self, byte: int):
        """Vraca (addr, cmd, data) kad je okvir ispravan, inace None."""
        if self.buf is None:
            if byte == SOF:
                self.buf = bytearray()
            return None
        self.buf.append(byte)
        if len(self.buf) == 3 and self.buf[2] > DATA_MAX:
            self.errors += 1
            self.reset()
            return None
        if len(self.buf) >= 3 and len(self.buf) == 3 + self.buf[2] + 2:
            body, rx = bytes(self.buf[:-2]), struct.unpack("<H", bytes(self.buf[-2:]))[0]
            self.reset()
            if rx != crc16(body):
                self.errors += 1
                return None
            return body[0], body[1], body[3:]
        return None


def status_encode(node_type, flags, events, uptime_s) -> bytes:
    return struct.pack("<BBHI", node_type, flags, events & 0xFFFF, uptime_s & 0xFFFFFFFF)


def status_decode(data: bytes):
    if len(data) != 8:
        return None
    node_type, flags, events, uptime_s = struct.unpack("<BBHI", data)
    return {"node_type": node_type, "flags": flags, "events": events, "uptime_s": uptime_s}


def events_delta(now: int, before: int) -> int:
    return (now - before) & 0xFFFF


class Node:
    """Logika cvora (isto sto i rs_slave_handle u C-u). handle() vraca (addr, cmd, data) ili None."""

    def __init__(self, addr, node_type=NODE_MOTION, flags=FLAG_ENABLED):
        self.addr, self.node_type, self.flags = addr, node_type, flags
        self.events = 0
        self.uptime_s = 0

    def status(self) -> bytes:
        return status_encode(self.node_type, self.flags, self.events, self.uptime_s)

    def _err(self, code):
        return self.addr, CMD_ERROR, bytes([code])

    def handle(self, addr, cmd, data):
        broadcast = addr == ADDR_BROADCAST
        if not broadcast and addr != self.addr:
            return None
        if cmd & CMD_RESP:
            return None
        if cmd == CMD_PING:
            if broadcast:
                return None
            if data:
                return self._err(ERR_LEN)
            return self.addr, CMD_PING | CMD_RESP, bytes([self.node_type, PROTO_VERSION])
        if cmd == CMD_READ:
            if broadcast:
                return None
            if data:
                return self._err(ERR_LEN)
            return self.addr, CMD_READ | CMD_RESP, self.status()
        if cmd == CMD_SET:
            err = 0
            if len(data) != 2:
                err = ERR_LEN
            elif data[1] > 1:
                err = ERR_PARAM
            elif data[0] in (OUT_LED, OUT_ENABLE):
                flag = FLAG_LED if data[0] == OUT_LED else FLAG_ENABLED
                self.flags = (self.flags | flag) if data[1] else (self.flags & ~flag & 0xFF)
            else:
                err = ERR_PARAM
            if broadcast:
                return None
            return self._err(err) if err else (self.addr, CMD_SET | CMD_RESP, self.status())
        if broadcast:
            return None
        return self._err(ERR_CMD)


def _open(port, baud):
    try:
        import serial  # pylint: disable=import-outside-toplevel
    except ImportError:
        sys.exit("Treba pyserial: pip install pyserial")
    return serial.Serial(port, baud, timeout=0.01)


def run_node(args):
    ser = _open(args.port, args.baud)
    node, parser = Node(args.addr), Parser()
    t0 = time.monotonic()
    next_motion = t0 + args.motion_every if args.motion_every else None
    motion_off = 0.0
    last_byte = t0
    print(f"cvor {args.addr} slusa na {args.port} ({args.baud} 8N1), Ctrl+C za kraj")
    while True:
        now = time.monotonic()
        node.uptime_s = int(now - t0)
        if next_motion and now >= next_motion:
            node.events += 1
            node.flags |= FLAG_MOTION
            motion_off = now + 2.0
            next_motion = now + args.motion_every
            print(f"[{node.uptime_s:5d}s] pokret, brojac={node.events}")
        if motion_off and now >= motion_off:
            node.flags &= ~FLAG_MOTION & 0xFF
            motion_off = 0.0
        chunk = ser.read(64)
        if chunk:
            if now - last_byte > 0.005:
                parser.reset()  # pauza usred okvira: odbaci
            last_byte = now
        for b in chunk:
            frame = parser.push(b)
            if frame:
                resp = node.handle(*frame)
                print(f"  zahtjev adr={frame[0]} cmd={frame[1]:02X} -> {'odgovor' if resp else 'bez odgovora'}")
                if resp:
                    time.sleep(0.002)  # master mora stici prebaciti u prijem
                    ser.write(build(*resp))


def run_master(args):
    ser = _open(args.port, args.baud)
    parser, last_events, timeouts = Parser(), None, 0
    print(f"master pita cvor {args.addr} na {args.port} svake {args.interval} s, Ctrl+C za kraj")
    while True:
        ser.reset_input_buffer()
        ser.write(build(args.addr, CMD_READ))
        deadline, frame = time.monotonic() + 0.05, None
        parser.reset()
        while time.monotonic() < deadline and frame is None:
            for b in ser.read(64):
                frame = frame or parser.push(b)
        if frame and frame[0] == args.addr and frame[1] == CMD_READ | CMD_RESP:
            s = status_decode(frame[2])
            new = events_delta(s["events"], last_events) if last_events is not None else 0
            last_events = s["events"]
            timeouts = 0
            print(f"adr={args.addr} flags={s['flags']:02X} pokreta od zadnjeg={new} uptime={s['uptime_s']}s greske CRC={parser.errors}")
        else:
            timeouts += 1
            print(f"adr={args.addr} nema odgovora ({timeouts})")
        time.sleep(args.interval)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="mode", required=True)
    for name in ("node", "master"):
        p = sub.add_parser(name)
        p.add_argument("--port", required=True)
        p.add_argument("--baud", type=int, default=115200)
        p.add_argument("--addr", type=int, required=True)
        if name == "node":
            p.add_argument("--motion-every", type=float, default=0, help="svakih N s simuliraj pokret")
        else:
            p.add_argument("--interval", type=float, default=1.0)
    args = ap.parse_args()
    try:
        (run_node if args.mode == "node" else run_master)(args)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
