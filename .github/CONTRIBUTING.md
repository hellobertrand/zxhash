# Contributing to zxhash

Thank you for your interest in contributing to zxhash! This guide will help you get started.

## Developer Certificate of Origin (DCO)

zxhash uses the [Developer Certificate of Origin 1.1](https://developercertificate.org/).
The full text is reproduced in the [appendix](#appendix-developer-certificate-of-origin-11)
at the end of this document.

By adding a `Signed-off-by` line to your commits, you certify the four clauses
of the DCO — in short: that you wrote the contribution or otherwise have the
right to submit it under the project's BSD-3-Clause license, and that you
understand the contribution is public and will be kept in the project history
indefinitely, together with the name and email address in your sign-off.

Sign off each commit as you write it:

```bash
git commit -s -m "feat: your commit message"
```

This appends the trailer automatically, using your configured `user.name` and
`user.email`:

```
Signed-off-by: Your Name <you@example.com>
```

The sign-off records your own certification, taken from your `user.name` and
`user.email`. Pseudonyms and GitHub `noreply` addresses are accepted; anonymous
contributions are not.

It does not have to match the commit author. If you are submitting someone
else's unmodified work under clause (c) of the DCO, keep their `Signed-off-by`
line and add yours below it, so that the chain of sign-offs stays complete.

## License Headers

Every new source file starts with an SPDX line, in the file's own comment syntax, followed by
the copyright notice without a year:

| Files | SPDX line |
|---|---|
| `.c`, `.cc` | `// SPDX-License-Identifier: BSD-3-Clause` |
| `.h` | `/* SPDX-License-Identifier: BSD-3-Clause */` |
| `.cmake`, `.cmake.in`, `CMakeLists.txt`, `Makefile` | `# SPDX-License-Identifier: BSD-3-Clause` |

The `SPDX Header Check` step of the quality workflow enforces the SPDX line.

## Quick Start

```bash
git clone https://github.com/hellobertrand/zxhash.git
cd zxhash
make test      # every backend this machine can run
make format    # clang-format
make lint      # ASCII-only sources, integer suffixes
```

## Requirements

- **C99** compiler (GCC, Clang, or MSVC); the header must also compile as C++11
- **CMake** 3.21+
- Follow `.clang-format` style (Google)
- All code must be ASCII-only

## Changing the results

The results may change before version 1.0, but never by accident. A change that alters them must
say so, give the same values on every backend, pass SMHasher3 again, and update `KAT` and `KAT128`
in `tests/unit/test.c`, the reference implementation there and
[SPECIFICATION.md](../docs/SPECIFICATION.md#stability). Never update `KAT` or `KAT128` just to make a
test pass.

A speed change needs measurements before and after, with `make bench` on an idle machine, on
at least one x86-64 and one AArch64 CPU: what helps one often slows the other.

## Submitting Changes

1. Fork and create a short-lived topic branch from `main` (`feat/...`, `fix/...`, `perf/...`, `docs/...`)
2. Add tests for new functionality
3. Ensure CI passes
4. Sign your commits with `-s`
5. Open a PR to `main`

## Releases (maintainers)

`vX.Y.0` is tagged on `main`, and `vX.Y.Z` with Z > 0 on `release/X.Y`, a branch created from the
`vX.Y.0` tag that only receives fixes. The release workflow refuses any other tag, and a tag that
does not match the version in `src/lib/zxhash.h`.

1. In a pull request from `bump/vX.Y.Z`, set the version in `src/lib/zxhash.h` and update `CHANGELOG`.
2. Once it is merged, tag the merge commit and push the tag: `git tag -s vX.Y.Z -m "vX.Y.Z" <commit>`.
   The workflow then builds and tests every archive, without publishing anything.
3. When it has passed, publish the GitHub release from the tag. The workflow builds the files again,
   signs them and attaches them.

## Use of AI Tools

AI-assisted contributions are welcome, under the same rules as any other:

- **You are the author.** Review, understand and test everything you submit,
  and be ready to explain it during review.
- **The DCO still applies.** Do not submit generated code that may reproduce
  third-party code under an incompatible license.
- **Verify claims.** Benchmark numbers and technical statements must be
  checked, not copied from model output.
- **Disclose significant use** briefly in the PR description. Routine help
  (autocompletion, rewording) does not need to be mentioned.

Unreviewed, low-effort AI-generated PRs or issues may be closed without detailed review.

## Reporting Issues

Include the zxhash version, the output of `zxh_backend()`, the compiler and its flags, the OS and
the CPU.

## Appendix: Developer Certificate of Origin 1.1

Reproduced verbatim from <https://developercertificate.org/>.

```text
Developer Certificate of Origin
Version 1.1

Copyright (C) 2004, 2006 The Linux Foundation and its contributors.

Everyone is permitted to copy and distribute verbatim copies of this
license document, but changing it is not allowed.


Developer's Certificate of Origin 1.1

By making a contribution to this project, I certify that:

(a) The contribution was created in whole or in part by me and I
    have the right to submit it under the open source license
    indicated in the file; or

(b) The contribution is based upon previous work that, to the best
    of my knowledge, is covered under an appropriate open source
    license and I have the right under that license to submit that
    work with modifications, whether created in whole or in part
    by me, under the same open source license (unless I am
    permitted to submit under a different license), as indicated
    in the file; or

(c) The contribution was provided directly to me by some other
    person who certified (a), (b) or (c) and I have not modified
    it.

(d) I understand and agree that this project and the contribution
    are public and that a record of the contribution (including all
    personal information I submit with it, including my sign-off) is
    maintained indefinitely and may be redistributed consistent with
    this project or the open source license(s) involved.
```
