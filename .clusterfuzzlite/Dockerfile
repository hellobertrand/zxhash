# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois and contributors.

FROM gcr.io/oss-fuzz-base/base-builder:v1@sha256:036f688603a7b11d4128d130af99beb83f492b791ff874d8567982e6e6b01601

COPY src $SRC/zxhash/src
COPY tests/fuzz $SRC/zxhash/tests/fuzz
COPY .clusterfuzzlite/build.sh $SRC/build.sh

WORKDIR $SRC/zxhash
