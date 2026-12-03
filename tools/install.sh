#!/bin/sh
# Envoltorio para lanzar el instalador desde tools/ (el script real esta en
# la raiz del repo). Uso: sh tools/install.sh
exec "$(cd "$(dirname "$0")/.." && pwd)/install.sh" "$@"
