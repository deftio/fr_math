#!/usr/bin/env bash
#
# make_release.sh — Guided release pipeline for FR_Math.
#
# Walks through every step from local validation to published GitHub
# Release and package registry uploads, pausing for confirmation before
# anything visible to others.
#
# The FR_MATH_VERSION_HEX macro in src/FR_math.h is the single source
# of truth; the version is parsed directly from the hex define.
#
# Usage:
#   bash tools/make_release.sh                 # full guided release
#   bash tools/make_release.sh --validate      # local validation only
#   bash tools/make_release.sh --skip-cross    # validation without the Docker
#                                              # cross-compile gate (implies
#                                              # --validate; never releases)
#
# Safe to re-run after any stop: an existing PR is reused, a PR that was
# already merged (by this script or on github.com) resumes at "switch to
# master", and a pushed tag without a release resumes at the release wait.
# Merging is done from the CLI (gh pr merge --squash) once CI is green and
# GitHub reports the PR mergeable; repository auto-merge is not needed.
#
# Exit status: 0 if every step passes, non-zero on first failure.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "${PROJECT_ROOT}"

# Log all output to release-logs/release-<timestamp>.log. Not under
# build/: step 3's `make clean` deletes build/ and the log with it.
# (*.log is gitignored.)
mkdir -p release-logs
LOG_FILE="release-logs/release-$(date -u '+%Y%m%d-%H%M%S').log"
exec > >(tee -a "$LOG_FILE") 2>&1
echo "Log: $LOG_FILE"

STEP=0
MODE="full"
BRANCH=""
ON_MASTER=false
TAG_EXISTS=false
ALREADY_MERGED=false
CI_SHA=""
SKIP_CROSS=0

# -----------------------------------------------------------------------
# Helpers
# -----------------------------------------------------------------------

step_header() {
    STEP=$((STEP + 1))
    echo ""
    echo "===[ Step $STEP: $1 ]==="
}

confirm() {
    local prompt="${1:-Continue?}"
    echo ""
    read -r -p "  $prompt [Y/n] " answer
    case "${answer:-y}" in
        [Yy]*) return 0 ;;
        *)
            echo "  Aborted by user."
            exit 1
            ;;
    esac
}

fail() {
    echo "  FAIL: $1" >&2
    exit 1
}

pass() {
    echo "  PASS: $1"
}

run_cmd() {
    echo "  \$ $*"
    "$@"
}

# Like confirm, but defaults to No and returns 1 instead of exiting, for
# optional or risky actions the caller handles either way.
ask() {
    local prompt="${1:-Continue?}"
    echo ""
    read -r -p "  $prompt [y/N] " answer
    case "${answer:-n}" in
        [Yy]*) return 0 ;;
        *) return 1 ;;
    esac
}

# Status checks that branch protection on master requires, one per line.
# Empty if there is no protection or the token cannot read it; callers
# then fall back to "every reported check".
required_contexts() {
    gh api "repos/{owner}/{repo}/branches/master/protection/required_status_checks" \
        --jq '.contexts[]' 2>/dev/null || true
}

# Evaluate CI from a JSON list of checks, each {name, result}, where result
# is one of pass / fail / pending / skipping / cancel (the `bucket` values
# of `gh pr checks --json`). Prints one line per check, then a final line
# with the overall verdict: pass, pending or fail. Every required context
# (passed as further arguments) must be present and passing; one that has
# not been reported yet counts as pending, so a workflow that starts late
# cannot be skipped.
#
# Do not test the raw `state` field: a running GitHub Actions job reports
# IN_PROGRESS or QUEUED there, never PENDING, which made an earlier version
# of this script treat running CI as finished.
evaluate_checks() {
    local checks_json="$1"; shift
    CHECKS_JSON="$checks_json" python3 - "$@" <<'EOF'
import json, os, sys
checks = json.loads(os.environ["CHECKS_JSON"] or "[]")
required = [r for r in sys.argv[1:] if r]
icons = {"pass": "ok", "fail": "FAIL", "cancel": "CANC", "pending": "...", "skipping": "skip"}
by_name = {}
for c in checks:
    print("  [%4s] %s" % (icons.get(c["result"], c["result"]), c["name"]))
    by_name.setdefault(c["name"], []).append(c["result"])
missing = [r for r in required if r not in by_name]
for r in missing:
    print("  [ ...] %s (required, not reported yet)" % r)
results = [x for v in by_name.values() for x in v]
if any(x in ("fail", "cancel") for x in results):
    print("fail")
elif missing or not results or any(x == "pending" for x in results):
    print("pending")
else:
    print("pass")
EOF
}

# Wait for CI. $1 = description, $2 = command that prints the checks as
# JSON [{name, result}]. Fails on any failed or cancelled check; asks
# before continuing on timeout.
wait_for_checks() {
    local what="$1" fetch="$2"
    local -a required=()
    local line
    while IFS= read -r line; do
        [ -n "$line" ] && required+=("$line")
    done < <(required_contexts)
    if [ ${#required[@]} -gt 0 ]; then
        echo "  Branch protection requires ${#required[@]} check(s) on master."
    else
        echo "  No required checks readable from branch protection; waiting for every reported check."
    fi

    local attempts=0 max_attempts=80   # 80 x 30 s = 40 min
    while [ $attempts -lt $max_attempts ]; do
        local checks_json out verdict
        checks_json=$($fetch)
        echo ""
        echo "  $what:"
        out=$(evaluate_checks "$checks_json" ${required[@]+"${required[@]}"}) || fail "Could not parse CI status."
        verdict=$(echo "$out" | tail -1)
        echo "$out" | sed '$d'

        case "$verdict" in
            pass)
                echo ""
                pass "All CI checks passed."
                return 0 ;;
            fail)
                echo ""
                fail "One or more CI checks failed or were cancelled. Fix the issue and re-run." ;;
        esac

        attempts=$((attempts + 1))
        echo "  ... checks still running; waiting 30s (attempt $attempts/$max_attempts)"
        sleep 30
    done

    echo ""
    echo "  Timed out waiting for CI after $max_attempts attempts."
    confirm "Continue without CI? (not recommended; branch protection may still block the merge)"
}

# Checks on the PR, as [{name, result}].
fetch_pr_checks() {
    # gh pr checks exits non-zero while checks are pending or failing;
    # the JSON is still printed.
    gh pr checks "$PR_NUM" --json name,bucket \
        --jq '[.[] | {name, result: .bucket}]' 2>/dev/null || true
}

# Check runs on a commit ($CI_SHA), as [{name, result}].
fetch_commit_checks() {
    gh api "repos/{owner}/{repo}/commits/$CI_SHA/check-runs?per_page=100" \
        --jq '[.check_runs[] | {name, result: (
            if .status != "completed" then "pending"
            elif (.conclusion == "success" or .conclusion == "neutral") then "pass"
            elif .conclusion == "skipped" then "skipping"
            elif .conclusion == "cancelled" then "cancel"
            else "fail" end)}]' 2>/dev/null || true
}

# -----------------------------------------------------------------------
# Step 1: Extract version from FR_MATH_VERSION_HEX
# -----------------------------------------------------------------------

do_extract_version() {
    step_header "Extract version from FR_math.h"

    local h_file="${PROJECT_ROOT}/src/FR_math.h"
    if [[ ! -f "${h_file}" ]]; then
        fail "src/FR_math.h not found"
    fi

    local raw_hex
    raw_hex=$(grep '#define FR_MATH_VERSION_HEX' "${h_file}" | awk '{print $3}' | tr -d '\r')
    if [[ -z "${raw_hex}" ]]; then
        fail "FR_MATH_VERSION_HEX not found in src/FR_math.h"
    fi

    local hex_num=$(( raw_hex ))
    VER_MAJ=$(( (hex_num >> 16) & 0xff ))
    VER_MIN=$(( (hex_num >> 8)  & 0xff ))
    VER_PAT=$(( hex_num & 0xff ))
    VER_STRING="${VER_MAJ}.${VER_MIN}.${VER_PAT}"
    VER_TAG="v${VER_STRING}"

    echo "  Version: $VER_STRING ($raw_hex)"
    echo "  Tag:     $VER_TAG"
}

# -----------------------------------------------------------------------
# Step 2: Sync version across all manifests
# -----------------------------------------------------------------------

do_sync_version() {
    step_header "Sync version across all manifests"

    if ! bash "${PROJECT_ROOT}/scripts/sync_version.sh" --check; then
        echo ""
        echo "  Running sync_version.sh to fix drift..."
        bash "${PROJECT_ROOT}/scripts/sync_version.sh"
        # Stage only the files sync_version.sh touches (not the whole tree).
        git add src/FR_math.h VERSION README.md pages/version.json \
                src/FR_math_2D.h src/FR_math_2D.cpp \
                library.properties library.json idf_component.yml llms.txt
        pass "Version synced to $VER_STRING (changes staged)"
    else
        pass "All version strings match $VER_STRING"
    fi
}

# -----------------------------------------------------------------------
# Step 3: Local validation (strict compile, tests, coverage)
# -----------------------------------------------------------------------

# True if a path is a tracked, non-empty binary file under examples/
# (a compiled example program checked in for users to run directly).
is_example_binary() {
    local f="$1"
    case "$f" in examples/*) ;; *) return 1 ;; esac
    [ -f "$f" ] && [ -s "$f" ] || return 1
    # grep -I treats binary files as non-matching.
    ! grep -Iq . "$f"
}

# Every tracked example binary must be rebuilt from current source on
# every release; otherwise it ships stale (old version string, old code).
# The usual cause is a new example missing from the makefile's
# `clean-examples` or `examples` target. Checked exactly, not by mtime
# (macOS bash 3.2 compares mtimes at 1 s resolution):
#   list_example_binaries   — before cleaning, record tracked binaries
#   check_example_binaries  — after cleaning, each must be gone;
#                             after building, each must be back
list_example_binaries() {
    local f
    while IFS= read -r f; do
        if is_example_binary "$f"; then echo "$f"; fi
    done < <(git ls-files examples)
}

check_example_binaries() {
    local phase="$1" list="$2" f bad=""
    while IFS= read -r f; do
        [ -n "$f" ] || continue
        if [ "$phase" = "cleaned" ] && [ -e "$f" ]; then bad="$bad $f"; fi
        if [ "$phase" = "built" ] && [ ! -e "$f" ]; then bad="$bad $f"; fi
    done <<< "$list"
    if [ -n "$bad" ]; then
        echo ""
        if [ "$phase" = "cleaned" ]; then
            echo "  Tracked example binaries NOT removed by 'make clean-examples':"
        else
            echo "  Tracked example binaries NOT rebuilt by 'make examples':"
        fi
        for f in $bad; do echo "    $f"; done
        echo ""
        fail "Add these examples to the makefile's clean-examples and examples targets (or untrack the binaries)."
    fi
}

do_validate() {
    step_header "Local validation (build, tests, warnings, coverage)"

    echo "  --- Clean build (library, tests, examples) ---"
    # clean-examples matters: example Makefiles rebuild by timestamp, so
    # without it a tracked example binary can survive a release stale.
    local example_bins
    example_bins=$(list_example_binaries)
    # trig-accuracy compares against libfixmath and is built only when it
    # is present (see the makefile's ex-trig-accuracy). Check before
    # cleaning, so a fresh checkout stops here with a fix rather than
    # after deleting the tracked binary.
    if echo "${example_bins}" | grep -qx "examples/trig-accuracy/trig_accuracy" &&
       [ ! -f compare_lfm/libfixmath/libfixmath/fix16.h ]; then
        fail "examples/trig-accuracy needs libfixmath to rebuild its tracked binary. Run: git clone https://github.com/PetteriAimonen/libfixmath.git compare_lfm/libfixmath"
    fi
    run_cmd make clean clean-examples >/dev/null 2>&1
    check_example_binaries cleaned "${example_bins}"

    echo ""
    echo "  --- Build library + examples (uses LIB_WARN from makefile) ---"
    mkdir -p build
    if ! make lib examples 2>build/strict_build.log; then
        cat build/strict_build.log
        fail "Library build failed (compiler warnings or errors)"
    fi
    pass "Library and examples built — zero warnings."
    check_example_binaries built "${example_bins}"
    pass "All $(echo "${example_bins}" | grep -c .) tracked example binaries rebuilt from current source."

    echo ""
    echo "  --- Full test suite ---"
    local test_log="build/make_test.log"
    if ! make test >"${test_log}" 2>&1; then
        tail -40 "${test_log}"
        fail "One or more test suites failed"
    fi
    if grep -E "Failed: [1-9]" "${test_log}" >/dev/null 2>&1; then
        grep -E "Failed: [1-9]" "${test_log}"
        fail "Test failures detected"
    fi
    TOTAL_PASSED=$(grep -Eo "Passed: [0-9]+" "${test_log}" | awk -F: '{sum+=$2} END {print sum+0}')
    pass "${TOTAL_PASSED} tests passed."

    echo ""
    echo "  --- Coverage ---"
    local cov_log="/tmp/fr_math_coverage_$$.log"
    if bash "${PROJECT_ROOT}/scripts/coverage_report.sh" >"${cov_log}" 2>&1; then
        OVERALL_PCT=$(sed 's/\x1b\[[0-9;]*m//g' "${cov_log}" | grep -E "^  Coverage:" | grep -Eo "[0-9]+%" | tail -1)
        pass "Coverage: ${OVERALL_PCT:-unknown}"
    else
        echo "  Coverage script failed (non-fatal)"
        OVERALL_PCT="unknown"
    fi
    rm -f "${cov_log}"

    echo ""
    echo "  --- Update README badges ---"
    local overall_num="${OVERALL_PCT%\%}"
    if [[ -n "${overall_num}" ]] && [[ "${overall_num}" =~ ^[0-9]+$ ]]; then
        local cov_color
        if   [[ "${overall_num}" -ge 90 ]]; then cov_color="brightgreen"
        elif [[ "${overall_num}" -ge 80 ]]; then cov_color="green"
        elif [[ "${overall_num}" -ge 70 ]]; then cov_color="yellowgreen"
        else                                      cov_color="yellow"
        fi
        perl -i -pe "s|(img\\.shields\\.io/badge/coverage-)[0-9]+%25-[a-z]+|\${1}${overall_num}%25-${cov_color}|g" README.md
        perl -i -pe "s|(img\\.shields\\.io/badge/tests-)[0-9]+%20passing-[a-z]+|\${1}${TOTAL_PASSED}%20passing-brightgreen|g" README.md
        pass "Badges updated (coverage=${overall_num}%, tests=${TOTAL_PASSED})"
    fi

    echo ""
    echo "  --- Size report ---"
    if command -v size >/dev/null 2>&1; then
        size build/FR_math.o build/FR_math_2D.o 2>/dev/null || ls -l build/FR_math.o build/FR_math_2D.o
    else
        ls -l build/FR_math.o build/FR_math_2D.o
    fi

    echo ""
    echo "  --- Accuracy table ---"
    bash "${PROJECT_ROOT}/scripts/accuracy_report.sh" --update
    pass "Accuracy table updated in README + docs."
}

# -----------------------------------------------------------------------
# Local release gates (run before do_validate)
# -----------------------------------------------------------------------
# The sanitizers and the shift-overflow checker (which CI also runs), plus
# cross-compiles for about 20 targets (CI builds only ARM and RISC-V),
# so problems show up before anything is pushed. The 32-bit suite is
# compiled but not run here (an Apple Silicon host needs x86 emulation);
# CI's test-32bit job runs it. They run before do_validate because they rebuild the
# tree with special flags; do_validate then starts from `make clean
# clean-examples`, so nothing built here is committed. A missing tool
# fails the gate: it is never skipped silently. --skip-cross skips the
# Docker (cross-compile) gate only.

SAN_FLAGS="-fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -g"

do_local_gates() {
    step_header "Local release gates (sanitizers, shift check, cross-compile)"
    mkdir -p release-logs
    local log

    command -v clang >/dev/null 2>&1 || fail "clang not found; needed for the sanitizer and shift-overflow gates."

    echo "  --- Sanitizers (ASan + UBSan, clang) ---"
    log="release-logs/gate-sanitizers.log"
    echo "  \$ CC=clang CFLAGS=\"$SAN_FLAGS\" make test   (log: $log)"
    if ! { make clean >/dev/null 2>&1 &&
           CC=clang CXX=clang++ CFLAGS="$SAN_FLAGS" CXXFLAGS="$SAN_FLAGS" make test >"$log" 2>&1; }; then
        tail -30 "$log"
        fail "Sanitizer gate failed (see $log)."
    fi
    if grep -E "Failed: [1-9]|runtime error|ERROR: AddressSanitizer" "$log" >/dev/null; then
        grep -E "Failed: [1-9]|runtime error|ERROR: AddressSanitizer" "$log" | head -10
        fail "Sanitizer gate reported problems (see $log)."
    fi
    pass "Sanitizers: clean."

    echo ""
    echo "  --- Shift-overflow checker ---"
    log="release-logs/gate-shift.log"
    echo "  \$ make test-shift   (log: $log)"
    if ! make test-shift >"$log" 2>&1; then
        tail -30 "$log"
        fail "Shift-overflow gate failed (see $log)."
    fi
    pass "Shift-overflow checker: clean."
    make clean >/dev/null 2>&1

    if [[ "${SKIP_CROSS}" == "1" ]]; then
        echo ""
        echo "  Cross-compile gate skipped (--skip-cross). Do not release like this."
        return 0
    fi

    command -v docker >/dev/null 2>&1 || fail "docker not found; needed for the cross-compile gate (or pass --skip-cross for a quick local check)."
    docker info >/dev/null 2>&1 || fail "Docker is not running; start it (or pass --skip-cross for a quick local check)."

    echo ""
    echo "  --- Cross-compile (scripts/crossbuild_sizes.sh) ---"
    log="release-logs/gate-cross.log"
    echo "  \$ scripts/crossbuild_sizes.sh   (log: $log)"
    if ! bash "${PROJECT_ROOT}/scripts/crossbuild_sizes.sh" >"$log" 2>&1; then
        tail -20 "$log"
        fail "Cross-compile gate failed (see $log)."
    fi
    # crossbuild_sizes.sh records a failed compile as FAIL in the CSV.
    if grep -q FAIL build/sizes.csv; then
        grep FAIL build/sizes.csv | sed 's/^/    /'
        fail "Cross-compile gate: some targets failed to compile."
    fi
    pass "Cross-compile: $(($(grep -c , build/sizes.csv) - 1)) targets, all build variants compile."
}

# -----------------------------------------------------------------------
# Step 4: Cross-compile sanity check
# -----------------------------------------------------------------------

do_cross_compile() {
    step_header "Cross-compile sanity check"

    if [[ "${SKIP_CROSS}" == "1" ]]; then
        echo "  skipped (--skip-cross)"
        return 0
    fi

    local tried=0
    for cc_cmd in arm-none-eabi-gcc riscv64-unknown-elf-gcc arm-linux-gnueabi-gcc; do
        if command -v "${cc_cmd}" >/dev/null 2>&1; then
            tried=$((tried + 1))
            if "${cc_cmd}" -Isrc -Wall -Os -c src/FR_math.c -o /tmp/fr_math_${cc_cmd}.o 2>/dev/null; then
                pass "${cc_cmd}: ok"
            else
                fail "${cc_cmd} failed to compile FR_math.c"
            fi
            rm -f "/tmp/fr_math_${cc_cmd}.o"
        fi
    done
    if [[ "${tried}" == "0" ]]; then
        echo "  no cross toolchains installed; skipped"
    fi
}

# -----------------------------------------------------------------------
# Step 5: Commit pipeline-generated changes
# -----------------------------------------------------------------------

# Files the pipeline itself may modify. Anything else dirty is unexpected
# and blocks the release.
#   version sync:    VERSION, src/*, manifests, llms.txt, pages/version.json
#   badges:          README.md
#   accuracy table:  README.md, docs/README.md, pages/index.html
#                    (scripts/accuracy_report.sh --update)
# Tracked example binaries under examples/ are also pipeline output: they
# embed FR_MATH_VERSION, so every version bump rebuilds them (see
# is_example_binary).
PIPELINE_FILES="README.md VERSION src/FR_math.h library.properties library.json idf_component.yml llms.txt pages/version.json src/FR_math_2D.h src/FR_math_2D.cpp docs/README.md pages/index.html"

is_pipeline_file() {
    local file="$1" known
    for known in $PIPELINE_FILES; do
        [ "$file" = "$known" ] && return 0
    done
    is_example_binary "$file"
}

do_commit_pipeline_changes() {
    step_header "Commit pipeline-generated changes"

    local status
    status=$(git status --porcelain)
    if [ -z "$status" ]; then
        pass "Working tree is clean — nothing to commit."
        return 0
    fi

    # Split dirty files into expected (pipeline) and unexpected.
    local unexpected=""
    local to_commit=""
    while IFS= read -r line; do
        # git status --porcelain: first two chars are status, then space, then path
        local file="${line:3}"
        # Only modifications (staged and/or unstaged: " M", "M ", "MM")
        # are pipeline output; added, deleted, renamed or untracked files
        # are always unexpected.
        if [[ "${line:0:2}" =~ ^[\ M][\ M]$ ]] && is_pipeline_file "$file"; then
            to_commit="$to_commit $file"
        else
            unexpected="$unexpected $file"
        fi
    done <<< "$status"

    if [ -n "$unexpected" ]; then
        echo ""
        echo "  Unexpected uncommitted files:"
        for f in $unexpected; do
            echo "    $f"
        done
        echo ""
        fail "Commit or stash these files before running the release pipeline."
    fi

    echo "  Modified by pipeline:"
    for f in $to_commit; do
        echo "    $f"
    done

    confirm "Commit these files?"
    # shellcheck disable=SC2086
    git add $to_commit
    git commit -m "update generated files (version strings, badges, accuracy tables, example binaries) for $VER_STRING"
    pass "Committed pipeline-generated changes."
}

# -----------------------------------------------------------------------
# Step 6: Check git state
# -----------------------------------------------------------------------

do_check_git() {
    step_header "Check git state"

    echo "  \$ git rev-parse --abbrev-ref HEAD"
    BRANCH=$(git rev-parse --abbrev-ref HEAD)
    echo "  Branch: $BRANCH"

    if [ "$BRANCH" = "master" ] || [ "$BRANCH" = "main" ]; then
        ON_MASTER=true
        echo "  Already on $BRANCH — will skip PR steps."
    else
        # Re-run after the PR was merged (by this script or by hand): a
        # merged PR whose head is exactly this commit. Resume at "switch to
        # master" instead of pushing the branch again, merging master back
        # into it and opening a second PR.
        local head_sha merged
        head_sha=$(git rev-parse HEAD)
        echo "  \$ gh pr list --head $BRANCH --base master --state merged"
        merged=$(gh pr list --head "$BRANCH" --base master --state merged \
            --json number,headRefOid \
            --jq "[.[] | select(.headRefOid == \"$head_sha\")][0].number // empty" 2>/dev/null || true)
        if [ -n "$merged" ]; then
            PR_NUM="$merged"
            ALREADY_MERGED=true
            echo "  PR #$PR_NUM from $BRANCH at $(git rev-parse --short HEAD) is already merged."
            echo "  Resuming: switch to master, verify, tag, release."
        fi
    fi

    # Tag check
    echo "  \$ git tag -l $VER_TAG"
    if git tag -l "$VER_TAG" | grep -q "$VER_TAG"; then
        echo "  Tag $VER_TAG already exists."
        if [ "$MODE" != "validate" ]; then
            local existing_release
            existing_release=$(gh release view "$VER_TAG" --json url --jq '.url' 2>/dev/null || true)
            if [ -n "$existing_release" ]; then
                echo ""
                pass "Release already published: $existing_release"
                echo "  Nothing to do. Bump FR_MATH_VERSION_HEX for the next release."
                exit 0
            fi
            echo "  Tag exists but no GitHub Release yet — will skip to release step."
            TAG_EXISTS=true
        else
            fail "Tag $VER_TAG already exists. Bump FR_MATH_VERSION_HEX in src/FR_math.h first."
        fi
    else
        pass "Tag $VER_TAG does not exist yet."
    fi

    # Working tree — should be clean after do_commit_pipeline_changes
    local status
    echo "  \$ git status --porcelain"
    status=$(git status --porcelain)
    if [ -n "$status" ]; then
        echo ""
        echo "  Uncommitted changes:"
        run_cmd git status --short
        fail "Working tree is dirty. Commit or stash before releasing."
    else
        pass "Working tree is clean."
    fi
}

# -----------------------------------------------------------------------
# Step 7: Sync with master and push branch
# -----------------------------------------------------------------------

do_push_branch() {
    step_header "Push $BRANCH to origin"

    run_cmd git fetch origin master

    if $ON_MASTER; then
        # On master: CI is checked on HEAD and HEAD is what gets tagged, so
        # a local master behind origin (say, after merging the PR on
        # github.com) would test and tag the old commit. Fast-forward it.
        local ahead behind
        ahead=$(git rev-list --count "origin/master..HEAD" 2>/dev/null || echo "0")
        behind=$(git rev-list --count "HEAD..origin/master" 2>/dev/null || echo "0")
        if [ "$behind" -gt 0 ] && [ "$ahead" -gt 0 ]; then
            fail "Local master and origin/master have diverged ($ahead local, $behind remote commit(s)). Resolve by hand first."
        fi
        if [ "$behind" -gt 0 ]; then
            echo "  Local master is $behind commit(s) behind origin/master."
            run_cmd git merge --ff-only origin/master
            pass "Fast-forwarded master to $(git rev-parse --short HEAD)."
            echo "  (Step \"Verify build on master\" rebuilds and tests this commit before tagging.)"
        fi
    else
        # Feature branch: merge in latest master first.
        local behind
        behind=$(git rev-list --count "HEAD..origin/master" 2>/dev/null || echo "0")
        if [ "$behind" -gt 0 ]; then
            echo "  Branch is $behind commit(s) behind origin/master."
            echo "  Merging origin/master..."
            if ! run_cmd git merge origin/master --no-edit; then
                fail "Merge conflict. Resolve manually and re-run."
            fi
            pass "Merged origin/master into $BRANCH."
        else
            pass "Branch is up to date with master."
        fi
    fi

    # Check if remote branch exists and whether we're ahead.
    local remote_exists=true
    if ! git rev-parse --verify "origin/$BRANCH" &>/dev/null; then
        remote_exists=false
    fi

    if $remote_exists; then
        local ahead
        ahead=$(git rev-list --count "origin/$BRANCH..HEAD" 2>/dev/null || echo "0")
        if [ "$ahead" -eq 0 ]; then
            pass "$BRANCH is up to date with origin."
            return 0
        fi
        echo "  $ahead commit(s) ahead of origin/$BRANCH."
    else
        echo "  Remote branch origin/$BRANCH does not exist yet."
    fi

    confirm "Push $BRANCH to origin?"
    run_cmd git push -u origin "$BRANCH"
    pass "Pushed."
}

# -----------------------------------------------------------------------
# Step 8: Open PR
# -----------------------------------------------------------------------

do_open_pr() {
    if $ON_MASTER; then return 0; fi

    step_header "Open PR to master"

    if ! command -v gh &>/dev/null; then
        fail "gh CLI not found. Install from https://cli.github.com/"
    fi

    local existing
    echo "  \$ gh pr list --head $BRANCH --base master --state open"
    existing=$(gh pr list --head "$BRANCH" --base master --state open --json number --jq '.[0].number' 2>/dev/null || true)
    if [ -n "$existing" ]; then
        echo "  PR #$existing already exists."
        PR_NUM="$existing"
        run_cmd gh pr view "$PR_NUM" --json title,url --jq '"  " + .title + "\n  " + .url'
        return 0
    fi

    echo "  No open PR found for $BRANCH -> master."
    confirm "Create PR?"

    local pr_url
    pr_url=$(gh pr create \
        --base master \
        --head "$BRANCH" \
        --title "Release $VER_STRING" \
        --body "Release $VER_STRING. See release_notes.md for details.")

    PR_NUM=$(gh pr view "$pr_url" --json number --jq '.number')
    echo "  Created: $pr_url"
}

# -----------------------------------------------------------------------
# Step 9: Wait for CI
# -----------------------------------------------------------------------

do_wait_ci() {
    if $ON_MASTER; then
        step_header "Wait for CI on master at $(git rev-parse --short HEAD)"
        CI_SHA=$(git rev-parse HEAD)
        wait_for_checks "Check runs on $(git rev-parse --short HEAD)" fetch_commit_checks
        return 0
    fi

    step_header "Wait for CI on PR #$PR_NUM"
    wait_for_checks "Checks on PR #$PR_NUM" fetch_pr_checks
}

# -----------------------------------------------------------------------
# Step 10: Merge PR
# -----------------------------------------------------------------------

# Squash-merge directly from the CLI once GitHub says the PR is mergeable.
# No --auto: auto-merge is a repository setting (off here), and with CI
# already green there is nothing to wait for. The squash commit's subject
# and body are set explicitly, so trailers from branch commits
# (Co-authored-by and the like) never reach master.
do_merge_pr() {
    if $ON_MASTER; then return 0; fi

    step_header "Merge PR #$PR_NUM"

    local head_sha
    head_sha=$(git rev-parse HEAD)

    local attempts=0 max_attempts=40   # 40 x 15 s = 10 min
    while [ $attempts -lt $max_attempts ]; do
        local info pr_state merge_state review pr_head
        echo "  \$ gh pr view $PR_NUM --json state,mergeStateStatus,reviewDecision,headRefOid"
        info=$(gh pr view "$PR_NUM" --json state,mergeStateStatus,reviewDecision,headRefOid \
            --jq '[.state, .mergeStateStatus, (.reviewDecision // ""), .headRefOid] | join("|")' 2>/dev/null || true)
        # "|"-separated: reviewDecision is often empty, and whitespace
        # splitting would shift headRefOid into its place.
        IFS='|' read -r pr_state merge_state review pr_head <<< "$info"

        if [ "$pr_state" = "MERGED" ]; then
            pass "PR #$PR_NUM is already merged."
            return 0
        fi
        if [ "$pr_state" = "CLOSED" ]; then
            fail "PR #$PR_NUM is closed without being merged."
        fi
        if [ -n "${pr_head:-}" ] && [ "$pr_head" != "$head_sha" ]; then
            fail "PR #$PR_NUM head is ${pr_head:0:7}, local HEAD is ${head_sha:0:7}. Someone pushed to the branch; pull and re-run."
        fi

        echo "  Merge state: ${merge_state:-unknown}${review:+, review: $review}"
        case "$merge_state" in
            CLEAN|HAS_HOOKS)
                confirm "Squash-merge PR #$PR_NUM into master as \"Release $VER_STRING (#$PR_NUM)\"?"
                run_cmd gh pr merge "$PR_NUM" --squash --delete-branch \
                    --match-head-commit "$head_sha" \
                    --subject "Release $VER_STRING (#$PR_NUM)" \
                    --body "Release $VER_STRING. See release_notes.md for details." \
                    || fail "gh pr merge failed (see message above). Nothing was merged."
                pass "PR #$PR_NUM merged."
                return 0 ;;
            BEHIND)
                echo "  Branch protection requires the branch to be up to date with master."
                confirm "Update the PR branch from master on GitHub (new CI run), then wait again?"
                run_cmd gh pr update-branch "$PR_NUM"
                fail "Branch updated on GitHub. Run 'git pull' on $BRANCH, then re-run this script to wait for the new CI run." ;;
            DIRTY)
                fail "PR #$PR_NUM has merge conflicts with master. Merge master into $BRANCH, resolve, and re-run." ;;
            DRAFT)
                confirm "PR #$PR_NUM is a draft. Mark it ready for review?"
                run_cmd gh pr ready "$PR_NUM" ;;
            UNSTABLE)
                fail "PR #$PR_NUM has failing checks (merge state UNSTABLE). Run 'gh pr checks $PR_NUM'." ;;
            BLOCKED)
                # Right after CI goes green GitHub can still report BLOCKED
                # for a short while, so give it time before deciding.
                if [ $attempts -ge 8 ]; then
                    echo ""
                    echo "  PR #$PR_NUM is still blocked by branch protection although CI passed."
                    if [ "$review" = "REVIEW_REQUIRED" ] || [ "$review" = "CHANGES_REQUESTED" ]; then
                        echo "  Reason: a pull request review is required ($review)."
                    fi
                    echo "  Settings: https://github.com/deftio/fr_math/settings/branches"
                    if ask "Merge anyway as an admin (gh pr merge --admin bypasses branch protection)?"; then
                        run_cmd gh pr merge "$PR_NUM" --squash --delete-branch --admin \
                            --match-head-commit "$head_sha" \
                            --subject "Release $VER_STRING (#$PR_NUM)" \
                            --body "Release $VER_STRING. See release_notes.md for details." \
                            || fail "gh pr merge --admin failed (see message above). Nothing was merged."
                        pass "PR #$PR_NUM merged (admin)."
                        return 0
                    fi
                    fail "Not merged. Resolve the block, then re-run this script (it resumes where it stopped)."
                fi ;;
            *)
                # UNKNOWN or empty: GitHub is still computing mergeability.
                ;;
        esac

        attempts=$((attempts + 1))
        echo "  ... waiting 15s (attempt $attempts/$max_attempts)"
        sleep 15
    done

    fail "PR #$PR_NUM did not become mergeable within 10 minutes. Check 'gh pr view $PR_NUM', then re-run."
}

# -----------------------------------------------------------------------
# Step 11: Wait for merge, switch to master
# -----------------------------------------------------------------------

do_switch_master() {
    if $ON_MASTER; then
        step_header "Verify master is in sync with origin"
        run_cmd git fetch origin master
        local ahead behind
        ahead=$(git rev-list --count "origin/master..HEAD" 2>/dev/null || echo "0")
        behind=$(git rev-list --count "HEAD..origin/master" 2>/dev/null || echo "0")
        if [ "$ahead" -ne 0 ]; then
            fail "Local master is $ahead commit(s) ahead of origin. Push first (this should not happen)."
        fi
        if [ "$behind" -ne 0 ]; then
            run_cmd git pull --ff-only origin master
        fi
        pass "master is in sync with origin at $(git rev-parse --short HEAD)."
        return 0
    fi

    step_header "Confirm PR #$PR_NUM is merged, then switch to master"

    local attempts=0
    while [ $attempts -lt 80 ]; do
        local pr_state
        echo "  \$ gh pr view $PR_NUM --json state"
        pr_state=$(gh pr view "$PR_NUM" --json state --jq '.state' 2>/dev/null || true)
        if [ "$pr_state" = "MERGED" ]; then
            echo ""
            pass "PR #$PR_NUM merged."
            break
        elif [ "$pr_state" = "CLOSED" ]; then
            fail "PR #$PR_NUM was closed without merging."
        fi
        attempts=$((attempts + 1))
        echo "  ... PR state: ${pr_state:-unknown} (attempt $attempts/80)"
        sleep 15
    done

    if [ $attempts -ge 80 ]; then
        fail "Timed out waiting for PR to merge."
    fi

    local merged_branch="$BRANCH" merge_sha
    merge_sha=$(gh pr view "$PR_NUM" --json mergeCommit --jq '.mergeCommit.oid // empty' 2>/dev/null || true)

    # gh pr merge --delete-branch may already have switched to master.
    if [ "$(git rev-parse --abbrev-ref HEAD)" != "master" ]; then
        run_cmd git checkout master
    fi
    run_cmd git fetch origin master

    if [ -n "$merge_sha" ] && ! git merge-base --is-ancestor "$merge_sha" origin/master 2>/dev/null; then
        fail "Merge commit ${merge_sha:0:7} of PR #$PR_NUM is not on origin/master."
    fi

    # Local master normally has no commits of its own and just
    # fast-forwards to the squash commit. If it does have some, they are
    # not on origin and would be lost by a reset, so ask.
    local local_only
    local_only=$(git rev-list --count "origin/master..HEAD" 2>/dev/null || echo "0")
    if [ "$local_only" -gt 0 ]; then
        echo "  Local master has $local_only commit(s) that are not on origin/master:"
        git log --oneline "origin/master..HEAD" | sed 's/^/    /'
        if ask "Discard them and reset local master to origin/master?"; then
            run_cmd git reset --hard origin/master
        else
            fail "Local master differs from origin/master. Sort it out by hand, then re-run."
        fi
    else
        run_cmd git merge --ff-only origin/master
    fi

    # After a merge on github.com (not by this script) the PR branch can
    # still exist on origin and locally.
    if [ "$merged_branch" != "master" ]; then
        if git ls-remote --exit-code --heads origin "$merged_branch" >/dev/null 2>&1; then
            if ask "Delete the merged branch $merged_branch on origin?"; then
                run_cmd git push origin --delete "$merged_branch"
            fi
        fi
        if git show-ref --verify --quiet "refs/heads/$merged_branch"; then
            echo "  Local branch $merged_branch is kept. Delete it with: git branch -D $merged_branch"
        fi
    fi

    BRANCH="master"
    ON_MASTER=true
    pass "On master at $(git rev-parse --short HEAD)."
}

# -----------------------------------------------------------------------
# Step 12: Verify on master
# -----------------------------------------------------------------------

do_verify_master() {
    step_header "Verify build on master"

    local log example_bins
    log=$(mktemp)
    example_bins=$(list_example_binaries)
    echo "  \$ make clean clean-examples && make lib examples test"
    make clean clean-examples >/dev/null 2>&1
    check_example_binaries cleaned "${example_bins}"
    if ! make lib examples test >"${log}" 2>&1; then
        tail -40 "${log}"
        rm -f "${log}"
        fail "Clean build/test failed on master. Tag NOT created."
    fi
    rm -f "${log}"
    check_example_binaries built "${example_bins}"
    pass "Clean build of library, examples and tests passes on master."

    # Master must be self-consistent: a clean rebuild of everything must
    # not change any tracked file. If it does, something generated (an
    # example binary, a version string) was not committed, and tagging
    # now would publish a release that does not match its own build.
    local drift
    drift=$(git status --porcelain --untracked-files=no)
    if [ -n "${drift}" ]; then
        echo ""
        echo "  Tracked files changed by a clean rebuild on master:"
        echo "${drift}" | sed 's/^/    /'
        echo ""
        fail "master is not consistent with its own build. Tag NOT created."
    fi
    pass "Clean rebuild leaves master unchanged."
}

# -----------------------------------------------------------------------
# Step 13: Tag and push
# -----------------------------------------------------------------------

do_tag() {
    step_header "Create and push tag $VER_TAG"

    confirm "Create annotated tag $VER_TAG and push to origin?"
    run_cmd git tag -a "$VER_TAG" -m "FR_Math $VER_STRING"
    run_cmd git push origin "$VER_TAG"
    pass "Tag $VER_TAG pushed. Release workflow triggered."
}

# -----------------------------------------------------------------------
# Step 14: Wait for GitHub Release
# -----------------------------------------------------------------------

do_wait_release() {
    step_header "Wait for GitHub Release (created by release.yml)"
    echo "  Polling every 30s..."

    local attempts=0
    while [ $attempts -lt 40 ]; do
        local release_url
        echo "  \$ gh release view $VER_TAG"
        release_url=$(gh release view "$VER_TAG" --json url --jq '.url' 2>/dev/null || true)
        if [ -n "$release_url" ]; then
            echo ""
            pass "Release published!"
            echo "  $release_url"
            return 0
        fi

        # Check if Release workflow failed
        local run_conclusion
        run_conclusion=$(gh api repos/:owner/:repo/actions/runs \
            --jq ".workflow_runs[] | select(.name==\"Release\" and .head_branch==\"$VER_TAG\") | .conclusion" \
            2>/dev/null | head -1 || true)
        if [ -n "$run_conclusion" ] && [ "$run_conclusion" != "success" ] && [ "$run_conclusion" != "null" ]; then
            echo ""
            echo "  Release workflow ended with '$run_conclusion'. Check:"
            echo "    https://github.com/deftio/fr_math/actions"
            echo ""
            echo "  To retry: delete the tag and re-run:"
            echo "    git tag -d $VER_TAG && git push origin :refs/tags/$VER_TAG"
            echo "  Or create the release manually:"
            echo "    gh release create $VER_TAG --title 'FR_Math $VER_STRING' --notes-file release_notes.md"
            exit 1
        fi

        attempts=$((attempts + 1))
        echo "  ... not yet (attempt $attempts/40)"
        sleep 30
    done

    echo ""
    echo "  Timed out waiting for release workflow."
    echo "  Check: https://github.com/deftio/fr_math/actions"
    echo "  Create release manually:"
    echo "    gh release create $VER_TAG --title 'FR_Math $VER_STRING' --notes-file release_notes.md"
    exit 1
}

# -----------------------------------------------------------------------
# Step 15: Registry publishing (handled by CI)
# -----------------------------------------------------------------------
# PlatformIO and Espressif publishing is handled automatically by the
# Release workflow (.github/workflows/release.yml) after the tag is pushed.
# No local publish step needed.

# -----------------------------------------------------------------------
# Step 17: Done
# -----------------------------------------------------------------------

do_done() {
    echo ""
    echo "============================================"
    echo "  FR_Math $VER_STRING released successfully."
    echo "  Tag: $VER_TAG"
    local release_url
    release_url=$(gh release view "$VER_TAG" --json url --jq '.url' 2>/dev/null || true)
    if [ -n "$release_url" ]; then
        echo "  GitHub: $release_url"
    fi
    echo "============================================"
    echo ""
    echo "  Reminder: Arduino Library Manager indexes from GitHub tags."
    echo "  If FR_Math is registered, the new version will appear automatically."
    echo "  To register: submit a PR to https://github.com/arduino/library-registry"
}

# -----------------------------------------------------------------------
# Main
# -----------------------------------------------------------------------

PR_NUM=""
VER_STRING=""
VER_TAG=""
VER_MAJ=0
VER_MIN=0
VER_PAT=0
TOTAL_PASSED=0
OVERALL_PCT=""

for arg in "$@"; do
    case "$arg" in
        --validate)
            MODE="validate" ;;
        --skip-cross)
            SKIP_CROSS=1 ;;
        --help|-h)
            echo "Usage: bash tools/make_release.sh [--validate] [--skip-cross]"
            echo ""
            echo "  (no args)        Full guided release (recommended)"
            echo "  --validate       Local validation only (build, tests, coverage)"
            echo "  --skip-cross     Skip the Docker cross-compile gate. Validation"
            echo "                   only: implies --validate, so it never releases"
            echo ""
            exit 0
            ;;
        *)
            echo "Unknown option: $arg"
            echo "Run with --help for usage."
            exit 1
            ;;
    esac
done
# A release always runs every gate: skipping one means validation only.
if [[ "${SKIP_CROSS}" == "1" ]]; then
    MODE="validate"
fi

echo "============================================"
echo "  FR_Math release pipeline"
echo "  Mode: $MODE"
echo "============================================"

# -- Always run --
do_extract_version
do_sync_version
do_local_gates
do_validate
do_cross_compile

if [ "$MODE" = "validate" ]; then
    echo ""
    echo "============================================"
    echo "  Validation passed."
    echo "  Version: $VER_STRING"
    echo "  Tests:   ${TOTAL_PASSED} passed"
    echo "  Coverage: ${OVERALL_PCT:-unknown}"
    echo "============================================"
    exit 0
fi

# -- Full release flow --
do_commit_pipeline_changes
do_check_git

if $TAG_EXISTS; then
    do_wait_release
    do_done
elif $ALREADY_MERGED; then
    # PR already merged (e.g. on github.com): pick up from master.
    do_switch_master
    do_wait_ci
    do_verify_master
    do_tag
    do_wait_release
    do_done
else
    do_push_branch
    do_open_pr
    do_wait_ci
    do_merge_pr
    do_switch_master
    do_verify_master
    do_tag
    do_wait_release
    do_done
fi
