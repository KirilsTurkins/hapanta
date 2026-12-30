#!/bin/sh
# Hapanta compiler @COMPILER_HEADER@
set -eu
umask 077
stage=$(mktemp -d "${TMPDIR:-/tmp}/hapanta.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
trap 'exit 1' HUP INT TERM
tail -c @SIZE@ "$0" | tar -xzf - -C "$stage"
"$stage/hapanta" run "$stage/setup.hir" --allow-unsigned --grant argv --grant deploy @FRONTEND@ --grant "spawn=$stage/hapanta" --grant env=HOME,PATH,TMPDIR,SDKROOT,DEVELOPER_DIR -- "$@"
exit $?
