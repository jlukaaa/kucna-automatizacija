# Kako radimo

## Grane

| Grana | Svrha | Pravila |
|---|---|---|
| `main` | stabilna, demonstrabilna verzija; svako izdanje je tag na `main` | samo PR iz `dev`, merge commit |
| `dev` | integracija svih podsistema (podrazumijevana grana) | samo PR iz radnih grana, squash merge |
| `feat/*`, `fix/*`, `docs/*`, `refactor/*`, `test/*`, `chore/*`, `ci/*` | radne grane, jedna po issue-u | prave se iz `dev`, brisu se nakon merge-a |

Nema direktnih pushova na `dev` i `main` (zasticeno pravilima grana).

Naziv radne grane: `<tip>/<podsistem>-<kratak-opis>`, npr. `feat/comfort-adc-temperature`.

## Tok rada

1. Otvori (ili uzmi) **issue**; dodijeli labele (`type:`, `area:`, `prio:`) i **milestone**.
2. `git switch dev && git pull && git switch -c feat/comfort-adc-temperature`
3. Radi male, smislene commit-e (Conventional Commits, dolje).
4. `git push -u origin HEAD`, otvori **PR prema `dev`**, napisi `Closes #<broj>`.
5. CI mora biti zelen (Lint, Unit tests, Firmware build, PR title), potreban je 1 approve od druge osobe i rijeseni komentari.
6. **Squash merge**; grana se brise automatski.

## Commit poruke i naslovi PR-ova

[Conventional Commits](https://www.conventionalcommits.org/): `<tip>(<opseg>): <opis u imperativu>`

- tipovi: `feat`, `fix`, `docs`, `refactor`, `test`, `ci`, `chore`, `perf`
- opsezi: `comfort`, `security`, `energy`, `ha`, `common`, `docs`, `ci`, `deps`, `release`
- primjer: `feat(comfort): publish internal temperature to Home Assistant`

Naslov PR-a postaje commit poruka pri squash merge-u, pa CI provjerava da je ispravan. Naslovi i commit poruke na engleskom, dokumentacija i issue-i mogu na srpskom.

## Labele i milestone-ovi

- `type: feat | fix | docs | refactor | test | ci | chore` odredjuje sekciju u napomenama izdanja
- `area: comfort | security | energy | ha | common | docs | infra` (PR-ovi ih dobijaju automatski prema izmijenjenim fajlovima)
- `prio: high | medium | low`, `status: blocked | needs-info`, `needs: hardware-test`
- milestone-ovi: M1 Gateway i komunikacija, M2 Senzori i aktuatori, M3 Integracija podsistema, M4 Dokumentacija i demonstracija

## Testiranje

Vidi [`docs/testing.md`](docs/testing.md). Ukratko: CI provjerava build, C unit testove i MQTT ugovor; sve sto dira hardver testira se na ploci i to se potvrdi u PR-u (kvacica u sablonu).

## Izdanja

Verzije po [SemVer](https://semver.org/) za cijeli sistem (`v0.1.0`, `v0.2.0`, ...).

1. Provjeri da je `dev` zelen i da su ispunjeni milestone-ovi izdanja.
2. Otvori PR `dev` -> `main` s naslovom `chore(release): v0.2.0`; merge **merge commit-om**.
3. Na `main` napravi tag: `git switch main && git pull && git tag -a v0.2.0 -m "v0.2.0" && git push origin v0.2.0`
4. Workflow **Release** izgradi firmver svih podsistema i objavi GitHub Release s `.elf/.bin/.hex` fajlovima, kontrolnim sumama i automatskim napomenama. Tag s crticom (`v0.2.0-rc1`) postaje pre-release.
5. Zatvori milestone.

Hitna ispravka na `main`: grana `fix/...` iz `main`, PR u `main`, tag, pa isti commit vrati u `dev` PR-om.

## Jedan firmver: ko sta smije mijenjati

Sva tri podsistema su moduli jednog firmvera (`firmware/`), pa se ovako izbjegavaju sukobi:

| Dio | Ko mijenja | Kako |
|---|---|---|
| `firmware/App/comfort/`, `App/security/`, `App/energy/` | vlasnik tog podsistema | obican PR (issue, grana, PR) |
| `firmware/Core/` (`main.c`), `firmware/*.ioc`, `firmware/Makefile`, `firmware/App/core/`, `firmware/App/app.c` | svi dijele | **zaseban issue i mali, brz PR**; ne drzati dugo otvoreno |
| `docs/pinout.md` | svi | novi pin se **prvo upise tamo**, u istom PR-u kao `.ioc` (test pada inace) |
| `docs/mqtt-contract.md`, `common/lib/` | svi dijele | dogovor sa ostalima prije izmjene |

- Poslije svakog generisanja u CubeMX-u pokreni `scripts/patch-makefile.sh firmware/Makefile` (CubeMX prepisuje Makefile).
- Sukob u `.ioc` fajlu se ne rjesava rucno: uzmi verziju iz `dev` i ponovo dodaj svoj pin.
- Novi modul: vidi `docs/architecture.md` (dio "Novi modul").

## Pravila MQTT-a

Svaka promjena topica, discovery poruka ili `client_id` mora ispostovati [`docs/mqtt-contract.md`](docs/mqtt-contract.md); `tests/py` to provjerava nad izvornim kodom firmvera.
