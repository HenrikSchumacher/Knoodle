#!/usr/bin/env bash
#
# study.sh -- build and run the Simplify options study (docs/simplify-defaults-study.md)
# on a SLURM cluster, or on a laptop.
#
# Site-agnostic, like sweep.sh: every cluster-specific value comes from the same
# PRIVATE config (cluster.conf.example says where it lives). Run it from the
# cluster's login node after you have authenticated; it only calls local
# sbatch/squeue.
#
# Usage:
#   ./study.sh config                  # print the resolved configuration
#   ./study.sh build                   # build every binary into $STUDY_OUT/bin
#   ./study.sh submit TASKS NAME [AFTER]   # one SLURM array task per line of TASKS;
#                                      # with AFTER, start once run AFTER has ended
#   ./study.sh local  TASKS NAME       # run the lines of TASKS one after another, here
#   ./study.sh status NAME             # how many tasks of NAME have finished
#   DRYRUN=1 ./study.sh submit ...     # print what submit would do, don't sbatch
#
# A task file holds one shell command per line (blank lines and # comments are
# skipped). Each runs under bash with these variables set:
#   STUDY_BIN   the binaries: simplify_study, loops_splay_ours, polyfold
#   STUDY_OUT   the study's output directory
#   TASK_DIR    a fresh directory for this task's own files
# Its stdout goes to $STUDY_OUT/NAME/task_<n>.tsv and its stderr to
# task_<n>.err; task_<n>.done records the exit status when it finishes.
#
# Config variables used here, beyond sweep.sh's MODULES, CXX, MARCH, PARTITION,
# ACCOUNT and QOS (see cluster.conf.example):
#   DISCO        disco-backbiting checkout          (default $HOME/disco-backbiting)
#   UMFPACK      1 = build simplify_study with UMFPACK, for --fingerprint;
#                0 = simplify_study_plain            (default 0)
#   STUDY_OUT    output directory                    (default $SCRATCH/knoodle_study)
#   STUDY_TIME   per-task wall-clock limit           (default 12:00:00)
#   STUDY_MEM    per-task memory                     (default 32G)
#   EXCLUSIVE    1 = one task per node, for timing   (default 1)
#   CONSTRAINT   node features for --constraint, for the build and every task
#                (default none). Name ONE CPU type: timings are comparable only
#                on one type, and PolyFold always builds with -march=native.
#
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TESTDIR="$(cd "$HERE/.." && pwd)"
REPO="$(cd "$TESTDIR/.." && pwd)"

resolve_conf() {
    if [ -n "${KNOODLE_CLUSTER_CONF:-}" ];          then echo "$KNOODLE_CLUSTER_CONF"; return; fi
    if [ -f "$HOME/.config/knoodle/cluster.conf" ]; then echo "$HOME/.config/knoodle/cluster.conf"; return; fi
    if [ -f "$HERE/cluster.conf" ];                 then echo "$HERE/cluster.conf"; return; fi
    echo ""
}
CONF="$(resolve_conf)"
if [ "$CONF" = "$HERE/cluster.conf" ] \
   && git -C "$HERE" ls-files --error-unmatch cluster.conf >/dev/null 2>&1; then
    echo "ERROR: $CONF is tracked by git -- it may contain site values." >&2
    exit 2
fi

# Generic defaults; the config overrides them.
MODULES="" ; CXX="clang++" ; MARCH="native"
PARTITION="" ; ACCOUNT="" ; QOS=""
DISCO="$HOME/disco-backbiting" ; UMFPACK="0"
STUDY_OUT="${SCRATCH:-$HOME/scratch}/knoodle_study"
STUDY_TIME="12:00:00" ; STUDY_MEM="32G" ; EXCLUSIVE="1" ; CONSTRAINT=""
# shellcheck disable=SC1090
[ -n "$CONF" ] && source "$CONF"

DRYRUN="${DRYRUN:-0}"
run() { if [ "$DRYRUN" = "1" ]; then echo "+ $*"; else "$@"; fi; }
BIN="$STUDY_OUT/bin"

SCHED_FLAGS=()
sched_flags() {
    SCHED_FLAGS=(--ntasks=1 --cpus-per-task=1 --time="$STUDY_TIME" --mem="$STUDY_MEM")
    [ "$EXCLUSIVE" = "1" ] && SCHED_FLAGS+=(--exclusive)        || true
    [ -n "$PARTITION" ]    && SCHED_FLAGS+=(--partition="$PARTITION") || true
    [ -n "$ACCOUNT" ]      && SCHED_FLAGS+=(--account="$ACCOUNT")     || true
    [ -n "$QOS" ]          && SCHED_FLAGS+=(--qos="$QOS")             || true
    [ -n "$CONSTRAINT" ]   && SCHED_FLAGS+=(--constraint="$CONSTRAINT") || true
}

# The task file's commands, without blank lines and comments.
task_lines() { grep -v '^[[:space:]]*\(#\|$\)' "$1"; }

cmd_config() {
    echo "config file : ${CONF:-<none, using defaults>}"
    for v in MODULES CXX MARCH PARTITION ACCOUNT QOS DISCO UMFPACK STUDY_OUT \
             STUDY_TIME STUDY_MEM EXCLUSIVE CONSTRAINT; do
        printf '  %-12s = %s\n' "$v" "${!v}"
    done
}

cmd_build() {
    local harness="simplify_study_plain"
    [ "$UMFPACK" = "1" ] && harness="simplify_study"
    [ -d "$DISCO" ] || { echo "no disco-backbiting checkout at $DISCO (set DISCO)" >&2; exit 2; }

    # Fetch submodules on this node (compute nodes often have no network), then
    # compile on a compute node, as sweep.sh does: many clusters forbid
    # compiling on the login node.
    run bash -c "cd '$REPO' && git submodule update --init --recursive"
    local ml=""; [ -n "$MODULES" ] && ml="module load $MODULES && "
    local cmd="${ml}make -C '$TESTDIR' CXX='$CXX' MARCH='$MARCH' $harness"
    cmd+=" && make -C '$DISCO' CC='${CXX/clang++/clang}' CXX='$CXX' OPTFLAGS='-O3 -march=$MARCH'"
    # PolyFold's own makefile; it takes CXX from the command line on Linux.
    cmd+=" && make -C '$REPO/devel/PolyFold' CXX='$CXX'"
    if [ -n "${SLURM_JOB_ID:-}" ]; then
        run bash -lc "$cmd"
    elif command -v srun >/dev/null 2>&1; then
        echo "compiling on a compute node via srun..."
        sched_flags
        run srun "${SCHED_FLAGS[@]}" bash -lc "$cmd"
    else
        echo "no SLURM detected; building here..."
        run bash -c "$cmd"
    fi

    # Copy the binaries, so that rebuilding the source trees cannot change what
    # running jobs execute, and record what was built.
    run mkdir -p "$BIN"
    run cp "$TESTDIR/$harness" "$BIN/simplify_study"
    run cp "$DISCO/build/loops_splay_ours" "$BIN/loops_splay_ours"
    run cp "$REPO/devel/PolyFold/polyfold" "$BIN/polyfold"
    if [ "$DRYRUN" != "1" ]; then
        {
            echo "built      $(date -u '+%Y-%m-%dT%H:%M:%SZ') on $(hostname)"
            echo "knoodle    $(git -C "$REPO" describe --always --dirty --tags)"
            echo "disco      $(git -C "$DISCO" describe --always --dirty --tags)"
            echo "harness    $harness"
            # CXX may carry flags, and the compiler may exist only under the modules.
            echo "cxx        $CXX ($(bash -lc "${ml}$CXX --version" 2>/dev/null | head -1))"
            echo "modules    ${MODULES:-none}"
            echo "march      $MARCH"
            echo "constraint ${CONSTRAINT:-none}"
        } > "$BIN/VERSIONS"
        cat "$BIN/VERSIONS"
    fi
}

cmd_submit() {
    local tasks="${1:?usage: study.sh submit TASKS NAME [AFTER]}" name="${2:?usage: study.sh submit TASKS NAME [AFTER]}"
    local after="${3:-}"
    [ -x "$BIN/simplify_study" ] || { echo "no binaries in $BIN: run 'study.sh build' first" >&2; exit 2; }
    local n; n=$(task_lines "$tasks" | wc -l | tr -d ' ')
    [ "$n" -gt 0 ] || { echo "$tasks has no tasks" >&2; exit 2; }
    local dir="$STUDY_OUT/$name"
    run mkdir -p "$dir"
    run cp "$tasks" "$dir/TASKS"
    sched_flags
    # afterany, not afterok: one failed task upstream should not stop the rest;
    # a task whose inputs are missing fails on its own and says so.
    if [ -n "$after" ]; then
        if [ "$DRYRUN" = "1" ]; then
            SCHED_FLAGS+=(--dependency="afterany:<job id of $after>")
        else
            [ -f "$STUDY_OUT/$after/JOBID" ] || { echo "no submitted run $after in $STUDY_OUT" >&2; exit 2; }
            SCHED_FLAGS+=(--dependency="afterany:$(cat "$STUDY_OUT/$after/JOBID")")
        fi
    fi
    local export="ALL,STUDY_BIN=$BIN,STUDY_OUT=$STUDY_OUT,STUDY_DIR=$dir,STUDY_MODULES=$MODULES"
    if [ "$DRYRUN" = "1" ]; then
        echo "+ sbatch --job-name=study_$name ${SCHED_FLAGS[*]} --array=1-$n --output=$dir/task_%a.slurm $HERE/study_task.sbatch"
        return
    fi
    local id
    id=$(sbatch --parsable --job-name="study_$name" "${SCHED_FLAGS[@]}" --array="1-$n" \
        --output="$dir/task_%a.slurm" --export="$export" "$HERE/study_task.sbatch")
    echo "${id%%;*}" > "$dir/JOBID"
    echo "submitted $n tasks as job ${id%%;*} -> $dir"
}

cmd_local() {
    local tasks="${1:?usage: study.sh local TASKS NAME}" name="${2:?usage: study.sh local TASKS NAME}"
    local dir="$STUDY_OUT/$name"
    mkdir -p "$dir"
    cp "$tasks" "$dir/TASKS"
    local n; n=$(task_lines "$tasks" | wc -l | tr -d ' ')
    for i in $(seq 1 "$n"); do
        STUDY_BIN="$BIN" STUDY_OUT="$STUDY_OUT" STUDY_DIR="$dir" SLURM_ARRAY_TASK_ID="$i" \
            bash "$HERE/study_task.sbatch"
        echo "task $i/$n: exit $(cat "$dir/task_$i.done")"
    done
}

cmd_status() {
    local name="${1:?usage: study.sh status NAME}" dir="$STUDY_OUT/${1:-}"
    [ -f "$dir/TASKS" ] || { echo "no study run $name in $STUDY_OUT" >&2; exit 2; }
    local n done=0 failed=0 f
    n=$(task_lines "$dir/TASKS" | wc -l | tr -d ' ')
    for f in "$dir"/task_*.done; do
        [ -e "$f" ] || continue
        done=$((done + 1))
        [ "$(cat "$f")" = "0" ] || failed=$((failed + 1))
    done
    echo "$name: $done of $n tasks finished, $failed with a nonzero exit"
}

case "${1:-}" in
    config) cmd_config ;;
    build)  cmd_build ;;
    submit) shift; cmd_submit "$@" ;;
    local)  shift; cmd_local "$@" ;;
    status) shift; cmd_status "$@" ;;
    *) sed -n '3,20p' "$0" >&2; exit 2 ;;
esac
