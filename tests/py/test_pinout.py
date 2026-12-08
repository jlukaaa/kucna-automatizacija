"""docs/pinout.md ne smije imati duplirane pinove i mora pokrivati sve pinove iz CubeMX (.ioc) fajlova."""
import re

from conftest import ROOT

PIN_ROW_RE = re.compile(r"^\|\s*`(P[A-K]\d{1,2})`\s*\|", re.M)
IOC_PIN_RE = re.compile(r"^Mcu\.Pin\d+=(P[A-K]\d{1,2})(?:-\S*)?\s*$", re.M)


def doc_pins():
    text = (ROOT / "docs" / "pinout.md").read_text(encoding="utf-8")
    return PIN_ROW_RE.findall(text)


def test_pinout_has_no_duplicate_pins():
    pins = doc_pins()
    assert pins, "docs/pinout.md nema nijedan red sa pinom"
    dupes = sorted({p for p in pins if pins.count(p) > 1})
    assert not dupes, f"Duplirani pinovi u docs/pinout.md: {', '.join(dupes)}"


def test_every_ioc_pin_is_documented():
    documented = set(doc_pins())
    missing = []
    for ioc in sorted(ROOT.glob("*/firmware/*.ioc")):
        for pin in IOC_PIN_RE.findall(ioc.read_text(encoding="utf-8", errors="replace")):
            if pin not in documented:
                missing.append(f"{pin} ({ioc.relative_to(ROOT)})")
    assert not missing, "Pinovi iz .ioc koji nisu u docs/pinout.md: " + ", ".join(missing)
