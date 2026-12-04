"""Provjera stvarnog koda firmvera u repou (prolazi trivijalno dok nema izvora)."""
import contract
from conftest import ROOT


def test_firmware_follows_mqtt_contract():
    sources = contract.collect_sources(ROOT)
    legacy = contract.load_legacy(ROOT / "tests" / "py" / "legacy_uniq_ids.txt")
    problems = contract.check_sources(sources, legacy)
    assert not problems, "Povrede MQTT ugovora (docs/mqtt-contract.md):\n" + "\n".join(problems)
