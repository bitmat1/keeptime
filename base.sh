# SPDX-License-Identifier: MPL-2.0
# Finds fm1-base and its Python: FM1_BASE, else base/ here, else FractalScope's next door. Sourced by build.sh and host/run.sh.
BASE="${FM1_BASE:-}"
[ -n "$BASE" ] || { if [ -f base/tools/build.py ]; then BASE=base; else BASE=../FractalScope/base; fi; }
[ -f "$BASE/tools/build.py" ] || { echo "no fm1-base in $BASE: git clone --recursive https://github.com/charlesvestal/fm1-base base" >&2; exit 1; }
if [ -z "${PYTHON:-}" ]; then if [ -x "$BASE/.venv/bin/python" ]; then PYTHON="$BASE/.venv/bin/python"; else PYTHON=python3; fi; fi
