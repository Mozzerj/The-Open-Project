# The build runner uses synthetic rows to test Windows ZIP checks without a GPU.
# Temporary files exercise the real packaging and comparison paths safely.
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import unittest

from benchmark_results import compare, load, spikes
from io import StringIO
from package_results import package


class Packaging(unittest.TestCase):
    def test_spike(self):
        trace = StringIO("frame,frame_ms,gpuFrame,gpu_ms\n1,8,0,-1\n2,55,1,6\n3,7,2,40\n")
        window = list(spikes(trace))
        self.assertEqual(len(window), 3)
        self.assertEqual(window[1], ("spike","2",{"frame_ms":"55"},{"gpu_ms":"40"}))

    def test_capture(self):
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
            header += "".join(f"Benchmark {name} mode=fifo\n" for name in names)
            log.write_text(header + "Benchmark complete\nEND Windows test\n")
            with phases.open("w") as summary, frames.open("w") as raw:
                print("phase,first_frame,frames,requested_frames,mode,ticks,mean_ms,p50_ms,p95_ms,p99_ms,"
                      "wall_ms,mission,survey_revision,active_actors,vehicles,objects,end_reason", file=summary)
                print("frame,mode,ticks,frame_ms,submitted,present_queued,gpu_ms,gpuFrame," + ",".join(f"tick{i}_ms" for i in range(1, 9)), file=raw)
                frame = 0
                for name, n in zip(names, [360, 360, 960, 960, 360]):
                    ticks = 2 if name == "live" else 0
                    print(f"{name},{frame+1},{n},{n},fifo,{ticks*n},5,5,5,5,{n*5},mission,1,0,1,0,complete",
                          file=summary)
                    for _ in range(n):
                        frame += 1
                        print(f"{frame},fifo,{ticks},5,1,1,-1,0," + ("1,1" if ticks else ",") + ","*6, file=raw)
            original = package(root, True)
            self.assertEqual(len(load(original)[1]), 5)
            self.assertEqual(load(original)[2], ((5, 5, 5), (1, 1, 1), 0, 0, 3000))
            log.write_text(log.read_text().replace("Machine test", "Machine other"))
            with self.assertRaises(ValueError):
                compare(original, package(root, True))
            rows = frames.read_text()
            for bad in (rows[:rows.rfind("\n", 0, -1)], rows.replace("3000,fifo,2", "3000,fifo,0"),
                        rows.replace("1,fifo,0,5,1,1", "1,fifo,0,5,1,0")):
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
