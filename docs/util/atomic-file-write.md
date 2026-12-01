# Atomic File Write

## 1. Pattern & Key Files
- `util/atomic_file_write.{h,cpp}` — `WriteFileAtomically(target, contents)`: writes a uniquely named `<target>.<random>.tmp` in the same folder, flushes and closes it, then renames it over `target`. `WriteFileThroughTemp(target, temp, contents)` is the step without fallback and returns a `TempWriteResult`.
- `app/settings.cpp` — `Settings::IO(SAVE)` writes config.toml through it.
- Tested in `tests/test_atomic_file_write.cpp`.

## 2. When to Use It
Do:
- Use it for every file the user would lose settings or data from if a write stopped halfway (config files, small stores).
- Serialize into a string first (`std::ostringstream << table`), then write it in one call.
Don't:
- Don't open the real file with `std::ofstream` and write into it: a failed write leaves it empty or cut off.
- Don't put the temporary file in another folder: a rename across drives is not atomic and can fail.

## 3. Minimal Usage
```cpp
std::ostringstream text;
text << table;
if (!WriteFileAtomically(path, text.str())) {
	spdlog::error("Failed to write {}", FileSystem::PathToUtf8(path));
	return false; // config.toml keeps its old contents
}
```

## 4. Invariants & Pitfalls
- A failed write of the temporary file (e.g. full disk) leaves `target` untouched and removes the temporary file.
- `std::filesystem::rename` replaces an existing file (MoveFileExW with MOVEFILE_REPLACE_EXISTING on MSVC, rename(2) on POSIX). On Windows a reader holding the file open makes it fail; only that is retried, `kReplaceAttempts` times, `kReplaceRetryDelay` apart (`ShouldRetryReplace`): a sharing or lock violation, or access denied while opening the target for deletion is a sharing violation too (`TargetOpenError`). Access denied by a read-only flag, a missing permission or a folder ends the save at once, like every other failure.
- There is no in-place fallback. When no temporary file can be created (folder not writable) or the rename keeps failing, `WriteFileAtomically` returns false and `target` keeps its old contents: writing the real file would truncate it first.
- A symlinked target is written through to its end file; an existing file's permissions are copied to the new one.
- The data is not forced to disk (no fsync), so a power loss right after a save is not covered.
- Each save uses its own temporary name, so two instances never write into one file; the last rename wins.
