#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
# Usage: package-release.sh <build dir> <version> <platform>
# Installs the build, checks that zxhsum starts on other machines and makes the archive.
set -euo pipefail

build=$1 version=$2 platform=$3
name="zxhash-$version-$platform"
rm -rf stage && mkdir stage
cmake --install "$build" --config Release --prefix "stage/$name"

exe="stage/$name/bin/zxhsum"
case $platform in
linux-*)
    # glibc 2.34: RHEL 9, Debian 12, Ubuntu 22.04.
    needs=$(objdump -p "$exe" | grep -o 'GLIBC_[A-Z0-9_.]*' | sort -u)
    [ -n "$needs" ] || { echo "::error::no glibc version found in $exe"; exit 1; }
    for v in $needs; do
        newest=$(printf '%s\n' 2.34 "${v#GLIBC_}" | sort -V | tail -n 1)
        [ "$newest" = 2.34 ] || { echo "::error::zxhsum needs $v, newer than glibc 2.34"; exit 1; }
    done
    ;;
windows-*)
    exe="$exe.exe"
    if grep -aqiE '(vcruntime|msvcp|ucrtbase)[0-9a-z_]*\.dll|api-ms-win-crt-' "$exe"; then
        echo "::error::zxhsum needs the Visual C++ runtime"
        exit 1
    fi
    ;;
esac

cp LICENSE "stage/$name/LICENSE.txt"
cp src/cli/zxhsum.1.md "stage/$name/MANUAL.md"
cat > "stage/$name/README.md" <<EOF
# zxhash $version

- \`bin/\`: \`zxhsum\`, the command. See [MANUAL.md](MANUAL.md).
- \`include/zxhash.h\`: the library, a single header.
- \`share/\`: CMake and pkg-config files.

Documentation and source: https://github.com/hellobertrand/zxhash
EOF

if [[ $platform == windows-* ]]; then
    archive="$name.zip"
    (cd stage && cmake -E tar cf "../$archive" --format=zip "$name")
else
    archive="$name.tar.gz"
    tar -C stage -czf "$archive" "$name"
fi

# What users will download, from another directory.
rm -rf unpacked && mkdir unpacked
(cd unpacked && cmake -E tar xf "../$archive")
"unpacked/${exe#stage/}" --version
for f in include/zxhash.h share/pkgconfig/libzxhash.pc share/cmake/zxhash/zxhashConfig.cmake; do
    [ -f "unpacked/$name/$f" ] || { echo "::error::$f is missing from $archive"; exit 1; }
done
rm -rf stage unpacked
