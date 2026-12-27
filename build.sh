#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build Keep Time: ./build.sh -> app/build/keeptime.fwsc (JieLi's toolchain; on macOS Docker or podman must be running).
#   --host  the simulator    --web, --rfm1  browser builds (Emscripten)    --release X.Y  a release package
set -e
cd "$(dirname "$0")"; . ./base.sh
exec "$PYTHON" "$BASE/tools/build.py" app "$@"
