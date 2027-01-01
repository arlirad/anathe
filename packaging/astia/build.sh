#!/bin/sh
# Cross-build anathe for Astia against a sysroot assembled from astia-packages
# (libc, gcc/libstdc++).  The executable links the shared C++ runtime.
set -eu

: "${ASTIA_SYSROOT:?set ASTIA_SYSROOT to the Astia sysroot prefix}"

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
sysroot=$(CDPATH= cd -- "$ASTIA_SYSROOT" && pwd)
arch=${ASTIA_ARCH:-x86_64}
cxx=${CXX:-clang++}
build=${ASTIA_BUILD_DIR:-$root/build/astia}

case "$arch" in
    x86_64)
        target=${ASTIA_TARGET:-x86_64-unknown-elf}
        arch_flags=-mno-red-zone
        link_flags=
        ;;
    aarch64)
        target=${ASTIA_TARGET:-aarch64-unknown-elf}
        arch_flags="-mno-outline-atomics -mstrict-align"
        link_flags=-fuse-ld=lld
        ;;
    armv7)
        target=${ASTIA_TARGET:-armv7-linux-gnueabihf}
        arch_flags="-march=armv7-a -marm -mfloat-abi=soft"
        link_flags=-fuse-ld=lld
        ;;
    i686)
        target=${ASTIA_TARGET:-i686-linux-gnu}
        arch_flags=-mstackrealign
        link_flags=-fuse-ld=lld
        ;;
    riscv64)
        target=${ASTIA_TARGET:-riscv64-unknown-elf}
        arch_flags="-march=rv64gc_zicsr_zifencei_zicntr -mabi=lp64d -mcmodel=medany -msmall-data-limit=0"
        link_flags=-fuse-ld=lld
        ;;
    *)
        echo "anathe: unknown ASTIA_ARCH '$arch'" >&2
        exit 1
        ;;
esac

resource_dir=$("$cxx" --target="$target" -print-resource-dir 2>/dev/null)
if [ -z "$resource_dir" ] || [ ! -d "$resource_dir" ]; then
    echo "anathe: clang resource directory not found for $target" >&2
    exit 1
fi

gcc_version=$(find "$sysroot/lib/include/c++" -mindepth 1 -maxdepth 1 -type d -print 2>/dev/null |
    sed 's|.*/||' | sort -V | tail -1)
if [ -z "$gcc_version" ]; then
    echo "anathe: libstdc++ headers missing under $sysroot" >&2
    exit 1
fi

gcc_include=$sysroot/lib/include/c++/$gcc_version
gcc_target=$(find "$sysroot/lib/gcc" -mindepth 1 -maxdepth 1 -type d -print 2>/dev/null |
    sed 's|.*/||' | head -1)
if [ -z "$gcc_target" ] || [ ! -d "$gcc_include/$gcc_target" ]; then
    echo "anathe: libstdc++ target headers missing under $gcc_include" >&2
    exit 1
fi

gcc_libdir=$sysroot/lib/gcc/$gcc_target/$gcc_version
crt0=$sysroot/lib/crt0.o
crtbegin=$gcc_libdir/crtbegin.o
crtend=$gcc_libdir/crtend.o
libstdcxx=$sysroot/lib/libstdc++.so.6
libgcc_s=$sysroot/lib/libgcc_s.so.1
libc=$sysroot/lib/libc.so
libm=$sysroot/lib/libm.so

for path in "$crt0" "$crtbegin" "$crtend" "$libstdcxx" "$libgcc_s" \
    "$libc" "$libm"; do
    if [ ! -f "$path" ]; then
        echo "anathe: Astia sysroot input missing: $path" >&2
        exit 1
    fi
done

# GCC's C++ headers expect the configure-time feature macros in an Astia
# freestanding build; these are the same defines used by the other C++ recipes.
cxx_defines="-D_GLIBCXX11_USE_C99_MATH=1 -D_GLIBCXX98_USE_C99_MATH=1"
cxx_defines="$cxx_defines -D_GLIBCXX_USE_C99_MATH_TR1=0"
cxx_defines="$cxx_defines -D_GLIBCXX11_USE_C99_STDIO=1 -D_GLIBCXX98_USE_C99_STDIO=1"
cxx_defines="$cxx_defines -D_GLIBCXX11_USE_C99_STDLIB=1 -D_GLIBCXX98_USE_C99_STDLIB=1"
cxx_defines="$cxx_defines -D_GLIBCXX11_USE_C99_WCHAR=1 -D_GLIBCXX98_USE_C99_WCHAR=1"

# shellcheck disable=SC2086 # the flag lists are intentionally split
common="--target=$target -D__astia__ -DNO_STDC_ALIGNED_ALLOC -fno-builtin -fPIE"
# shellcheck disable=SC2086
common="$common -fno-stack-protector -fno-asynchronous-unwind-tables $arch_flags"
common="$common -nostdinc -nostdinc++"
common="$common -isystem $resource_dir/include"
common="$common -isystem $gcc_include -isystem $gcc_include/$gcc_target"
common="$common -isystem $sysroot/lib/include"
common="$common $cxx_defines"

objects=$build/obj
rm -rf "$objects" "$build/anathe"
mkdir -p "$objects"

sources=$(find "$root" \
    \( -name .git -o -name build -o -name bin -o -name tests \) -prune -o \
    -type f -name '*.cpp' -print | sort)
if [ -z "$sources" ]; then
    echo "anathe: no C++ sources found under $root" >&2
    exit 1
fi

for source in $sources; do
    relative=${source#"$root"/}
    object=$objects/$(printf '%s' "$relative" | tr '/' '_').o
    # shellcheck disable=SC2086 # the flag lists are intentionally split
    "$cxx" $common -std=c++17 -O2 -I"$root" -c "$source" -o "$object"
done

# shellcheck disable=SC2086 # the flag lists are intentionally split
"$cxx" $common -nostdlib++ -nostdlib $link_flags \
    -Wl,-Bdynamic -Wl,-pie -Wl,-e,_start \
    -Wl,--dynamic-linker=/lib/ld.astia.so \
    -Wl,-rpath-link,"$sysroot/lib" -Wl,--allow-shlib-undefined \
    "$crt0" "$crtbegin" "$objects"/*.o \
    "$libstdcxx" "$libgcc_s" "$libc" "$libm" "$crtend" \
    -o "$build/anathe"

test -x "$build/anathe"
echo "anathe: built $build/anathe"
