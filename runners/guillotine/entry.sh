#!/usr/bin/env bash
set -euo pipefail
dir=$(dirname "$0")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT

if [[ -n ${GUILLOTINE_ROOT:-} ]]; then
    include="$GUILLOTINE_ROOT/sdks/c/include"
    lib="$GUILLOTINE_ROOT/zig-out/lib"
else
    include="$build"
    lib="$build"
    case "$(uname -s)-$(uname -m)" in
        Darwin-arm64) library=libguillotine_ffi.dylib; digest=07c341e62ec261d26fccb282b8ad562b8eaf8317cbcc4060d555477626d737f9 ;;
        Linux-x86_64) library=libguillotine_ffi.so; digest=ff956f9c6561fbf98027277237abd7f45e673f0c4cedf3ced2ecb16a1bb9ab80 ;;
        *) echo "Set GUILLOTINE_ROOT to a native release build for this platform." >&2; exit 1 ;;
    esac
    if command -v sha256sum >/dev/null; then
        checksum=(sha256sum)
    else
        checksum=(shasum -a 256)
    fi
    fetch() {
        curl -fsSL --retry 2 "https://github.com/evmts/guillotine/releases/download/v0.1.1/$1" -o "$build/$1"
        local actual
        actual=$("${checksum[@]}" "$build/$1")
        if [[ ${actual%% *} != "$2" ]]; then
            echo "SHA-256 mismatch for Guillotine v0.1.1 $1" >&2
            exit 1
        fi
    }
    fetch guillotine.h f63e085de713dbaf881f891eea8caa6d2ebda21a642efc6b5523fe3dde003b8d
    fetch "$library" "$digest"
fi

"${CXX:-c++}" -std=c++17 -O3 -I"$include" "$dir/runner.cpp" -L"$lib" -Wl,-rpath,"$lib" -lguillotine_ffi -o "$build/runner"
"$build/runner" "$@"
