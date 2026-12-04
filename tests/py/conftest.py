from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"


@pytest.fixture(scope="session")
def root():
    return ROOT


@pytest.fixture
def sample_text():
    return (FIXTURES / "komfor_main_sample.c").read_text()
