# Windows packaging and comparisons use this to reject partial or different work.
# Read the phase table and raw rows so an average cannot hide missing frames.
"""Compare two M01 benchmark ZIPs with Python, independent of the game install."""
import csv
import io
import math
from pathlib import Path
import sys
from zipfile import ZipFile


def require(valid, message):
    if not valid:
        raise ValueError(message)


def validate(log, phases, frames):
    lines = log.splitlines()
    require("Benchmark complete" in lines and "END Windows test" in lines,
            "Benchmark was cancelled or unfinished")
    meta = []
    for key in ("Workload ", "Vulkan 1.3 device=", "Machine ", "Compiler "):
        values = [line for line in lines if line.startswith(key)]
        require(len(values) == 1, "Missing or duplicate " + key)
        meta.append(values[0])
    meta.extend(line for line in lines if line.startswith("Primary display nominal Hz="))
    rows = list(csv.DictReader(phases))
    require(rows and len(rows) == sum(line.startswith("Benchmark ") and " mode=" in line
                                      for line in lines), "Missing phase summaries")
    names = [row["phase"] for row in rows]
    require([line.split(" mode=")[0][10:] for line in lines if line.startswith("Benchmark ") and " mode=" in line] == names,
            "Log and phase names differ")
    rescue = meta[0].startswith("Workload release rescue-v1 ")
    if rescue:
        require(names == ["startup", "outbound", "collection", "return_flight", "hospital"],
                "Missing rescue workload")
        require([int(r["requested_frames"]) for r in rows] == [696, 3300, 1400, 3100, 1700],
                "Wrong rescue frame counts")
        require(len({(r["mission"], r["survey_revision"]) for r in rows}) == 1, "Mixed missions")
        require("Rescue verified treatment, boarding, handover and next dispatch" in lines,
                "Incomplete rescue")
    elif meta[0].startswith("Workload release "):
        expected_names = ["ground_first", "ground_repeat", "crossing_first", "crossing_repeat", "live"]
        counts = [360, 360, 960, 960, 360]
        # Keep pre-driving archives readable, but never accept them as a new run.
        driving = meta[0].startswith("Workload release driving-v1 ")
        if driving:
            expected_names += ["optics", "stock_board", "stock_drive", "assisted_board", "assisted_drive"]
            counts += [120, 176, 600, 176, 600]
        require(names == expected_names, "Missing release workload")
        require([int(r["requested_frames"]) for r in rows] == counts, "Wrong release frame counts")
        if driving:
            require(len({(r["mission"], r["survey_revision"]) for r in rows}) == 1, "Mixed missions")
            for board, drive in (rows[6:8], rows[8:10]):
                progress = float(drive["end_z"]) - float(board["end_z"])
                require(math.isfinite(progress) and progress >= 35,
                        drive["phase"] + " made less than 35 m forward progress. Retain raw logs")
    else:
        require(meta[0].startswith("Workload reference "), "Unknown workload")
        required = {"empty", "infantry", "warm", "pacing", "forest", "optics", "boarding",
                    "departure", "track", "ruts", "stock_boarding", "stock_departure", "stock_track"}
        require(required.issubset(names), "Missing reference workload")
    raw = csv.DictReader(frames)
    frame = 0
    work = []
    intervals, steps = [], []
    gpu_frames = set()
    worst = streak = 0
    for row in rows:
        name = row["phase"]
        count, requested = int(row["frames"]), int(row["requested_frames"])
        require(int(row["first_frame"]) == frame + 1 and 0 < count <= requested, "Invalid frame range")
        if name in ("track", "stock_track"):
            require(row["end_reason"] == "finish" and float(row["end_z"]) >= 170,
                    "Mobility route unfinished. Retain raw logs for diagnosis")
        else:
            require(count == requested and row["end_reason"] == "complete", "Truncated phase " + name)
        advancing = rescue or name in {"empty", "infantry", "forest", "optics", "boarding", "departure", "track",
                             "ruts", "stock_boarding", "stock_departure", "stock_track", "live",
                             "stock_board", "stock_drive", "assisted_board", "assisted_drive"}
        for field in ("mean_ms", "p50_ms", "p95_ms", "p99_ms", "wall_ms"):
            value = float(row[field])
            require(math.isfinite(value) and value > 0, "Invalid " + field)
        expected = 2 if advancing else 0
        require(int(row["ticks"]) == count * expected, "Missing ticks in " + name)
        for _ in range(count):
            frame += 1
            sample = next(raw, None)
            require(sample and int(sample["frame"]) == frame and int(sample["ticks"]) == expected
                    and sample["mode"] == row["mode"], "Frame mismatch at " + str(frame))
            require(None not in sample and math.isfinite(float(sample["frame_ms"])) and float(sample["frame_ms"]) > 0,
                    "Invalid frame duration")
            require(sample["submitted"] == "1" and
                    sample["present_queued"] == ("0" if row["mode"] == "offscreen" else "1"),
                    "Missing submission or presentation at " + str(frame))
            intervals.append(float(sample["frame_ms"]))
            streak = streak + 1 if intervals[-1] > 1000 / 60 else 0
            worst = max(worst, streak)
            gpu = float(sample["gpu_ms"])
            require(math.isfinite(gpu) and (gpu == -1 or gpu >= 0), "Invalid GPU time")
            if gpu >= 0:
                origin = int(sample["gpuFrame"])
                require(0 < origin <= frame and origin not in gpu_frames, "Invalid GPU frame")
                gpu_frames.add(origin)
            for i in range(1, 9):
                duration = sample[f"tick{i}_ms"]
                require((duration == "" if i > expected else
                         math.isfinite(float(duration)) and float(duration) >= 0), "Invalid step time")
                if i <= expected:
                    steps.append(float(duration))
        work.append(tuple(row[k] for k in ("mission", "survey_revision", "phase", "mode",
                    "frames", "requested_frames", "ticks", "active_actors", "vehicles", "objects", "end_reason")))
    require(next(raw, None) is None, "Unmatched frame rows")

    # Pool actual samples across all phases, including warm-ups. Never average percentiles.
    def percentiles(values):
        values.sort()
        return tuple(values[math.ceil(q * len(values)) - 1] for q in (.50, .95, .99))

    return (meta, work), rows, (percentiles(intervals), percentiles(steps), worst, len(gpu_frames), frame)


def load(path):
    with ZipFile(path) as z:
        def source(name):
            return io.StringIO(z.read(name).decode("utf-8", errors="replace"))
        return validate(source("Windows-Test.log").read(), source("Benchmark.csv"), source("Frames.csv"))


def spikes(stream, limit=3):
    """Keep the full CSV off the game thread. Join delayed GPU timings to their submit frame."""
    rows = list(csv.DictReader(stream))
    gpu = {r.get("gpuFrame"): r for r in rows if r.get("gpuFrame") not in (None, "", "0")}
    ranked = sorted(range(len(rows)), key=lambda i: float(rows[i]["frame_ms"]), reverse=True)
    chosen = []
    for i in ranked:
        if len(chosen) >= limit or float(rows[i]["frame_ms"]) <= 1000/60:
            break
        if any(abs(i-j) <= 4 for j in chosen):
            continue
        chosen.append(i)
        for j in range(max(0,i-2), min(len(rows),i+3)):
            r = rows[j]
            timing = gpu.get(r["frame"], {})
            fields = ("frame_ms", "simulation_ms", "backlog_ms", "prepare", "record", "wait",
                      "acquire_ms", "present_ms", "allocations", "bytes", "landscape_upload_bytes",
                      "pending_tiles", "tree_prepare_ms", "cover_prepare_ms")
            passes = ("gpu_ms","near_ms","far_ms","ground_gpu_ms","plant_gpu_ms",
                      "lens_ground_gpu_ms","lens_plant_gpu_ms")
            yield ("spike" if j == i else "nearby", r["frame"],
                   {k:r[k] for k in fields if k in r}, {k:timing[k] for k in passes if k in timing})


def compare(before, after):
    left, a, first = load(before)
    right, b, second = load(after)
    require(left == right, "Different hardware, content, modes or completed work")
    for label, (frames, ticks, worst, samples, count) in (("Before", first), ("After", second)):
        print(label, "all phases p50/p95/p99 ms", "frames", frames, "steps", ticks,
              "longest streak over 60 Hz budget", worst, "GPU samples", f"{samples}/{count}")
    for path in (before, after):
        with ZipFile(path) as z, z.open("Frames.csv") as data:
            for record in spikes(io.TextIOWrapper(data,encoding="utf-8")):
                print(path.name, *record)
    for x, y in zip(a, b):
        delta = 100 * (float(y["wall_ms"]) / float(x["wall_ms"]) - 1)
        print(x["phase"], x["mode"], f"wall time {delta:+.2f}%", "p99 ms", x["p99_ms"], "->", y["p99_ms"])


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Expected baseline.zip and candidate.zip")
    compare(Path(sys.argv[1]), Path(sys.argv[2]))
