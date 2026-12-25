import pathlib
import statistics
import subprocess
import sys
import time


ROOT = pathlib.Path(__file__).resolve().parents[1]
SAMPLES = 5


def measure(command):
    durations = []
    for _ in range(SAMPLES + 1):
        started = time.perf_counter()
        completed = subprocess.run(
            command, capture_output=True, text=True, check=True
        )
        durations.append(time.perf_counter() - started)
        matching_result = False
        for line in completed.stdout.splitlines():
            try:
                matching_result = float(line.strip()) == 49995000
            except ValueError:
                continue
            if matching_result:
                break
        if not matching_result:
            raise RuntimeError("benchmark output did not match expected result")
    return durations[1:]


def main():
    if len(sys.argv) != 2:
        print("Usage: python benchmarks\\run_comparison.py <intent.exe>",
              file=sys.stderr)
        return 2
    interpreter = pathlib.Path(sys.argv[1]).resolve()
    if not interpreter.is_file():
        print("Interpreter executable not found: {}".format(interpreter),
              file=sys.stderr)
        return 2

    intent_command = [str(interpreter), str(ROOT / "benchmarks" / "sum_loop.in")]
    python_command = [
        sys.executable,
        str(ROOT / "benchmarks" / "sum_reference.py"),
        "10000",
    ]
    for label, command in (("INTENT", intent_command), ("Python", python_command)):
        samples = measure(command)
        print("{} median wall time: {:.6f}s ({} measured runs)".format(
            label, statistics.median(samples), len(samples)
        ))
    print("Wall-time comparison only; this does not measure energy use.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
