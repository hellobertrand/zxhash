# GitHub Actions Workflows

| Workflow | Triggers | What it checks |
|---|---|---|
| `build.yml` | push, PR | Linux, macOS and Windows (MSVC), x86_64 and arm64, every test; the installed CMake package; WebAssembly |
| `multiarch.yml` | push, PR | Every supported Ubuntu, Windows and macOS image (x86_64, i386, arm64); 18 configurations under QEMU, big-endian included; SSE2, AVX2, AVX-512 and APX under Intel SDE; warnings are errors |
| `multicomp.yml` | push, PR | Clang 12 to 23, GCC 9 to 16, MinGW; warnings are errors |
| `quality.yml` | push, PR | clang-format, Cppcheck, Clang Static Analyzer, Valgrind, ASCII, integer suffixes, SPDX headers |
| `security.yml` | push, PR | CodeQL |
| `fuzzing.yml` | PR (sources), weekly | ClusterFuzzLite: SIMD, scalar and streaming results must agree, under ASan and UBSan |
| `coverage.yml` | push, PR (sources) | lcov report, uploaded to Codecov (needs the `CODECOV_TOKEN` secret) |
| `benchmark.yml` | push (sources), manual | Speed against rapidhash, lanehash and xxHash, as Markdown in the job summary and as artifacts |
| `release.yml` | PR (sources), tag `v*`, GitHub release | Builds and tests the archives for Linux, macOS and Windows, and the SPDX SBOM; checks that the tag is on its branch; publishes the files, signed and with their SLSA provenance, with a GitHub release only (needs the `MINISIGN_SECRET_KEY` and `MINISIGN_PASSWORD` secrets) |
| `changelog.yml` | push to `bump/**` and `release/**`, manual | Generates `CHANGELOG` with git-cliff, as an artifact |
| `scorecard.yml` | weekly, push to main | OSSF Scorecard |
| `pages.yml` | push to main and PR (`site/**`), GitHub release, manual | Builds [libzxhash.org](https://libzxhash.org) from [`site/`](../../site/README.md) and the docs of the newest release; deploys it to Cloudflare from `main` or for the newest release only, so not for PRs, manual runs on other branches, prereleases or older releases (needs the `CLOUDFLARE_API_TOKEN` and `CLOUDFLARE_ACCOUNT_ID` secrets of the `cloudflare` environment) |

"Push" means push to `main` or `release/**`. Every workflow can also be started by hand.
