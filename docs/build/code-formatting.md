# C++ Formatting & Line-Ending Workflow

## 1. Pattern & Key Files

- [`.clang-format`](../../.clang-format): C++23 (`Standard: Latest`), tab indentation (width 4, `UseTab: ForContinuationAndIndentation`, `NamespaceIndentation: All`), K&R braces, 140-column limit, `IncludeBlocks: Preserve`, `InsertBraces: false`, `ReflowComments: Never`, `SeparateDefinitionBlocks: Leave`, and one-arg-per-line wrapping (`BinPackArguments: false`, `BinPackParameters: OnePerLine`).
- [`.clang-format-ignore`](../../.clang-format-ignore) and `DisableFormat: true` overrides in [`ext/.clang-format`](../../ext/.clang-format), [`source/ext/.clang-format`](../../source/ext/.clang-format), and [`source/protobuf/.clang-format`](../../source/protobuf/.clang-format): exclude vendored, generated, and build trees.
- [`.editorconfig`](../../.editorconfig) and [`.gitattributes`](../../.gitattributes): keep C++/CMake/shader/config files on `LF` (`eol=lf`) and Windows `.bat`/`.cmd` scripts on `CRLF` (`eol=crlf`).

## 2. When to Use It (Do's & Don'ts)

- **Do** run `git clang-format` (using `clang-format` 21+ to match `ubuntu-26.04` CI) after edits so only modified lines are formatted.
- **Do** keep `#include "app/main.h"` (PCH) and a file's primary header in their own blank-line-separated include block (`IncludeBlocks: Preserve`).
- **Don't** run unguarded `clang-format -i` across `ext/`, `source/ext/`, or `source/protobuf/`.
- **Don't** commit CRLF endings in C++ files; on an existing Windows clone with `core.autocrlf=true`, refresh a clean tree once with `git rm --cached -r . && git reset --hard` and verify with `git ls-files --eol`.

## 3. Minimal Usage

```powershell
# Windows: match ubuntu-26.04 CI clang-format major version (21)
python -m pip install --user --upgrade "clang-format>=21,<22"

# Preview diff, then format staged changes (or pass -f for unstaged edits) and restage
git add -u
git clang-format --staged --diff
git clang-format --staged
```

## 4. Invariants & Pitfalls

- `clang-format` 21 rejects `Standard: c++23` as an unknown enum; always use `Standard: Latest` for C++23 parsing.
- In `.clang-format-ignore`, trailing `/` does not ignore directories (and LLVM 19 lacked `**` support): keep `DisableFormat: true` `.clang-format` files inside `ext/`, `source/ext/`, and `source/protobuf/`.
- `git clang-format --diff` exits with `1` when formatting diffs exist and `>1` on invocation errors.
