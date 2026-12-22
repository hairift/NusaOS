#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
versi=7a9013f305de0bea1f6310e76e7baba30499fef0
if [[ ! -d limine/.git ]]; then
    git init limine
    git -C limine remote add origin https://github.com/limine-bootloader/limine.git
fi
if [[ $(git -C limine rev-parse HEAD 2>/dev/null || true) != "$versi" ]]; then
    git -C limine fetch --depth=1 origin "$versi"
    git -C limine checkout --detach FETCH_HEAD
fi
make -C limine
