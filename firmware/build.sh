#!/usr/bin/env bash
# Run inside a dedicated west workspace containing the manifest from this directory.
set -euo pipefail
src="$(cd "$(dirname "$0")" && pwd)"
cd "$(west topdir)"
export ZEPHYR_BASE="$PWD/zephyr"
cc -std=c11 -Wall -Wextra -Werror -I "$src/boards/angrymiao/hatsu" \
    "$src/tests/state.c" -o ./hatsu-state-test
./hatsu-state-test
build_image() {
    local role=$1 profile=$2 name=$1 board=hatsu_$1
    local -a options=() extra=() configs=()
    if [[ "$profile" != stock ]]; then
        name+="-$profile"
        extra+=("-DKEYMAP_FILE=$src/profiles/$profile.keymap")
        configs+=("$src/profiles/enhanced.conf")
        if [[ "$profile" == enthusiast ]]; then
            configs+=("$src/profiles/enthusiast.conf")
        fi
    fi
    case $role in
        left)
            options+=(-S studio-rpc-usb-uart)
            configs+=("$src/profiles/central.conf")
            ;;
        receiver)
            board=xiao_ble/nrf52840/zmk
            options+=(--shield hatsu_receiver -S studio-rpc-usb-uart)
            ;;
        satellite|satellite-right)
            board=hatsu_left
            if [[ $role == satellite-right ]]; then
                board=hatsu_right
            fi
            configs+=("$src/profiles/$role.conf")
            extra+=("-DKEYMAP_FILE=$src/profiles/peripheral.keymap")
            configs+=("$src/profiles/peripheral.conf")
            ;;
    esac
    if ((${#configs[@]})); then
        extra+=("-DEXTRA_CONF_FILE=$(IFS=';'; echo "${configs[*]}")")
    fi
    west build -p always -b "$board" "${options[@]}" -d "build-$name" zmk/app -- \
        -DBUILD_VERSION=10ba6d0cb38b "${extra[@]}"
}

# Peripherals share the same physical position protocol across all three profiles.
for role in right satellite satellite-right; do
    build_image "$role" stock
done
for role in left receiver; do
    for profile in stock enhanced enthusiast; do
        build_image "$role" "$profile"
    done
done

python3 -B "$src/tests/negative.py" .
python3 -B "$src/verify.py" . --package hatsu-suite
(cd hatsu-suite && sha256sum -c SHA256SUMS)
