"""Samoprovjera pravila ugovora na izmisljenim izvorima (dokaz da provjera hvata greske)."""
import contract


def check(text, sub="comfort", legacy=frozenset()):
    return contract.check_sources({sub: {"f.c": text}}, legacy)


def has(problems, fragment):
    return any(fragment in p for p in problems)


def test_sample_is_clean(sample_text):
    assert check(sample_text) == []


def test_payloads_are_parsed(sample_text):
    payloads = {name: obj for name, obj, err in contract.extract_payloads(sample_text)}
    assert set(payloads) == {"CFG_SW", "CFG_UP"}
    assert payloads["CFG_SW"]["cmd_t"] == "komfor/led/set"
    assert payloads["CFG_UP"]["unit_of_meas"] == "s"


def test_invalid_json_is_reported(sample_text):
    broken = sample_text.replace('\\"name\\":\\"Uptime\\",', '\\"name\\":\\"Uptime\\"')
    assert has(check(broken), "neispravan JSON")


def test_wrong_namespace_topic_in_payload(sample_text):
    bad = sample_text.replace('\\"komfor/uptime\\"', '\\"energija/uptime\\"')
    assert has(check(bad), "nije u namespace-u 'komfor/'")


def test_wrong_namespace_plain_literal(sample_text):
    bad = sample_text + '\nstatic const char *t = "sigurnost/alarm/state";\n'
    assert has(check(bad), "pripada namespace-u 'sigurnost'")


def test_availability_topic_required(sample_text):
    bad = sample_text.replace('\\"avty_t\\":\\"komfor/status\\",', "", 1)
    assert has(check(bad), "avty_t mora biti")


def test_uniq_id_prefix(sample_text):
    bad = sample_text.replace("komfor_uptime", "uptime")
    problems = check(bad)
    assert has(problems, "mora poceti s 'komfor_'")


def test_legacy_uniq_id_is_allowed(sample_text):
    legacy_text = sample_text.replace("komfor_led", "stm32_led")
    assert has(check(legacy_text), "mora poceti s 'komfor_'")
    assert check(legacy_text, legacy=frozenset({"stm32_led"})) == []


def test_duplicate_uniq_id_across_subsystems(sample_text):
    other = sample_text.replace("komfor", "sigurnost")
    other = other.replace("sigurnost_led", "komfor_led")  # isti uniq_id u drugom podsistemu
    problems = contract.check_sources({"comfort": {"a.c": sample_text}, "security": {"b.c": other}})
    assert has(problems, "vec postoji")


def test_duplicate_client_id_across_subsystems(sample_text):
    other = sample_text.replace("komfor", "sigurnost")
    other = other.replace("stm32-sigurnost", "stm32-komfor")
    problems = contract.check_sources({"comfort": {"a.c": sample_text}, "security": {"b.c": other}})
    assert has(problems, "client_id 'stm32-komfor' vec koristi")


def test_config_topic_needs_matching_payload(sample_text):
    bad = sample_text.replace("homeassistant/sensor/komfor_uptime/config", "homeassistant/sensor/komfor_temp/config")
    assert has(check(bad), "nema payload s tim uniq_id")


def test_malformed_config_topic(sample_text):
    bad = sample_text + '\nstatic const char *t = "homeassistant/komfor_led/config";\n'
    assert has(check(bad), "nije homeassistant/<komponenta>/<uniq_id>/config")


def test_required_keys(sample_text):
    bad = sample_text.replace('\\"dev\\":{\\"ids\\":[\\"komfor_gateway\\"]}', '\\"x\\":1')
    assert has(check(bad), "nedostaje 'dev.ids'")
