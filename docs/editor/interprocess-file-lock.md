# Interprocess file lock

## 1. Pattern & Key Files

`InterprocessFileLock` (`source/util/interprocess_file_lock.{h,cpp}`) is an exclusive lock shared by every
process on the machine. It is held through an open handle to a lock file: `LockFileEx` on Windows, `flock()`
elsewhere. Tests: `tests/test_interprocess_file_lock.cpp` with the second-process
helper `tests/helpers/lock_probe.cpp`.

## 2. When to Use It

- Do use it around a read-modify-write of a file that several editor instances may change (Quick Tilesets).
- Do keep the critical section short; `Acquire` waits up to its timeout, then the caller reports an error.
- Don't build locks from file age or "create exclusive, delete when stale": a paused owner loses its lock and
  two waiters can both delete it.
- Don't delete the lock file: only the open handle matters, and deleting it races with a waiter.

## 3. Minimal Usage

```cpp
const auto lock = InterprocessFileLock::Acquire(target + ".lock", std::chrono::milliseconds(3000));
if (!lock) {
	return "Another editor instance is saving.";
}
ReadMergeWrite(target); // the lock is released when `lock` goes out of scope
```

## 4. Invariants & Pitfalls

- The operating system keeps the lock while the owner runs, however long it pauses, and drops it when the
  process exits or crashes. Nothing ever has to decide that a lock is stale.
- On POSIX the lock belongs to the open file description, so a second `TryAcquire` in the same process
  conflicts too; the tests rely on that.
- Other programs may open the lock file (backup tools, virus scanners) without taking the lock.
- A lock file that cannot be opened (permissions, missing folder) is reported through `open_error` at once,
  not as a held lock after the timeout.
