"""Svaka discovery poruka (topic + payload) mora stati u lwIP MQTT izlazni bafer (256 B), vidi docs/mqtt-contract.md."""
import re

import contract
from conftest import ROOT

LIMIT = 240  # topic + payload; zaglavlje MQTT paketa ostaje u preostalih 16 B
ENTRY_RE = re.compile(r'\{\s*"(homeassistant/[^"]+)"\s*,\s*(\w+)\s*\}')


def _all_sources():
    text = {}
    for files in contract.collect_sources(ROOT).values():
        text.update(files)
    return text


def test_discovery_messages_fit_output_buffer():
    sources = _all_sources()
    payloads = {}
    for body in sources.values():
        for m in contract.DEFINE_RE.finditer(body):
            joined = "".join(contract.string_literals(m.group(2)))
            if joined.lstrip().startswith("{"):
                payloads[m.group(1)] = joined
    too_long = []
    seen = 0
    for path, body in sources.items():
        for topic, macro in ENTRY_RE.findall(body):
            if macro not in payloads:
                continue
            seen += 1
            n = len(topic.encode()) + len(payloads[macro].encode())
            if n > LIMIT:
                too_long.append(f"{path}: {macro} ({topic}) je {n} B, dozvoljeno {LIMIT} B")
    assert seen > 0, "nijedna discovery poruka nije pronadjena (test ne provjerava nista)"
    assert not too_long, "Predugacke discovery poruke:\n" + "\n".join(too_long)
