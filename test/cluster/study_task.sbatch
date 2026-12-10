#!/bin/bash
# Simplify-study array worker: task n runs line n of $STUDY_DIR/TASKS (blank
# lines and # comments skipped). Every parameter arrives through the
# environment (STUDY_*), exported by study.sh; this file contains NO
# site-specific values. Submit it with `study.sh submit`, or run tasks here with
# `study.sh local`.
#SBATCH --job-name=study
#SBATCH --ntasks=1

set -uo pipefail

if [ -n "${STUDY_MODULES:-}" ]; then
    module load ${STUDY_MODULES} || true
fi

N="${SLURM_ARRAY_TASK_ID:?must run as a SLURM job array (or via study.sh local)}"
LINE="$(grep -v '^[[:space:]]*\(#\|$\)' "${STUDY_DIR}/TASKS" | sed -n "${N}p")"
if [ -z "$LINE" ]; then
    echo "no task $N in ${STUDY_DIR}/TASKS" >&2
    echo 2 > "${STUDY_DIR}/task_${N}.done"
    exit 2
fi

export STUDY_BIN STUDY_OUT
export TASK_DIR="${STUDY_DIR}/task_${N}.d"
rm -rf "$TASK_DIR"
mkdir -p "$TASK_DIR"

{
    echo "# task $N on $(hostname) at $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
    echo "# $LINE"
} > "${STUDY_DIR}/task_${N}.err"

bash -c "$LINE" > "${STUDY_DIR}/task_${N}.tsv" 2>> "${STUDY_DIR}/task_${N}.err"
STATUS=$?
echo "$STATUS" > "${STUDY_DIR}/task_${N}.done"
exit "$STATUS"
