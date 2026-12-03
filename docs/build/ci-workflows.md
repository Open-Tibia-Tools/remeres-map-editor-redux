# GitHub Actions CI & Release Workflows

## 1. Pattern & Key Files

- [`.github/workflows/build.yml`](../../.github/workflows/build.yml): Linux (`ubuntu-26.04`) and Windows (`windows-2025`) builds, `ctest`, Linux `ldd` check, alpha packaging, and `workflow_dispatch` release retry via `run_id`.
- [`.github/workflows/clang-format.yml`](../../.github/workflows/clang-format.yml): non-blocking advisory PR `git clang-format --diff` check on `ubuntu-26.04` (`clang-format` 21+) covering modified lines in `source/` and `tests/` (excluding `source/ext/` and `source/protobuf/`).
- [`.github/actions/setup-vcpkg/action.yml`](../../.github/actions/setup-vcpkg/action.yml): composite action caching `vcpkg/` (excluding `downloads`/`buildtrees`/`packages`/`installed`) and pre-bootstrapping with `gh release download` retries + SHA-512 (Linux) / SHA-256 + Authenticode (Windows) checks against HTTP 618.
- [`.github/workflows/opencode-review.yml`](../../.github/workflows/opencode-review.yml): automated PR reviews via `dceoy/opencode-action` (`runtime: v2`, `review-only: true`).
- [`.github/workflows/triage.yml`](../../.github/workflows/triage.yml) and [`.github/dependabot.yml`](../../.github/dependabot.yml): issue/PR triage and weekly `github-actions` dependency updates.

## 2. When to Use It (Do's & Don'ts)

- **Do** pin all third-party actions (including inside composite actions) by full 40-character commit SHA with a `# vX.Y.Z` comment, and let Dependabot keep them current.
- **Do** keep `env.VCPKG_COMMIT_ID` in `build.yml` synchronized with `builtin-baseline` in [`vcpkg.json`](../../vcpkg.json), and include the runner image + `VCPKG_COMMIT_ID` in `build/vcpkg_installed` cache keys.
- **Do** pass `GITHUB_TOKEN` and `CCACHE_DISABLE: '1'` in `Configure CMake` so `vcpkg` avoids GitHub API rate limits and port builds do not evict RME objects from `ccache`.
- **Do** re-publish an alpha release from an existing green `Build RME` run by triggering `workflow_dispatch` with its `run_id` instead of rebuilding both platforms.
- **Don't** check out untrusted PR head code inside `pull_request_target` workflows with write tokens; `opencode-review.yml` uses `review-only: true` and reads frozen commit blobs via GitHub API.

## 3. Minimal Usage

```yaml
# Retry alpha release publishing from an existing green Build RME run:
# GitHub UI -> Actions -> Build RME -> Run workflow -> run_id: <RUN_ID>
# Or via CLI:
# gh workflow run build.yml -f run_id=45497873668
```

## 4. Invariants & Pitfalls

- `Build Linux` and `Build Windows` job names must match the required status checks in `master` ruleset `12110183`—do not rename those job `name:` fields without updating the ruleset.
- In `build.yml`, `release` uses `!cancelled()` in its `if:` condition because `needs: [build-linux, build-windows]` would otherwise skip `release` when `run_id` skips the build jobs.
- `build-windows` sets up MSVC via `vswhere.exe` + `vcvars64.bat` (preserving `PATH` precedence by reversing `$addedPaths` into `GITHUB_PATH` and pinning `CC=cl`/`CXX=cl` + `-DCMAKE_{C,CXX}_COMPILER=cl`) and relies on preinstalled Ninja on `windows-2025` so CMake does not pick `Llvm/x64/bin/clang++.exe`.
- `setup-vcpkg` writes `vcpkg/vcpkgLastBuiltCommitId` without a trailing newline (`doNotUpdateVcpkg: true`) because `lukka/run-vcpkg` compares it strictly (`===`) before skipping `bootstrap-vcpkg`.
