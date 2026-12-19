#!/usr/bin/env bash
# Jednokratno podesavanje GitHub repozitorija: repo, grane (main + dev), postavke,
# labele, milestone-ovi, pocetni backlog, zastita grana, saradnici, Project tabla.
#
# Preduslovi: git i gh (https://cli.github.com), `gh auth login` gotov.
# Pokretanje iz korijena projekta:
#   DRY_RUN=1 scripts/bootstrap-github.sh      # samo ispise sta bi uradio
#   SECURITY_USER=mirkovicmatija ENERGY_USER=andjelaketa scripts/bootstrap-github.sh
#
# Promjenljive (sve opcione):
#   REPO_NAME      ime repoa                  (kucna-automatizacija)
#   VISIBILITY     private | public           (private)
#   OWNER_USER     tvoj GitHub nalog          (uzima se iz gh)
#   SECURITY_USER  GitHub nalog kolege        (po defaultu OWNER_USER)
#   ENERGY_USER    GitHub nalog kolegice      (po defaultu OWNER_USER)
#   SETUP_PROJECT  1 = napravi Project tablu  (1)
#   DRY_RUN        1 = ne mijenja nista       (0)
set -euo pipefail

REPO_NAME="${REPO_NAME:-kucna-automatizacija}"
VISIBILITY="${VISIBILITY:-private}"
OWNER_USER="${OWNER_USER:-}"
SECURITY_USER="${SECURITY_USER:-}"
ENERGY_USER="${ENERGY_USER:-}"
SETUP_PROJECT="${SETUP_PROJECT:-1}"
DRY_RUN="${DRY_RUN:-0}"
DESCRIPTION="Kucna automatizacija: komfor, sigurnost, energetska efikasnost (STM32 + MQTT + Home Assistant)"
PROJECT_TITLE="Kucna automatizacija"

MILESTONES=(
  "M1 - Gateway i komunikacija|Ethernet, MQTT i Home Assistant discovery rade pouzdano"
  "M2 - Senzori i aktuatori|Stvarni senzori, aktuatori, RTC/displeji, CAN, DALI, bezicna opcija"
  "M3 - Integracija podsistema|Komfor, sigurnost i energija zajedno na jednom brokeru i HA"
  "M4 - Dokumentacija i demonstracija|Dokumentacija i zavrsna demonstracija"
)

cd "$(dirname "$0")/.."

say() { printf '\n\033[1;34m==> %s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m[!] %s\033[0m\n' "$*" >&2; }
run() {
  if [ "$DRY_RUN" = 1 ]; then
    printf '[dry-run]'
    printf ' %q' "$@"
    printf '\n'
  else
    "$@"
  fi
}
try() { run "$@" || warn "nije uspjelo (nastavljam): $*"; }

command -v git >/dev/null || { echo "git nije instaliran" >&2; exit 1; }
if [ "$DRY_RUN" != 1 ]; then
  command -v gh >/dev/null || { echo "gh nije instaliran: sudo apt install gh" >&2; exit 1; }
  gh auth status >/dev/null 2>&1 || { echo "pokreni: gh auth login" >&2; exit 1; }
  [ -n "$OWNER_USER" ] || OWNER_USER="$(gh api user --jq .login)"
  if ! git config user.email >/dev/null; then
    echo "podesi git: git config --global user.name '...' && git config --global user.email '...'" >&2
    exit 1
  fi
fi
OWNER_USER="${OWNER_USER:-OWNER}"
SECURITY_USER="${SECURITY_USER:-$OWNER_USER}"
ENERGY_USER="${ENERGY_USER:-$OWNER_USER}"
SLUG="$OWNER_USER/$REPO_NAME"

say "1/9 Lokalni git repo i vlasnici koda ($SLUG)"
[ -d .git ] || run git init -b main
run sed -i \
  -e "s/@COMFORT_OWNER/@$OWNER_USER/g" \
  -e "s/@SECURITY_OWNER/@$SECURITY_USER/g" \
  -e "s/@ENERGY_OWNER/@$ENERGY_USER/g" .github/CODEOWNERS
run sed -i "s#OWNER/REPO#$SLUG#g" README.md
run git add -A
if [ "$DRY_RUN" = 1 ] || ! git diff --cached --quiet; then
  run git commit -m "chore: initial repository structure"
fi

say "2/9 Repozitorij na GitHubu"
if [ "$DRY_RUN" != 1 ] && gh repo view "$SLUG" >/dev/null 2>&1; then
  warn "repo $SLUG vec postoji, preskacem kreiranje"
  git remote get-url origin >/dev/null 2>&1 || run git remote add origin "https://github.com/$SLUG.git"
else
  run gh repo create "$SLUG" "--$VISIBILITY" --description "$DESCRIPTION" --source=. --remote=origin
fi
run git push -u origin main

say "3/9 Grana dev"
if ! git rev-parse --verify dev >/dev/null 2>&1; then
  run git switch -c dev
fi
run git push -u origin dev

say "4/9 Postavke repoa (default grana dev, squash/merge commit, brisanje grana)"
run gh repo edit "$SLUG" --default-branch dev --delete-branch-on-merge \
  --enable-squash-merge --enable-merge-commit --enable-rebase-merge=false \
  --enable-auto-merge --enable-issues --enable-wiki=false
try gh api -X PATCH "repos/$SLUG" \
  -f squash_merge_commit_title=PR_TITLE -f squash_merge_commit_message=PR_BODY \
  -f merge_commit_title=PR_TITLE -f merge_commit_message=PR_BODY

say "5/9 Labele"
for l in bug documentation duplicate enhancement "good first issue" "help wanted" invalid question wontfix; do
  try gh label delete "$l" --repo "$SLUG" --yes
done
while IFS='|' read -r name color desc; do
  case "$name" in '' | '#'*) continue ;; esac
  run gh label create "$name" --color "$color" --description "$desc" --force --repo "$SLUG"
done < scripts/labels.txt

say "6/9 Milestone-ovi"
for m in "${MILESTONES[@]}"; do
  IFS='|' read -r title desc <<<"$m"
  try gh api -X POST "repos/$SLUG/milestones" -f title="$title" -f description="$desc"
done

say "7/9 Pocetni backlog"
while IFS='|' read -r title labels milestone state body; do
  case "$title" in '' | '#'*) continue ;; esac
  args=(--repo "$SLUG" --title "$title" --milestone "$milestone" --body "$(printf '%b' "$body")")
  IFS=',' read -ra lbls <<<"$labels"
  for l in "${lbls[@]}"; do args+=(--label "$l"); done
  if [ "$DRY_RUN" = 1 ]; then
    run gh issue create "${args[@]}"
    [ "$state" = closed ] && run gh issue close "<url>" --reason completed
  else
    url="$(gh issue create "${args[@]}")"
    echo "$url"
    if [ "$state" = closed ]; then
      gh issue close "$url" --reason completed --comment "Zavrseno prije uvodjenja repozitorija; zapisano radi historije." >/dev/null
    fi
  fi
done < scripts/backlog.txt

say "8/9 Zastita grana (rulesets) i saradnici"
for r in dev main; do
  try gh api -X POST "repos/$SLUG/rulesets" --input ".github/rulesets/$r.json"
done
for u in "$SECURITY_USER" "$ENERGY_USER"; do
  [ "$u" = "$OWNER_USER" ] && continue
  try gh api -X PUT "repos/$SLUG/collaborators/$u" -f permission=push
done

say "9/9 Project tabla"
if [ "$SETUP_PROJECT" = 1 ]; then
  try gh project create --owner "$OWNER_USER" --title "$PROJECT_TITLE"
fi

cat <<MSG

Gotovo: https://github.com/$SLUG
Dalje:
  * ako je neki korak upozorio na plan (privatni repo na Free planu ne dozvoljava zastitu grana):
    napravi repo javnim (gh repo edit $SLUG --visibility public --accept-visibility-change-consequences)
    pa ponovi: gh api -X POST repos/$SLUG/rulesets --input .github/rulesets/dev.json (i main.json)
  * Project tabla: ako nije napravljena, gh auth refresh -s project pa ponovo ili recimo na github.com
  * kolege moraju prihvatiti pozivnicu za saradnju
  * radi na granama iz dev (vidi CONTRIBUTING.md)
MSG
