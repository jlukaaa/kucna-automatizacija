"""Imena scena u common/lib/scene.c i u "options" discovery-ja (CFG_SCENE) moraju biti ista i istim redom."""
import re

from conftest import ROOT


def test_scene_names_match_discovery_options():
    lib = (ROOT / "common/lib/scene.c").read_text()
    names = re.findall(r'\{"(\w+)",\s*\d+,\s*\d+,\s*\d+\}', lib)
    assert names, "u scene.c nije nadjena nijedna scena"
    cfg = (ROOT / "firmware/App/comfort/scene_cfg.h").read_text()
    m = re.search(r'options\\":\[(.*?)\]', cfg)
    assert m, "u CFG_SCENE nije nadjen 'options'"
    options = re.findall(r'\\"(\w+)\\"', m.group(1))
    assert options == names, f"scene.c: {names}, CFG_SCENE: {options}"
