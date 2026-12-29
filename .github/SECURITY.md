# Security Policy

## Scope

zxhash detects accidental corruption. It is not a cryptographic hash: building collisions, for
any of its output sizes, is easy and is **not** a vulnerability. Reading or writing out of
bounds, or undefined behaviour on valid arguments, is.

## Supported Versions

Only the latest release is maintained.

## Reporting a Vulnerability

**Please do not report security vulnerabilities through public GitHub issues.**

If you have discovered a security issue in zxhash, please email us privately at **zxc.codec@gmail.com**.

## Verifying a Release

Each release has a `checksums.sha256` file signed with minisign, an SPDX SBOM and an SLSA provenance
file, and each archive has a GitHub build attestation. The commands are in [docs/INSTALL.md](../docs/INSTALL.md#release-archives). If a
check fails, do not use the file, and report it to the address above.
