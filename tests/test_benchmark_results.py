# The build runner uses synthetic rows to test Windows ZIP checks without a GPU.
# Temporary files exercise the real packaging and comparison paths safely.
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import unittest

from benchmark_results import GEOMETRY, GPU_INTERVALS, budget_misses, compare, load, phase_samples, spikes
from io import StringIO
from package_results import package


class Packaging(unittest.TestCase):
    def test_work_budgets_and_gpu_origins(self):
        self.assertEqual(budget_misses([8, 9, 10, 11, 20, 5, 24]),
                         {60: (2, 1), 100: (3, 2), 120: (5, 4)})
        self.assertEqual(budget_misses([1000 / 120])[120], (0, 0))
        phases = [{"phase": "a", "first_frame": 1, "frames": 2},
                  {"phase": "b", "first_frame": 3, "frames": 2}]
        rows = [{"gpuFrame": i, "gpu_ms": t, "frame_ms": 8}
                for i, t in [(0, -1), (0, -1), (1, 19), (2, 9)]]
        a, b = phase_samples(rows, phases)
        self.assertEqual(a[2:], (0, 14))
        self.assertEqual(b[2:], (2, None))

    def test_spike(self):
        trace = StringIO("frame,frame_ms,gpuFrame,gpu_ms\n1,8,0,-1\n2,55,1,6\n3,7,2,40\n")
        window = list(spikes(trace))
        self.assertEqual(len(window), 3)
        self.assertEqual(window[1], ("spike","2",{"frame_ms":"55"},{"gpu_ms":"40"}))
        detailed = StringIO("frame,frame_ms,gpuFrame,gpu_ms,gpu_setup_ms,world_ms," + ",".join(GEOMETRY) +
                            "\n1,55,1,21,1,15,3,4,-1,-1\n")
        self.assertEqual(next(spikes(detailed))[3]["world_unattributed_ms"], 8)

    def test_capture(self):
        self.capture(False)

    def test_driving(self):
        self.capture(True)

    def test_rescue(self):
        self.capture(False, True)

    def capture(self, driving, rescue=False):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "build").mkdir()
            (root / "build/test-start").touch()
            for file in ("Performance.csv", "Traction.csv", "Frames.csv", "Windows-Test.log"):
                (root / file).touch()
            with ZipFile(package(root, False)) as archive:
                self.assertEqual(len(archive.namelist()), 4)
            log = root / "Windows-Test.log"
            phases = root / "Benchmark.csv"
            frames = root / "Frames.csv"
            names = ["ground_first", "ground_repeat", "crossing_first", "crossing_repeat", "live"]
            header = "Machine test\nCompiler test\nVulkan 1.3 device=test\nWorkload release test\n"
            counts = [360, 360, 960, 960, 360]
            if driving:
                header = header.replace("release test", "release driving-v1 test")
                names += ["optics", "stock_board", "stock_drive", "assisted_board", "assisted_drive"]
                counts += [120, 176, 600, 176, 600]
            if rescue:
                header = header.replace("release test", "release rescue-v1 test")
                header += "Rescue verified treatment, boarding, handover and next dispatch\n"
                names = ["startup", "outbound", "collection", "return_flight", "hospital"]
                counts = [696, 3300, 1400, 3100, 1700]
            header += "".join(f"Benchmark {name} mode=fifo\n" for name in names)
            log.write_text(header + "Benchmark complete\nEND Windows test\n")
            with phases.open("w") as summary, frames.open("w") as raw:
                print("phase,first_frame,frames,requested_frames,mode,ticks,mean_ms,p50_ms,p95_ms,p99_ms,"
                      "wall_ms,mission,survey_revision,active_actors,vehicles,objects,end_reason,end_z", file=summary)
                print("frame,mode,ticks,frame_ms,submitted,present_queued,gpu_ms,gpuFrame," + ",".join(f"tick{i}_ms" for i in range(1, 9)), file=raw)
                frame = 0
                for name, n in zip(names, counts):
                    ticks = 2 if rescue or frame >= 2640 else 0
                    z = -120 if name.endswith("_drive") else -166
                    print(f"{name},{frame+1},{n},{n},fifo,{ticks*n},5,5,5,5,{n*5},mission,1,0,1,0,complete,{z}",
                          file=summary)
                    for _ in range(n):
                        frame += 1
                        print(f"{frame},fifo,{ticks},5,1,1,-1,0," + ("1,1" if ticks else ",") + ","*6, file=raw)
            original = package(root, True)
            self.assertEqual(len(load(original)[1]), len(names))
            self.assertEqual(load(original)[2], ((5, 5, 5), (1, 1, 1), 0, 0, sum(counts)))
            if driving or rescue:
                old_rows = frames.read_text()
                lines = old_rows.splitlines()
                lines[0] += "," + ",".join((*GPU_INTERVALS, *GEOMETRY, "previous_interval_ms"))
                for i in range(1, len(lines)):
                    if i <= 2:
                        lines[i] += ",-1" * 10
                    else:
                        lines[i] = lines[i].replace(",1,1,-1,0,", f",1,1,6,{i-2},") + ",1" * 6 + ",0.2,0.3,-1,-1"
                    lines[i] += ",-1" if i == 1 else ",6"
                log.write_text((header + "Benchmark complete\nEND Windows test\n").replace("-v1 ", "-v2 "))
                with self.assertRaisesRegex(ValueError, "Missing v2"):
                    package(root, True)
                frames.write_text("\n".join(lines))
                current = package(root, True)
                self.assertEqual(load(current)[2][3], sum(counts)-2)
                with self.assertRaisesRegex(ValueError, "Different hardware"):
                    compare(original, current)
                for bad, reason in [(lines[3].replace(",1,1,6,1,", ",1,1,6,2,"), "Shifted"),
                                    (lines[3].replace(",0.2,", ",nan,"), "geometry"),
                                    (lines[3].rsplit(",", 1)[0], "Malformed")]:
                    frames.write_text("\n".join(lines[:3] + [bad] + lines[4:]))
                    with self.assertRaisesRegex(ValueError, reason):
                        package(root, True)
                lines[3] = lines[3].replace(",1,1,6,1,", ",1,1,8,1,")
                frames.write_text("\n".join(lines))
                with self.assertRaisesRegex(ValueError, "GPU intervals"):
                    package(root, True)
                frames.write_text(old_rows)
                log.write_text(header + "Benchmark complete\nEND Windows test\n")
            if driving:
                good = phases.read_text()
                phases.write_text(good.replace("complete,-120", "complete,-165", 1))
                with self.assertRaisesRegex(ValueError, "forward progress"):
                    package(root, True)
                phases.write_text(good)
            elif rescue:
                good = log.read_text()
                log.write_text(good.replace("Rescue verified", "Interrupted"))
                with self.assertRaisesRegex(ValueError, "Incomplete rescue"):
                    package(root, True)
                log.write_text(good)
            else:
                log.write_text(log.read_text().replace("release test", "release driving-v1 test"))
                with self.assertRaisesRegex(ValueError, "Missing release workload"):
                    package(root, True)
                log.write_text(log.read_text().replace("release driving-v1 test", "release test"))
            log.write_text(log.read_text().replace("Machine test", "Machine other"))
            with self.assertRaises(ValueError):
                compare(original, package(root, True))
            rows = frames.read_text()
            for bad in (rows[:rows.rfind("\n", 0, -1)], rows.replace("3000,fifo,2", "3000,fifo,0"),
                        rows.replace(",5,1,1,-1,", ",5,1,0,-1,", 1)):
                frames.write_text(bad)
                with self.assertRaises(ValueError):
                    package(root, True)
            frames.write_text(rows)
            log.write_text(header)
            with self.assertRaises(ValueError):
                package(root, True)
            os.utime(frames, (1, 1))
            with self.assertRaises(ValueError):
                package(root, False)


if __name__ == "__main__":
    unittest.main()
