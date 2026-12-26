"""Offline M07 backend trial. Compare durable dirty writes and interrupt a
child before publishing. Uses only disposable local files and Python SQLite."""
import os
from pathlib import Path
import sqlite3
import statistics
import subprocess
import sys
import tempfile
import time

PAGE = bytes(4096)
COUNT = 2048


def database(path, mode):
    db = sqlite3.connect(path)
    assert db.execute("pragma journal_mode=" + mode).fetchone()[0] == mode
    db.execute("pragma synchronous=full")
    return db


def publish(path, mode, revision, interrupt=False):
    value = revision.to_bytes(4, "little") + PAGE[4:]
    if mode == "file":
        tmp = path.with_suffix(".pending")
        with tmp.open("wb") as out:
            out.write(value)
            out.write(PAGE * (COUNT - 1))
            out.flush()
            os.fsync(out.fileno())
        if interrupt:
            os._exit(17)
        os.replace(tmp, path)
        if os.name != "nt":
            fd = os.open(path.parent, os.O_RDONLY)
            os.fsync(fd)
            os.close(fd)
    else:
        db = database(path, mode)
        with db:
            db.execute("update pages set data=? where id=0", (value,))
            if interrupt:
                os._exit(17)
        db.close()


def trial(path, mode):
    if mode != "file":
        db = database(path, mode)
        with db:
            db.execute("create table pages(id integer primary key, data blob)")
            db.executemany("insert into pages values(?,?)", ((i, PAGE) for i in range(COUNT)))
        db.close()
    timings = []
    for n in range(11):
        start = time.perf_counter()
        publish(path, mode, n)
        timings.append((time.perf_counter() - start) * 1000)
    result = subprocess.run([sys.executable, __file__, path, mode], check=False)
    assert result.returncode == 17
    if mode == "file":
        data = path.read_bytes()[:4]
    else:
        db = database(path, mode)
        data = db.execute("select data from pages where id=0").fetchone()[0][:4]
        db.execute("pragma max_page_count=" + str(db.execute("pragma page_count").fetchone()[0]))
        try:
            with db:
                db.execute("insert into pages values(-1, zeroblob(1048576))")
        except sqlite3.OperationalError as error:
            assert error.sqlite_errorcode == sqlite3.SQLITE_FULL
        else:
            raise AssertionError("Expected storage exhaustion")
        assert db.execute("pragma integrity_check").fetchone()[0] == "ok"
        db.close()
    assert int.from_bytes(data, "little") == 10
    print(mode, "median/max ms", statistics.median(timings[1:]), max(timings[1:]))


if __name__ == "__main__":
    if len(sys.argv) == 3:
        publish(Path(sys.argv[1]), sys.argv[2], 11, True)
    else:
        with tempfile.TemporaryDirectory(dir=".") as folder:
            for backend in ("file", "delete", "wal"):
                trial(Path(folder) / backend, backend)
